/*****************************************************************//**
 * @file   WorldHoldViewModelBase.h
 * @brief  최소 유지 시간 기반 전환 예약 뷰모델 베이스 클래스 정의
 * @details UWorldViewModelBase를 상속하며 열림 이후 MinHoldDuration 동안 RequestToOpen/RequestToClose 요청을 단일 슬롯에 덮어쓰기 예약했다가 최소 유지 시간 충족 시 실행함
 * @date   2026-12-01
 *********************************************************************/

#pragma once

#include "CoreMinimal.h"
#include "ViewModel/WorldViewModelBase.h"
#include "Engine/TimerHandle.h"
#include "Containers/Ticker.h"
#include "WorldHoldViewModelBase.generated.h"

/**
 * 최소 유지 시간 대기 중 단일 슬롯에 예약되는 전환 액션 종류
 */
enum class EWorldHoldPendingAction : uint8
{
	None,
	Open,
	OpenWithAnim,
	Close,
	CloseWithAnim
};

/**
 * 최소 유지 시간 만료 시 실행할 단일 예약 요청 정보
 */
struct FWorldHoldPendingRequest
{
	/* 내부 함수 */
public:
	void Reset();

	/* 멤버 변수 */
public:
	EWorldHoldPendingAction ActionType = EWorldHoldPendingAction::None;
	FWorldUIOnWidgetAnimFinishedSignature NativeComplete;
	FWorldUIOnWidgetAnimFinishedDynamicSignature DynamicComplete;
};

/**
 * 최소 유지 시간(MinHoldDuration) 제어 기능을 갖춘 월드 UI MVVM 뷰모델 베이스 클래스
 * 오픈 시점(OnStartOpening)부터 최소 유지 시간을 측정하며, 충족 전 들어온 RequestTo* 요청은 마지막 요청 1건만 덮어쓰기 보관 후 만료 시 실행함
 */
UCLASS(Abstract, BlueprintType, Blueprintable, meta = (DisplayName = "World Hold ViewModel Base"))
class WORLDUI_API UWorldHoldViewModelBase : public UWorldViewModelBase
{
	GENERATED_BODY()

	/* 생성자 및 수명 주기 */
public:
	UWorldHoldViewModelBase();

	virtual void BeginDestroy() override;

	/* 최소 유지 시간 기반 오픈·클로즈 요청 인터페이스 */
public:
	/**
	 * 최소 유지 시간이 충족된 상태면 즉시 Open()을 호출하고, 대기 중이면 단일 예약 슬롯을 Open 요청으로 덮어씀
	 */
	UFUNCTION(BlueprintCallable, Category = "WorldUI|MVVM")
	void RequestToOpen();

	/**
	 * 최소 유지 시간이 충족된 상태면 즉시 Close()를 호출하고, 대기 중이면 단일 예약 슬롯을 Close 요청으로 덮어씀
	 */
	UFUNCTION(BlueprintCallable, Category = "WorldUI|MVVM")
	void RequestToClose();

	/**
	 * 최소 유지 시간 충족 시 OpenWithAnimDynamic을 실행하도록 요청함 (대기 중 호출 시 기존 예약과 대리자를 덮어씀)
	 * @param OnComplete 오픈 애니메이션 완료 시 호출될 대리자
	 */
	UFUNCTION(BlueprintCallable, Category = "WorldUI|MVVM", meta = (DisplayName = "Request To Open With Anim"))
	void RequestToOpenWithAnimDynamic(FWorldUIOnWidgetAnimFinishedDynamicSignature OnComplete);

	/**
	 * C++ 전용 RequestToOpenWithAnim 오버로딩
	 * @param OnComplete 오픈 애니메이션 완료 시 호출될 대리자
	 */
	void RequestToOpenWithAnim(FWorldUIOnWidgetAnimFinishedSignature OnComplete = FWorldUIOnWidgetAnimFinishedSignature());

	/**
	 * 최소 유지 시간 충족 시 CloseWithAnimDynamic을 실행하도록 요청함 (대기 중 호출 시 기존 예약과 대리자를 덮어씀)
	 * @param OnComplete 클로즈 애니메이션 완료 시 호출될 대리자
	 */
	UFUNCTION(BlueprintCallable, Category = "WorldUI|MVVM", meta = (DisplayName = "Request To Close With Anim"))
	void RequestToCloseWithAnimDynamic(FWorldUIOnWidgetAnimFinishedDynamicSignature OnComplete);

	/**
	 * C++ 전용 RequestToCloseWithAnim 오버로딩
	 * @param OnComplete 클로즈 애니메이션 완료 시 호출될 대리자
	 */
	void RequestToCloseWithAnim(FWorldUIOnWidgetAnimFinishedSignature OnComplete = FWorldUIOnWidgetAnimFinishedSignature());

	/* 최소 유지 시간 및 예약 상태 조회 */
public:
	/**
	 * 현재 최소 유지 시간 타이머가 활성 상태로 대기 중인지 여부 반환
	 */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "WorldUI|MVVM")
	bool IsHoldDurationActive() const;

	/**
	 * 최소 유지 시간 만료를 기다리는 예약 요청 존재 여부 반환
	 */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "WorldUI|MVVM")
	bool HasPendingTransitionRequest() const;

	/* 뷰모델 수명 주기 및 전환 훅 오버라이드 */
protected:
	virtual void EndViewModel() override;
	virtual void OnStartOpening() override;
	virtual void OnStartClosing() override;

	/* 내부 타이머 및 예약 실행 헬퍼 */
private:
	void EnqueueOrExecuteHoldRequest(
		EWorldHoldPendingAction InActionType,
		FWorldUIOnWidgetAnimFinishedSignature&& InNativeComplete,
		FWorldUIOnWidgetAnimFinishedDynamicSignature&& InDynamicComplete
	);

	void ExecuteHoldTransitionAction(
		EWorldHoldPendingAction InActionType,
		FWorldUIOnWidgetAnimFinishedSignature&& InNativeComplete,
		FWorldUIOnWidgetAnimFinishedDynamicSignature&& InDynamicComplete
	);

	void StartHoldTimer();
	void ClearHoldTimer();
	void ClearHoldState();
	void HandleMinHoldDurationExpired();

	/* 설정 프로퍼티 */
protected:
	/* 오픈 시작 시점부터 보장할 최소 유지 시간(초 단위, 0 이하면 지연 없이 즉시 실행) */
	UPROPERTY(Category = "WorldUI|MVVM", EditDefaultsOnly, BlueprintReadWrite, meta = (ClampMin = "0.0", UIMin = "0.0"))
	float MinHoldDuration = 0.0f;

	/* true면 월드 타이머(일시정지·월드 타임 딜레이션 반영), false면 실시간 코어 티커(무관하게 경과) 사용 */
	UPROPERTY(Category = "WorldUI|MVVM", EditDefaultsOnly, BlueprintReadWrite)
	bool bApplyWorldPauseAndTimeDilation = false;

	/* 내부 런타임 상태 */
private:
	/* 최소 유지 시간 대기 중 마지막 1건만 유지되는 예약 요청 슬롯 */
	FWorldHoldPendingRequest PendingRequest;

	/* 월드 일시정지/배율 적용 모드에서 사용하는 월드 타이머 핸들 */
	FTimerHandle HoldTimerHandle;

	/* 실시간 모드에서 사용하는 코어 티커 핸들 */
	FTSTicker::FDelegateHandle HoldTickerHandle;

	/* 현재 활성 타이머가 월드 타이머(true)인지 코어 티커(false)인지 기록 */
	bool bUsingWorldTimer = false;

	/* 최소 유지 시간 타이머 활성 여부 */
	bool bIsHoldDurationActive = false;
};
