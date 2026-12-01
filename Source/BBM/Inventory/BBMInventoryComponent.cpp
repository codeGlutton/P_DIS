#include "Inventory/BBMInventoryComponent.h"
#include "Inventory/BBMInventory.h"
#include "Inventory/BBMInventoryDefinition.h"
#include "Item/DISItemStack.h"
#include "Item/DISItemEntry.h"
#include "Item/DISItemTypes.h"
#include "Item/BBMItemDefinition.h"

UBBMInventoryComponent::UBBMInventoryComponent() :
	Inventory(nullptr)
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UBBMInventoryComponent::InitializeInventory(const UBBMInventoryDefinition* InDefinition)
{
	if (InDefinition == nullptr)
	{
		UE_LOG(LogTemp, Warning, TEXT("[UBBMInventoryComponent] InitializeInventory failed: InDefinition is nullptr."));
		return;
	}

	// 인벤토리 인스턴스가 없으면 새로 생성
	if (Inventory == nullptr)
	{
		Inventory = NewObject<UBBMInventory>(this, UBBMInventory::StaticClass());
	}

	// 정적 정의 에셋 기반으로 인벤토리 슬롯 및 강화 초기화 실행 (인벤토리 내부에서 정의 참조 보관)
	Inventory->InitializeInventory(InDefinition);
}

void UBBMInventoryComponent::ClearAllInventory()
{
	if (Inventory != nullptr)
	{
		const int32 TotalSlots = Inventory->GetSlotCount();
		for (int32 SlotIdx = 0; SlotIdx < TotalSlots; ++SlotIdx)
		{
			Inventory->ClearSlot(SlotIdx);
		}
	}

	UsedEquipmentStorage.Empty();
	UsedItemStorage.Empty();
	InitialItemPlacements.Empty();
}

bool UBBMInventoryComponent::RestoreInventoryFromSaveRecords(
	const TArray<FBBMInventorySlotSaveRecord>& SlotRecords,
	const TArray<FBBMEquipmentSaveRecord>& ArchivedRecords
)
{
	if (Inventory == nullptr)
	{
		UE_LOG(LogTemp, Warning, TEXT("[UBBMInventoryComponent] RestoreInventoryFromSaveRecords failed: Inventory is nullptr."));
		return false;
	}

	// 1. 기존 슬롯 및 분리 보관소 초기화
	ClearAllInventory();

	// 2. 인벤토리 슬롯 아이템 복원
	for (const FBBMInventorySlotSaveRecord& Record : SlotRecords)
	{
		if (Record.SlotIndex == INDEX_NONE || Record.ItemDefinitionPath.IsNull() == true || Record.StackCount <= 0)
		{
			continue;
		}

		UBBMItemDefinition* ItemDef = Cast<UBBMItemDefinition>(Record.ItemDefinitionPath.TryLoad());
		if (ItemDef == nullptr)
		{
			UE_LOG(LogTemp, Warning, TEXT("[UBBMInventoryComponent] Restore failed to load ItemDefinition at path: %s"), *Record.ItemDefinitionPath.ToString());
			continue;
		}

		UDISItemStack* ItemStack = NewObject<UDISItemStack>(Inventory);
		for (int32 i = 0; i < Record.StackCount; ++i)
		{
			UDISItemEntry* Entry = NewObject<UDISItemEntry>(ItemStack);
			Entry->InitializeEntry(ItemDef);
			ItemStack->PushEntry(Entry);
		}

		ItemStack->SetRotation(Record.Rotation);

		const FDISItemPlacementResult PlacementResult = Inventory->SetSlotItemStack(Record.SlotIndex, ItemStack);
		if (PlacementResult.bSuccess == false)
		{
			UE_LOG(LogTemp, Warning, TEXT("[UBBMInventoryComponent] Restore failed to place item at slot %d (Item: %s)"), Record.SlotIndex, *ItemDef->GetName());
		}
	}

	// 3. 분리 보관소(UsedEquipmentStorage) 장비 복원
	for (const FBBMEquipmentSaveRecord& EquipRecord : ArchivedRecords)
	{
		if (EquipRecord.ItemDefinitionPath.IsNull() == true || EquipRecord.StackCount <= 0)
		{
			continue;
		}

		UBBMItemDefinition* EquipDef = Cast<UBBMItemDefinition>(EquipRecord.ItemDefinitionPath.TryLoad());
		if (EquipDef == nullptr)
		{
			continue;
		}

		UDISItemStack* EquipStack = NewObject<UDISItemStack>(this);
		for (int32 i = 0; i < EquipRecord.StackCount; ++i)
		{
			UDISItemEntry* Entry = NewObject<UDISItemEntry>(EquipStack);
			Entry->InitializeEntry(EquipDef);
			EquipStack->PushEntry(Entry);
		}

		EquipStack->SetRotation(EquipRecord.Rotation);
		UsedEquipmentStorage.Add(EquipStack);
	}

	return true;
}

UBBMInventory* UBBMInventoryComponent::GetInventory() const
{
	return Inventory;
}

const UBBMInventoryDefinition* UBBMInventoryComponent::GetInventoryDefinition() const
{
	if (Inventory != nullptr)
	{
		return Cast<const UBBMInventoryDefinition>(Inventory->GetInventoryDefinition());
	}
	return nullptr;
}

TArray<UDISItemStack*> UBBMInventoryComponent::GetItemStacksInExtractionOrder() const
{
	if (Inventory != nullptr)
	{
		return Inventory->GetItemStacksInExtractionOrder();
	}
	return TArray<UDISItemStack*>();
}

bool UBBMInventoryComponent::HasValidInventory() const
{
	return Inventory != nullptr;
}

bool UBBMInventoryComponent::ArchiveEquipment(UDISItemStack* InItemStack)
{
	return ArchiveStackToStorage(UsedEquipmentStorage, InItemStack, TEXT("ArchiveEquipment"));
}

bool UBBMInventoryComponent::ArchiveEquipmentAtSlot(int32 SlotIndex)
{
	if (Inventory == nullptr)
	{
		UE_LOG(LogTemp, Warning, TEXT("[UBBMInventoryComponent::ArchiveEquipmentAtSlot] Inventory is nullptr."));
		return false;
	}

	UDISItemStack* StackAtSlot = Inventory->GetSlotItemStack(SlotIndex);
	if (StackAtSlot == nullptr)
	{
		UE_LOG(LogTemp, Warning, TEXT("[UBBMInventoryComponent::ArchiveEquipmentAtSlot] No ItemStack found at slot %d."), SlotIndex);
		return false;
	}

	return ArchiveEquipment(StackAtSlot);
}

bool UBBMInventoryComponent::RestoreArchivedEquipmentToSlot(UDISItemStack* InItemStack, int32 TargetSlotIndex)
{
	return RestoreStackFromStorageToSlot(UsedEquipmentStorage, InItemStack, TargetSlotIndex, TEXT("RestoreArchivedEquipmentToSlot"));
}

UDISItemStack* UBBMInventoryComponent::TakeArchivedEquipment(UDISItemStack* InItemStack)
{
	if (InItemStack == nullptr)
	{
		return nullptr;
	}

	const int32 StackIndex = UsedEquipmentStorage.Find(InItemStack);
	if (StackIndex != INDEX_NONE)
	{
		UDISItemStack* ExtractedStack = UsedEquipmentStorage[StackIndex];
		UsedEquipmentStorage.RemoveAt(StackIndex);
		return ExtractedStack;
	}

	return nullptr;
}

bool UBBMInventoryComponent::RestoreArchivedEquipment(UDISItemStack* InItemStack, bool bTryRotateToFit)
{
	if (InItemStack == nullptr || Inventory == nullptr)
	{
		return false;
	}

	const int32 StackIndex = UsedEquipmentStorage.Find(InItemStack);
	if (StackIndex == INDEX_NONE)
	{
		UE_LOG(LogTemp, Warning, TEXT("[UBBMInventoryComponent::RestoreArchivedEquipment] ItemStack is not found in UsedEquipmentStorage."));
		return false;
	}

	// 비어있는 공간에 최대한 채워 배치 시도
	if (TryFitItemStackIntoEmptySpace(InItemStack, bTryRotateToFit) == true)
	{
		UsedEquipmentStorage.RemoveAt(StackIndex);
		return true;
	}

	return false;
}

int32 UBBMInventoryComponent::RestoreAllArchivedEquipment(TArray<UDISItemStack*>& OutFailedToRestoreStacks, bool bTryRotateToFit)
{
	OutFailedToRestoreStacks.Reset();

	if (Inventory == nullptr)
	{
		UE_LOG(LogTemp, Warning, TEXT("[UBBMInventoryComponent::RestoreAllArchivedEquipment] Inventory is nullptr."));
		OutFailedToRestoreStacks = GatherValidStacksFromStorage(UsedEquipmentStorage);
		return 0;
	}

	int32 RestoredCount = 0;

	// 뒤에서부터 순회하여 성공 시 보관소에서 안전하게 제거
	for (int32 Index = UsedEquipmentStorage.Num() - 1; Index >= 0; --Index)
	{
		UDISItemStack* Stack = UsedEquipmentStorage[Index];
		if (Stack == nullptr)
		{
			UsedEquipmentStorage.RemoveAt(Index);
			continue;
		}

		// 비어있는 공간에 최대한 채워 배치 시도
		if (TryFitItemStackIntoEmptySpace(Stack, bTryRotateToFit) == true)
		{
			UsedEquipmentStorage.RemoveAt(Index);
			++RestoredCount;
		}
		else
		{
			OutFailedToRestoreStacks.Add(Stack);
		}
	}

	return RestoredCount;
}

bool UBBMInventoryComponent::IsEquipmentArchived(const UDISItemStack* InItemStack) const
{
	if (InItemStack == nullptr)
	{
		return false;
	}

	return UsedEquipmentStorage.Contains(InItemStack);
}

TArray<UDISItemStack*> UBBMInventoryComponent::GetArchivedEquipmentStacks() const
{
	return GatherValidStacksFromStorage(UsedEquipmentStorage);
}

int32 UBBMInventoryComponent::GetArchivedEquipmentCount() const
{
	return UsedEquipmentStorage.Num();
}

bool UBBMInventoryComponent::HasArchivedEquipment() const
{
	return UsedEquipmentStorage.IsEmpty() == false;
}

void UBBMInventoryComponent::ClearArchivedEquipment()
{
	UsedEquipmentStorage.Reset();
}

void UBBMInventoryComponent::CaptureInitialItemPlacements()
{
	InitialItemPlacements.Reset();

	if (Inventory == nullptr)
	{
		return;
	}

	const int32 TotalSlots = Inventory->GetSlotCount();
	TSet<const UDISItemStack*> VisitedStacks;
	VisitedStacks.Reserve(TotalSlots);

	for (int32 SlotIdx = 0; SlotIdx < TotalSlots; ++SlotIdx)
	{
		UDISItemStack* Stack = Inventory->GetSlotItemStack(SlotIdx);
		if (Stack == nullptr || VisitedStacks.Contains(Stack) == true)
		{
			continue;
		}

		VisitedStacks.Add(Stack);

		const int32 RootSlot = Inventory->GetItemStackRootSlot(Stack);
		if (RootSlot != INDEX_NONE)
		{
			InitialItemPlacements.Add(Stack, FBBMInitialItemPlacementRecord(RootSlot, Stack->GetRotation()));
		}
	}
}

void UBBMInventoryComponent::ClearInitialItemPlacements()
{
	InitialItemPlacements.Reset();
}

bool UBBMInventoryComponent::GetInitialItemPlacement(const UDISItemStack* InItemStack, FBBMInitialItemPlacementRecord& OutRecord) const
{
	if (InItemStack == nullptr)
	{
		return false;
	}

	if (const FBBMInitialItemPlacementRecord* FoundRecord = InitialItemPlacements.Find(InItemStack))
	{
		OutRecord = *FoundRecord;
		return FoundRecord->IsValid();
	}

	return false;
}

bool UBBMInventoryComponent::ArchiveUsedItem(UDISItemStack* InItemStack)
{
	return ArchiveStackToStorage(UsedItemStorage, InItemStack, TEXT("ArchiveUsedItem"));
}

int32 UBBMInventoryComponent::RestoreUsedItemsAndInventoryToInitialPositions(TArray<UDISItemStack*>& OutFailedToRestoreStacks)
{
	OutFailedToRestoreStacks.Reset();

	if (Inventory == nullptr)
	{
		UE_LOG(LogTemp, Warning, TEXT("[UBBMInventoryComponent::RestoreUsedItemsAndInventoryToInitialPositions] Inventory is nullptr."));
		OutFailedToRestoreStacks = GatherValidStacksFromStorage(UsedItemStorage);
		return 0;
	}

	// 1. 현재 배낭에 남아있는 모든 고유 아이템 스택을 수집하고 점유 슬롯을 잠시 비워 초기 위치 복원 충돌을 방지함
	//    (UsedEquipmentStorage 내 장비는 전혀 건드리지 않음)
	TArray<UDISItemStack*> InventoryStacksToRestore;
	const int32 TotalSlots = Inventory->GetSlotCount();
	TSet<const UDISItemStack*> VisitedStacks;
	VisitedStacks.Reserve(TotalSlots);

	for (int32 SlotIdx = 0; SlotIdx < TotalSlots; ++SlotIdx)
	{
		UDISItemStack* Stack = Inventory->GetSlotItemStack(SlotIdx);
		if (Stack != nullptr && VisitedStacks.Contains(Stack) == false)
		{
			VisitedStacks.Add(Stack);
			InventoryStacksToRestore.Add(Stack);
		}
	}

	for (UDISItemStack* Stack : InventoryStacksToRestore)
	{
		Inventory->ClearItemStack(Stack);
	}

	// 2. UsedItemStorage의 무기 스택들을 추출하여 복원 대상에 합류시킴
	TArray<UDISItemStack*> UsedStacksToRestore = GatherValidStacksFromStorage(UsedItemStorage);
	UsedItemStorage.Reset();

	TSet<const UDISItemStack*> UsedStackSet;
	UsedStackSet.Reserve(UsedStacksToRestore.Num());
	for (UDISItemStack* WeaponStack : UsedStacksToRestore)
	{
		UsedStackSet.Add(WeaponStack);
	}

	TArray<UDISItemStack*> AllRestoreTargets;
	AllRestoreTargets.Reserve(InventoryStacksToRestore.Num() + UsedStacksToRestore.Num());
	AllRestoreTargets.Append(InventoryStacksToRestore);
	AllRestoreTargets.Append(UsedStacksToRestore);

	int32 RestoredUsedItemCount = 0;
	TArray<UDISItemStack*> UnplacedStacks;

	// 3. 전투 시작 시 초기 위치 스냅샷이 있는 아이템들을 정확한 초기 슬롯 및 회전으로 먼저 복원함
	for (UDISItemStack* Stack : AllRestoreTargets)
	{
		if (Stack == nullptr)
		{
			continue;
		}

		FBBMInitialItemPlacementRecord OriginRecord;
		if (GetInitialItemPlacement(Stack, OriginRecord) == true)
		{
			Stack->SetRotation(OriginRecord.Rotation);
			if (Inventory->CanAcceptItemStackAtSlot(Stack, OriginRecord.SlotIndex) == true)
			{
				const FDISItemPlacementResult PlaceResult = Inventory->SetSlotItemStack(OriginRecord.SlotIndex, Stack);
				if (PlaceResult.bSuccess == true)
				{
					if (UsedStackSet.Contains(Stack) == true)
					{
						++RestoredUsedItemCount;
					}
					continue;
				}
			}
		}

		// 초기 위치 스냅샷이 없거나 배치에 실패한 예외 케이스는 빈 공간 폴백 목록으로 이관
		UnplacedStacks.Add(Stack);
	}

	// 4. 스냅샷 미기록 또는 예외적으로 초기 슬롯에 못 들어간 스택들은 빈 공간에 폴백 배치 시도
	for (UDISItemStack* FallbackStack : UnplacedStacks)
	{
		if (FallbackStack == nullptr)
		{
			continue;
		}

		if (TryFitItemStackIntoEmptySpace(FallbackStack, true) == true)
		{
			if (UsedStackSet.Contains(FallbackStack) == true)
			{
				++RestoredUsedItemCount;
			}
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("[UBBMInventoryComponent::RestoreUsedItemsAndInventoryToInitialPositions] Failed to restore item stack into inventory."));
			OutFailedToRestoreStacks.Add(FallbackStack);
			if (UsedStackSet.Contains(FallbackStack) == true)
			{
				// 유실 방지를 위해 UsedItemStorage에 재보관함
				UsedItemStorage.Add(FallbackStack);
			}
		}
	}

	return RestoredUsedItemCount;
}

bool UBBMInventoryComponent::IsItemArchivedInUsedStorage(const UDISItemStack* InItemStack) const
{
	if (InItemStack == nullptr)
	{
		return false;
	}

	return UsedItemStorage.Contains(InItemStack);
}

TArray<UDISItemStack*> UBBMInventoryComponent::GetUsedItemStacks() const
{
	return GatherValidStacksFromStorage(UsedItemStorage);
}

int32 UBBMInventoryComponent::GetUsedItemCount() const
{
	return UsedItemStorage.Num();
}

bool UBBMInventoryComponent::HasUsedItems() const
{
	return UsedItemStorage.IsEmpty() == false;
}

void UBBMInventoryComponent::ClearUsedItems()
{
	UsedItemStorage.Reset();
}

bool UBBMInventoryComponent::ArchiveStackToStorage(TArray<TObjectPtr<UDISItemStack>>& OutStorage, UDISItemStack* InItemStack, const TCHAR* InCallerContext)
{
	if (InItemStack == nullptr)
	{
		UE_LOG(LogTemp, Warning, TEXT("[UBBMInventoryComponent::%s] InItemStack is nullptr."), InCallerContext);
		return false;
	}

	if (Inventory == nullptr)
	{
		UE_LOG(LogTemp, Warning, TEXT("[UBBMInventoryComponent::%s] Inventory is nullptr."), InCallerContext);
		return false;
	}

	// 이미 해당 보관소에 보관 중인 경우 중복 보관 방지
	if (OutStorage.Contains(InItemStack) == true)
	{
		UE_LOG(LogTemp, Warning, TEXT("[UBBMInventoryComponent::%s] ItemStack is already archived in storage."), InCallerContext);
		return false;
	}

	// 인벤토리 내 좌상단 루트 슬롯 인덱스 조회 (배치되어 있지 않은 경우 실패)
	const int32 RootSlotIndex = Inventory->GetItemStackRootSlot(InItemStack);
	if (RootSlotIndex == INDEX_NONE)
	{
		UE_LOG(LogTemp, Warning, TEXT("[UBBMInventoryComponent::%s] ItemStack is not placed in the inventory."), InCallerContext);
		return false;
	}

	// 배낭 인벤토리 슬롯 점유 해제
	const bool bCleared = Inventory->ClearItemStack(InItemStack);
	if (bCleared == false)
	{
		UE_LOG(LogTemp, Warning, TEXT("[UBBMInventoryComponent::%s] Failed to clear ItemStack from inventory."), InCallerContext);
		return false;
	}

	OutStorage.Add(InItemStack);
	return true;
}

bool UBBMInventoryComponent::RestoreStackFromStorageToSlot(TArray<TObjectPtr<UDISItemStack>>& InOutStorage, UDISItemStack* InItemStack, int32 InTargetSlotIndex, const TCHAR* InCallerContext)
{
	if (InItemStack == nullptr || Inventory == nullptr)
	{
		return false;
	}

	const int32 StackIndex = InOutStorage.Find(InItemStack);
	if (StackIndex == INDEX_NONE)
	{
		UE_LOG(LogTemp, Warning, TEXT("[UBBMInventoryComponent::%s] ItemStack is not found in storage."), InCallerContext);
		return false;
	}

	// 목표 슬롯 수용 검증
	if (Inventory->CanAcceptItemStackAtSlot(InItemStack, InTargetSlotIndex) == false)
	{
		return false;
	}

	const FDISItemPlacementResult PlacementResult = Inventory->SetSlotItemStack(InTargetSlotIndex, InItemStack);
	if (PlacementResult.bSuccess == true)
	{
		InOutStorage.RemoveAt(StackIndex);
		return true;
	}

	return false;
}

TArray<UDISItemStack*> UBBMInventoryComponent::GatherValidStacksFromStorage(const TArray<TObjectPtr<UDISItemStack>>& InStorage) const
{
	TArray<UDISItemStack*> Result;
	Result.Reserve(InStorage.Num());
	for (const TObjectPtr<UDISItemStack>& Stack : InStorage)
	{
		if (Stack != nullptr)
		{
			Result.Add(Stack);
		}
	}
	return Result;
}

bool UBBMInventoryComponent::TryFitItemStackIntoEmptySpace(UDISItemStack* InItemStack, bool bTryRotateToFit)
{
	if (InItemStack == nullptr || Inventory == nullptr)
	{
		return false;
	}

	const int32 TotalSlotCount = Inventory->GetSlotCount();
	if (TotalSlotCount <= 0)
	{
		return false;
	}

	const EDISItemRotation InitialRotation = InItemStack->GetRotation();

	// 시도할 회전 각도 목록 구성
	TArray<EDISItemRotation, TInlineAllocator<4>> RotationsToTry;
	RotationsToTry.Add(InitialRotation);

	if (bTryRotateToFit == true && InItemStack->CanRotate() == true)
	{
		const EDISItemRotation AllRotations[] = {
			EDISItemRotation::Rotate0,
			EDISItemRotation::Rotate90,
			EDISItemRotation::Rotate180,
			EDISItemRotation::Rotate270
		};

		for (EDISItemRotation Rot : AllRotations)
		{
			if (RotationsToTry.Contains(Rot) == false)
			{
				RotationsToTry.Add(Rot);
			}
		}
	}

	// 회전 각도별로 슬롯을 순회하여 배치 가능한 비어있는 공간 탐색
	for (EDISItemRotation Rot : RotationsToTry)
	{
		InItemStack->SetRotation(Rot);

		for (int32 SlotIdx = 0; SlotIdx < TotalSlotCount; ++SlotIdx)
		{
			if (Inventory->CanAcceptItemStackAtSlot(InItemStack, SlotIdx) == true)
			{
				const FDISItemPlacementResult PlacementResult = Inventory->SetSlotItemStack(SlotIdx, InItemStack);
				if (PlacementResult.bSuccess == true)
				{
					return true;
				}
			}
		}
	}

	// 모든 회전과 슬롯에서 배치 실패 시 초기 회전 상태로 복구
	InItemStack->SetRotation(InitialRotation);
	return false;
}
