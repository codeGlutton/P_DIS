/*****************************************************************//**
 * @file   BBMCombatManagerSubsystem.cpp
 * @brief  BBM(비트 배낭 상인) 인카운터 액터 스폰/제거 및 1D 타일 라인 전투 관리 월드 서브시스템 구현
 * @date   2026-11-04
 *********************************************************************/

#include "Combat/BBMCombatManagerSubsystem.h"
#include "Combat/BBM1DTileMapActor.h"
#include "Global/BBMGlobalSettings.h"
#include "Combat/Pawn/BBMCombatantBase.h"
#include "Combat/Pawn/BBMPlayerMerchantBase.h"
#include "Combat/Pawn/BBMAICombatantBase.h"
#include "Combat/Pawn/BBMAICombatantDefinition.h"
#include "Combat/Pawn/BBMPlayerCharacterDefinition.h"
#include "Combat/GAS/BBMAttributeSet.h"
#include "Stage/BBMStageTypes.h"
#include "Stage/BBMEncounterDefinition.h"
#include "Stage/BBMChestActorBase.h"
#include "Stage/BBMEventNpcBase.h"
#include "Level/BBMWorldSettings.h"
#include "Save/BBMGameDataSubsystem.h"
#include "Item/BBMItemEntry.h"
#include "Item/DISItemStack.h"
#include "Inventory/BBMInventoryComponent.h"
#include "Animation/AnimInstance.h"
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
	ClearCurrentEncounter();
}

void UBBMCombatManagerSubsystem::Deinitialize()
{
	ClearCurrentEncounter();
	Super::Deinitialize();
}

bool UBBMCombatManagerSubsystem::SetupEncounter(
	const FBBMRuntimeEncounterData* RuntimeData,
	AActor* RoomStartPointActor,
	const UBBMPlayerCharacterDefinition* PlayerDef,
	TSubclassOf<ABBM1DTileMapActor> InTileMapClass
)
{
	// 1단계: 이전 만남 액터 전량 정리
	ClearCurrentEncounter();

	if (RuntimeData == nullptr)
	{
		return false;
	}

	UWorld* World = GetWorld();
	if (World == nullptr)
	{
		return false;
	}

	const UBBMEncounterDefinition* EncounterDef = RuntimeData->EncounterDefinition.LoadSynchronous();
	if (EncounterDef == nullptr)
	{
		return false;
	}

	// 1D 배틀 타일 라인의 기준 중앙점(Center Point) 및 방향 계산
	const FTransform CenterTransform = RoomStartPointActor ? RoomStartPointActor->GetActorTransform() : FTransform::Identity;
	const FVector CenterLocation = CenterTransform.GetLocation();
	const FRotator CenterRotation = CenterTransform.GetRotation().Rotator();
	const FVector LineForward = CenterTransform.GetRotation().GetForwardVector();

	// 1D 타일 맵 액터 스폰 (중앙점에 위치하여 아군 3칸, 적군 3칸의 타일 및 슬롯 트랜스폼 제공)
	TSubclassOf<ABBM1DTileMapActor> TileClass = InTileMapClass;
	if (TileClass == nullptr)
	{
		TileClass = ABBM1DTileMapActor::StaticClass();
	}
	FActorSpawnParameters TileSpawnParams;
	TileSpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ActiveTileMapActor = World->SpawnActor<ABBM1DTileMapActor>(TileClass, CenterTransform, TileSpawnParams);
	if (ActiveTileMapActor != nullptr)
	{
		SpawnedEncounterActors.Add(ActiveTileMapActor);
	}

	// 1D 배틀 라인 중앙점 기준 좌우 배치 간격 (Centimeters, TileMap 미생성 시 폴백용)
	constexpr float FallbackCenterOffset = 180.0f;
	constexpr float FallbackSlotSpacing = 120.0f;

	// 2단계: 플레이어 상인 배치 (ActiveTileMapActor의 아군 0번 슬롯 트랜스폼 활용)
	const FTransform PlayerTransform = ActiveTileMapActor
		? ActiveTileMapActor->GetSlotTransform(EBBMCombatLane::AllyLane, 0)
		: FTransform(CenterRotation, CenterLocation - (LineForward * FallbackCenterOffset));
	const FVector PlayerLocation = PlayerTransform.GetLocation();
	const FRotator PlayerRotation = PlayerTransform.GetRotation().Rotator();

	if (ActivePlayerMerchant == nullptr || !IsValid(ActivePlayerMerchant))
	{
		TSubclassOf<ABBMPlayerMerchantBase> MerchantClass = ABBMPlayerMerchantBase::StaticClass();
		if (PlayerDef != nullptr)
		{
			if (UClass* LoadedClass = PlayerDef->GetPawnClass().LoadSynchronous())
			{
				if (LoadedClass->IsChildOf(ABBMPlayerMerchantBase::StaticClass()))
				{
					MerchantClass = LoadedClass;
				}
			}
		}

		ActivePlayerMerchant = World->SpawnActorDeferred<ABBMPlayerMerchantBase>(
			MerchantClass,
			PlayerTransform,
			nullptr,
			nullptr,
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn
		);

		if (ActivePlayerMerchant != nullptr)
		{
			// PostInitializeComponents 및 BeginPlay 실행 전에 CharacterDefinition을 우선 주입하여 초기화 무결성 보장
			if (PlayerDef != nullptr)
			{
				ActivePlayerMerchant->SetCharacterDefinition(PlayerDef);
			}

			ActivePlayerMerchant->FinishSpawning(PlayerTransform);

			// 런 세이브 데이터가 존재할 경우 플레이어 상인에게 세이브 데이터(체력, 골드, 배낭 슬롯, 장비) 역방향 복원 적용
			if (UGameInstance* GI = World->GetGameInstance())
			{
				if (UBBMGameDataSubsystem* GameData = GI->GetSubsystem<UBBMGameDataSubsystem>())
				{
					if (GameData->HasActiveRun() == true)
					{
						GameData->ApplyRunDataToMerchant(ActivePlayerMerchant);
					}
				}
			}
		}
	}
	else
	{
		// 이전 인카운터에서 유지된 상인 위치 텔레포트
		ActivePlayerMerchant->SetActorLocationAndRotation(
			PlayerLocation,
			PlayerRotation,
			false,
			nullptr,
			ETeleportType::TeleportPhysics
		);
	}

	const EBBMEncounterType EncType = EncounterDef->GetEncounterType();

	// 3단계: 만남 유형별 액터 스폰 및 배치 (적/상자/NPC: 중앙점 오른쪽 +LineForward 방향)
	const FRotator FacingPlayerRotation = (CenterRotation + FRotator(0.0f, 180.0f, 0.0f)).GetNormalized();

	if (EncType == EBBMEncounterType::Treasure)
	{
		if (const UBBMTreasureEncounterDefinition* TreasureDef = Cast<UBBMTreasureEncounterDefinition>(EncounterDef))
		{
			TSubclassOf<ABBMChestActorBase> ChestClass = TreasureDef->ChestClass.LoadSynchronous();
			if (ChestClass == nullptr)
			{
				ChestClass = ABBMChestActorBase::StaticClass();
			}

			// 상자는 적군 0번 슬롯에 플레이어를 마주보게 배치
			const FTransform ChestTransform = ActiveTileMapActor
				? ActiveTileMapActor->GetSlotTransform(EBBMCombatLane::EnemyLane, 0)
				: FTransform(FacingPlayerRotation, CenterLocation + (LineForward * (FallbackCenterOffset * 0.5f)));

			FActorSpawnParameters SpawnParams;
			SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			ABBMChestActorBase* SpawnedChest = World->SpawnActor<ABBMChestActorBase>(ChestClass, ChestTransform, SpawnParams);
			if (SpawnedChest != nullptr)
			{
				SpawnedEncounterActors.Add(SpawnedChest);
			}
		}
		return true;
	}
	else if (EncType == EBBMEncounterType::Event)
	{
		const FBBMRuntimeEventEncounterData* EventData = static_cast<const FBBMRuntimeEventEncounterData*>(RuntimeData);
		const TArray<FBBMRuntimeNpcData>& NpcList = EventData->EventNpcs;

		for (int32 i = 0; i < NpcList.Num(); ++i)
		{
			TSubclassOf<ABBMEventNpcBase> NpcClass = NpcList[i].NpcClass.LoadSynchronous();
			if (NpcClass == nullptr)
			{
				NpcClass = ABBMEventNpcBase::StaticClass();
			}

			const FTransform NpcTransform = ActiveTileMapActor
				? ActiveTileMapActor->GetSlotTransform(EBBMCombatLane::EnemyLane, i)
				: FTransform(FacingPlayerRotation, CenterLocation + (LineForward * (FallbackCenterOffset + (i * FallbackSlotSpacing))));

			FActorSpawnParameters SpawnParams;
			SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			ABBMEventNpcBase* SpawnedNpc = World->SpawnActor<ABBMEventNpcBase>(NpcClass, NpcTransform, SpawnParams);
			if (SpawnedNpc != nullptr)
			{
				SpawnedEncounterActors.Add(SpawnedNpc);
			}
		}
		return true;
	}
	else if (EncType == EBBMEncounterType::Combat || EncType == EBBMEncounterType::BossCombat)
	{
		ActiveCombatEncounterDef = Cast<UBBMCombatEncounterDefinition>(EncounterDef);
		TArray<ABBMAICombatantBase*> SpawnedMonsters;
		if (const UBBMCombatEncounterDefinition* CombatDef = Cast<UBBMCombatEncounterDefinition>(EncounterDef))
		{
			int32 MonsterIndex = 0;
			for (const TSoftObjectPtr<UBBMAICombatantDefinition>& MonsterDefPtr : CombatDef->GetMonsterList())
			{
				if (const UBBMAICombatantDefinition* MonsterDef = MonsterDefPtr.LoadSynchronous())
				{
					TSubclassOf<ABBMAICombatantBase> AIClass = ABBMAICombatantBase::StaticClass();
					if (UClass* LoadedClass = MonsterDef->GetPawnClass().LoadSynchronous())
					{
						if (LoadedClass->IsChildOf(ABBMAICombatantBase::StaticClass()))
						{
							AIClass = LoadedClass;
						}
					}

					const FTransform MonsterTransform = ActiveTileMapActor
						? ActiveTileMapActor->GetSlotTransform(EBBMCombatLane::EnemyLane, MonsterIndex)
						: FTransform(FacingPlayerRotation, CenterLocation + (LineForward * (FallbackCenterOffset + (MonsterIndex * FallbackSlotSpacing))));

					ABBMAICombatantBase* MonsterActor = World->SpawnActorDeferred<ABBMAICombatantBase>(
						AIClass,
						MonsterTransform,
						nullptr,
						nullptr,
						ESpawnActorCollisionHandlingMethod::AlwaysSpawn
					);

					if (MonsterActor != nullptr)
					{
						// PostInitializeComponents 및 BeginPlay 실행 전에 CharacterDefinition을 우선 주입하여 초기화 무결성 보장
						MonsterActor->SetCharacterDefinition(MonsterDef);
						MonsterActor->FinishSpawning(MonsterTransform);

						SpawnedMonsters.Add(MonsterActor);
						SpawnedEncounterActors.Add(MonsterActor);
					}
					++MonsterIndex;
				}
			}
		}

		// 1D 전투 라인 초기 진형 구축 (아군: ActivePlayerMerchant, 적군: SpawnedMonsters)
		InitializeBattleFormation(ActivePlayerMerchant, SpawnedMonsters);
		return true;
	}

	return false;
}

bool UBBMCombatManagerSubsystem::SetupEncounterFromInstancedStruct(
	const TInstancedStruct<FBBMRuntimeEncounterData>& InEncounterData,
	AActor* RoomStartPointActor,
	const UBBMPlayerCharacterDefinition* PlayerDef,
	TSubclassOf<ABBM1DTileMapActor> InTileMapClass
)
{
	if (InEncounterData.IsValid() == false)
	{
		return false;
	}

	return SetupEncounter(InEncounterData.GetPtr<FBBMRuntimeEncounterData>(), RoomStartPointActor, PlayerDef, InTileMapClass);
}

void UBBMCombatManagerSubsystem::ClearCurrentEncounter()
{
	StopTurnVisualPlayback(true);

	ActiveCombatEncounterDef = nullptr;
	ActiveTileMapActor = nullptr;
	ActiveBeatRangeHandles.Empty();
	PendingRewardItemIds.Empty();

	// 1D 라인 슬롯 비우기
	AllyLane.Slots.Empty();
	EnemyLane.Slots.Empty();

	// 스폰되었던 인카운터 액터들 안전 파괴
	for (const TWeakObjectPtr<AActor>& ActorPtr : SpawnedEncounterActors)
	{
		if (ActorPtr.IsValid() == true)
		{
			ActorPtr->Destroy();
		}
	}
	SpawnedEncounterActors.Empty();
}

void UBBMCombatManagerSubsystem::InitializeBattleFormation(ABBMPlayerMerchantBase* Merchant, const TArray<ABBMAICombatantBase*>& Monsters)
{
	AllyLane.Slots.Empty();
	EnemyLane.Slots.Empty();

	// 아군 레인: 플레이어 상인을 최전방 Index 0에 배치 및 전투 시작 시 초기 배낭 위치 스냅샷 기록
	if (Merchant != nullptr)
	{
		AllyLane.Slots.Add(Merchant);
		if (UBBMInventoryComponent* InvenComp = Merchant->GetInventoryComponent())
		{
			InvenComp->CaptureInitialItemPlacements();
		}
	}

	// 적군 레인: 몬스터들을 Index 0부터 차례로 배치
	for (ABBMAICombatantBase* Monster : Monsters)
	{
		if (Monster != nullptr)
		{
			EnemyLane.Slots.Add(Monster);
		}
	}
}

bool UBBMCombatManagerSubsystem::AddCombatantToLane(EBBMCombatLane Lane, ABBMCombatantBase* Combatant, int32 PreferredSlotIndex)
{
	if (Combatant == nullptr)
	{
		return false;
	}

	FBBM1DCombatLane& TargetLane = (Lane == EBBMCombatLane::AllyLane) ? AllyLane : EnemyLane;

	if (PreferredSlotIndex >= 0 && PreferredSlotIndex < TargetLane.Slots.Num())
	{
		TargetLane.Slots.Insert(Combatant, PreferredSlotIndex);
	}
	else
	{
		TargetLane.Slots.Add(Combatant);
	}

	return true;
}

bool UBBMCombatManagerSubsystem::RemoveCombatantFromLane(ABBMCombatantBase* Combatant)
{
	if (Combatant == nullptr)
	{
		return false;
	}

	bool bRemoved = false;
	for (int32 i = 0; i < AllyLane.Slots.Num(); ++i)
	{
		if (AllyLane.Slots[i].Get() == Combatant)
		{
			AllyLane.Slots.RemoveAt(i);
			bRemoved = true;
			break;
		}
	}

	if (bRemoved == false)
	{
		for (int32 i = 0; i < EnemyLane.Slots.Num(); ++i)
		{
			if (EnemyLane.Slots[i].Get() == Combatant)
			{
				EnemyLane.Slots.RemoveAt(i);
				bRemoved = true;
				break;
			}
		}
	}

	return bRemoved;
}

ABBMCombatantBase* UBBMCombatManagerSubsystem::GetFrontlineCombatant(EBBMCombatLane Lane, bool bLivingOnly) const
{
	const FBBM1DCombatLane& TargetLane = (Lane == EBBMCombatLane::AllyLane) ? AllyLane : EnemyLane;

	for (const TWeakObjectPtr<ABBMCombatantBase>& SlotPtr : TargetLane.Slots)
	{
		if (ABBMCombatantBase* Combatant = SlotPtr.Get())
		{
			if (bLivingOnly == false || Combatant->IsDead() == false)
			{
				return Combatant;
			}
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
	const FBBM1DCombatLane& TargetLane = (Lane == EBBMCombatLane::AllyLane) ? AllyLane : EnemyLane;
	List.Reserve(TargetLane.Slots.Num());

	for (const TWeakObjectPtr<ABBMCombatantBase>& SlotPtr : TargetLane.Slots)
	{
		if (ABBMCombatantBase* Combatant = SlotPtr.Get())
		{
			if (bLivingOnly == false || Combatant->IsDead() == false)
			{
				List.Add(Combatant);
			}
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
	ResultList.Reserve(AllyLane.Slots.Num() + EnemyLane.Slots.Num());

	for (const TWeakObjectPtr<ABBMCombatantBase>& SlotPtr : AllyLane.Slots)
	{
		if (ABBMCombatantBase* Combatant = SlotPtr.Get())
		{
			if (bLivingOnly == false || Combatant->IsDead() == false)
			{
				ResultList.Add(Combatant);
			}
		}
	}

	for (const TWeakObjectPtr<ABBMCombatantBase>& SlotPtr : EnemyLane.Slots)
	{
		if (ABBMCombatantBase* Combatant = SlotPtr.Get())
		{
			if (bLivingOnly == false || Combatant->IsDead() == false)
			{
				ResultList.Add(Combatant);
			}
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
	if (StepCount <= 0)
	{
		return;
	}

	FBBM1DCombatLane& TargetLane = (Lane == EBBMCombatLane::AllyLane) ? AllyLane : EnemyLane;
	if (TargetLane.Slots.IsEmpty() == true)
	{
		return;
	}

	if (Direction == EBBMLaneShiftDirection::Backward)
	{
		// 후퇴: 앞쪽에 nullptr 빈 슬롯을 삽입하여 전체를 뒤로 밀어냄
		for (int32 i = 0; i < StepCount; ++i)
		{
			TargetLane.Slots.Insert(nullptr, 0);
		}
	}
	else if (Direction == EBBMLaneShiftDirection::Frontward)
	{
		// 전진: 앞쪽의 빈 슬롯이 있으면 우선 제거하고 앞으로 당김
		for (int32 i = 0; i < StepCount && TargetLane.Slots.Num() > 0; ++i)
		{
			if (TargetLane.Slots[0].IsValid() == false)
			{
				TargetLane.Slots.RemoveAt(0);
			}
			else
			{
				break;
			}
		}
	}
}

void UBBMCombatManagerSubsystem::SwapSlots(EBBMCombatLane Lane, int32 SlotA, int32 SlotB)
{
	FBBM1DCombatLane& TargetLane = (Lane == EBBMCombatLane::AllyLane) ? AllyLane : EnemyLane;
	if (TargetLane.Slots.IsValidIndex(SlotA) == true && TargetLane.Slots.IsValidIndex(SlotB) == true)
	{
		TargetLane.Slots.Swap(SlotA, SlotB);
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

	if (bClearLitTiles == true && ActiveTileMapActor != nullptr && IsValid(ActiveTileMapActor) == true)
	{
		ActiveTileMapActor->ClearAllLitTiles();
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
			if (CurrentPlaybackWindowIndex == 0 && ActiveTileMapActor != nullptr && IsValid(ActiveTileMapActor) == true)
			{
				ActiveTileMapActor->SetBeatLitProgress(BeatResult.BeatIndex);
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
	if (ActivePlayerMerchant != nullptr && IsValid(ActivePlayerMerchant) == true)
	{
		return ActivePlayerMerchant;
	}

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

	// 4. 대상 1초 정도 뒤에 Dissolve 처리 (가상 함수 껍데기 호출)
	DeadCombatant->StartDissolve();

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


