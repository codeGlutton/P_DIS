#include "Level/BBMStageGameMode.h"
#include "Level/BBMPlayerController.h"
#include "Level/BBMCameraActorBase.h"
#include "Stage/BBMStageSubsystem.h"
#include "Stage/BBMEncounterSubsystem.h"
#include "Stage/BBMRegionDefinition.h"
#include "Save/BBMGameDataSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

ABBMStageGameMode::ABBMStageGameMode()
{
	PlayerControllerClass = ABBMPlayerController::StaticClass();
	DefaultPawnClass = ABBMCameraActorBase::StaticClass();
}

void ABBMStageGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnbindStageSaveDelegate();

	Super::EndPlay(EndPlayReason);
}

void ABBMStageGameMode::InitializeLevelSpecificGameMode()
{
	Super::InitializeLevelSpecificGameMode();

	// 초기 인카운터 적용 및 후속 방 전환 완료 시 런 저장이 동작하도록 대리자를 선바인딩함
	BindStageSaveDelegate();

	// 활성화된 런 상태가 존재하는 경우 인카운터 및 1D 배틀 진형을 레벨에 적용
	ApplyInitialEncounterIfActive();
}

UBBMStageSubsystem* ABBMStageGameMode::GetStageSubsystem() const
{
	UGameInstance* GameInstance = GetGameInstance();
	if (GameInstance == nullptr)
	{
		return nullptr;
	}

	return GameInstance->GetSubsystem<UBBMStageSubsystem>();
}

void ABBMStageGameMode::ApplyInitialEncounterIfActive()
{
	UBBMStageSubsystem* StageSubsystem = GetStageSubsystem();
	if (StageSubsystem != nullptr && StageSubsystem->GetCurrentRegion() != nullptr)
	{
		StageSubsystem->ApplyCurrentEncounterToLevel();
	}
}

void ABBMStageGameMode::BindStageSaveDelegate()
{
	UnbindStageSaveDelegate();

	UBBMStageSubsystem* StageSubsystem = GetStageSubsystem();
	if (StageSubsystem == nullptr)
	{
		return;
	}

	TransitionFinishedHandle = StageSubsystem->OnTransitionFinishedNative.AddUObject(
		this,
		&ABBMStageGameMode::HandleStageTransitionFinished
	);
}

void ABBMStageGameMode::UnbindStageSaveDelegate()
{
	UBBMStageSubsystem* StageSubsystem = GetStageSubsystem();
	if (StageSubsystem != nullptr && TransitionFinishedHandle.IsValid() == true)
	{
		StageSubsystem->OnTransitionFinishedNative.Remove(TransitionFinishedHandle);
	}

	TransitionFinishedHandle.Reset();
}

void ABBMStageGameMode::HandleStageTransitionFinished()
{
	UGameInstance* GameInstance = GetGameInstance();
	UBBMStageSubsystem* StageSubsystem = GetStageSubsystem();
	if (GameInstance == nullptr || StageSubsystem == nullptr)
	{
		return;
	}

	UBBMGameDataSubsystem* GameData = GameInstance->GetSubsystem<UBBMGameDataSubsystem>();
	if (GameData == nullptr)
	{
		return;
	}

	ABBMPlayerMerchantBase* TargetMerchant = nullptr;
	UWorld* World = GetWorld();
	if (World != nullptr)
	{
		UBBMEncounterSubsystem* EncounterSubsystem = World->GetSubsystem<UBBMEncounterSubsystem>();
		if (EncounterSubsystem != nullptr)
		{
			TargetMerchant = EncounterSubsystem->GetActivePlayerMerchant();
		}
	}

	const UBBMRegionDefinition* CurrentRegion = StageSubsystem->GetCurrentRegion();
	const FPrimaryAssetId RegionId = (CurrentRegion != nullptr) ? CurrentRegion->GetPrimaryAssetId() : FPrimaryAssetId();

	GameData->ExtractLevelData(
		TargetMerchant,
		RegionId,
		StageSubsystem->GetCurrentEncounterIndex(),
		StageSubsystem->GetPlannedEncounters(),
		StageSubsystem->GetStageRngSeed()
	);
	GameData->SaveCurrentRunAsync();
}

