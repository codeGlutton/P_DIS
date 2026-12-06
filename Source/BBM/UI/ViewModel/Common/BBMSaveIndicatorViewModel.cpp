#include "UI/ViewModel/Common/BBMSaveIndicatorViewModel.h"
#include "Stage/BBMStageSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

UBBMSaveIndicatorViewModel::UBBMSaveIndicatorViewModel() :
	bHasIncrementedTransitionDelay(false)
{
	MinHoldDuration = 1.0f; // 최소 유지 시간 설정 (예: 0.5초)
	bApplyWorldPauseAndTimeDilation = false; // 월드 일시정지 및 시간 지연 적용 여부 설정
}

void UBBMSaveIndicatorViewModel::EndViewModel()
{
	ReleaseTransitionPreparationDelay();

	Super::EndViewModel();
}

void UBBMSaveIndicatorViewModel::OnStartOpening()
{
	Super::OnStartOpening();

	AcquireTransitionPreparationDelay();
}

void UBBMSaveIndicatorViewModel::OnFinishOpening(bool bInterrupted)
{
	ReleaseTransitionPreparationDelay();

	Super::OnFinishOpening(bInterrupted);
}

UBBMStageSubsystem* UBBMSaveIndicatorViewModel::GetStageSubsystem() const
{
	UWorld* World = GetWorld();
	if (IsValid(World) == false)
	{
		return nullptr;
	}

	UGameInstance* GameInstance = World->GetGameInstance();
	if (IsValid(GameInstance) == false)
	{
		return nullptr;
	}

	UBBMStageSubsystem* StageSubsystem = GameInstance->GetSubsystem<UBBMStageSubsystem>();
	if (IsValid(StageSubsystem) == false)
	{
		return nullptr;
	}

	return StageSubsystem;
}

void UBBMSaveIndicatorViewModel::AcquireTransitionPreparationDelay()
{
	if (bHasIncrementedTransitionDelay == true)
	{
		return;
	}

	UBBMStageSubsystem* StageSubsystem = GetStageSubsystem();
	if (StageSubsystem == nullptr)
	{
		return;
	}

	StageSubsystem->IncrementTransitionPreparationDelay();
	DelayedStageSubsystem = StageSubsystem;
	bHasIncrementedTransitionDelay = true;
}

void UBBMSaveIndicatorViewModel::ReleaseTransitionPreparationDelay()
{
	if (bHasIncrementedTransitionDelay == false)
	{
		return;
	}

	UBBMStageSubsystem* StageSubsystem = DelayedStageSubsystem.Get();

	// Decrement 내부 TryEvaluateTransitionPrepared 재진입을 막기 위해 상태 먼저 정리
	DelayedStageSubsystem.Reset();
	bHasIncrementedTransitionDelay = false;

	if (IsValid(StageSubsystem) == true)
	{
		StageSubsystem->DecrementTransitionPreparationDelay();
	}
}
