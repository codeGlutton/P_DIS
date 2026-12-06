#include "Stage/BBMStageSubsystem.h"
#include "Stage/BBMEncounterSubsystem.h"
#include "Stage/BBMRegionDefinition.h"
#include "Stage/BBMEncounterDefinition.h"
#include "Combat/Pawn/BBMPlayerCharacterDefinition.h"
#include "Save/BBMRunSaveGame.h"
#include "Engine/AssetManager.h"
#include "DISAssetBundles.h"
#include "Kismet/GameplayStatics.h"

void FBBMPendingStageTransition::Reset()
{
	bIsActive = false;
	bHasMainPreloadCompleted = false;
	bHasNextRegionsUIPreloadCompleted = false;
	bHasPreloadCompleted = false;
	bIsPrepared = false;
	bIsRegionChanging = false;
	bHasPendingRngStream = false;
	bHasChainedEncounterPreload = false;
	TargetPlayerDefinition = nullptr;
	TargetRegion = nullptr;
	TargetPlayerId = FPrimaryAssetId();
	TargetRegionId = FPrimaryAssetId();
	TargetEncounterIndex = 0;
	PendingPlannedEncounters.Empty();
	PendingRngStream = FRandomStream();
}

UBBMStageSubsystem::UBBMStageSubsystem() :
	ActivePlayerDefinition(nullptr),
	CurrentRegion(nullptr),
	CurrentEncounterIndex(0),
	TransitionPreparationDelayCount(0)
{
}

void UBBMStageSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	StageRngStream.GenerateNewSeed();
}

void UBBMStageSubsystem::Deinitialize()
{
	CancelPendingTransition();
	CancelCurrentTransition();
	TransitionPreparationDelayCount = 0;

	Super::Deinitialize();
}

bool UBBMStageSubsystem::StartNewRun(const UBBMPlayerCharacterDefinition* PlayerDef)
{
	if (HasPendingTransition() == true)
	{
		UE_LOG(LogTemp, Warning, TEXT("[UBBMStageSubsystem::StartNewRun] Transition is already pending."));
		return false;
	}

	if (PlayerDef == nullptr)
	{
		UE_LOG(LogTemp, Warning, TEXT("[UBBMStageSubsystem::StartNewRun] PlayerDef is nullptr."));
		return false;
	}

	const TSoftObjectPtr<UBBMRegionDefinition>& StartRegionRef = PlayerDef->GetStartRegionDefinition();
	if (StartRegionRef.IsNull() == true)
	{
		UE_LOG(LogTemp, Warning, TEXT("[UBBMStageSubsystem::StartNewRun] PlayerDef->StartRegionDefinition is null."));
		return false;
	}

	const UBBMRegionDefinition* LoadedStartRegion = StartRegionRef.Get();
	FPrimaryAssetId StartRegionId;
	if (LoadedStartRegion != nullptr)
	{
		StartRegionId = LoadedStartRegion->GetPrimaryAssetId();
	}
	else if (UAssetManager* AssetManager = UAssetManager::GetIfInitialized(); AssetManager != nullptr)
	{
		StartRegionId = AssetManager->GetPrimaryAssetIdForPath(StartRegionRef.ToSoftObjectPath());
	}

	if (LoadedStartRegion == nullptr && StartRegionId.IsValid() == false)
	{
		UE_LOG(LogTemp, Warning, TEXT("[UBBMStageSubsystem::StartNewRun] Failed to resolve StartRegionId for '%s'."),
			*StartRegionRef.ToSoftObjectPath().ToString());
		return false;
	}

	// 외부(호출부)에서 UBBMGameDataSubsystem::ResetAndInitializeNewRun을 이미 수행했다는 전제로 Pending 전환을 구성함
	PendingTransition.Reset();
	PendingTransition.bIsActive = true;
	PendingTransition.bIsRegionChanging = true;
	PendingTransition.bHasPendingRngStream = true;
	PendingTransition.PendingRngStream.GenerateNewSeed();
	PendingTransition.TargetPlayerDefinition = PlayerDef;
	PendingTransition.TargetPlayerId = PlayerDef->GetPrimaryAssetId();
	PendingTransition.TargetRegion = LoadedStartRegion;
	PendingTransition.TargetRegionId = StartRegionId;
	PendingTransition.TargetEncounterIndex = 1;

	// 시작 지역이 미로드 상태면 RequestPendingTransitionPreload() 비동기 로드 후 HandleTransitionPreloadCompleted()에서 만남 생성·프리로드를 체이닝함
	if (LoadedStartRegion != nullptr)
	{
		GeneratePlannedEncountersInto(
			LoadedStartRegion,
			PendingTransition.PendingRngStream,
			PendingTransition.PendingPlannedEncounters
		);
	}

	return BeginPendingTransitionPrepare();
}

bool UBBMStageSubsystem::ContinueSavedRun(const UBBMRunSaveGame* InRunSaveData)
{
	if (HasPendingTransition() == true)
	{
		UE_LOG(LogTemp, Warning, TEXT("[UBBMStageSubsystem::ContinueSavedRun] Transition is already pending."));
		return false;
	}

	if (InRunSaveData == nullptr || InRunSaveData->bHasActiveRun == false)
	{
		UE_LOG(LogTemp, Warning, TEXT("[UBBMStageSubsystem::ContinueSavedRun] RunSaveData is invalid or has no active run."));
		return false;
	}

	if (InRunSaveData->CurrentRegionId.IsValid() == false)
	{
		UE_LOG(LogTemp, Warning, TEXT("[UBBMStageSubsystem::ContinueSavedRun] Saved CurrentRegionId is invalid."));
		return false;
	}

	if (InRunSaveData->CurrentEncounterIndex < 1 || InRunSaveData->CurrentEncounterIndex > 5)
	{
		UE_LOG(LogTemp, Warning, TEXT("[UBBMStageSubsystem::ContinueSavedRun] Saved CurrentEncounterIndex (%d) is out of range [1..5]."), InRunSaveData->CurrentEncounterIndex);
		return false;
	}

	PendingTransition.Reset();
	PendingTransition.bIsActive = true;
	PendingTransition.bIsRegionChanging = true;
	PendingTransition.bHasPendingRngStream = true;
	PendingTransition.PendingRngStream.Initialize(InRunSaveData->RngSeed);
	PendingTransition.TargetPlayerId = InRunSaveData->PlayerCharacterId;
	PendingTransition.TargetRegionId = InRunSaveData->CurrentRegionId;
	PendingTransition.TargetEncounterIndex = InRunSaveData->CurrentEncounterIndex;
	PendingTransition.PendingPlannedEncounters = InRunSaveData->SavedPlannedEncounters;

	// 이미 메모리에 로드된 에셋은 선점 참조해 프리로드 직후 역참조 안전성을 확보함
	if (UAssetManager* AssetManager = UAssetManager::GetIfInitialized(); AssetManager != nullptr)
	{
		if (PendingTransition.TargetPlayerId.IsValid() == true)
		{
			PendingTransition.TargetPlayerDefinition = Cast<UBBMPlayerCharacterDefinition>(
				AssetManager->GetPrimaryAssetObject(PendingTransition.TargetPlayerId)
			);
		}
		PendingTransition.TargetRegion = Cast<UBBMRegionDefinition>(
			AssetManager->GetPrimaryAssetObject(PendingTransition.TargetRegionId)
		);
	}

	return BeginPendingTransitionPrepare();
}


bool UBBMStageSubsystem::AdvanceToNextEncounter()
{
	if (HasPendingTransition() == true)
	{
		UE_LOG(LogTemp, Warning, TEXT("[UBBMStageSubsystem::AdvanceToNextEncounter] Transition is already pending."));
		return false;
	}

	if (CurrentRegion == nullptr)
	{
		UE_LOG(LogTemp, Warning, TEXT("[UBBMStageSubsystem::AdvanceToNextEncounter] CurrentRegion is nullptr."));
		return false;
	}

	if (CurrentEncounterIndex < 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("[UBBMStageSubsystem::AdvanceToNextEncounter] Invalid CurrentEncounterIndex (%d)."), CurrentEncounterIndex);
		return false;
	}

	// 5회차 만남 완료 시: 불필요한 방 이동 트랜지션 없이 다음 지역 분기 선택 UI를 오픈하고 유저 입력 대기
	if (CurrentEncounterIndex >= 5)
	{
		CurrentEncounterIndex = 6;
		OnRegionCompleted.Broadcast(CurrentRegion.Get());
		return false;
	}

	PendingTransition.Reset();
	PendingTransition.bIsActive = true;
	PendingTransition.bIsRegionChanging = false;
	PendingTransition.TargetPlayerDefinition = ActivePlayerDefinition;
	PendingTransition.TargetRegion = CurrentRegion;
	PendingTransition.TargetRegionId = CurrentRegion->GetPrimaryAssetId();
	PendingTransition.TargetEncounterIndex = CurrentEncounterIndex + 1;
	PendingTransition.PendingPlannedEncounters = PlannedEncounters;

	return BeginPendingTransitionPrepare();
}


bool UBBMStageSubsystem::SelectNextRegion(const UBBMRegionDefinition* InChosenRegion)
{
	if (HasPendingTransition() == true)
	{
		UE_LOG(LogTemp, Warning, TEXT("[UBBMStageSubsystem::SelectNextRegion] Transition is already pending."));
		return false;
	}

	if (InChosenRegion == nullptr)
	{
		UE_LOG(LogTemp, Warning, TEXT("[UBBMStageSubsystem::SelectNextRegion] InChosenRegion is nullptr."));
		return false;
	}

	PendingTransition.Reset();
	PendingTransition.bIsActive = true;
	PendingTransition.bIsRegionChanging = CurrentRegion.Get() != InChosenRegion;
	PendingTransition.bHasPendingRngStream = true;
	PendingTransition.PendingRngStream = StageRngStream;
	PendingTransition.TargetPlayerDefinition = ActivePlayerDefinition;
	PendingTransition.TargetRegion = InChosenRegion;
	PendingTransition.TargetRegionId = InChosenRegion->GetPrimaryAssetId();
	PendingTransition.TargetEncounterIndex = 1;

	GeneratePlannedEncountersInto(
		InChosenRegion,
		PendingTransition.PendingRngStream,
		PendingTransition.PendingPlannedEncounters
	);

	return BeginPendingTransitionPrepare();
}

bool UBBMStageSubsystem::CommitTransition()
{
	if (HasPendingTransition() == false)
	{
		UE_LOG(LogTemp, Warning, TEXT("[UBBMStageSubsystem::CommitTransition] No pending transition exists."));
		return false;
	}

	if (IsTransitionPrepared() == false)
	{
		UE_LOG(LogTemp, Warning, TEXT("[UBBMStageSubsystem::CommitTransition] Pending transition is not prepared yet."));
		return false;
	}

	const UBBMRegionDefinition* NextRegion = PendingTransition.TargetRegion;
	if (NextRegion == nullptr)
	{
		UE_LOG(LogTemp, Error, TEXT("[UBBMStageSubsystem::CommitTransition] TargetRegion is null after preparation."));
		CancelPendingTransition();
		return false;
	}

	const UBBMPlayerCharacterDefinition* NextPlayerDef = PendingTransition.TargetPlayerDefinition;
	const int32 NextEncounterIndex = PendingTransition.TargetEncounterIndex;
	TArray<FBBMPlannedEncounter> NextPlannedEncounters = MoveTemp(PendingTransition.PendingPlannedEncounters);
	const bool bApplyRngStream = PendingTransition.bHasPendingRngStream;
	const FRandomStream NextRngStream = PendingTransition.PendingRngStream;

	const bool bRegionChanged = (CurrentRegion.Get() != NextRegion);

	// 확정 시점에만 활성 런 상태와 프리로드 핸들을 커밋하고 Pending 상태를 비움
	if (NextPlayerDef != nullptr)
	{
		ActivePlayerDefinition = NextPlayerDef;
	}
	CurrentRegion = NextRegion;
	CurrentEncounterIndex = NextEncounterIndex;
	PlannedEncounters = MoveTemp(NextPlannedEncounters);
	if (bApplyRngStream == true)
	{
		StageRngStream = NextRngStream;
	}

	CurrentEncounterStreamableHandle = PendingTransitionStreamableHandle;
	PendingTransitionStreamableHandle.Reset();

	if (PendingNextRegionsUIStreamableHandle.IsValid() == true)
	{
		if (NextRegionsUIStreamableHandle.IsValid() == true)
		{
			NextRegionsUIStreamableHandle->CancelHandle();
		}
		NextRegionsUIStreamableHandle = PendingNextRegionsUIStreamableHandle;
		PendingNextRegionsUIStreamableHandle.Reset();
	}
	else if (bRegionChanged == true && NextRegionsUIStreamableHandle.IsValid() == true)
	{
		NextRegionsUIStreamableHandle->CancelHandle();
		NextRegionsUIStreamableHandle.Reset();
	}

	PendingTransition.Reset();

	// 대상 레벨이 유효하고 현재 월드와 다른 맵인 경우 OpenLevel 실행 (새 레벨 BeginPlay에서 ApplyCurrentEncounterToLevel 및 저장 수행)
	UWorld* World = GetWorld();
	const TSoftObjectPtr<UWorld>& TargetLevelRef = NextRegion->GetLevelReference();
	if (World != nullptr && World->IsGameWorld() == true && TargetLevelRef.IsNull() == false)
	{
		const FString CurrentMapName = UGameplayStatics::GetCurrentLevelName(World, true);
		const FString TargetMapName = TargetLevelRef.GetAssetName();
		if (TargetMapName.IsEmpty() == false && CurrentMapName != TargetMapName)
		{
			UGameplayStatics::OpenLevelBySoftObjectPtr(World, TargetLevelRef);
			return true;
		}
	}

	// 동일 레벨 진행 또는 비게임 테스트 월드: 인카운터 레벨 배치 시도 (상태 커밋 자체는 완료되었으므로 true 반환)
	ApplyCurrentEncounterToLevel();
	return true;
}

void UBBMStageSubsystem::CancelPendingTransition()
{
	if (PendingTransitionStreamableHandle.IsValid() == true)
	{
		PendingTransitionStreamableHandle->CancelHandle();
		PendingTransitionStreamableHandle.Reset();
	}
	if (PendingNextRegionsUIStreamableHandle.IsValid() == true)
	{
		PendingNextRegionsUIStreamableHandle->CancelHandle();
		PendingNextRegionsUIStreamableHandle.Reset();
	}
	PendingTransition.Reset();
}

int32 UBBMStageSubsystem::IncrementTransitionPreparationDelay()
{
	++TransitionPreparationDelayCount;
	return TransitionPreparationDelayCount;
}

int32 UBBMStageSubsystem::DecrementTransitionPreparationDelay()
{
	if (TransitionPreparationDelayCount <= 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("[UBBMStageSubsystem::DecrementTransitionPreparationDelay] Delay count is already 0."));
		TransitionPreparationDelayCount = 0;
		return 0;
	}

	--TransitionPreparationDelayCount;
	if (TransitionPreparationDelayCount == 0)
	{
		TryEvaluateTransitionPrepared();
	}
	return TransitionPreparationDelayCount;
}

void UBBMStageSubsystem::ApplyCurrentEncounterToLevel()
{
	const int32 ArrayIdx = CurrentEncounterIndex - 1;
	if (PlannedEncounters.IsValidIndex(ArrayIdx) == false)
	{
		return;
	}

	const FBBMPlannedEncounter& PlannedEncounter = PlannedEncounters[ArrayIdx];
	const UBBMEncounterDefinition* Encounter = PlannedEncounter.EncounterDefinition.LoadSynchronous();
	if (Encounter == nullptr)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (IsValid(World) == false)
	{
		return;
	}

	// 1. WorldSubsystem(UBBMEncounterSubsystem)에 지역·계획 만남(정의+보상 시드)·플레이어 정의를 전달해 스폰·배치 위임
	if (UBBMEncounterSubsystem* EncounterSubsystem = World->GetSubsystem<UBBMEncounterSubsystem>(); EncounterSubsystem != nullptr)
	{
		EncounterSubsystem->SetupEncounter(
			CurrentRegion.Get(),
			PlannedEncounter,
			ActivePlayerDefinition.Get()
		);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[UBBMStageSubsystem::ApplyCurrentEncounterToLevel] UBBMEncounterSubsystem is null."));
	}

	// 2. 레벨 배치 완료 및 전환 종료 브로드캐스트 (런 저장은 OnTransitionFinishedNative 외부 구독자가 처리함)
	OnEncounterChanged.Broadcast(Encounter);
	OnTransitionFinishedNative.Broadcast();
	OnTransitionFinished.Broadcast();
}

const UBBMRegionDefinition* UBBMStageSubsystem::GetCurrentRegion() const
{
	return CurrentRegion.Get();
}

int32 UBBMStageSubsystem::GetCurrentEncounterIndex() const
{
	return CurrentEncounterIndex;
}

const UBBMEncounterDefinition* UBBMStageSubsystem::GetCurrentEncounter() const
{
	const int32 ArrayIdx = CurrentEncounterIndex - 1;
	if (PlannedEncounters.IsValidIndex(ArrayIdx) == true && PlannedEncounters[ArrayIdx].IsValid() == true)
	{
		return PlannedEncounters[ArrayIdx].EncounterDefinition.Get();
	}
	return nullptr;
}

const TArray<FBBMPlannedEncounter>& UBBMStageSubsystem::GetPlannedEncounters() const
{
	return PlannedEncounters;
}

TArray<TSoftObjectPtr<UBBMRegionDefinition>> UBBMStageSubsystem::GetNextRegionOptions() const
{
	if (CurrentRegion != nullptr)
	{
		return CurrentRegion->GetNextRegionOptions();
	}
	return TArray<TSoftObjectPtr<UBBMRegionDefinition>>();
}

bool UBBMStageSubsystem::BeginPendingTransitionPrepare()
{
	if (PendingTransition.bIsActive == false)
	{
		return false;
	}

	// 1. 전환 시작 알림 발송 (Loading UI 오픈 및 외부 준비 지연 카운트 등록 기회 제공)
	OnTransitionStartedNative.Broadcast();
	OnTransitionStarted.Broadcast();

	// 리스너 내부에서 CancelPendingTransition을 호출한 경우 프리로드를 진행하지 않음
	if (PendingTransition.bIsActive == false)
	{
		return false;
	}

	// 2. 다음 지역/캐릭터/인카운터 에셋 비동기 프리로드 시작
	RequestPendingTransitionPreload();
	return true;
}

void UBBMStageSubsystem::RequestPendingTransitionPreload()
{
	if (PendingTransition.bIsActive == false)
	{
		return;
	}

	PendingTransition.bHasMainPreloadCompleted = false;
	PendingTransition.bHasPreloadCompleted = false;

	// 목표 지역이 이미 확정된 경우 다음 분기 지역들의 UI 번들 프리로드를 병행 시작함 (체인 재진입 시 중복 재시작 생략)
	if (PendingTransition.bHasChainedEncounterPreload == false && PendingTransition.TargetRegion != nullptr)
	{
		if (PendingTransition.bIsRegionChanging == true || NextRegionsUIStreamableHandle.IsValid() == false)
		{
			RequestPendingNextRegionsUIPreload();
		}
		else
		{
			PendingTransition.bHasNextRegionsUIPreloadCompleted = true;
		}
	}

	UAssetManager* AssetManager = UAssetManager::GetIfInitialized();
	TArray<FPrimaryAssetId> AssetIdsToLoad;

	if (PendingTransition.TargetPlayerDefinition == nullptr && PendingTransition.TargetPlayerId.IsValid() == true)
	{
		AssetIdsToLoad.AddUnique(PendingTransition.TargetPlayerId);
	}

	if (PendingTransition.bIsRegionChanging == true || PendingTransition.TargetRegion == nullptr)
	{
		const FPrimaryAssetId RegionAssetId = (PendingTransition.TargetRegion != nullptr)
			? PendingTransition.TargetRegion->GetPrimaryAssetId()
			: PendingTransition.TargetRegionId;
		if (RegionAssetId.IsValid() == true)
		{
			AssetIdsToLoad.AddUnique(RegionAssetId);
		}
	}

	const int32 TargetArrayIdx = PendingTransition.TargetEncounterIndex - 1;
	if (AssetManager != nullptr
		&& PendingTransition.PendingPlannedEncounters.IsValidIndex(TargetArrayIdx) == true
		&& PendingTransition.PendingPlannedEncounters[TargetArrayIdx].IsValid() == true)
	{
		const FPrimaryAssetId EncounterAssetId = AssetManager->GetPrimaryAssetIdForPath(
			PendingTransition.PendingPlannedEncounters[TargetArrayIdx].EncounterDefinition.ToSoftObjectPath()
		);
		if (EncounterAssetId.IsValid() == true)
		{
			AssetIdsToLoad.AddUnique(EncounterAssetId);
		}
	}

	if (AssetIdsToLoad.IsEmpty() == true || AssetManager == nullptr)
	{
		HandleTransitionPreloadCompleted();
		return;
	}

	// Optional 번들을 제외한 필수 번들(Data, World, UI)만 비동기 프리로드함
	const TArray<FName> BundlesToLoad = { DISAssetBundles::Data, DISAssetBundles::World, DISAssetBundles::UI };
	if (PendingTransitionStreamableHandle.IsValid() == true)
	{
		PendingTransitionStreamableHandle->CancelHandle();
		PendingTransitionStreamableHandle.Reset();
	}

	PendingTransitionStreamableHandle = AssetManager->LoadPrimaryAssets(AssetIdsToLoad, BundlesToLoad);
	if (PendingTransitionStreamableHandle.IsValid() == true && PendingTransitionStreamableHandle->HasLoadCompleted() == false)
	{
		const bool bBound = PendingTransitionStreamableHandle->BindCompleteDelegate(FStreamableDelegate::CreateWeakLambda(this, [this]()
		{
			HandleTransitionPreloadCompleted();
		}));

		if (bBound == false)
		{
			HandleTransitionPreloadCompleted();
		}
	}
	else
	{
		HandleTransitionPreloadCompleted();
	}
}

void UBBMStageSubsystem::RequestPendingNextRegionsUIPreload()
{
	if (PendingTransition.bIsActive == false || PendingTransition.TargetRegion == nullptr)
	{
		HandleNextRegionsUIPreloadCompleted();
		return;
	}

	PendingTransition.bHasNextRegionsUIPreloadCompleted = false;

	UAssetManager* AssetManager = UAssetManager::GetIfInitialized();
	if (AssetManager == nullptr)
	{
		HandleNextRegionsUIPreloadCompleted();
		return;
	}

	TArray<FPrimaryAssetId> NextRegionIds;
	const TArray<TSoftObjectPtr<UBBMRegionDefinition>>& CandidateRegions = PendingTransition.TargetRegion->GetNextPossibleRegions();
	NextRegionIds.Reserve(CandidateRegions.Num());

	for (const TSoftObjectPtr<UBBMRegionDefinition>& SoftRegion : CandidateRegions)
	{
		if (SoftRegion.IsNull() == true)
		{
			continue;
		}

		const FPrimaryAssetId RegionAssetId = AssetManager->GetPrimaryAssetIdForPath(SoftRegion.ToSoftObjectPath());
		if (RegionAssetId.IsValid() == true)
		{
			NextRegionIds.AddUnique(RegionAssetId);
		}
	}

	if (NextRegionIds.IsEmpty() == true)
	{
		HandleNextRegionsUIPreloadCompleted();
		return;
	}

	if (PendingNextRegionsUIStreamableHandle.IsValid() == true)
	{
		PendingNextRegionsUIStreamableHandle->CancelHandle();
		PendingNextRegionsUIStreamableHandle.Reset();
	}

	// GetNextRegionOptions UI 미리보기용으로 다음 지역 DA를 UI 번들로만 제한해 프리로드함
	const TArray<FName> UiOnlyBundles = { DISAssetBundles::UI };
	PendingNextRegionsUIStreamableHandle = AssetManager->LoadPrimaryAssets(NextRegionIds, UiOnlyBundles);
	if (PendingNextRegionsUIStreamableHandle.IsValid() == true
		&& PendingNextRegionsUIStreamableHandle->HasLoadCompleted() == false)
	{
		const bool bBound = PendingNextRegionsUIStreamableHandle->BindCompleteDelegate(FStreamableDelegate::CreateWeakLambda(this, [this]()
		{
			HandleNextRegionsUIPreloadCompleted();
		}));

		if (bBound == false)
		{
			HandleNextRegionsUIPreloadCompleted();
		}
	}
	else
	{
		HandleNextRegionsUIPreloadCompleted();
	}
}

void UBBMStageSubsystem::HandleTransitionPreloadCompleted()
{
	if (PendingTransition.bIsActive == false || PendingTransition.bHasMainPreloadCompleted == true)
	{
		return;
	}

	const bool bTargetRegionWasNull = (PendingTransition.TargetRegion == nullptr);

	// 저장 복원 등으로 ID만 전달된 플레이어/지역 정의가 프리로드 완료 후 실제 메모리에 로드되어 있는지 검증함 (미로드 시 에러 판정)
	UAssetManager* AssetManager = UAssetManager::GetIfInitialized();
	if (PendingTransition.TargetPlayerDefinition == nullptr && PendingTransition.TargetPlayerId.IsValid() == true)
	{
		if (AssetManager != nullptr)
		{
			PendingTransition.TargetPlayerDefinition = AssetManager->GetPrimaryAssetObject<UBBMPlayerCharacterDefinition>(
				PendingTransition.TargetPlayerId
			);
		}

		if (PendingTransition.TargetPlayerDefinition == nullptr)
		{
			UE_LOG(LogTemp, Error, TEXT("[UBBMStageSubsystem::HandleTransitionPreloadCompleted] TargetPlayerDefinition (%s) is not loaded after preload."),
				*PendingTransition.TargetPlayerId.ToString());
			CancelPendingTransition();
			return;
		}
	}

	if (PendingTransition.TargetRegion == nullptr)
	{
		if (AssetManager != nullptr && PendingTransition.TargetRegionId.IsValid() == true)
		{
			PendingTransition.TargetRegion = AssetManager->GetPrimaryAssetObject<UBBMRegionDefinition>(
				PendingTransition.TargetRegionId
			);
		}

		if (PendingTransition.TargetRegion == nullptr)
		{
			UE_LOG(LogTemp, Error, TEXT("[UBBMStageSubsystem::HandleTransitionPreloadCompleted] TargetRegion (%s) is not loaded after preload."),
				*PendingTransition.TargetRegionId.ToString());
			CancelPendingTransition();
			return;
		}
	}

	// ContinueSavedRun 등에서 지역 정의가 방금 로드된 경우 다음 분기 지역 UI 번들 프리로드를 개시함
	if (bTargetRegionWasNull == true)
	{
		RequestPendingNextRegionsUIPreload();
	}

	// 저장 데이터에 계획된 인카운터 목록이 비어 있었던 예외 케이스는 지역 로드 직후 생성·프리로드를 1회 체이닝함
	const int32 TargetArrayIdx = PendingTransition.TargetEncounterIndex - 1;
	if (PendingTransition.PendingPlannedEncounters.IsValidIndex(TargetArrayIdx) == false)
	{
		GeneratePlannedEncountersInto(
			PendingTransition.TargetRegion,
			PendingTransition.PendingRngStream,
			PendingTransition.PendingPlannedEncounters
		);

		if (PendingTransition.bHasChainedEncounterPreload == false
			&& PendingTransition.PendingPlannedEncounters.IsValidIndex(TargetArrayIdx) == true)
		{
			PendingTransition.bHasChainedEncounterPreload = true;
			RequestPendingTransitionPreload();
			return;
		}
	}

	PendingTransition.bHasMainPreloadCompleted = true;
	PendingTransition.bHasPreloadCompleted =
		(PendingTransition.bHasMainPreloadCompleted == true && PendingTransition.bHasNextRegionsUIPreloadCompleted == true);
	TryEvaluateTransitionPrepared();
}

void UBBMStageSubsystem::HandleNextRegionsUIPreloadCompleted()
{
	if (PendingTransition.bIsActive == false || PendingTransition.bHasNextRegionsUIPreloadCompleted == true)
	{
		return;
	}

	PendingTransition.bHasNextRegionsUIPreloadCompleted = true;
	PendingTransition.bHasPreloadCompleted =
		(PendingTransition.bHasMainPreloadCompleted == true && PendingTransition.bHasNextRegionsUIPreloadCompleted == true);
	TryEvaluateTransitionPrepared();
}

void UBBMStageSubsystem::TryEvaluateTransitionPrepared()
{
	if (PendingTransition.bIsActive == false
		|| PendingTransition.bIsPrepared == true
		|| PendingTransition.bHasPreloadCompleted == false
		|| TransitionPreparationDelayCount > 0)
	{
		return;
	}

	PendingTransition.bIsPrepared = true;
	OnTransitionPreparedNative.Broadcast();
	OnTransitionPrepared.Broadcast();
}

void UBBMStageSubsystem::CancelCurrentTransition()
{
	if (CurrentEncounterStreamableHandle.IsValid() == true)
	{
		CurrentEncounterStreamableHandle->CancelHandle();
		CurrentEncounterStreamableHandle.Reset();
	}

	if (NextRegionsUIStreamableHandle.IsValid() == true)
	{
		NextRegionsUIStreamableHandle->CancelHandle();
		NextRegionsUIStreamableHandle.Reset();
	}
}

void UBBMStageSubsystem::GeneratePlannedEncountersInto(
	const UBBMRegionDefinition* InRegion,
	FRandomStream& InOutRngStream,
	TArray<FBBMPlannedEncounter>& OutPlannedEncounters) const
{
	OutPlannedEncounters.Empty();
	if (InRegion == nullptr)
	{
		return;
	}

	OutPlannedEncounters.Reserve(5);

	// 1. 지역 풀에서 5회 만남 소프트 레퍼런스 선정 (에셋 동기 로드 및 다형성 인스턴스 할당 없음)
	const TArray<FBBMEncounterPoolConfig>& EncounterPools = InRegion->GetEncounterPools();
	const TArray<TSoftObjectPtr<UBBMCombatEncounterDefinition>>& BossPool = InRegion->GetBossEncountersPool();

	struct FEncounterTypeCandidate
	{
		EBBMEncounterType Type;
		float Weight;
		const TArray<TSoftObjectPtr<UBBMEncounterDefinition>>* PoolPtr;
	};

	// 1~4회차 공통 후보군을 루프 밖에서 1회만 구축함
	TArray<FEncounterTypeCandidate> ValidTypeCandidates;
	ValidTypeCandidates.Reserve(EncounterPools.Num());
	float TotalTypeWeight = 0.0f;

	for (const FBBMEncounterPoolConfig& PoolConfig : EncounterPools)
	{
		if (PoolConfig.EncounterType == EBBMEncounterType::BossCombat || PoolConfig.EncountersPool.IsEmpty() == true)
		{
			continue;
		}

		const float Weight = FMath::Max(0.0f, PoolConfig.TypeWeight);
		if (Weight > 0.0f)
		{
			ValidTypeCandidates.Add({ PoolConfig.EncounterType, Weight, &PoolConfig.EncountersPool });
			TotalTypeWeight += Weight;
		}
	}

	// 1~4회차: 1단계 인카운터 타입 가중치 룰렛 -> 2단계 해당 타입 풀에서 1/N 소프트 레퍼런스 및 보상 시드 배정
	for (int32 Index = 0; Index < 4; ++Index)
	{
		TSoftObjectPtr<UBBMEncounterDefinition> SoftEncounter;

		if (ValidTypeCandidates.IsEmpty() == false && TotalTypeWeight > 0.0f)
		{
			const float Roll = InOutRngStream.FRandRange(0.0f, TotalTypeWeight);
			float Accumulated = 0.0f;
			const FEncounterTypeCandidate* SelectedCand = &ValidTypeCandidates.Last();

			for (const FEncounterTypeCandidate& Cand : ValidTypeCandidates)
			{
				Accumulated += Cand.Weight;
				if (Roll <= Accumulated)
				{
					SelectedCand = &Cand;
					break;
				}
			}

			if (SelectedCand->PoolPtr != nullptr)
			{
				SoftEncounter = PickRandomSoftEncounterFromPool(*SelectedCand->PoolPtr, InOutRngStream);
			}
		}

		if (SoftEncounter.IsNull() == false)
		{
			OutPlannedEncounters.Emplace(SoftEncounter, InOutRngStream.RandRange(1, MAX_int32));
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("[UBBMStageSubsystem::GeneratePlannedEncountersInto] Failed to pick encounter for index %d."), Index);
		}
	}

	// 5회차: 보스 만남 풀이 존재하면 1/N 무작위 선정 및 보상 시드 배정
	TSoftObjectPtr<UBBMEncounterDefinition> BossSoftEncounter;
	if (BossPool.IsEmpty() == false)
	{
		BossSoftEncounter = PickRandomSoftEncounterFromPool(BossPool, InOutRngStream);
	}

	if (BossSoftEncounter.IsNull() == false)
	{
		OutPlannedEncounters.Emplace(BossSoftEncounter, InOutRngStream.RandRange(1, MAX_int32));
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[UBBMStageSubsystem::GeneratePlannedEncountersInto] No boss encounter selected for 5th encounter."));
	}
}

