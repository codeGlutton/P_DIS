#include "ViewModel/WorldHoldViewModelBase.h"
#include "Engine/World.h"
#include "TimerManager.h"

void FWorldHoldPendingRequest::Reset()
{
	ActionType = EWorldHoldPendingAction::None;
	NativeComplete.Unbind();
	DynamicComplete.Unbind();
}

UWorldHoldViewModelBase::UWorldHoldViewModelBase() :
	MinHoldDuration(0.0f),
	bApplyWorldPauseAndTimeDilation(false),
	bUsingWorldTimer(false),
	bIsHoldDurationActive(false)
{
}

void UWorldHoldViewModelBase::BeginDestroy()
{
	if (IsTemplate() == false)
	{
		ClearHoldState();
	}

	Super::BeginDestroy();
}

void UWorldHoldViewModelBase::RequestToOpen()
{
	EnqueueOrExecuteHoldRequest(
		EWorldHoldPendingAction::Open,
		FWorldUIOnWidgetAnimFinishedSignature(),
		FWorldUIOnWidgetAnimFinishedDynamicSignature()
	);
}

void UWorldHoldViewModelBase::RequestToClose()
{
	EnqueueOrExecuteHoldRequest(
		EWorldHoldPendingAction::Close,
		FWorldUIOnWidgetAnimFinishedSignature(),
		FWorldUIOnWidgetAnimFinishedDynamicSignature()
	);
}

void UWorldHoldViewModelBase::RequestToOpenWithAnimDynamic(FWorldUIOnWidgetAnimFinishedDynamicSignature OnComplete)
{
	EnqueueOrExecuteHoldRequest(
		EWorldHoldPendingAction::OpenWithAnim,
		FWorldUIOnWidgetAnimFinishedSignature(),
		MoveTemp(OnComplete)
	);
}

void UWorldHoldViewModelBase::RequestToOpenWithAnim(FWorldUIOnWidgetAnimFinishedSignature OnComplete)
{
	EnqueueOrExecuteHoldRequest(
		EWorldHoldPendingAction::OpenWithAnim,
		MoveTemp(OnComplete),
		FWorldUIOnWidgetAnimFinishedDynamicSignature()
	);
}

void UWorldHoldViewModelBase::RequestToCloseWithAnimDynamic(FWorldUIOnWidgetAnimFinishedDynamicSignature OnComplete)
{
	EnqueueOrExecuteHoldRequest(
		EWorldHoldPendingAction::CloseWithAnim,
		FWorldUIOnWidgetAnimFinishedSignature(),
		MoveTemp(OnComplete)
	);
}

void UWorldHoldViewModelBase::RequestToCloseWithAnim(FWorldUIOnWidgetAnimFinishedSignature OnComplete)
{
	EnqueueOrExecuteHoldRequest(
		EWorldHoldPendingAction::CloseWithAnim,
		MoveTemp(OnComplete),
		FWorldUIOnWidgetAnimFinishedDynamicSignature()
	);
}

bool UWorldHoldViewModelBase::IsHoldDurationActive() const
{
	if (bIsHoldDurationActive == false)
	{
		return false;
	}

	if (bUsingWorldTimer == true)
	{
		const UWorld* World = GetWorld();
		return (IsValid(World) == true) && (World->GetTimerManager().IsTimerActive(HoldTimerHandle) == true);
	}

	return (HoldTickerHandle.IsValid() == true);
}

bool UWorldHoldViewModelBase::HasPendingTransitionRequest() const
{
	return (PendingRequest.ActionType != EWorldHoldPendingAction::None);
}

void UWorldHoldViewModelBase::EndViewModel()
{
	ClearHoldState();

	Super::EndViewModel();
}

void UWorldHoldViewModelBase::OnStartOpening()
{
	Super::OnStartOpening();

	StartHoldTimer();
}

void UWorldHoldViewModelBase::OnStartClosing()
{
	// 직접 Close/CloseWithAnim 호출 시 대기 중이던 타이머 및 예약 요청을 정리하여 지연 재실행을 차단함
	ClearHoldState();

	Super::OnStartClosing();
}

void UWorldHoldViewModelBase::EnqueueOrExecuteHoldRequest(
	EWorldHoldPendingAction InActionType,
	FWorldUIOnWidgetAnimFinishedSignature&& InNativeComplete,
	FWorldUIOnWidgetAnimFinishedDynamicSignature&& InDynamicComplete
)
{
	if (InActionType == EWorldHoldPendingAction::None)
	{
		return;
	}

	// 최소 유지 시간 대기 중이면 마지막 요청 1건만 덮어쓰기로 예약 보관함
	if (IsHoldDurationActive() == true)
	{
		PendingRequest.ActionType = InActionType;
		PendingRequest.NativeComplete = MoveTemp(InNativeComplete);
		PendingRequest.DynamicComplete = MoveTemp(InDynamicComplete);
		return;
	}

	ExecuteHoldTransitionAction(InActionType, MoveTemp(InNativeComplete), MoveTemp(InDynamicComplete));
}

void UWorldHoldViewModelBase::ExecuteHoldTransitionAction(
	EWorldHoldPendingAction InActionType,
	FWorldUIOnWidgetAnimFinishedSignature&& InNativeComplete,
	FWorldUIOnWidgetAnimFinishedDynamicSignature&& InDynamicComplete
)
{
	switch (InActionType)
	{
	case EWorldHoldPendingAction::Open:
		Open();
		break;

	case EWorldHoldPendingAction::OpenWithAnim:
		if (InDynamicComplete.IsBound() == true)
		{
			OpenWithAnimDynamic(MoveTemp(InDynamicComplete));
		}
		else
		{
			OpenWithAnim(MoveTemp(InNativeComplete));
		}
		break;

	case EWorldHoldPendingAction::Close:
		Close();
		break;

	case EWorldHoldPendingAction::CloseWithAnim:
		if (InDynamicComplete.IsBound() == true)
		{
			CloseWithAnimDynamic(MoveTemp(InDynamicComplete));
		}
		else
		{
			CloseWithAnim(MoveTemp(InNativeComplete));
		}
		break;

	case EWorldHoldPendingAction::None:
	default:
		break;
	}
}

void UWorldHoldViewModelBase::StartHoldTimer()
{
	ClearHoldTimer();

	if (FMath::IsFinite(MinHoldDuration) == false || MinHoldDuration <= 0.0f)
	{
		return;
	}

	if (bApplyWorldPauseAndTimeDilation == true)
	{
		UWorld* World = GetWorld();
		if (IsValid(World) == false)
		{
			UE_LOG(LogTemp, Warning, TEXT("[UWorldHoldViewModelBase::StartHoldTimer] bApplyWorldPauseAndTimeDilation가 true이나 World가 유효하지 않아 최소 유지 시간 타이머를 생략함"));
			return;
		}

		bUsingWorldTimer = true;
		bIsHoldDurationActive = true;
		World->GetTimerManager().SetTimer(
			HoldTimerHandle,
			this,
			&UWorldHoldViewModelBase::HandleMinHoldDurationExpired,
			MinHoldDuration,
			false
		);
		return;
	}

	bUsingWorldTimer = false;

	const TWeakObjectPtr<UWorldHoldViewModelBase> WeakSelf(this);
	HoldTickerHandle = FTSTicker::GetCoreTicker().AddTicker(
		TEXT("WorldHoldViewModelBase"),
		MinHoldDuration,
		[WeakSelf](float /*InDeltaTime*/) -> bool
		{
			UWorldHoldViewModelBase* Self = WeakSelf.Get();
			if (Self != nullptr)
			{
				Self->HandleMinHoldDurationExpired();
			}
			return false;
		}
	);
	bIsHoldDurationActive = (HoldTickerHandle.IsValid() == true);
}

void UWorldHoldViewModelBase::ClearHoldTimer()
{
	if (HoldTimerHandle.IsValid() == true)
	{
		UWorld* World = GetWorld();
		if (IsValid(World) == true)
		{
			World->GetTimerManager().ClearTimer(HoldTimerHandle);
		}
		HoldTimerHandle.Invalidate();
	}

	if (HoldTickerHandle.IsValid() == true)
	{
		FTSTicker::RemoveTicker(HoldTickerHandle);
		HoldTickerHandle.Reset();
	}

	bUsingWorldTimer = false;
	bIsHoldDurationActive = false;
}

void UWorldHoldViewModelBase::ClearHoldState()
{
	ClearHoldTimer();
	PendingRequest.Reset();
}

void UWorldHoldViewModelBase::HandleMinHoldDurationExpired()
{
	if (bIsHoldDurationActive == false)
	{
		return;
	}

	// 콜백 재진입 시 새 타이머나 새 요청과 충돌하지 않도록 타이머와 예약 슬롯을 먼저 비운 뒤 실행함
	FWorldHoldPendingRequest ExtractedRequest = MoveTemp(PendingRequest);
	ClearHoldState();

	if (ExtractedRequest.ActionType != EWorldHoldPendingAction::None)
	{
		ExecuteHoldTransitionAction(
			ExtractedRequest.ActionType,
			MoveTemp(ExtractedRequest.NativeComplete),
			MoveTemp(ExtractedRequest.DynamicComplete)
		);
	}
}
