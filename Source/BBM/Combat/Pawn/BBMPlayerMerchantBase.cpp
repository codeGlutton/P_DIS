#include "Combat/Pawn/BBMPlayerMerchantBase.h"
#include "Combat/Pawn/BBMPlayerCharacterDefinition.h"
#include "Global/BBMGlobalSettings.h"
#include "Inventory/BBMInventoryComponent.h"
#include "Inventory/BBMInventoryDefinition.h"
#include "Inventory/BBMInventory.h"
#include "Item/DISItemStack.h"
#include "Item/BBMItemEntry.h"
#include "Item/BBMItemDefinition.h"
#include "Item/BBMItemProfileTypes.h"
#include "Save/BBMRunSaveGame.h"
#include "Combat/GAS/BBMAttributeSet.h"

ABBMPlayerMerchantBase::ABBMPlayerMerchantBase() :
	InventoryComponent(nullptr),
	CurrentGold(0)
{
	// 플레이어 상인 기본 팀 설정
	SetGenericTeamId(FGenericTeamId(static_cast<uint8>(EBBMTeamType::Player)));

	// 배낭 인벤토리 래퍼 컴포넌트 서브오브젝트 생성
	InventoryComponent = CreateDefaultSubobject<UBBMInventoryComponent>(TEXT("InventoryComponent"));
}

void ABBMPlayerMerchantBase::InitializeFromDefinition_Implementation()
{
	Super::InitializeFromDefinition_Implementation();

	// 플레이어 정의 에셋 기반 배낭 인벤토리 자동 초기화
	InitializeInventoryFromDefinition();
}

void ABBMPlayerMerchantBase::UpdateBeatSequence()
{
	GenerateBeatSequenceFromInventory();
}

const FBBMBeatSequence& ABBMPlayerMerchantBase::GetCurrentBeatSequence() const
{
	return CachedBeatSequence;
}

FBBMBeatSequence ABBMPlayerMerchantBase::GenerateBeatSequenceFromInventory()
{
	const int32 MaxBeatsPerTurn = UBBMGlobalSettings::GetMaxBeatsPerTurn();

	CachedBeatSequence = FBBMBeatSequence();
	CachedBeatSequence.Beats.SetNum(MaxBeatsPerTurn); // 턴 최대 비트 슬롯 기본 확보

	UBBMInventory* TargetInventory = GetInventory();
	if (TargetInventory == nullptr)
	{
		return CachedBeatSequence;
	}

	// 1. 인벤토리 Definition의 ExtractionOrder에 따라 정렬된 아이템 스택 목록 획득
	const TArray<UDISItemStack*> OrderedStacks = TargetInventory->GetItemStacksInExtractionOrder();

	int32 CurrentBeat = 0;

	// 이번 턴 타임라인에 등록 확정된 아이템 스택 목록 (무기 이관, 장비 이관 및 소모품 1스택 차감 처리용)
	TArray<UDISItemStack*> StacksToArchiveUsedWeapons;
	TArray<UDISItemStack*> StacksToArchiveEquipment;
	TArray<UDISItemStack*> StacksToConsume;

	// 2. 순차적으로 아이템 비트를 누적하여 최대 비트 타임라인 구성
	for (UDISItemStack* ItemStack : OrderedStacks)
	{
		if (ItemStack == nullptr || ItemStack->IsEmpty() == true)
		{
			continue;
		}

		// 아이템이 점유하는 칸 수(Point Count)가 곧 행동에 필요한 비트 수
		const int32 ItemBeatCost = ItemStack->GetOccupiedPoints().Num();
		if (ItemBeatCost <= 0)
		{
			continue;
		}

		const int32 StartBeat = CurrentBeat;
		const int32 EndBeat = StartBeat + ItemBeatCost;

		// 최대 비트 초과 시 타임라인 등록 중단 (Overflow로 이번 턴 미실행 및 배낭 유지)
		if (EndBeat > MaxBeatsPerTurn)
		{
			break;
		}

		// 아이템의 비트 시퀀스 획득 (BBMItemEntry의 DynamicBeatSequence 우선, 없을 시 BBMItemDefinition의 BeatSequence)
		const FBBMBeatSequence* ItemSeq = nullptr;
		const UBBMItemEntry* BBMEntry = Cast<UBBMItemEntry>(ItemStack->GetTopEntry());
		if (BBMEntry != nullptr)
		{
			ItemSeq = &BBMEntry->GetDynamicBeatSequence();
		}
		else if (ItemStack->GetTopEntry() != nullptr)
		{
			const UBBMItemDefinition* ItemDef = Cast<UBBMItemDefinition>(ItemStack->GetTopEntry()->GetItemDefinition());
			if (ItemDef != nullptr)
			{
				ItemSeq = &ItemDef->GetBeatSequence();
			}
		}

		// 비트 액션 및 애니메이션 복사
		for (int32 BeatOffset = 0; BeatOffset < ItemBeatCost; ++BeatOffset)
		{
			const int32 TargetBeat = StartBeat + BeatOffset;
			if (ItemSeq != nullptr && ItemSeq->Beats.IsValidIndex(BeatOffset) == true)
			{
				CachedBeatSequence.Beats[TargetBeat] = ItemSeq->Beats[BeatOffset];
			}
		}

		// 비트 구간 지속 효과(EffectRanges) 및 Anim Layer(AnimLayerRanges) 시간 오프셋 시프트 및 등록
		if (ItemSeq != nullptr)
		{
			for (const FBBMBeatEffectRange& Range : ItemSeq->EffectRanges)
			{
				FBBMBeatEffectRange ShiftedRange = Range;
				ShiftedRange.StartBeat += StartBeat;
				ShiftedRange.EndBeat += StartBeat;
				ShiftedRange.EndBeat = FMath::Min(ShiftedRange.EndBeat, MaxBeatsPerTurn);

				if (ShiftedRange.IsValid() == true)
				{
					CachedBeatSequence.EffectRanges.Add(ShiftedRange);
				}
			}

			for (const FBBMBeatAnimLayerRange& LayerRange : ItemSeq->AnimLayerRanges)
			{
				FBBMBeatAnimLayerRange ShiftedRange = LayerRange;
				ShiftedRange.StartBeat += StartBeat;
				ShiftedRange.EndBeat += StartBeat;
				ShiftedRange.EndBeat = FMath::Min(ShiftedRange.EndBeat, MaxBeatsPerTurn);

				if (ShiftedRange.IsValid() == true)
				{
					CachedBeatSequence.AnimLayerRanges.Add(ShiftedRange);
				}
			}
		}

		// 등록 확정된 아이템의 유형별 사후 분류 (무기 -> UsedItemStorage 이관, 장비 -> UsedEquipmentStorage 이관, 소모품 -> 1스택 차감)
		if (const UDISItemEntry* TopEntry = ItemStack->GetTopEntry(); TopEntry != nullptr)
		{
			if (const UDISItemDefinition* ItemDef = TopEntry->GetItemDefinition(); ItemDef != nullptr)
			{
				const FGameplayTag& TypeTag = ItemDef->ItemTypeTag;
				if (TypeTag.MatchesTag(BBMItemTypeTags::Item_Weapon) == true)
				{
					StacksToArchiveUsedWeapons.Add(ItemStack);
				}
				else if (TypeTag.MatchesTag(BBMItemTypeTags::Item_Equipment) == true)
				{
					StacksToArchiveEquipment.Add(ItemStack);
				}
				else if (TypeTag.MatchesTag(BBMItemTypeTags::Item_Consumable) == true)
				{
					StacksToConsume.Add(ItemStack);
				}
			}
		}

		CurrentBeat = EndBeat;
	}

	// 3. 등록 확정된 무기 이관(UsedItemStorage), 장비 이관(UsedEquipmentStorage) 및 소모품 1스택 차감 처리
	if (InventoryComponent != nullptr)
	{
		for (UDISItemStack* WeaponStack : StacksToArchiveUsedWeapons)
		{
			InventoryComponent->ArchiveUsedItem(WeaponStack);
		}

		for (UDISItemStack* EquipStack : StacksToArchiveEquipment)
		{
			InventoryComponent->ArchiveEquipment(EquipStack);
		}
	}

	for (UDISItemStack* ConsumableStack : StacksToConsume)
	{
		if (ConsumableStack == nullptr)
		{
			continue;
		}

		ConsumableStack->PopEntry();
		if (ConsumableStack->IsEmpty() == true)
		{
			TargetInventory->ClearItemStack(ConsumableStack);
		}
	}

	return CachedBeatSequence;
}

void ABBMPlayerMerchantBase::ClearBeatSequence()
{
	const int32 MaxBeatsPerTurn = UBBMGlobalSettings::GetMaxBeatsPerTurn();
	CachedBeatSequence = FBBMBeatSequence();
	CachedBeatSequence.Beats.SetNum(MaxBeatsPerTurn);
}

bool ABBMPlayerMerchantBase::HasUsableCombatItemsInInventory() const
{
	UBBMInventory* TargetInventory = GetInventory();
	if (TargetInventory == nullptr)
	{
		return false;
	}

	const int32 MaxBeatsPerTurn = UBBMGlobalSettings::GetMaxBeatsPerTurn();
	const TArray<UDISItemStack*> OrderedStacks = TargetInventory->GetItemStacksInExtractionOrder();

	for (const UDISItemStack* ItemStack : OrderedStacks)
	{
		if (ItemStack == nullptr || ItemStack->IsEmpty() == true)
		{
			continue;
		}

		const int32 ItemBeatCost = ItemStack->GetOccupiedPoints().Num();
		if (ItemBeatCost > 0 && ItemBeatCost <= MaxBeatsPerTurn)
		{
			return true;
		}
	}

	return false;
}

UBBMInventoryComponent* ABBMPlayerMerchantBase::GetInventoryComponent() const
{
	return InventoryComponent;
}

UBBMInventory* ABBMPlayerMerchantBase::GetInventory() const
{
	if (InventoryComponent != nullptr)
	{
		return InventoryComponent->GetInventory();
	}
	return nullptr;
}

const UBBMPlayerCharacterDefinition* ABBMPlayerMerchantBase::GetPlayerCharacterDefinition() const
{
	return Cast<const UBBMPlayerCharacterDefinition>(CombatantDefinition.Get());
}

void ABBMPlayerMerchantBase::InitializeInventoryFromDefinition()
{
	if (InventoryComponent == nullptr)
	{
		return;
	}

	const UBBMPlayerCharacterDefinition* PlayerDef = GetPlayerCharacterDefinition();
	if (PlayerDef != nullptr)
	{
		if (const UBBMInventoryDefinition* InvenDef = PlayerDef->GetInventoryDefinition().LoadSynchronous(); InvenDef != nullptr)
		{
			InventoryComponent->InitializeInventory(InvenDef);
		}
	}
}

int32 ABBMPlayerMerchantBase::GetGold() const
{
	return CurrentGold;
}

void ABBMPlayerMerchantBase::SetGold(int32 InGold)
{
	CurrentGold = FMath::Max(0, InGold);
}

void ABBMPlayerMerchantBase::AddGold(int32 InAmount)
{
	CurrentGold = FMath::Max(0, CurrentGold + InAmount);
}

bool ABBMPlayerMerchantBase::ApplyRunSaveData(const UBBMRunSaveGame* RunData)
{
	if (RunData == nullptr)
	{
		return false;
	}

	// 1. 골드 복원
	SetGold(RunData->CurrentGold);

	// 2. GAS 체력 스탯 복원
	if (UBBMAttributeSet* AttrSet = GetAttributeSet(); AttrSet != nullptr)
	{
		if (RunData->CurrentHealth > 0.0f)
		{
			AttrSet->SetHealth(RunData->CurrentHealth);
		}
		if (RunData->MaxHealth > 0.0f)
		{
			AttrSet->SetMaxHealth(RunData->MaxHealth);
		}
	}

	// 3. 배낭 인벤토리 슬롯 및 보관 장비 복원
	if (InventoryComponent != nullptr)
	{
		if (RunData->SavedInventorySlots.Num() > 0 || RunData->ArchivedEquipments.Num() > 0)
		{
			InventoryComponent->RestoreInventoryFromSaveRecords(RunData->SavedInventorySlots, RunData->ArchivedEquipments);
		}
		else
		{
			// 저장된 인벤토리 레코드가 비어있다면 정적 정의 기본 인벤토리로 초기화
			InitializeInventoryFromDefinition();
		}
	}

	return true;
}
