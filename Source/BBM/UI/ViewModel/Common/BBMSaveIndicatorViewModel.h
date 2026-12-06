/*****************************************************************//**
 * @file   BBMSaveIndicatorViewModel.h
 * @brief  BBM(비트 배낭 상인) 세이브 인디케이터 MVVM 뷰모델 정의
 * @details 게임 데이터 저장 시작 및 완료 이벤트에 연동되어 세이브 인디케이터 위젯의 Open/Close 애니메이션 전환 상태를 제어함
 * @date   2026-12-01
 *********************************************************************/

#pragma once

#include "CoreMinimal.h"
#include "ViewModel/WorldHoldViewModelBase.h"
#include "BBMSaveIndicatorViewModel.generated.h"

/* 독립 전방 선언 */
class UBBMStageSubsystem;

/**
 * BBM 세이브 인디케이터 MVVM 뷰모델
 * UWorldViewModelBase의 OpenWithAnim/CloseWithAnim 전환 상태, MinHoldDuration(1초) 및 오픈 중 스테이지 전환 준비 지연을 제어함
 */
UCLASS(BlueprintType, Blueprintable, meta = (DisplayName = "BBM Save Indicator ViewModel"))
class BBM_API UBBMSaveIndicatorViewModel : public UWorldHoldViewModelBase
{
	GENERATED_BODY()

	/* 생성자 */
public:
	UBBMSaveIndicatorViewModel();

	/* 수명 주기 및 전환 훅 오버라이드 */
protected:
	virtual void EndViewModel() override;
	virtual void OnStartOpening() override;
	virtual void OnFinishOpening(bool bInterrupted) override;

	/* 내부 헬퍼 */
private:
	/* 월드 GameInstance로부터 스테이지 서브시스템 조회 */
	UBBMStageSubsystem* GetStageSubsystem() const;

	/* 오픈 시작 시 스테이지 전환 준비 지연 카운트를 1회 증가시킴 */
	void AcquireTransitionPreparationDelay();

	/* 오픈 완료·중단·파괴 시 보유 중이던 스테이지 전환 준비 지연 카운트를 1회 해제함 */
	void ReleaseTransitionPreparationDelay();

	/* 내부 런타임 상태 */
private:
	/* 지연 카운트를 증가시킨 대상 스테이지 서브시스템 약참조 */
	UPROPERTY(Transient)
	TWeakObjectPtr<UBBMStageSubsystem> DelayedStageSubsystem;

	/* 현재 이 뷰모델이 스테이지 전환 준비 지연 카운트를 점유 중인지 여부 */
	bool bHasIncrementedTransitionDelay;
};
