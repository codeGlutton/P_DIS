/*****************************************************************//**
 * @file   BBMCombatManagerSubsystem.cpp
 * @brief  BBM(비트 배낭 상인) 1D 타일 라인 전투 및 턴 시뮬레이션 관리 월드 서브시스템 구현
 * @date   2026-11-04
 *********************************************************************/

#include "Combat/BBMCombatManagerSubsystem.h"
#include "Stage/BBM1DTileMapActor.h"
#include "Stage/BBMRailActorInterface.h"
#include "Stage/BBMEncounterSubsystem.h"
#include "Item/BBMBeatTypes.h"
#include "Global/BBMGlobalSettings.h"
#include "Combat/Pawn/BBMCombatantBase.h"
#include "Combat/Pawn/BBMPlayerMerchantBase.h"
#include "Combat/Pawn/BBMAICombatantBase.h"
#include "Combat/GAS/BBMAttributeSet.h"
#include "Item/BBMItemEntry.h"
#include "Item/DISItemStack.h"
#include "Inventory/BBMInventoryComponent.h"
#include "GameplayEffect.h"
#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"

namespace
{
	FORCEINLINE EBBMVisualWindow MapActionCategoryToVisualWindow(EBBMActionCategory Category)
	{
		switch (Category)
		{
		case EBBMActionCategory::PreMovement:
			return EBBMVisualWindow::PreMoveWindow;
		case EBBMActionCategory::PreBuffDebuff:
		case EBBMActionCategory::Defense:
			return EBBMVisualWindow::PrepDefenseWindow;
		case EBBMActionCategory::Damage:
		case EBBMActionCategory::PostBuffDebuff:
			return EBBMVisualWindow::ImpactWindow;
		case EBBMActionCategory::PostMovement:
			return EBBMVisualWindow::PostMoveWindow;
		default:
			return EBBMVisualWindow::ImpactWindow;
		}
	}
}

UBBMCombatManagerSubsystem::UBBMCombatManagerSubsystem()
{
}

void UBBMCombatManagerSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	ResetCombatState();
}

void UBBMCombatManagerSubsystem::Deinitialize()
{
	ResetCombatState();
	Super::Deinitialize();
}

void UBBMCombatManagerSubsystem::ResetCombatState()
{
	StopTurnVisualPlayback(true);

	if (ABBM1DTileMapActor* TileMap = BattleTileMapActor.Get(); IsValid(TileMap) == true)
	{
		TileMap->ClearAllLanes();
	}

	BattleTileMapActor.Reset();
	EncounterSubsystemRef.Reset();
	ActiveBeatRangeHandles.Empty();
	PendingRewardItemIds.Empty();
}

void UBBMCombatManagerSubsystem::SetEncounterContext(ABBM1DTileMapActor* InTileMapActor, UBBMEncounterSubsystem* InEncounterSubsystem)
{
	BattleTileMapActor = InTileMapActor;
	EncounterSubsystemRef = InEncounterSubsystem;
}

void UBBMCombatManagerSubsystem::InitializeBattleFormation(ABBMPlayerMerchantBase* Merchant, const TArray<ABBMAICombatantBase*>& Monsters, ABBM1DTileMapActor* InTileMapActor)
{
	if (InTileMapActor != nullptr)
	{
		BattleTileMapActor = InTileMapActor;
	}

	ABBM1DTileMapActor* TileMap = BattleTileMapActor.Get();
	if (IsValid(TileMap) == false)
	{
		UE_LOG(LogTemp, Warning, TEXT("[UBBMCombatManagerSubsystem::InitializeBattleFormation] BattleTileMapActor is null."));
		return;
	}

	// 아군 레인: 플레이어 상인을 최전방 Index 0에 배치 요청 및 초기 배낭 위치 스냅샷 기록
	TArray<AActor*> AllyActors;
	if (Merchant != nullptr)
	{
		AllyActors.Add(Merchant);
		if (UBBMInventoryComponent* InvenComp = Merchant->GetInventoryComponent())
		{
			InvenComp->CaptureInitialItemPlacements();
		}
	}
	TileMap->InitializeLane(EBBMCombatLane::AllyLane, AllyActors);

	// 적군 레인: 몬스터들을 Index 0부터 순차 배치 요청
	TArray<AActor*> EnemyActors;
	EnemyActors.Reserve(Monsters.Num());
	for (ABBMAICombatantBase* Monster : Monsters)
	{
		if (Monster != nullptr)
		{
			EnemyActors.Add(Monster);
		}
	}
	TileMap->InitializeLane(EBBMCombatLane::EnemyLane, EnemyActors);
}

bool UBBMCombatManagerSubsystem::AddCombatantToLane(EBBMCombatLane Lane, ABBMCombatantBase* Combatant, int32 PreferredSlotIndex)
{
	if (Combatant == nullptr)
	{
		return false;
	}

	ABBM1DTileMapActor* TileMap = BattleTileMapActor.Get();
	if (IsValid(TileMap) == false)
	{
		UE_LOG(LogTemp, Warning, TEXT("[UBBMCombatManagerSubsystem::AddCombatantToLane] BattleTileMapActor is null."));
		return false;
	}

	const bool bPlaced = TileMap->PlaceActorInLane(Lane, Combatant, PreferredSlotIndex);
	if (bPlaced == true)
	{
		if (UBBMEncounterSubsystem* EncounterSS = EncounterSubsystemRef.Get(); IsValid(EncounterSS) == true)
		{
			EncounterSS->RegisterEncounterActor(Combatant);
		}
	}

	return bPlaced;
}

bool UBBMCombatManagerSubsystem::RemoveCombatantFromLane(ABBMCombatantBase* Combatant)
{
	if (Combatant == nullptr)
	{
		return false;
	}

	ABBM1DTileMapActor* TileMap = BattleTileMapActor.Get();
	if (IsValid(TileMap) == false)
	{
		return false;
	}

	// 사망 후 디졸브 중이거나 방 종료 전까지 SpawnedEncounterActors 추적은 유지하고 레인 슬롯에서만 제외함
	return TileMap->RemoveActorFromLane(Combatant);
}

ABBMCombatantBase* UBBMCombatManagerSubsystem::GetFrontlineCombatant(EBBMCombatLane Lane, bool bLivingOnly) const
{
	const ABBM1DTileMapActor* TileMap = BattleTileMapActor.Get();
	if (IsValid(TileMap) == false)
	{
		return nullptr;
	}

	for (AActor* Actor : TileMap->GetActorsInLane(Lane))
	{
		ABBMCombatantBase* Combatant = Cast<ABBMCombatantBase>(Actor);
		if (Combatant != nullptr && (bLivingOnly == false || Combatant->IsDead() == false))
		{
			return Combatant;
		}
	}

	return nullptr;
}

ABBMCombatantBase* UBBMCombatManagerSubsystem::GetLivingFrontlineCombatant(EBBMCombatLane Lane) const
{
	return GetFrontlineCombatant(Lane, true);
}

TArray<ABBMCombatantBase*> UBBMCombatManagerSubsystem::GetCombatantsInLane(EBBMCombatLane Lane, bool bLivingOnly) const
{
	TArray<ABBMCombatantBase*> List;
	const ABBM1DTileMapActor* TileMap = BattleTileMapActor.Get();
	if (IsValid(TileMap) == false)
	{
		return List;
	}

	const TArray<AActor*> LaneActors = TileMap->GetActorsInLane(Lane);
	List.Reserve(LaneActors.Num());

	for (AActor* Actor : LaneActors)
	{
		ABBMCombatantBase* Combatant = Cast<ABBMCombatantBase>(Actor);
		if (Combatant != nullptr && (bLivingOnly == false || Combatant->IsDead() == false))
		{
			List.Add(Combatant);
		}
	}

	return List;
}

TArray<ABBMCombatantBase*> UBBMCombatManagerSubsystem::GetLivingCombatantsInLane(EBBMCombatLane Lane) const
{
	return GetCombatantsInLane(Lane, true);
}

TArray<ABBMCombatantBase*> UBBMCombatManagerSubsystem::GetAllCombatants(bool bLivingOnly) const
{
	TArray<ABBMCombatantBase*> ResultList;
	const ABBM1DTileMapActor* TileMap = BattleTileMapActor.Get();
	if (IsValid(TileMap) == false)
	{
		return ResultList;
	}

	const TArray<AActor*> AllActors = TileMap->GetAllLaneActors();
	ResultList.Reserve(AllActors.Num());

	for (AActor* Actor : AllActors)
	{
		ABBMCombatantBase* Combatant = Cast<ABBMCombatantBase>(Actor);
		if (Combatant != nullptr && (bLivingOnly == false || Combatant->IsDead() == false))
		{
			ResultList.Add(Combatant);
		}
	}

	return ResultList;
}

TArray<ABBMCombatantBase*> UBBMCombatManagerSubsystem::GetAllLivingCombatants() const
{
	return GetAllCombatants(true);
}

void UBBMCombatManagerSubsystem::ShiftLane(EBBMCombatLane Lane, EBBMLaneShiftDirection Direction, int32 StepCount)
{
	if (ABBM1DTileMapActor* TileMap = BattleTileMapActor.Get(); IsValid(TileMap) == true)
	{
		TileMap->ShiftLane(Lane, Direction, StepCount);
	}
}

void UBBMCombatManagerSubsystem::SwapSlots(EBBMCombatLane Lane, int32 SlotA, int32 SlotB)
{
	if (ABBM1DTileMapActor* TileMap = BattleTileMapActor.Get(); IsValid(TileMap) == true)
	{
		TileMap->SwapSlots(Lane, SlotA, SlotB);
	}
}

float UBBMCombatManagerSubsystem::ResolveAttack(ABBMCombatantBase* Instigator, ABBMCombatantBase* Target, float BaseDamage, bool bTargetParrying, TMap<TWeakObjectPtr<ABBMCombatantBase>, FBBMCombatantActionLog>& OutCombatLogs)
{
	if (Target == nullptr || BaseDamage <= 0.0f)
	{
		return 0.0f;
	}

	// 1단계: 패링 체크 (패링 성공 시 공격 완전 무효화, 0 피해, 방어도/체력 100% 보존)
	if (bTargetParrying == true)
	{
		return 0.0f;
	}

	UAbilitySystemComponent* TargetASC = Target->GetAbilitySystemComponent();
	UBBMAttributeSet* TargetAttr = Target->GetAttributeSet();
	if (TargetASC == nullptr || TargetAttr == nullptr)
	{
		return 0.0f;
	}

	float RemainingDamage = BaseDamage;

	// 2단계: 턴 방어도(TurnArmor) 차감 (해당 턴에 획득한 방어도로 우선 흡수)
	const float CurrentTurnArmor = TargetAttr->GetTurnArmor();
	const float TurnAbsorb = FMath::Min(CurrentTurnArmor, RemainingDamage);
	const float NewTurnArmor = FMath::Max(0.0f, CurrentTurnArmor - TurnAbsorb);
	TargetASC->SetNumericAttributeBase(UBBMAttributeSet::GetTurnArmorAttribute(), NewTurnArmor);
	RemainingDamage -= TurnAbsorb;

	// 3단계: 지속 방어도(Armor) 차감 (전투 내내 누적된 지속 방어력으로 2차 흡수)
	const float CurrentArmor = TargetAttr->GetArmor();
	const float ArmorAbsorb = FMath::Min(CurrentArmor, RemainingDamage);
	const float NewArmor = FMath::Max(0.0f, CurrentArmor - ArmorAbsorb);
	TargetASC->SetNumericAttributeBase(UBBMAttributeSet::GetArmorAttribute(), NewArmor);
	RemainingDamage -= ArmorAbsorb;

	// 4단계: 남은 데미지 처리 (최종 체력 차감)
	const float CurrentHealth = TargetAttr->GetHealth();
	const float ActualHealthDamage = FMath::Min(CurrentHealth, RemainingDamage);
	const float NewHealth = FMath::Max(0.0f, CurrentHealth - RemainingDamage);
	TargetASC->SetNumericAttributeBase(UBBMAttributeSet::GetHealthAttribute(), NewHealth);

	// 5단계: 전투 로그 및 델타 수치 기록
	FBBMCombatantActionLog& TargetLog = OutCombatLogs.FindOrAdd(Target);

	if (TurnAbsorb > 0.0f)
	{
		float& Delta = TargetLog.AttributeDeltas.FindOrAdd(UBBMAttributeSet::GetTurnArmorAttribute());
		Delta -= TurnAbsorb;
	}

	if (ArmorAbsorb > 0.0f)
	{
		float& Delta = TargetLog.AttributeDeltas.FindOrAdd(UBBMAttributeSet::GetArmorAttribute());
		Delta -= ArmorAbsorb;
	}

	if (ActualHealthDamage > 0.0f)
	{
		float& Delta = TargetLog.AttributeDeltas.FindOrAdd(UBBMAttributeSet::GetHealthAttribute());
		Delta -= ActualHealthDamage;
	}

	if (TurnAbsorb > 0.0f || ArmorAbsorb > 0.0f || ActualHealthDamage > 0.0f)
	{
		TargetLog.AnimationTags.AddTag(BBMAnimationTags::Animation_Hit);
	}

	if (Target->IsDead() == true)
	{
		TargetLog.bIsDead = true;
		TargetLog.AnimationTags.AddTag(BBMAnimationTags::Animation_Death);
	}

	return ActualHealthDamage;
}

TArray<float> UBBMCombatManagerSubsystem::ResolveMultiAttack(ABBMCombatantBase* Instigator, const TArray<ABBMCombatantBase*>& Targets, float BaseDamage, TMap<TWeakObjectPtr<ABBMCombatantBase>, FBBMCombatantActionLog>& OutCombatLogs)
{
	TArray<float> DamageResults;
	DamageResults.Reserve(Targets.Num());

	for (ABBMCombatantBase* Target : Targets)
	{
		const float Dealt = ResolveAttack(Instigator, Target, BaseDamage, false, OutCombatLogs);
		DamageResults.Add(Dealt);
	}

	return DamageResults;
}

void UBBMCombatManagerSubsystem::AddPersistentArmor(ABBMCombatantBase* Target, float Amount, TMap<TWeakObjectPtr<ABBMCombatantBase>, FBBMCombatantActionLog>& OutCombatLogs)
{
	if (Target == nullptr || Amount <= 0.0f)
	{
		return;
	}

	UAbilitySystemComponent* ASC = Target->GetAbilitySystemComponent();
	UBBMAttributeSet* AttrSet = Target->GetAttributeSet();
	if (ASC != nullptr && AttrSet != nullptr)
	{
		const float NewArmor = AttrSet->GetArmor() + Amount;
		ASC->SetNumericAttributeBase(UBBMAttributeSet::GetArmorAttribute(), NewArmor);

		FBBMCombatantActionLog& Log = OutCombatLogs.FindOrAdd(Target);
		float& Delta = Log.AttributeDeltas.FindOrAdd(UBBMAttributeSet::GetArmorAttribute());
		Delta += Amount;
	}
}

void UBBMCombatManagerSubsystem::AddTurnArmor(ABBMCombatantBase* Target, float Amount, TMap<TWeakObjectPtr<ABBMCombatantBase>, FBBMCombatantActionLog>& OutCombatLogs)
{
	if (Target == nullptr || Amount <= 0.0f)
	{
		return;
	}

	UAbilitySystemComponent* ASC = Target->GetAbilitySystemComponent();
	UBBMAttributeSet* AttrSet = Target->GetAttributeSet();
	if (ASC != nullptr && AttrSet != nullptr)
	{
		const float NewTurnArmor = AttrSet->GetTurnArmor() + Amount;
		ASC->SetNumericAttributeBase(UBBMAttributeSet::GetTurnArmorAttribute(), NewTurnArmor);

		FBBMCombatantActionLog& Log = OutCombatLogs.FindOrAdd(Target);
		float& Delta = Log.AttributeDeltas.FindOrAdd(UBBMAttributeSet::GetTurnArmorAttribute());
		Delta += Amount;
	}
}

void UBBMCombatManagerSubsystem::ClearTurnArmor(ABBMCombatantBase* Target, TMap<TWeakObjectPtr<ABBMCombatantBase>, FBBMCombatantActionLog>& OutCombatLogs)
{
	if (Target == nullptr)
	{
		return;
	}

	UAbilitySystemComponent* ASC = Target->GetAbilitySystemComponent();
	UBBMAttributeSet* AttrSet = Target->GetAttributeSet();
	if (ASC != nullptr && AttrSet != nullptr)
	{
		const float PrevTurnArmor = AttrSet->GetTurnArmor();
		ASC->SetNumericAttributeBase(UBBMAttributeSet::GetTurnArmorAttribute(), 0.0f);

		if (PrevTurnArmor > 0.0f)
		{
			FBBMCombatantActionLog& Log = OutCombatLogs.FindOrAdd(Target);
			float& Delta = Log.AttributeDeltas.FindOrAdd(UBBMAttributeSet::GetTurnArmorAttribute());
			Delta -= PrevTurnArmor;
		}
	}
}

void UBBMCombatManagerSubsystem::ClearAllTurnArmors(TMap<TWeakObjectPtr<ABBMCombatantBase>, FBBMCombatantActionLog>& OutCombatLogs)
{
	for (ABBMCombatantBase* Combatant : GetAllLivingCombatants())
	{
		ClearTurnArmor(Combatant, OutCombatLogs);
	}
}

void UBBMCombatManagerSubsystem::ApplyStatusEffect(ABBMCombatantBase* Target, const FGameplayTag& StatusTag, int32 StacksToAdd, TMap<TWeakObjectPtr<ABBMCombatantBase>, FBBMCombatantActionLog>& OutCombatLogs)
{
	if (Target == nullptr || StatusTag.IsValid() == false || StacksToAdd <= 0)
	{
		return;
	}

	if (UAbilitySystemComponent* ASC = Target->GetAbilitySystemComponent())
	{
		ASC->AddLooseGameplayTag(StatusTag, StacksToAdd);

		FBBMCombatantActionLog& Log = OutCombatLogs.FindOrAdd(Target);
		int32& Delta = Log.StatusStackDeltas.FindOrAdd(StatusTag);
		Delta += StacksToAdd;
	}
}

int32 UBBMCombatManagerSubsystem::GetStatusStacks(const ABBMCombatantBase* Target, const FGameplayTag& StatusTag) const
{
	if (Target == nullptr || StatusTag.IsValid() == false)
	{
		return 0;
	}

	if (UAbilitySystemComponent* ASC = Target->GetAbilitySystemComponent())
	{
		return ASC->GetTagCount(StatusTag);
	}

	return 0;
}

void UBBMCombatManagerSubsystem::ProcessTurnEndStatusTicks(TMap<TWeakObjectPtr<ABBMCombatantBase>, FBBMCombatantActionLog>& OutCombatLogs)
{
	for (ABBMCombatantBase* Combatant : GetAllCombatants())
	{
		if (Combatant == nullptr)
		{
			continue;
		}

		UAbilitySystemComponent* ASC = Combatant->GetAbilitySystemComponent();
		if (ASC == nullptr)
		{
			continue;
		}

		// 1. 독 상태이상 처리 (현재 누적 스택 수만큼 피해 적용 후 1스택 차감)
		const int32 PoisonStacks = ASC->GetTagCount(BBMStatusTags::Status_Poison);
		if (PoisonStacks > 0)
		{
			ResolveAttack(nullptr, Combatant, static_cast<float>(PoisonStacks), false, OutCombatLogs);
			ASC->RemoveLooseGameplayTag(BBMStatusTags::Status_Poison, 1);

			FBBMCombatantActionLog& Log = OutCombatLogs.FindOrAdd(Combatant);
			int32& StackDelta = Log.StatusStackDeltas.FindOrAdd(BBMStatusTags::Status_Poison);
			StackDelta -= 1;
		}

		// 2. 화상 상태이상 처리 (기본 고정 피해 5.0f 적용 후 1스택 차감)
		const int32 BurnStacks = ASC->GetTagCount(BBMStatusTags::Status_Burn);
		if (BurnStacks > 0)
		{
			ResolveAttack(nullptr, Combatant, 5.0f, false, OutCombatLogs);
			ASC->RemoveLooseGameplayTag(BBMStatusTags::Status_Burn, 1);

			FBBMCombatantActionLog& Log = OutCombatLogs.FindOrAdd(Combatant);
			int32& StackDelta = Log.StatusStackDeltas.FindOrAdd(BBMStatusTags::Status_Burn);
			StackDelta -= 1;
		}
	}
}

bool UBBMCombatManagerSubsystem::ApplyItemGrantedEffects(ABBMCombatantBase* TargetCombatant, UBBMItemEntry* ItemEntry, TArray<FActiveGameplayEffectHandle>& OutHandles)
{
	if (TargetCombatant == nullptr || ItemEntry == nullptr)
	{
		return false;
	}

	UAbilitySystemComponent* ASC = TargetCombatant->GetAbilitySystemComponent();
	if (ASC == nullptr)
	{
		return false;
	}

	for (const FBBMBeatEffectRange& Range : ItemEntry->GetEffectRanges())
	{
		for (const FBBMItemGameplayEffectConfig& Config : Range.GrantedEffects)
		{
			TSubclassOf<UGameplayEffect> EffectClass = Config.EffectClass.Get();
			if (EffectClass == nullptr)
			{
				EffectClass = Config.EffectClass.LoadSynchronous();
			}

			if (EffectClass == nullptr)
			{
				continue;
			}

			FGameplayEffectContextHandle ContextHandle = ASC->MakeEffectContext();
			ContextHandle.AddInstigator(TargetCombatant, TargetCombatant);

			FGameplayEffectSpecHandle SpecHandle = ASC->MakeOutgoingSpec(EffectClass, 1.0f, ContextHandle);
			if (SpecHandle.IsValid() == true && SpecHandle.Data.IsValid() == true)
			{
				// 필수 기본 스탯 태그가 설정되어 있다면 0.0f로 초기화하여 SetByCaller 미지정 에러 방지
				static const FGameplayTag AttackTag = FGameplayTag::RequestGameplayTag(FName("BBM.Combat.AttackPower"), false);
				static const FGameplayTag DefenseTag = FGameplayTag::RequestGameplayTag(FName("BBM.Combat.DefensePower"), false);
				static const FGameplayTag ArmorTag = FGameplayTag::RequestGameplayTag(FName("BBM.Combat.Armor"), false);

				if (AttackTag.IsValid() == true)
				{
					SpecHandle.Data->SetSetByCallerMagnitude(AttackTag, 0.0f);
				}
				if (DefenseTag.IsValid() == true)
				{
					SpecHandle.Data->SetSetByCallerMagnitude(DefenseTag, 0.0f);
				}
				if (ArmorTag.IsValid() == true)
				{
					SpecHandle.Data->SetSetByCallerMagnitude(ArmorTag, 0.0f);
				}

				// SetByCallerMagnitude 동적 주입
				for (const TPair<FGameplayTag, float>& Pair : Config.SetByCallerMagnitudes)
				{
					SpecHandle.Data->SetSetByCallerMagnitude(Pair.Key, Pair.Value);
				}

				FActiveGameplayEffectHandle ActiveHandle = ASC->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
				if (ActiveHandle.IsValid() == true)
				{
					OutHandles.Add(ActiveHandle);
				}
			}
		}
	}

	return true;
}

void UBBMCombatManagerSubsystem::RemoveItemGrantedEffects(ABBMCombatantBase* TargetCombatant, const TArray<FActiveGameplayEffectHandle>& InHandles)
{
	if (TargetCombatant == nullptr)
	{
		return;
	}

	UAbilitySystemComponent* ASC = TargetCombatant->GetAbilitySystemComponent();
	if (ASC == nullptr)
	{
		return;
	}

	for (const FActiveGameplayEffectHandle& Handle : InHandles)
	{
		if (Handle.IsValid() == true)
		{
			ASC->RemoveActiveGameplayEffect(Handle);
		}
	}
}

void UBBMCombatManagerSubsystem::CapturePlayerInitialItemPositions()
{
	if (ABBMPlayerMerchantBase* Merchant = FindActivePlayerMerchant())
	{
		if (UBBMInventoryComponent* InvenComp = Merchant->GetInventoryComponent())
		{
			InvenComp->CaptureInitialItemPlacements();
		}
	}
}

bool UBBMCombatManagerSubsystem::CanPlayerExecuteNormalTurn() const
{
	if (const ABBMPlayerMerchantBase* Merchant = FindActivePlayerMerchant())
	{
		return Merchant->HasUsableCombatItemsInInventory();
	}

	return false;
}

bool UBBMCombatManagerSubsystem::SimulateTurn(FBBMTurnVisualResult& OutTurnResult)
{
	return ExecuteTurnSimulation(OutTurnResult, false, nullptr);
}

bool UBBMCombatManagerSubsystem::ExecuteRerollTurn(FBBMTurnVisualResult& OutTurnResult, TArray<UDISItemStack*>& OutFailedToRestoreWeapons)
{
	OutFailedToRestoreWeapons.Reset();
	return ExecuteTurnSimulation(OutTurnResult, true, &OutFailedToRestoreWeapons);
}

bool UBBMCombatManagerSubsystem::ExecuteTurnSimulation(FBBMTurnVisualResult& OutTurnResult, bool bInIsRerollTurn, TArray<UDISItemStack*>* OutFailedToRestoreWeapons)
{
	OutTurnResult.BeatResults.Empty();
	OutTurnResult.StatusTickResult = FBBMVisualWindowResult();
	OutTurnResult.TurnEndResult = FBBMVisualWindowResult();

	// 1. 한 턴 시작 시 행동 처리: 일반 턴이면 배낭 기반 비트 시퀀스 합성, 리롤 턴이면 플레이어 시퀀스를 비우고 1턴 휴식
	for (ABBMCombatantBase* Combatant : GetAllCombatants())
	{
		if (ABBMPlayerMerchantBase* Merchant = Cast<ABBMPlayerMerchantBase>(Combatant))
		{
			if (bInIsRerollTurn == true)
			{
				Merchant->ClearBeatSequence();
			}
			else
			{
				Merchant->UpdateBeatSequence();
			}
		}
	}

	bool bEnded = false;
	bool bVictory = false;

	// 2. 비트 루프 (비트 0 ~ MaxBeatsPerTurn - 1)
	const int32 MaxBeatsPerTurn = UBBMGlobalSettings::GetMaxBeatsPerTurn();
	for (int32 BeatIndex = 0; BeatIndex < MaxBeatsPerTurn; ++BeatIndex)
	{
		FBBMBeatResult CurrentBeatResult;
		CurrentBeatResult.BeatIndex = BeatIndex;

		// 3. 한 비트 시작: Effect Range 시작점 적용 및 Anim Layer 전환 태그 수집
		ProcessBeatStart(BeatIndex, CurrentBeatResult.StartAnimLayerTags);

		// 4. 4대 비주얼 윈도우 순차 연출 처리

		uint8 VisualIdx = 0;
		uint8 ActionIdx = 0;
		for (; VisualIdx <= static_cast<uint8>(EBBMVisualWindow::PostMoveWindow); ++VisualIdx)
		{
			const EBBMVisualWindow VisualWindow = static_cast<EBBMVisualWindow>(VisualIdx);

			FBBMVisualWindowResult CurrentWindowResult;
			CurrentWindowResult.VisualWindow = VisualWindow;

			for (; ActionIdx <= static_cast<uint8>(EBBMActionCategory::PostMovement); ++ActionIdx)
			{
				const EBBMActionCategory ActionCategory = static_cast<EBBMActionCategory>(ActionIdx);
				if (MapActionCategoryToVisualWindow(ActionCategory) != VisualWindow)
				{
					break;
				}

				// 5. 아군 처리
				ExecuteCombatantsActionForCategory(EBBMCombatLane::AllyLane, BeatIndex, ActionCategory, VisualWindow, CurrentWindowResult);
				// 6. 적군 처리
				ExecuteCombatantsActionForCategory(EBBMCombatLane::EnemyLane, BeatIndex, ActionCategory, VisualWindow, CurrentWindowResult);
			}

			// 해당 윈도우 종료 시점의 모든 전투원 스탯 스냅샷 기록
			for (ABBMCombatantBase* Combatant : GetAllCombatants())
			{
				if (Combatant != nullptr)
				{
					CurrentWindowResult.Snapshots.Add(Combatant, Combatant->CreateAttributeSnapshot());
				}
			}

			CurrentBeatResult.WindowResults.Add(MoveTemp(CurrentWindowResult));
		}

		// 7. 하나의 비트 종료: Effect Range 종료점 해제 및 Anim Layer 해제 태그 수집
		ProcessBeatEnd(BeatIndex, CurrentBeatResult.EndAnimLayerTags);

		// 8. 캐릭터 죽음 정리 (순수 논리 정리만 수행)
		CheckAndProcessDeadCombatants();

		OutTurnResult.BeatResults.Add(MoveTemp(CurrentBeatResult));

		if (CheckBattleOutcome(bEnded, bVictory) == true && bEnded == true)
		{
			break;
		}
	}

	// 9. 턴 종료 연출 처리 (미종료 시)
	if (bEnded == false)
	{
		ProcessTurnEndStatusTicks(OutTurnResult.StatusTickResult.CombatLogs);

		// 해당 윈도우 종료 시점의 모든 전투원 스탯 스냅샷 기록
		for (ABBMCombatantBase* Combatant : GetAllCombatants())
		{
			if (Combatant != nullptr)
			{
				OutTurnResult.StatusTickResult.Snapshots.Add(Combatant, Combatant->CreateAttributeSnapshot());
			}
		}

		ClearAllTurnArmors(OutTurnResult.TurnEndResult.CombatLogs);

		// 해당 윈도우 종료 시점의 모든 전투원 스탯 스냅샷 기록
		for (ABBMCombatantBase* Combatant : GetAllCombatants())
		{
			if (Combatant != nullptr)
			{
				OutTurnResult.TurnEndResult.Snapshots.Add(Combatant, Combatant->CreateAttributeSnapshot());
			}
		}

		CheckAndProcessDeadCombatants();
		CheckBattleOutcome(bEnded, bVictory);
	}

	// 턴 전체 완료 델리게이트 브로드캐스트
	OnTurnSimulationFinishedNative.Broadcast(OutTurnResult);

	if (bEnded == true)
	{
		ProcessBattleOutcome(bVictory);
	}
	else
	{
		// 리롤 턴 종료 후 UsedItemStorage 무기 및 인벤토리 아이템을 전투 초기 위치로 복원함
		if (bInIsRerollTurn == true)
		{
			RestorePlayerWeaponsAndInventoryToInitialPositions(OutFailedToRestoreWeapons);
		}

		for (ABBMCombatantBase* Combatant : GetAllCombatants())
		{
			if (ABBMAICombatantBase* AICombatant = Cast<ABBMAICombatantBase>(Combatant))
			{
				AICombatant->UpdateBeatSequence();
			}
		}
	}

	return true;
}

bool UBBMCombatManagerSubsystem::StartTurnVisualPlayback(const FBBMTurnVisualResult& InTurnResult)
{
	UWorld* World = GetWorld();
	if (World == nullptr)
	{
		return false;
	}

	StopTurnVisualPlayback(false);

	CachedPlaybackTurnResult = InTurnResult;
	CurrentPlaybackBeatIndex = 0;
	CurrentPlaybackWindowIndex = 0;
	bIsVisualPlaybackActive = true;

	// 첫 번째 윈도우(1비트 시작 & 바닥 타일 점등)를 즉시 실행한 뒤, 잔여 스텝이 있으면 4윈도우 타이머 가동
	AdvanceVisualPlaybackStep();

	if (bIsVisualPlaybackActive == true)
	{
		const float WindowDuration = UBBMGlobalSettings::GetVisualWindowDurationSeconds();
		World->GetTimerManager().SetTimer(
			VisualPlaybackTimerHandle,
			this,
			&UBBMCombatManagerSubsystem::AdvanceVisualPlaybackStep,
			WindowDuration,
			true
		);
	}

	return true;
}

void UBBMCombatManagerSubsystem::StopTurnVisualPlayback(bool bClearLitTiles)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(VisualPlaybackTimerHandle);
	}
	VisualPlaybackTimerHandle.Invalidate();

	bIsVisualPlaybackActive = false;
	CurrentPlaybackBeatIndex = 0;
	CurrentPlaybackWindowIndex = 0;
	CachedPlaybackTurnResult = FBBMTurnVisualResult();

	if (bClearLitTiles == true)
	{
		if (ABBM1DTileMapActor* TileMap = BattleTileMapActor.Get(); IsValid(TileMap) == true)
		{
			TileMap->ClearAllLitTiles();
		}
	}
}

void UBBMCombatManagerSubsystem::AdvanceVisualPlaybackStep()
{
	if (bIsVisualPlaybackActive == false)
	{
		return;
	}

	const int32 NumBeats = CachedPlaybackTurnResult.BeatResults.Num();

	// 1. 비트별 윈도우 순회 중 빈 WindowResults 방어 스킵
	while (CurrentPlaybackBeatIndex < NumBeats)
	{
		const FBBMBeatResult& BeatResult = CachedPlaybackTurnResult.BeatResults[CurrentPlaybackBeatIndex];
		if (BeatResult.WindowResults.IsValidIndex(CurrentPlaybackWindowIndex) == true)
		{
			// 비트 진입 첫 윈도우 시점에 3D 바닥 타일 우→좌 누적 점등 동기화
			if (CurrentPlaybackWindowIndex == 0)
			{
				if (ABBM1DTileMapActor* TileMap = BattleTileMapActor.Get(); IsValid(TileMap) == true)
				{
					TileMap->SetBeatLitProgress(BeatResult.BeatIndex);
				}
			}

			const FBBMVisualWindowResult& WindowResult = BeatResult.WindowResults[CurrentPlaybackWindowIndex];
			OnVisualWindowStepNative.Broadcast(BeatResult.BeatIndex, WindowResult.VisualWindow, WindowResult);

			++CurrentPlaybackWindowIndex;
			if (CurrentPlaybackWindowIndex >= BeatResult.WindowResults.Num())
			{
				CurrentPlaybackWindowIndex = 0;
				++CurrentPlaybackBeatIndex;
			}
			return;
		}

		CurrentPlaybackWindowIndex = 0;
		++CurrentPlaybackBeatIndex;
	}

	// 2. 모든 비트 완료 후 상태이상 틱 윈도우 (이 시점까지 누적 점등 유지)
	if (CurrentPlaybackBeatIndex == NumBeats)
	{
		OnVisualWindowStepNative.Broadcast(INDEX_NONE, EBBMVisualWindow::ImpactWindow, CachedPlaybackTurnResult.StatusTickResult);
		++CurrentPlaybackBeatIndex;
		return;
	}

	// 3. 턴 종료 정리 윈도우 및 완료 후 바닥 일괄 소등
	if (CurrentPlaybackBeatIndex == NumBeats + 1)
	{
		OnVisualWindowStepNative.Broadcast(INDEX_NONE, EBBMVisualWindow::PostMoveWindow, CachedPlaybackTurnResult.TurnEndResult);
		StopTurnVisualPlayback(true);
		OnTurnVisualPlaybackFinishedNative.Broadcast();
		return;
	}

	StopTurnVisualPlayback(true);
	OnTurnVisualPlaybackFinishedNative.Broadcast();
}

ABBMPlayerMerchantBase* UBBMCombatManagerSubsystem::FindActivePlayerMerchant() const
{
	for (ABBMCombatantBase* Combatant : GetCombatantsInLane(EBBMCombatLane::AllyLane))
	{
		if (ABBMPlayerMerchantBase* Merchant = Cast<ABBMPlayerMerchantBase>(Combatant))
		{
			return Merchant;
		}
	}

	return nullptr;
}

int32 UBBMCombatManagerSubsystem::RestorePlayerWeaponsAndInventoryToInitialPositions(TArray<UDISItemStack*>* OutFailedToRestoreWeapons)
{
	ABBMPlayerMerchantBase* Merchant = FindActivePlayerMerchant();
	if (Merchant == nullptr)
	{
		return 0;
	}

	UBBMInventoryComponent* InvenComp = Merchant->GetInventoryComponent();
	if (InvenComp == nullptr)
	{
		return 0;
	}

	TArray<UDISItemStack*> LocalFailedList;
	TArray<UDISItemStack*>& FailedTarget = (OutFailedToRestoreWeapons != nullptr) ? *OutFailedToRestoreWeapons : LocalFailedList;
	return InvenComp->RestoreUsedItemsAndInventoryToInitialPositions(FailedTarget);
}

void UBBMCombatManagerSubsystem::ProcessBeatStart(int32 BeatIndex, TMap<TWeakObjectPtr<ABBMCombatantBase>, FGameplayTag>& OutStartAnimLayers)
{
	for (ABBMCombatantBase* Combatant : GetAllCombatants())
	{
		if (Combatant == nullptr)
		{
			continue;
		}

		UAbilitySystemComponent* ASC = Combatant->GetAbilitySystemComponent();
		if (ASC == nullptr)
		{
			continue;
		}

		const FBBMBeatSequence& Seq = Combatant->GetCurrentBeatSequence();

		// 1. EffectRange 시작점 적용
		for (const FBBMBeatEffectRange& Range : Seq.EffectRanges)
		{
			if (Range.IsStartingAtBeat(BeatIndex) == true)
			{
				for (const FBBMItemGameplayEffectConfig& Config : Range.GrantedEffects)
				{
					TSubclassOf<UGameplayEffect> EffectClass = Config.EffectClass.Get();
					if (EffectClass == nullptr)
					{
						EffectClass = Config.EffectClass.LoadSynchronous();
					}

					if (EffectClass == nullptr)
					{
						continue;
					}

					FGameplayEffectContextHandle ContextHandle = ASC->MakeEffectContext();
					ContextHandle.AddInstigator(Combatant, Combatant);

					FGameplayEffectSpecHandle SpecHandle = ASC->MakeOutgoingSpec(EffectClass, 1.0f, ContextHandle);
					if (SpecHandle.IsValid() == true && SpecHandle.Data.IsValid() == true)
					{
						for (const TPair<FGameplayTag, float>& Pair : Config.SetByCallerMagnitudes)
						{
							SpecHandle.Data->SetSetByCallerMagnitude(Pair.Key, Pair.Value);
						}

						FActiveGameplayEffectHandle ActiveHandle = ASC->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
						if (ActiveHandle.IsValid() == true)
						{
							ActiveBeatRangeHandles.FindOrAdd(Combatant).Add(ActiveHandle);
						}
					}
				}
			}
		}

		// 2. AnimLayer 시작점 태그 수집 (실제 링크는 연출 시스템에 위임)
		for (const FBBMBeatAnimLayerRange& LayerRange : Seq.AnimLayerRanges)
		{
			if (LayerRange.IsStartingAtBeat(BeatIndex) == true && LayerRange.AnimLayerTag.IsValid() == true)
			{
				OutStartAnimLayers.Add(Combatant, LayerRange.AnimLayerTag);
			}
		}
	}
}

void UBBMCombatManagerSubsystem::ProcessBeatEnd(int32 BeatIndex, TMap<TWeakObjectPtr<ABBMCombatantBase>, FGameplayTag>& OutEndAnimLayers)
{
	for (ABBMCombatantBase* Combatant : GetAllCombatants())
	{
		if (Combatant == nullptr)
		{
			continue;
		}

		UAbilitySystemComponent* ASC = Combatant->GetAbilitySystemComponent();
		const FBBMBeatSequence& Seq = Combatant->GetCurrentBeatSequence();

		// 1. EffectRange 종료점 해제
		for (const FBBMBeatEffectRange& Range : Seq.EffectRanges)
		{
			if (Range.IsEndingAtBeat(BeatIndex) == true)
			{
				if (ASC != nullptr)
				{
					if (TArray<FActiveGameplayEffectHandle>* HandlesPtr = ActiveBeatRangeHandles.Find(Combatant))
					{
						for (const FActiveGameplayEffectHandle& Handle : *HandlesPtr)
						{
							if (Handle.IsValid() == true)
							{
								ASC->RemoveActiveGameplayEffect(Handle);
							}
						}
						HandlesPtr->Empty();
					}
				}
			}
		}

		// 2. AnimLayer 종료점 태그 수집 (실제 언링크는 연출 시스템에 위임)
		for (const FBBMBeatAnimLayerRange& LayerRange : Seq.AnimLayerRanges)
		{
			if (LayerRange.IsEndingAtBeat(BeatIndex) == true && LayerRange.AnimLayerTag.IsValid() == true)
			{
				OutEndAnimLayers.Add(Combatant, LayerRange.AnimLayerTag);
			}
		}
	}
}

void UBBMCombatManagerSubsystem::ExecuteCombatantsActionForCategory(EBBMCombatLane Lane, int32 BeatIndex, EBBMActionCategory Category, EBBMVisualWindow Window, FBBMVisualWindowResult& InOutWindowResult)
{
	TArray<ABBMCombatantBase*> Combatants = GetCombatantsInLane(Lane);
	for (ABBMCombatantBase* Combatant : Combatants)
	{
		if (Combatant == nullptr)
		{
			continue;
		}

		const FBBMBeatSequence& Seq = Combatant->GetCurrentBeatSequence();
		if (Seq.Beats.IsValidIndex(BeatIndex) == false)
		{
			continue;
		}

		const FBBMBeatDefinition& BeatDef = Seq.Beats[BeatIndex];

		// 해당 윈도우에 매칭되는 애니메이션 태그 조회
		for (const FBBMBeatAnimationConfig& AnimConfig : BeatDef.Animations)
		{
			// 시전자 액션 애니메이션 기록
			if (AnimConfig.VisualWindow == Window && AnimConfig.StateTag.IsValid())
			{
				FBBMCombatantActionLog& InstigatorLog = InOutWindowResult.CombatLogs.FindOrAdd(Combatant);
				InstigatorLog.AnimationTags.AddTag(AnimConfig.StateTag);
			}
		}

		for (const TInstancedStruct<FBBMBeatAction>& ActionStruct : BeatDef.Actions)
		{
			if (const FBBMBeatAction* Action = ActionStruct.GetPtr<FBBMBeatAction>())
			{
				if (Action->GetActionCategory() == Category)
				{
					// 다형성 커맨드 패턴 실행 및 전투 로그 전달
					Action->ExecuteAction(this, Combatant, InOutWindowResult.CombatLogs);
				}
			}
		}
	}
}

void UBBMCombatManagerSubsystem::CheckAndProcessDeadCombatants()
{
	for (ABBMCombatantBase* Combatant : GetAllCombatants())
	{
		if (Combatant != nullptr && Combatant->IsDead() == true)
		{
			HandleCombatantDeath(Combatant);
		}
	}
}

void UBBMCombatManagerSubsystem::HandleCombatantDeath(ABBMCombatantBase* DeadCombatant)
{
	if (DeadCombatant == nullptr)
	{
		return;
	}

	// 1. 걸려있던 Effect Range의 Effect들 제거
	if (TArray<FActiveGameplayEffectHandle>* HandlesPtr = ActiveBeatRangeHandles.Find(DeadCombatant))
	{
		if (UAbilitySystemComponent* ASC = DeadCombatant->GetAbilitySystemComponent())
		{
			for (const FActiveGameplayEffectHandle& Handle : *HandlesPtr)
			{
				if (Handle.IsValid() == true)
				{
					ASC->RemoveActiveGameplayEffect(Handle);
				}
			}
		}
		ActiveBeatRangeHandles.Remove(DeadCombatant);
	}

	// 2. 캐싱된 자신과 연관된 행동, Effect Range, Anim Layer 제거 (비트 시퀀스 초기화)
	// (슬롯에서 제거되면 다음 비트 순회 대상에서 제외됨)

	// 3. 죽은 대상에게 죽음에 대한 Animation Tag 부여
	if (UAbilitySystemComponent* ASC = DeadCombatant->GetAbilitySystemComponent())
	{
		ASC->AddLooseGameplayTag(BBMAnimationTags::Animation_Death, 1);
	}

	// 4. 대상 1초 정도 뒤에 Dissolve 처리 (인터페이스 훅 호출)
	IBBMRailActorInterface::Execute_StartDissolve(DeadCombatant);

	// 5. 1D 라인 슬롯에서 제거
	RemoveCombatantFromLane(DeadCombatant);
}

void UBBMCombatManagerSubsystem::SetPendingRewardItems(const TArray<FPrimaryAssetId>& InRewardItemIds)
{
	PendingRewardItemIds = InRewardItemIds;
}

void UBBMCombatManagerSubsystem::AddPendingRewardItem(const FPrimaryAssetId& InRewardItemId)
{
	PendingRewardItemIds.Add(InRewardItemId);
}

const TArray<FPrimaryAssetId>& UBBMCombatManagerSubsystem::GetPendingRewardItems() const
{
	return PendingRewardItemIds;
}

void UBBMCombatManagerSubsystem::ClearPendingRewardItems()
{
	PendingRewardItemIds.Empty();
}

bool UBBMCombatManagerSubsystem::CheckBattleOutcome(bool& bOutCombatEnded, bool& bOutPlayerVictory)
{
	bOutCombatEnded = false;
	bOutPlayerVictory = false;

	const bool bAlliesDead = GetLivingCombatantsInLane(EBBMCombatLane::AllyLane).IsEmpty();
	const bool bEnemiesDead = GetLivingCombatantsInLane(EBBMCombatLane::EnemyLane).IsEmpty();

	if (bAlliesDead == true)
	{
		bOutCombatEnded = true;
		bOutPlayerVictory = false;
		return true;
	}
	else if (bEnemiesDead == true)
	{
		bOutCombatEnded = true;
		bOutPlayerVictory = true;
		return true;
	}

	return false;
}

void UBBMCombatManagerSubsystem::ProcessBattleOutcome(bool bVictory)
{
	if (bVictory == true)
	{
		// 1. 전투 승리로 인한 다음 만남 진입 전, UsedItemStorage 무기 및 배낭 아이템을 초기 위치로 복원
		RestorePlayerWeaponsAndInventoryToInitialPositions();

		// 2. UsedEquipmentStorage 전달
		TArray<UDISItemStack*> UsedEquipmentList;
		if (ABBMPlayerMerchantBase* Merchant = FindActivePlayerMerchant())
		{
			if (UBBMInventoryComponent* InvenComp = Merchant->GetInventoryComponent())
			{
				UsedEquipmentList = InvenComp->GetArchivedEquipmentStacks();
			}
		}

		// 3. 보상 아이템 PAD 목록 전달 (PendingRewardItemIds)
		const TArray<FPrimaryAssetId>& RewardItemIds = PendingRewardItemIds;

		OnCombatVictory.Broadcast(UsedEquipmentList, RewardItemIds);
		OnCombatVictoryNative.Broadcast(UsedEquipmentList, RewardItemIds);
	}
	else
	{
		OnCombatDefeat.Broadcast();
		OnCombatDefeatNative.Broadcast();
	}
}


