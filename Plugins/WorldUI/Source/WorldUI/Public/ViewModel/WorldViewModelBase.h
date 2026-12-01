/*****************************************************************//**
 * @file   WorldViewModelBase.h
 * @brief  월드 UI 공용 MVVM 뷰모델 베이스 클래스 정의
 * @details 언리얼 엔진 공식 ModelViewViewModel 플러그인을 기반으로 단일 진실 공급원 및 Open/Close 제어 주체 역할을 수행함
 * @date   2026-11-16
 *********************************************************************/

#pragma once

#include "CoreMinimal.h"
#include "MVVMViewModelBase.h"
#include "WorldUITypes.h"
#include "WorldViewModelBase.generated.h"

/* 독립 전방 선언 */
class UDualAnimTransition;

/**
 * 월드 UI 공용 MVVM 뷰모델 베이스 클래스
 * 모든 월드 UI 뷰모델의 최상위 부모로서 Open/Close 제어, 상태 관리(FieldNotify) 및 프레젠테이션 핸드셰이크를 담당함
 */
UCLASS(Abstract, BlueprintType, Blueprintable, meta = (DisplayName = "World ViewModel Base"))
class WORLDUI_API UWorldViewModelBase : public UMVVMViewModelBase
{
	GENERATED_BODY()

	/* 생성자 및 수명 주기 */
public:
	UWorldViewModelBase();

	virtual void BeginDestroy() override;

	/* 오픈 및 클로즈 제어 인터페이스 */
public:
	/**
	 * UI를 즉시 엽니다 (논리 상태 IsOpen을 즉시 true로 갱신하고 연결된 View에 표시 요청)
	 */
	UFUNCTION(BlueprintCallable, Category = "WorldUI|MVVM")
	void Open();

	/**
	 * UI를 즉시 닫습니다 (논리 상태 IsOpen을 즉시 false로 갱신하고 연결된 View에 숨김/탈착 요청)
	 */
	UFUNCTION(BlueprintCallable, Category = "WorldUI|MVVM")
	void Close();

	/**
	 * 오픈 애니메이션 재생과 함께 UI를 열고, 애니메이션 완료 시 대리자를 호출함 (블루프린트용)
	 * @param OnComplete 오픈 애니메이션 완료 시 호출될 대리자
	 */
	UFUNCTION(BlueprintCallable, Category = "WorldUI|MVVM", meta = (DisplayName = "Open With Anim"))
	void OpenWithAnimDynamic(FWorldUIOnWidgetAnimFinishedDynamicSignature OnComplete);

	/**
	 * C++ 전용 OpenWithAnim 오버로딩
	 * @param OnComplete 오픈 애니메이션 완료 시 호출될 대리자
	 */
	void OpenWithAnim(FWorldUIOnWidgetAnimFinishedSignature OnComplete = FWorldUIOnWidgetAnimFinishedSignature());

	/**
	 * 클로즈 애니메이션 재생과 함께 UI를 닫고, 애니메이션 완료 시 대리자를 호출함 (블루프린트용)
	 * @param OnComplete 클로즈 애니메이션 완료 시 호출될 대리자
	 */
	UFUNCTION(BlueprintCallable, Category = "WorldUI|MVVM", meta = (DisplayName = "Close With Anim"))
	void CloseWithAnimDynamic(FWorldUIOnWidgetAnimFinishedDynamicSignature OnComplete);

	/**
	 * C++ 전용 CloseWithAnim 오버로딩
	 * @param OnComplete 클로즈 애니메이션 완료 시 호출될 대리자
	 */
	void CloseWithAnim(FWorldUIOnWidgetAnimFinishedSignature OnComplete = FWorldUIOnWidgetAnimFinishedSignature());

	/* 상태 조회 */
public:
	/**
	 * 현재 UI의 논리적 열림 여부 반환 (Starting 또는 Started 상태일 때 true, Ending 또는 Ended 상태일 때 false)
	 */
	UFUNCTION(BlueprintCallable, BlueprintPure, FieldNotify, Category = "WorldUI|MVVM")
	bool IsOpen() const;

	/**
	 * 현재 UI가 화면에 표시 중(또는 전환 애니메이션 진행 중)인지 여부 반환 (Ended가 아닐 때 true)
	 */
	UFUNCTION(BlueprintCallable, BlueprintPure, FieldNotify, Category = "WorldUI|MVVM")
	bool IsShowing() const;

	/**
	 * 애니메이션 전환 단계를 포함한 세부 열림 상태 반환
	 */
	UFUNCTION(BlueprintCallable, BlueprintPure, FieldNotify, Category = "WorldUI|MVVM")
	EDualAnimState GetOpenState() const;

	/**
	 * Open/Close 전환 모듈 인스턴스 반환
	 */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "WorldUI|MVVM")
	UDualAnimTransition* GetOpenCloseTransition() const { return OpenCloseTransition; }

	/* 뷰모델 초기화 완료 알림 */
public:
	void FinishInitialization();

	/* 뷰모델 초기화 및 오픈/클로즈 수명 주기 훅 */
protected:
	/**
	 * 실제 뷰모델 인스턴스 초기화 직후 호출되는 C++ 가상 함수
	 */
	virtual void BeginViewModel();
	virtual void EndViewModel();

	/**
	 * Open/OpenWithAnim 호출 직후 즉시 호출되는 C++ 가상 함수 (OpenState == Starting 시점)
	 */
	virtual void OnStartOpening();

	/**
	 * Close/CloseWithAnim 호출 직후 즉시 호출되는 C++ 가상 함수 (OpenState == Ending 시점)
	 */
	virtual void OnStartClosing();

	/**
	 * 오픈 애니메이션 완료 시(애니메이션 미설정 시 즉시) 호출되는 C++ 가상 함수
	 */
	virtual void OnFinishOpening(bool bInterrupted);

	/**
	 * 클로즈 애니메이션 완료 시(애니메이션 미설정 시 즉시) 호출되는 C++ 가상 함수
	 */
	virtual void OnFinishClosing(bool bInterrupted);

	/* 내부 전환 모듈 연동 핸들러 */
private:
	void HandleTransitionOpenStarted(bool bWithAnim);
	void HandleTransitionCloseStarted(bool bWithAnim);
	void HandleTransitionOpenFinished(bool bInterrupted);
	void HandleTransitionCloseFinished(bool bInterrupted);
	void HandleTransitionStateChanged(UObject* InObject, UE::FieldNotification::FFieldId InFieldId);
	void HandleTransitionStartedChanged(UObject* InObject, UE::FieldNotification::FFieldId InFieldId);
	void HandleTransitionActiveChanged(UObject* InObject, UE::FieldNotification::FFieldId InFieldId);

	/* 멤버 변수 */
private:
	/* Open/Close 양방향 전환 상태·콜백·핸드셰이크 전담 모듈 */
	UPROPERTY(Category = "WorldUI|MVVM", BlueprintReadOnly, meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UDualAnimTransition> OpenCloseTransition;

	/* VM의 초기화 여부 */
	bool bIsInitialized = false;
};