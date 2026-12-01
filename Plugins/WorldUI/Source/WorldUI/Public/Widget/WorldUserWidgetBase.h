/*****************************************************************//**
 * @file   WorldUserWidgetBase.h
 * @brief  월드 UI 공용 사용자 위젯 베이스 클래스 정의
 * @details 단일 ViewModel 기반 Open/Close 프레젠테이션 수신, 범용 애니메이션 전환 헬퍼 및 뷰포트 수명 주기 최적화 제공
 * @date   2026-11-16
 *********************************************************************/

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "WorldUITypes.h"
#include "WorldUserWidgetBase.generated.h"

/* 독립 전방 선언 */
class UWorldViewModelBase;
class USingleAnimTransition;
class UDualAnimTransition;
class UWorldUISubsystem;
struct FWidgetAnimationState;

/**
 * 월드 UI 공용 사용자 위젯 베이스 클래스
 * 단일 ViewModel(UWorldViewModelBase)로부터 열림/닫힘 프레젠테이션 요청을 전달받아 뷰포트, 가시성 및 애니메이션을 처리함
 */
UCLASS(BlueprintType, Blueprintable, meta = (DisplayName = "World User Widget Base"))
class WORLDUI_API UWorldUserWidgetBase : public UUserWidget
{
	GENERATED_BODY()

	/* 생성자 및 UMG 수명 주기 */
public:
	UWorldUserWidgetBase(const FObjectInitializer& ObjectInitializer);

	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void BeginDestroy() override;

	/* 상태 및 설정 조회 */
public:
	/* 최적화 수명 주기 정책 반환 */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "WorldUI")
	EWorldWidgetLifecyclePolicy GetLifecyclePolicy() const { return LifecyclePolicy; }

	/* 기본 ZOrder 레이어 반환 */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "WorldUI")
	EWorldWidgetZOrder GetDefaultZOrderLayer() const { return DefaultZOrderLayer; }

	/* 기본 ZOrder 레이어 설정 */
	UFUNCTION(BlueprintCallable, Category = "WorldUI")
	void SetDefaultZOrderLayer(EWorldWidgetZOrder InZOrderLayer) { DefaultZOrderLayer = InZOrderLayer; }

	/* 언어(Culture) 변경 알림 수신 여부 반환 */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "WorldUI|Localization")
	bool IsListeningCultureChanged() const { return bListenCultureChanged; }

	/* NativeConstruct 시점 현재 언어 즉시 동기화 여부 반환 */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "WorldUI|Localization")
	bool ShouldSyncCultureOnConstruct() const { return bSyncCultureOnConstruct; }

	/* 레이어 부착 및 최상단 ZOrder 관리 */
public:
	/**
	 * UWorldUISubsystem의 루트 위젯 내 지정된 ZOrder 레이어 캔버스 자식으로 추가함
	 * (이미 뷰포트 또는 레이어 위에 올라가 있거나 서브시스템이 없으면 false 반환)
	 * @param InLayer 배치할 대상 ZOrder 레이어
	 * @return 레이어 추가 성공 여부
	 */
	UFUNCTION(BlueprintCallable, Category = "WorldUI|Layer")
	bool AddToLayer(EWorldWidgetZOrder InLayer);

	/**
	 * 현재 소속된 레이어 캔버스 내에서 이 위젯의 ZOrder를 최상단으로 승격함
	 * @return 최상단 이동 성공 여부
	 */
	UFUNCTION(BlueprintCallable, Category = "WorldUI|Layer")
	bool BringToLayerTop();

	/**
	 * 위젯이 뷰포트에 직접 등록되었거나 루트 레이어 캔버스 내부에 위치하는지 여부를 반환함
	 */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "WorldUI|Layer")
	bool IsInLayer() const;

	/* 단일 ViewModel 연결 및 조회 인터페이스 */
public:
	/**
	 * 위젯에 단일 뷰모델 인스턴스를 수동(Manual) 주입하고 프레젠테이션·MVVMView 확장에 바인딩함
	 * @param InViewModel 주입할 뷰모델 인스턴스 (nullptr 전달 시 기존 연결 해제)
	 */
	UFUNCTION(BlueprintCallable, Category = "WorldUI|MVVM")
	void SetViewModelInstance(UWorldViewModelBase* InViewModel);

	/**
	 * 현재 위젯에 연결된 단일 뷰모델 인스턴스를 반환함
	 */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "WorldUI|MVVM")
	UWorldViewModelBase* GetViewModel() const { return ViewModel.Get(); }

	/**
	 * 연결된 단일 ViewModel 변수를 지정 타입으로 캐스팅하여 반환하는 C++ 템플릿 헬퍼
	 */
	template<typename T>
	T* GetViewModelAs() const
	{
		return Cast<T>(ViewModel.Get());
	}

	/* 프레젠테이션 이벤트 확장 */
protected:
	/* View 프레젠테이션이 열렸을 때 호출되는 블루프린트 이벤트 */
	UFUNCTION(BlueprintImplementableEvent, Category = "WorldUI", meta = (DisplayName = "On Opened"))
	void BP_OnOpened();

	/* View 프레젠테이션이 닫혔을 때 호출되는 블루프린트 이벤트 */
	UFUNCTION(BlueprintImplementableEvent, Category = "WorldUI", meta = (DisplayName = "On Closed"))
	void BP_OnClosed();

	/**
	 * 뷰모델이 주입되었을 때 블루프린트에서 추가 바인딩이나 처리를 수행할 수 있는 이벤트
	 */
	UFUNCTION(BlueprintImplementableEvent, Category = "WorldUI|MVVM", meta = (DisplayName = "On ViewModel Assigned"))
	void BP_OnViewModelAssigned(UWorldViewModelBase* InViewModel);

	virtual void OnOpened();
	virtual void OnClosed();

	/* 언어(Culture) 변경 시 호출되는 블루프린트 이벤트 */
	UFUNCTION(BlueprintImplementableEvent, Category = "WorldUI|Localization", meta = (DisplayName = "On Culture Changed"))
	void BP_OnCultureChanged(const FString& InCultureName);

	/**
	 * 언어(Culture) 변경 시 호출되는 C++ 확장 가상 함수
	 * @param InCultureName 변경된 현재 언어 코드(예: "ko-KR", "en")
	 */
	virtual void OnCultureChanged(const FString& InCultureName);

	/* 뷰모델 프레젠테이션 바인딩 확장 가상 함수 */
protected:
	/**
	 * 뷰모델 인스턴스 주입 시 프레젠테이션 및 애니메이션 전환 핸들러를 일괄 등록하는 확장 가상 함수
	 * @param InViewModel 새로 연결되는 뷰모델 인스턴스 (non-null 보장)
	 */
	virtual void BindViewModelPresentationHandlers(UWorldViewModelBase* InViewModel);

	/**
	 * 뷰모델 인스턴스 해제 시 프레젠테이션 및 애니메이션 전환 핸들러를 일괄 해제하는 확장 가상 함수
	 * @param InViewModel 연결 해제 대상 뷰모델 인스턴스 (non-null 보장)
	 */
	virtual void ClearViewModelPresentationHandlers(UWorldViewModelBase* InViewModel);

	/* 범용 애니메이션 재생 및 전환 헬퍼 */
protected:
	/**
	 * 단일 애니메이션 전환 모듈(USingleAnimTransition) 연동 전용 범용 요청 핸들러
	 * @param bWithAnim 애니메이션 재생 여부
	 * @param InTransition 완료 통지를 수신할 단일 전환 모듈
	 * @param InConfig 애니메이션 설정
	 */
	void HandleSingleTransitionRequested(
		bool bWithAnim,
		USingleAnimTransition* InTransition,
		const FWorldWidgetAnimConfig& InConfig
	);

	/**
	 * 이중 애니메이션 전환 모듈(UDualAnimTransition)의 Start(열기/시작) 전용 범용 요청 핸들러
	 * @param bWithAnim 애니메이션 재생 여부
	 * @param InDualTransition 완료 통지를 수신할 이중 전환 모듈
	 * @param InStartConfig 시작 애니메이션 설정
	 * @param InEndConfig 종료 애니메이션 설정
	 */
	void HandleDualTransitionStartRequested(
		bool bWithAnim,
		UDualAnimTransition* InDualTransition,
		const FWorldWidgetAnimConfig& InStartConfig,
		const FWorldWidgetAnimConfig& InEndConfig
	);

	/**
	 * 이중 애니메이션 전환 모듈(UDualAnimTransition)의 End(닫기/종료) 전용 범용 요청 핸들러
	 * @param bWithAnim 애니메이션 재생 여부
	 * @param InDualTransition 완료 통지를 수신할 이중 전환 모듈
	 * @param InStartConfig 시작 애니메이션 설정
	 * @param InEndConfig 종료 애니메이션 설정
	 */
	void HandleDualTransitionEndRequested(
		bool bWithAnim,
		UDualAnimTransition* InDualTransition,
		const FWorldWidgetAnimConfig& InStartConfig,
		const FWorldWidgetAnimConfig& InEndConfig
	);

	/* 애니메이션 설정(EWorldWidgetAnimPlayMode, 속도, 반복 횟수)에 따른 UMG 분기 재생 헬퍼 */
	void PlayAnimationByConfig(const FWorldWidgetAnimConfig& InConfig);

	/* 애니메이션 설정(EWorldWidgetAnimPlayMode, 속도, 반복 횟수)에 따른 UMG 정지 헬퍼 */
	void StopAnimationByConfig(const FWorldWidgetAnimConfig& InConfig);

	/* 애니메이션 간에 연속 재생 체크 */
	bool IsRelativeAnimations(const FWorldWidgetAnimConfig& InPreConfig, const FWorldWidgetAnimConfig& InNextConfig);

	/* 지정 설정이 가리키는 소유 위젯의 애니메이션 완료 바인딩 */
	void BindToAnimationFinishedByConfig(const FWorldWidgetAnimConfig& InConfig, const FWidgetAnimationDynamicEvent& InFinishedDelegate);

	/* 지정 설정이 가리키는 소유 위젯의 애니메이션 완료 바인딩 해제 */
	void UnbindAllFromAnimationFinishedByConfig(const FWorldWidgetAnimConfig& InConfig);

	/* 오픈/클로즈 프레젠테이션 요청 핸들러 및 완료 훅 */
private:
	/* ViewModel의 오픈 요청 수신 핸들러 (기본: 가시성 켜기 + HandleDualTransitionStartRequested) */
	void HandleOpenPresentationRequested(bool bWithAnim);

	/* ViewModel의 클로즈 요청 수신 핸들러 (기본: HandleDualTransitionEndRequested + 가시성 끄기) */
	void HandleClosePresentationRequested(bool bWithAnim);

	/* 오픈 애니메이션 종료 직후(완료 통지 직전) 호출 */
	UFUNCTION()
	void HandleOpenAnimationFinished();

	/* 클로즈 애니메이션 종료 직후(가시성 숨김 직후, 완료 통지 직전) 호출 */
	UFUNCTION()
	void HandleCloseAnimationFinished();

	/* 내부 헬퍼 */
private:
	/* 현재 월드에서 UWorldUISubsystem을 조회하는 공통 헬퍼 */
	UWorldUISubsystem* ResolveWorldUISubsystem() const;

	/* 수명 주기 정책에 따른 레이어 등록, 최상단 ZOrder 승격 및 가시성 표시 적용 */
	void ApplyOpenViewportPresentation();

	/* 수명 주기 정책에 따른 레이어 분리 또는 가시성 숨김 적용 */
	void ApplyCloseViewportPresentation();

	/* bListenCultureChanged 활성 시 FInternationalization::OnCultureChanged 바인딩 */
	void BindCultureChangedHandler();

	/* FInternationalization::OnCultureChanged 바인딩 해제 */
	void UnbindCultureChangedHandler();

	/* FInternationalization::OnCultureChanged 수신 핸들러 */
	void HandleCultureChanged();

	/* 설정 및 연결 멤버 변수 */
protected:
	/* 위젯 최적화 수명 주기 방식 */
	UPROPERTY(Category = "WorldUI|Optimization", EditDefaultsOnly, BlueprintReadOnly)
	EWorldWidgetLifecyclePolicy LifecyclePolicy;

	/* 기본 뷰포트 ZOrder 레이어 */
	UPROPERTY(Category = "WorldUI|Optimization", EditDefaultsOnly, BlueprintReadOnly)
	EWorldWidgetZOrder DefaultZOrderLayer;

	/* 언어(Culture) 변경 알림 수신 여부 (활성 시 NativeConstruct에서 바인딩, NativeDestruct에서 해제) */
	UPROPERTY(Category = "WorldUI|Localization", EditDefaultsOnly, BlueprintReadOnly)
	bool bListenCultureChanged;

	/* NativeConstruct에서 언어 변경 바인딩 직후 현재 언어 기준으로 OnCultureChanged 훅을 1회 즉시 호출할지 여부 */
	UPROPERTY(Category = "WorldUI|Localization", EditDefaultsOnly, BlueprintReadOnly, meta = (EditCondition = "bListenCultureChanged"))
	bool bSyncCultureOnConstruct;

	/* 오픈 전용 애니메이션 설정 [애니메이션 이름, 재생 방향, 속도] */
	UPROPERTY(Category = "WorldUI|Animation", EditDefaultsOnly, BlueprintReadWrite)
	FWorldWidgetAnimConfig OpenAnimConfig;

	/* 클로즈 전용 애니메이션 설정 [애니메이션 이름, 재생 방향, 속도] */
	UPROPERTY(Category = "WorldUI|Animation", EditDefaultsOnly, BlueprintReadWrite)
	FWorldWidgetAnimConfig CloseAnimConfig;

private:
	/* 현재 위젯에 바인딩된 단일 ViewModel 인스턴스 (비소유 약참조) */
	UPROPERTY(Category = "WorldUI|MVVM", Transient, BlueprintReadOnly, meta = (AllowPrivateAccess = "true"))
	TWeakObjectPtr<UWorldViewModelBase> ViewModel;

	/* 언어 변경 델리게이트 등록 핸들 (중복 바인딩 방지 및 안전 해제용) */
	FDelegateHandle CultureChangedDelegateHandle;
};