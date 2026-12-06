/*****************************************************************//**
 * @file   BBMLoadingViewModel.h
 * @brief  로딩 화면 UI 상태 및 랜덤 팁 텍스트를 관리하는 MVVM 뷰모델 클래스
 * @date   2026-12-01
 *********************************************************************/

#pragma once

#include "CoreMinimal.h"
#include "ViewModel/WorldHoldViewModelBase.h"
#include "BBMLoadingViewModel.generated.h"

/**
 * 로딩 화면 UI의 표시 상태, 최소 유지 시간 및 랜덤 팁 프로퍼티를 관리하는 MVVM 뷰모델
 * UWorldHoldViewModelBase를 상속해 MinHoldDuration 및 RequestTo* 예약 전환을 지원하며, 오픈 시작 시마다 팁을 갱신함
 */
UCLASS(BlueprintType, Blueprintable, meta = (DisplayName = "BBM Loading ViewModel"))
class BBM_API UBBMLoadingViewModel : public UWorldHoldViewModelBase
{
	GENERATED_BODY()

	/* 생성자 */
public:
	UBBMLoadingViewModel();

	/* 팁 조회 및 갱신 */
public:
	/**
	 * 현재 로딩 화면에 바인딩할 팁 텍스트 반환
	 */
	UFUNCTION(BlueprintCallable, BlueprintPure, FieldNotify, Category = "BBM|UI|Loading")
	const FText& GetCurrentTip() const { return CurrentTip; }

	/**
	 * UBBMGlobalLogic에서 무작위 로딩 팁을 조회해 CurrentTip을 갱신함 (없으면 빈 텍스트로 초기화)
	 */
	UFUNCTION(BlueprintCallable, Category = "BBM|UI|Loading")
	void RefreshRandomTip();

	/* 수명 주기 오버라이드 */
protected:
	virtual void OnStartOpening() override;

	/* 바인딩 프로퍼티 */
private:
	/* 현재 로딩 화면에 표시할 팁 텍스트 */
	UPROPERTY(Category = "BBM|UI|Loading", BlueprintReadOnly, FieldNotify, Getter = GetCurrentTip, meta = (AllowPrivateAccess = "true"))
	FText CurrentTip;
};
