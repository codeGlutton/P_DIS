#include "Stage/BBMEncounterSubsystem.h"
#include "Stage/BBM1DTileMapActor.h"
#include "Stage/BBMRailActorInterface.h"
#include "Stage/BBMRailActorDefinition.h"
#include "Stage/BBMRegionDefinition.h"
#include "Stage/BBMStageTypes.h"
#include "Stage/BBMEncounterDefinition.h"
#include "Combat/BBMCombatManagerSubsystem.h"
#include "Combat/Pawn/BBMPlayerMerchantBase.h"
#include "Combat/Pawn/BBMPlayerCharacterDefinition.h"
#include "Item/BBMItemDefinition.h"
#include "Level/BBMWorldSettings.h"
#include "Save/BBMGameDataSubsystem.h"
#include "DISAssetBundles.h"
#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/AssetManager.h"
#include "Engine/GameInstance.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Modules/ModuleManager.h"

namespace
{
	// TileMap 미생성 시 중앙 기준점 대비 좌우 폴백 배치 간격 (cm)
	constexpr float FallbackCenterOffsetCm = 180.0f;
	constexpr float FallbackSlotSpacingCm = 120.0f;
}

UBBMEncounterSubsystem::UBBMEncounterSubsystem()
{
}

void UBBMEncounterSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	ClearCurrentEncounter();
}

void UBBMEncounterSubsystem::Deinitialize()
{
	ClearCurrentEncounter();

	if (IsValid(ActiveTileMapActor) == true)
	{
		ActiveTileMapActor->Destroy();
	}
	ActiveTileMapActor = nullptr;
	ActivePlayerMerchant = nullptr;

	Super::Deinitialize();
}

bool UBBMEncounterSubsystem::SetupEncounter(
	const UBBMRegionDefinition* InRegionDef,
	const FBBMPlannedEncounter& InPlannedEncounter,
	const UBBMPlayerCharacterDefinition* InPlayerDef
)
{
	// 1단계: 이전 만남 액터·비동기 아이템 핸들·전투 상태 전량 정리
	ClearCurrentEncounter();

	UWorld* World = GetWorld();
	if (IsValid(World) == false)
	{
		return false;
	}

	const UBBMEncounterDefinition* EncounterDef = InPlannedEncounter.EncounterDefinition.LoadSynchronous();
	if (EncounterDef == nullptr)
	{
		UE_LOG(LogTemp, Warning, TEXT("[UBBMEncounterSubsystem::SetupEncounter] Failed to resolve EncounterDefinition."));
		return false;
	}

	// 만남 유형에 맞는 다형성 런타임 데이터 인스턴스를 생성하고 보상 난수 스트림을 초기화함
	const EBBMEncounterType EncounterType = EncounterDef->GetEncounterType();
	if (EncounterType == EBBMEncounterType::Treasure)
	{
		CurrentRuntimeEncounter = TInstancedStruct<FBBMRuntimeEncounterData>::Make<FBBMRuntimeTreasureEncounterData>();
	}
	else if (EncounterType == EBBMEncounterType::Event)
	{
		CurrentRuntimeEncounter = TInstancedStruct<FBBMRuntimeEncounterData>::Make<FBBMRuntimeEventEncounterData>();
	}
	else
	{
		CurrentRuntimeEncounter = TInstancedStruct<FBBMRuntimeEncounterData>::Make<FBBMRuntimeCombatEncounterData>();
	}

	FBBMRuntimeEncounterData& RuntimeData = CurrentRuntimeEncounter.GetMutable<FBBMRuntimeEncounterData>();
	RuntimeData.EncounterDefinition = InPlannedEncounter.EncounterDefinition;
	RuntimeData.RewardRandomStream.Initialize(InPlannedEncounter.RewardSeed);

	// 레일 액터 InitializeFromDefinition() 실행 전에 현재 지역 정의를 선행 보관함
	CurrentRegionDefinition = InRegionDef;

	// 2단계: WorldSettings 기반 메인 카메라 이동 및 기준 중앙점 트랜스폼 계산 (미설정 시 Identity 폴백)
	const FTransform CenterTransform = ResolveCenterTransformAndMoveCamera(World, EncounterDef);

	// 3단계: 지역 정의의 1D 타일 맵 액터 클래스 해석 후 재사용/스폰 및 플레이어 상인 배치
	TSubclassOf<ABBM1DTileMapActor> RegionTileMapClass = nullptr;
	if (InRegionDef != nullptr)
	{
		RegionTileMapClass = InRegionDef->GetTileMapActorClass().LoadSynchronous();
	}
	SpawnOrReuseTileMapActor(World, CenterTransform, RegionTileMapClass);
	SpawnOrReusePlayerMerchant(World, CenterTransform, InPlayerDef);

	// 4단계: 통합 레일 액터 정의 배열 순회 스폰 및 적군/인카운터 레인 일괄 배치
	const FRotator FacingPlayerRotation = (CenterTransform.GetRotation().Rotator() + FRotator(0.0f, 180.0f, 0.0f)).GetNormalized();
	const FVector LineForward = CenterTransform.GetRotation().GetForwardVector();

	const TArray<TSoftObjectPtr<UBBMRailActorDefinition>>& RailActorDefs = EncounterDef->GetRailActorDefinitions();
	for (int32 SlotIndex = 0; SlotIndex < RailActorDefs.Num(); ++SlotIndex)
	{
		const UBBMRailActorDefinition* RailDef = RailActorDefs[SlotIndex].LoadSynchronous();
		if (RailDef == nullptr)
		{
			UE_LOG(LogTemp, Warning, TEXT("[UBBMEncounterSubsystem::SetupEncounter] RailActorDefinitions[%d] failed to load."), SlotIndex);
			continue;
		}

		UClass* LoadedActorClass = RailDef->GetActorClass().LoadSynchronous();
		if (LoadedActorClass == nullptr || LoadedActorClass->ImplementsInterface(UBBMRailActorInterface::StaticClass()) == false)
		{
			UE_LOG(LogTemp, Warning, TEXT("[UBBMEncounterSubsystem::SetupEncounter] RailActorDefinition '%s' ActorClass is null or missing IBBMRailActorInterface."), *RailDef->GetName());
			continue;
		}

		const FTransform InitialTransform = (IsValid(ActiveTileMapActor) == true)
			? ActiveTileMapActor->GetSlotTransform(EBBMCombatLane::EnemyLane, SlotIndex)
			: FTransform(FacingPlayerRotation, CenterTransform.GetLocation() + (LineForward * (FallbackCenterOffsetCm + (SlotIndex * FallbackSlotSpacingCm))));

		AActor* SpawnedActor = World->SpawnActorDeferred<AActor>(
			LoadedActorClass,
			InitialTransform,
			nullptr,
			nullptr,
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn
		);

		if (IsValid(SpawnedActor) == false)
		{
			UE_LOG(LogTemp, Warning, TEXT("[UBBMEncounterSubsystem::SetupEncounter] Failed to spawn rail actor at slot %d."), SlotIndex);
			continue;
		}

		// FinishSpawning(PostInitializeComponents) 전에 정적 정의를 먼저 주입해 초기화 무결성을 보장함
		IBBMRailActorInterface::Execute_SetRailActorDefinition(SpawnedActor, RailDef);
		SpawnedActor->FinishSpawning(InitialTransform);

		if (IsValid(ActiveTileMapActor) == true)
		{
			ActiveTileMapActor->PlaceActorInLane(EBBMCombatLane::EnemyLane, SpawnedActor, SlotIndex);
		}

		RegisterEncounterActor(SpawnedActor);
	}

	// 5단계: 모든 스폰 완료 후 만남 유형별 후속 파이프라인 분기
	switch (EncounterDef->GetEncounterType())
	{
	case EBBMEncounterType::Combat:
	case EBBMEncounterType::BossCombat:
		if (UBBMCombatManagerSubsystem* CombatMgr = World->GetSubsystem<UBBMCombatManagerSubsystem>(); CombatMgr != nullptr)
		{
			CombatMgr->SetEncounterContext(ActiveTileMapActor, this);
			CombatMgr->CapturePlayerInitialItemPositions();
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("[UBBMEncounterSubsystem::SetupEncounter] UBBMCombatManagerSubsystem is null."));
		}
		return true;

	case EBBMEncounterType::Treasure:
	case EBBMEncounterType::Event:
		return true;

	default:
		return false;
	}
}

void UBBMEncounterSubsystem::ClearCurrentEncounter()
{
	// 진행 중인 비동기 아이템 로드 핸들 취소 및 해제
	for (const TSharedPtr<FStreamableHandle>& Handle : ActiveItemStreamableHandles)
	{
		if (Handle.IsValid() == true)
		{
			Handle->CancelHandle();
		}
	}
	ActiveItemStreamableHandles.Empty();

	CurrentRegionDefinition = nullptr;
	CurrentRuntimeEncounter.Reset();

	if (UWorld* World = GetWorld(); World != nullptr)
	{
		if (UBBMCombatManagerSubsystem* CombatMgr = World->GetSubsystem<UBBMCombatManagerSubsystem>(); CombatMgr != nullptr)
		{
			CombatMgr->ResetCombatState();
		}
	}

	// 스폰되었던 일회성 인카운터 액터들 안전 파괴
	for (const TWeakObjectPtr<AActor>& ActorPtr : SpawnedEncounterActors)
	{
		AActor* Actor = ActorPtr.Get();
		if (IsValid(Actor) == true)
		{
			if (IsValid(ActiveTileMapActor) == true)
			{
				ActiveTileMapActor->RemoveActorFromLane(Actor);
			}
			Actor->Destroy();
		}
	}
	SpawnedEncounterActors.Empty();

	if (IsValid(ActiveTileMapActor) == true)
	{
		ActiveTileMapActor->ClearAllLanes();
		ActiveTileMapActor->ClearAllLitTiles();
	}
}

void UBBMEncounterSubsystem::RegisterEncounterActor(AActor* InActor)
{
	if (IsValid(InActor) == false)
	{
		return;
	}

	// 재사용 수명 주기를 갖는 상인 및 타일맵 액터는 일회성 파괴 목록에 포함하지 않음
	if (InActor == ActivePlayerMerchant || InActor == ActiveTileMapActor)
	{
		return;
	}

	SpawnedEncounterActors.AddUnique(InActor);
}

bool UBBMEncounterSubsystem::UnregisterEncounterActor(AActor* InActor, bool bInDestroyActor)
{
	if (InActor == nullptr)
	{
		return false;
	}

	if (IsValid(ActiveTileMapActor) == true)
	{
		ActiveTileMapActor->RemoveActorFromLane(InActor);
	}

	const int32 RemovedCount = SpawnedEncounterActors.RemoveAll([InActor](const TWeakObjectPtr<AActor>& Ptr)
	{
		return Ptr.Get() == InActor || Ptr.IsValid() == false;
	});

	if (bInDestroyActor == true && IsValid(InActor) == true && InActor != ActivePlayerMerchant && InActor != ActiveTileMapActor)
	{
		InActor->Destroy();
	}

	return RemovedCount > 0;
}

const FBBMRuntimeEncounterData* UBBMEncounterSubsystem::GetCurrentRuntimeEncounterData() const
{
	return CurrentRuntimeEncounter.GetPtr<FBBMRuntimeEncounterData>();
}

const TArray<TSoftObjectPtr<UBBMItemDefinition>>& UBBMEncounterSubsystem::ResolveEffectiveItemPool(
	EBBMItemPoolType InPoolType,
	const FBBMItemPoolOverride& InPoolOverride) const
{
	if (IsValid(CurrentRegionDefinition) == true)
	{
		return InPoolOverride.ResolveItemPool(CurrentRegionDefinition->GetItemPool(InPoolType));
	}

	static const TArray<TSoftObjectPtr<UBBMItemDefinition>> EmptyDefaultPool;
	return InPoolOverride.ResolveItemPool(EmptyDefaultPool);
}

TSoftObjectPtr<UBBMItemDefinition> UBBMEncounterSubsystem::PickRandomItem(
	const TArray<TSoftObjectPtr<UBBMItemDefinition>>& InPool,
	const TMap<FGameplayTag, float>& InWeights,
	FRandomStream& InOutStream) const
{
	const TArray<TSoftObjectPtr<UBBMItemDefinition>> Picked = PickRandomItemsInternal(InPool, InWeights, 1, true, InOutStream);
	return (Picked.IsEmpty() == false) ? Picked[0] : TSoftObjectPtr<UBBMItemDefinition>();
}

TArray<TSoftObjectPtr<UBBMItemDefinition>> UBBMEncounterSubsystem::PickRandomItemsWithoutDuplicates(
	const TArray<TSoftObjectPtr<UBBMItemDefinition>>& InPool,
	const TMap<FGameplayTag, float>& InWeights,
	int32 InCount,
	FRandomStream& InOutStream) const
{
	return PickRandomItemsInternal(InPool, InWeights, InCount, false, InOutStream);
}

void UBBMEncounterSubsystem::RequestRandomItemsAsync(
	UObject* InRequester,
	EBBMItemPoolType InPoolType,
	const FBBMItemPoolOverride& InPoolOverride,
	int32 InCount,
	bool bInAllowDuplicates,
	TFunction<void(TArray<UBBMItemDefinition*>)> InOnLoaded)
{
	const bool bTrackRequester = (InRequester != nullptr);
	if (bTrackRequester == true && IsValid(InRequester) == false)
	{
		return;
	}

	FBBMRuntimeEncounterData* MutableRuntimeData = CurrentRuntimeEncounter.GetMutablePtr<FBBMRuntimeEncounterData>();
	if (MutableRuntimeData == nullptr)
	{
		UE_LOG(LogTemp, Warning, TEXT("[UBBMEncounterSubsystem::RequestRandomItemsAsync] CurrentRuntimeEncounter is invalid."));
		if (static_cast<bool>(InOnLoaded) == true)
		{
			InOnLoaded(TArray<UBBMItemDefinition*>());
		}
		return;
	}

	const TArray<TSoftObjectPtr<UBBMItemDefinition>>& EffectivePool = ResolveEffectiveItemPool(InPoolType, InPoolOverride);
	const TMap<FGameplayTag, float> EffectiveWeights = ResolveEffectiveRarityWeights();

	// 1단계: 에셋 동기 로드 없이 CurrentRuntimeEncounter의 RewardRandomStream을 전진시키며 후보 소프트 레퍼런스를 결정함
	const TArray<TSoftObjectPtr<UBBMItemDefinition>> PickedSoftItems = PickRandomItemsInternal(
		EffectivePool,
		EffectiveWeights,
		InCount,
		bInAllowDuplicates,
		MutableRuntimeData->RewardRandomStream
	);

	if (PickedSoftItems.IsEmpty() == true)
	{
		if (static_cast<bool>(InOnLoaded) == true)
		{
			InOnLoaded(TArray<UBBMItemDefinition*>());
		}
		return;
	}

	// 2단계: PrimaryAssetId 및 미로드 소프트 경로를 분류해 비동기 로드 준비
	UAssetManager* AssetManager = UAssetManager::GetIfInitialized();
	TArray<FPrimaryAssetId> PrimaryIdsToLoad;
	TArray<FSoftObjectPath> FallbackPathsToLoad;
	PrimaryIdsToLoad.Reserve(PickedSoftItems.Num());

	for (const TSoftObjectPtr<UBBMItemDefinition>& SoftItem : PickedSoftItems)
	{
		if (SoftItem.IsNull() == true)
		{
			continue;
		}

		const FSoftObjectPath SoftPath = SoftItem.ToSoftObjectPath();
		if (AssetManager != nullptr)
		{
			const FPrimaryAssetId ItemAssetId = AssetManager->GetPrimaryAssetIdForPath(SoftPath);
			if (ItemAssetId.IsValid() == true && AssetManager->GetPrimaryAssetPath(ItemAssetId).IsValid() == true)
			{
				PrimaryIdsToLoad.AddUnique(ItemAssetId);
				continue;
			}
		}

		if (SoftItem.Get() == nullptr && SoftPath.IsNull() == false)
		{
			FallbackPathsToLoad.AddUnique(SoftPath);
		}
	}

	TWeakObjectPtr<UBBMEncounterSubsystem> WeakThis(this);
	TWeakObjectPtr<UObject> WeakRequester(InRequester);

	auto DispatchLoadedItems = [WeakThis, bTrackRequester, WeakRequester, PickedSoftItems, OnLoaded = MoveTemp(InOnLoaded)]()
	{
		if (WeakThis.IsValid() == false)
		{
			return;
		}

		if (bTrackRequester == true && WeakRequester.IsValid() == false)
		{
			return;
		}

		TArray<UBBMItemDefinition*> LoadedItems;
		LoadedItems.Reserve(PickedSoftItems.Num());
		for (const TSoftObjectPtr<UBBMItemDefinition>& SoftItem : PickedSoftItems)
		{
			if (UBBMItemDefinition* LoadedItem = SoftItem.Get(); IsValid(LoadedItem) == true)
			{
				LoadedItems.Add(LoadedItem);
			}
		}

		if (static_cast<bool>(OnLoaded) == true)
		{
			OnLoaded(MoveTemp(LoadedItems));
		}
	};

	TSharedPtr<FStreamableHandle> LoadHandle;
	if (AssetManager != nullptr && PrimaryIdsToLoad.IsEmpty() == false && FallbackPathsToLoad.IsEmpty() == true)
	{
		const TArray<FName> ItemBundles = { DISAssetBundles::Data, DISAssetBundles::UI, DISAssetBundles::World };
		LoadHandle = AssetManager->LoadPrimaryAssets(PrimaryIdsToLoad, ItemBundles);
	}
	else if (AssetManager != nullptr && (PrimaryIdsToLoad.IsEmpty() == false || FallbackPathsToLoad.IsEmpty() == false))
	{
		TArray<FSoftObjectPath> CombinedPaths;
		CombinedPaths.Reserve(PickedSoftItems.Num());
		for (const TSoftObjectPtr<UBBMItemDefinition>& SoftItem : PickedSoftItems)
		{
			if (SoftItem.IsNull() == false)
			{
				CombinedPaths.AddUnique(SoftItem.ToSoftObjectPath());
			}
		}
		LoadHandle = AssetManager->GetStreamableManager().RequestAsyncLoad(CombinedPaths);
	}

	if (LoadHandle.IsValid() == true && LoadHandle->HasLoadCompleted() == false)
	{
		const bool bBound = LoadHandle->BindCompleteDelegate(FStreamableDelegate::CreateLambda(DispatchLoadedItems));
		if (bBound == true)
		{
			ActiveItemStreamableHandles.Add(LoadHandle);
			return;
		}

		UE_LOG(LogTemp, Warning, TEXT("[UBBMEncounterSubsystem::RequestRandomItemsAsync] Failed to bind LoadHandle complete delegate. Dispatching fallback immediately."));
		DispatchLoadedItems();
		return;
	}

	if (LoadHandle.IsValid() == true)
	{
		ActiveItemStreamableHandles.Add(LoadHandle);
	}

	DispatchLoadedItems();
}

void UBBMEncounterSubsystem::RequestRandomItemAsync(
	UObject* InRequester,
	EBBMItemPoolType InPoolType,
	const FBBMItemPoolOverride& InPoolOverride,
	TFunction<void(UBBMItemDefinition*)> InOnLoaded)
{
	RequestRandomItemsAsync(
		InRequester,
		InPoolType,
		InPoolOverride,
		1,
		true,
		[OnLoaded = MoveTemp(InOnLoaded)](TArray<UBBMItemDefinition*> InLoadedItems)
		{
			if (static_cast<bool>(OnLoaded) == true)
			{
				OnLoaded((InLoadedItems.IsEmpty() == false) ? InLoadedItems[0] : nullptr);
			}
		}
	);
}

void UBBMEncounterSubsystem::RequestRandomItemsAsyncBP(
	UObject* InRequester,
	EBBMItemPoolType InPoolType,
	const FBBMItemPoolOverride& InPoolOverride,
	int32 InCount,
	bool bInAllowDuplicates,
	FBBMOnEncounterItemsLoadedSignature InOnLoaded)
{
	RequestRandomItemsAsync(
		InRequester,
		InPoolType,
		InPoolOverride,
		InCount,
		bInAllowDuplicates,
		[OnLoadedDelegate = MoveTemp(InOnLoaded)](TArray<UBBMItemDefinition*> InLoadedItems)
		{
			OnLoadedDelegate.ExecuteIfBound(InLoadedItems);
		}
	);
}

void UBBMEncounterSubsystem::RequestRandomItemAsyncBP(
	UObject* InRequester,
	EBBMItemPoolType InPoolType,
	const FBBMItemPoolOverride& InPoolOverride,
	FBBMOnEncounterItemLoadedSignature InOnLoaded)
{
	RequestRandomItemAsync(
		InRequester,
		InPoolType,
		InPoolOverride,
		[OnLoadedDelegate = MoveTemp(InOnLoaded)](UBBMItemDefinition* InLoadedItem)
		{
			OnLoadedDelegate.ExecuteIfBound(InLoadedItem);
		}
	);
}

TMap<FGameplayTag, float> UBBMEncounterSubsystem::ResolveEffectiveRarityWeights() const
{
	if (IsValid(CurrentRegionDefinition) == true)
	{
		return CurrentRegionDefinition->GetEffectiveRarityWeights();
	}

	return UBBMRegionDefinition::GetDefaultRarityWeights();
}

TArray<TSoftObjectPtr<UBBMItemDefinition>> UBBMEncounterSubsystem::PickRandomItemsInternal(
	const TArray<TSoftObjectPtr<UBBMItemDefinition>>& InPool,
	const TMap<FGameplayTag, float>& InWeights,
	int32 InCount,
	bool bInAllowDuplicates,
	FRandomStream& InOutStream)
{
	TArray<TSoftObjectPtr<UBBMItemDefinition>> Picked;
	if (InPool.IsEmpty() == true || InCount <= 0)
	{
		return Picked;
	}

	// 루프 진입 전 희귀도 버킷을 1회만 구축해 중복 AssetRegistry 조회와 TMap 재할당을 제거함
	TMap<FGameplayTag, TArray<TSoftObjectPtr<UBBMItemDefinition>>> ItemsByRarity;
	BuildItemsByRarityBuckets(InPool, InWeights, ItemsByRarity);
	if (ItemsByRarity.IsEmpty() == true)
	{
		return Picked;
	}

	Picked.Reserve(InCount);

	for (int32 PickLoop = 0; PickLoop < InCount; ++PickLoop)
	{
		FGameplayTag SelectedRarityTag;
		const TSoftObjectPtr<UBBMItemDefinition> PickedItem = PickOneFromRarityBuckets(ItemsByRarity, InWeights, InOutStream, SelectedRarityTag);
		if (PickedItem.IsNull() == true)
		{
			break;
		}

		Picked.Add(PickedItem);

		if (bInAllowDuplicates == false)
		{
			// 중복 금지 모드: 선택된 아이템을 당첨 버킷에서 제거(동일 소프트 경로 포함) 후 빈 버킷 정리
			TArray<TSoftObjectPtr<UBBMItemDefinition>>* BucketItems = ItemsByRarity.Find(SelectedRarityTag);
			if (BucketItems != nullptr)
			{
				const FSoftObjectPath PickedPath = PickedItem.ToSoftObjectPath();
				BucketItems->RemoveAll([&PickedItem, &PickedPath](const TSoftObjectPtr<UBBMItemDefinition>& SoftPtr)
				{
					return SoftPtr == PickedItem || SoftPtr.ToSoftObjectPath() == PickedPath;
				});

				if (BucketItems->IsEmpty() == true)
				{
					ItemsByRarity.Remove(SelectedRarityTag);
				}
			}

			if (ItemsByRarity.IsEmpty() == true)
			{
				break;
			}
		}
	}

	return Picked;
}

void UBBMEncounterSubsystem::BuildItemsByRarityBuckets(
	const TArray<TSoftObjectPtr<UBBMItemDefinition>>& InPool,
	const TMap<FGameplayTag, float>& InWeights,
	TMap<FGameplayTag, TArray<TSoftObjectPtr<UBBMItemDefinition>>>& OutItemsByRarity)
{
	OutItemsByRarity.Empty();

	IAssetRegistry* CachedAssetRegistry = nullptr;
	for (const TSoftObjectPtr<UBBMItemDefinition>& SoftItem : InPool)
	{
		const FGameplayTag RarityTag = ResolveItemRarityTag(SoftItem, CachedAssetRegistry);
		const float Weight = UBBMRegionDefinition::GetRarityWeight(RarityTag, InWeights);
		if (Weight > 0.0f)
		{
			OutItemsByRarity.FindOrAdd(RarityTag).Add(SoftItem);
		}
	}
}

TSoftObjectPtr<UBBMItemDefinition> UBBMEncounterSubsystem::PickOneFromRarityBuckets(
	const TMap<FGameplayTag, TArray<TSoftObjectPtr<UBBMItemDefinition>>>& InItemsByRarity,
	const TMap<FGameplayTag, float>& InWeights,
	FRandomStream& InOutStream,
	FGameplayTag& OutSelectedRarityTag)
{
	OutSelectedRarityTag = FGameplayTag::EmptyTag;
	if (InItemsByRarity.IsEmpty() == true)
	{
		return TSoftObjectPtr<UBBMItemDefinition>();
	}

	float TotalRarityWeight = 0.0f;
	for (const TPair<FGameplayTag, TArray<TSoftObjectPtr<UBBMItemDefinition>>>& Pair : InItemsByRarity)
	{
		if (Pair.Value.IsEmpty() == false)
		{
			TotalRarityWeight += UBBMRegionDefinition::GetRarityWeight(Pair.Key, InWeights);
		}
	}

	if (TotalRarityWeight <= 0.0f)
	{
		return TSoftObjectPtr<UBBMItemDefinition>();
	}

	// 1단계: 희귀도 룰렛 추첨 (Rarity Roll)
	const float Roll = InOutStream.FRandRange(0.0f, TotalRarityWeight);
	float Accumulated = 0.0f;

	for (const TPair<FGameplayTag, TArray<TSoftObjectPtr<UBBMItemDefinition>>>& Pair : InItemsByRarity)
	{
		if (Pair.Value.IsEmpty() == true)
		{
			continue;
		}

		Accumulated += UBBMRegionDefinition::GetRarityWeight(Pair.Key, InWeights);
		if (Roll <= Accumulated)
		{
			OutSelectedRarityTag = Pair.Key;
			break;
		}
	}

	if (OutSelectedRarityTag.IsValid() == false)
	{
		// 부동소수점 오차 안전 폴백: 첫 번째 비어 있지 않은 유효 희귀도 채택
		for (const TPair<FGameplayTag, TArray<TSoftObjectPtr<UBBMItemDefinition>>>& Pair : InItemsByRarity)
		{
			if (Pair.Value.IsEmpty() == false)
			{
				OutSelectedRarityTag = Pair.Key;
				break;
			}
		}
	}

	// 2단계: 당첨된 희귀도 아이템 목록에서 1/N 균일 무작위 추첨 (Uniform Item Roll)
	const TArray<TSoftObjectPtr<UBBMItemDefinition>>* FoundItems = InItemsByRarity.Find(OutSelectedRarityTag);
	if (FoundItems != nullptr && FoundItems->IsEmpty() == false)
	{
		const int32 RandIdx = InOutStream.RandRange(0, FoundItems->Num() - 1);
		return (*FoundItems)[RandIdx];
	}

	return TSoftObjectPtr<UBBMItemDefinition>();
}

FGameplayTag UBBMEncounterSubsystem::ResolveItemRarityTag(
	const TSoftObjectPtr<UBBMItemDefinition>& InSoftItem,
	IAssetRegistry*& InOutCachedAssetRegistry)
{
	if (InSoftItem.IsNull() == true)
	{
		return FGameplayTag::EmptyTag;
	}

	// 이미 메모리에 존재하는 에셋/인스턴스(예: 테스트 객체)는 로드 없이 직접 참조함
	const UBBMItemDefinition* LoadedItem = InSoftItem.Get();
	if (LoadedItem != nullptr)
	{
		return LoadedItem->RarityTag;
	}

	// 디스크 미로드 에셋은 AssetRegistry의 검색 가능 메타데이터에서 RarityTag를 조회함 (모듈 조회 1회 캐싱)
	if (InOutCachedAssetRegistry == nullptr)
	{
		InOutCachedAssetRegistry = &FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
	}

	const FAssetData AssetData = InOutCachedAssetRegistry->GetAssetByObjectPath(InSoftItem.ToSoftObjectPath());
	if (AssetData.IsValid() == true)
	{
		FString TagExportString;
		if (AssetData.GetTagValue(GET_MEMBER_NAME_CHECKED(UDISItemDefinition, RarityTag), TagExportString) == true)
		{
			FGameplayTag ParsedTag;
			ParsedTag.FromExportString(TagExportString);
			return ParsedTag;
		}
	}

	return FGameplayTag::EmptyTag;
}

FTransform UBBMEncounterSubsystem::ResolveCenterTransformAndMoveCamera(UWorld* InWorld, const UBBMEncounterDefinition* InEncounterDef) const
{
	const ABBMWorldSettings* WorldSettings = ABBMWorldSettings::GetBBMWorldSettings(InWorld);
	if (IsValid(WorldSettings) == false)
	{
		UE_LOG(LogTemp, Warning, TEXT("[UBBMEncounterSubsystem::SetupEncounter] ABBMWorldSettings is not configured on world. Falling back to Identity transform."));
		return FTransform::Identity;
	}

	const FName& SpawnKey = InEncounterDef->GetSpawnSettingKey();
	AActor* CameraActor = WorldSettings->GetMainCameraPoint(SpawnKey);
	AActor* StartPointActor = WorldSettings->GetRoomStartPoint(SpawnKey);

	// Default Pawn(카메라 폰)을 해당 방의 MainCameraPoint로 즉시 이동
	if (IsValid(CameraActor) == true)
	{
		if (APlayerController* PlayerController = UGameplayStatics::GetPlayerController(InWorld, 0); PlayerController != nullptr)
		{
			if (APawn* DefaultPawn = PlayerController->GetPawn(); DefaultPawn != nullptr)
			{
				DefaultPawn->SetActorTransform(
					CameraActor->GetActorTransform(),
					false,
					nullptr,
					ETeleportType::TeleportPhysics
				);
			}
		}
	}

	return (IsValid(StartPointActor) == true) ? StartPointActor->GetActorTransform() : FTransform::Identity;
}

void UBBMEncounterSubsystem::SpawnOrReuseTileMapActor(UWorld* InWorld, const FTransform& InCenterTransform, TSubclassOf<ABBM1DTileMapActor> InTileMapClass)
{
	TSubclassOf<ABBM1DTileMapActor> TargetTileClass = InTileMapClass;
	if (TargetTileClass == nullptr)
	{
		TargetTileClass = ABBM1DTileMapActor::StaticClass();
	}

	// 기존 타일 맵 액터가 유효하고 동일 클래스(또는 기본 클래스 요청)라면 위치/레인/타일 캐시/점등을 일괄 갱신해 재사용함
	if (IsValid(ActiveTileMapActor) == true)
	{
		if (InTileMapClass == nullptr || ActiveTileMapActor->GetClass() == TargetTileClass)
		{
			ActiveTileMapActor->RelocateAndReset(InCenterTransform);
			return;
		}

		ActiveTileMapActor->Destroy();
		ActiveTileMapActor = nullptr;
	}

	FActorSpawnParameters TileSpawnParams;
	TileSpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ActiveTileMapActor = InWorld->SpawnActor<ABBM1DTileMapActor>(TargetTileClass, InCenterTransform, TileSpawnParams);
	if (IsValid(ActiveTileMapActor) == false)
	{
		UE_LOG(LogTemp, Warning, TEXT("[UBBMEncounterSubsystem::SpawnOrReuseTileMapActor] Failed to spawn ABBM1DTileMapActor."));
	}
}

void UBBMEncounterSubsystem::SpawnOrReusePlayerMerchant(UWorld* InWorld, const FTransform& InCenterTransform, const UBBMPlayerCharacterDefinition* InPlayerDef)
{
	const FRotator CenterRotation = InCenterTransform.GetRotation().Rotator();
	const FVector LineForward = InCenterTransform.GetRotation().GetForwardVector();
	const FTransform PlayerTransform = (IsValid(ActiveTileMapActor) == true)
		? ActiveTileMapActor->GetSlotTransform(EBBMCombatLane::AllyLane, 0)
		: FTransform(CenterRotation, InCenterTransform.GetLocation() - (LineForward * FallbackCenterOffsetCm));

	if (IsValid(ActivePlayerMerchant) == true)
	{
		if (IsValid(ActiveTileMapActor) == true)
		{
			ActiveTileMapActor->PlaceActorInLane(EBBMCombatLane::AllyLane, ActivePlayerMerchant, 0);
		}
		else
		{
			ActivePlayerMerchant->SetActorLocationAndRotation(
				PlayerTransform.GetLocation(),
				PlayerTransform.GetRotation().Rotator(),
				false,
				nullptr,
				ETeleportType::TeleportPhysics
			);
		}
		return;
	}

	TSubclassOf<ABBMPlayerMerchantBase> MerchantClass = ABBMPlayerMerchantBase::StaticClass();
	if (InPlayerDef != nullptr)
	{
		if (UClass* LoadedClass = InPlayerDef->GetActorClass().LoadSynchronous(); LoadedClass != nullptr)
		{
			if (LoadedClass->IsChildOf(ABBMPlayerMerchantBase::StaticClass()) == true)
			{
				MerchantClass = LoadedClass;
			}
		}
	}

	ActivePlayerMerchant = InWorld->SpawnActorDeferred<ABBMPlayerMerchantBase>(
		MerchantClass,
		PlayerTransform,
		nullptr,
		nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn
	);

	if (ActivePlayerMerchant == nullptr)
	{
		UE_LOG(LogTemp, Warning, TEXT("[UBBMEncounterSubsystem::SpawnOrReusePlayerMerchant] Failed to spawn ABBMPlayerMerchantBase."));
		return;
	}

	// PostInitializeComponents 및 BeginPlay 실행 전에 정적 정의를 우선 주입해 초기화 무결성을 보장함
	if (InPlayerDef != nullptr)
	{
		IBBMRailActorInterface::Execute_SetRailActorDefinition(ActivePlayerMerchant, InPlayerDef);
	}

	ActivePlayerMerchant->FinishSpawning(PlayerTransform);

	if (IsValid(ActiveTileMapActor) == true)
	{
		ActiveTileMapActor->PlaceActorInLane(EBBMCombatLane::AllyLane, ActivePlayerMerchant, 0);
	}

	// 활성 런 세이브가 존재하면 상인(체력/골드/배낭/장비)에 세이브 데이터 역방향 복원 적용
	if (UGameInstance* GameInstance = InWorld->GetGameInstance(); GameInstance != nullptr)
	{
		if (UBBMGameDataSubsystem* GameData = GameInstance->GetSubsystem<UBBMGameDataSubsystem>(); GameData != nullptr)
		{
			if (GameData->HasActiveRun() == true)
			{
				GameData->ApplyRunDataToMerchant(ActivePlayerMerchant);
			}
		}
	}
}
