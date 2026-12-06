/*****************************************************************//**
 * @file   BBMGameModeBase.h
 * @brief  BBM(비트 배낭 상인) 기본 게임모드 베이스 클래스 정의
 * @details 기본 컨트롤러/카메라 폰 지정 및 월드 레벨 전역 위젯(HUD, FadeLoading 등) 라이프사이클 총괄
 * @date   2026-11-04
 *********************************************************************/

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "UI/BBMUITypes.h"
#include "BBMGameModeBase.generated.h"

/* 독립 전방 선언 */
class UBBMGameDataSubsystem;
class UBBMLoadingViewModel;
class UBBMSaveIndicatorViewModel;

/**
 * BBM 기본 게임모드 베이스 클래스
 * 기본 카메라 폰 및 플레이어 컨트롤러를 구성하고, 월드 위젯 서브시스템과 연동하여
 * 인카운터 초기화 전/후 위젯 자동 생성 및 수명 주기를 관리함
 */
UCLASS(Abstract, Blueprintable, meta = (DisplayName = "BBM Game Mode Base"))
class BBM_API ABBMGameModeBase : public AGameModeBase
{
	GENERATED_BODY()

	/* 생성자 */
public:
	ABBMGameModeBase();

	/* AActor 라이프사이클 오버라이드 */
public:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/* 위젯 자동 생성 헬퍼 */
public:
	/**
	 * 특정 생성 타이밍(인카운터 초기화 전/후)에 해당하는 UI(위젯 및 ViewModel)를 월드 UI 서브시스템에 일괄 생성/등록
	 * @param Phase 생성 타이밍 (BeforeEncounter / AfterEncounter)
	 */
	UFUNCTION(BlueprintCallable, Category = "BBM|UI")
	void CreateWorldUIsByPhase(EBBMWidgetCreationPhase Phase);

	/* 레벨 특화 게임모드 라이프사이클 오버라이드 지점 */
protected:
	/**
	 * 파생 게임모드(타이틀, 스테이지 등)에서 고유 레벨 로직을 수행하기 위한 가상 함수
	 * BeginPlay() 직후, BeforeEncounter UI가 생성되기 전에 호출
	 */
	virtual void PreInitializeLevelSpecificGameMode();
	/**
	 * 파생 게임모드(타이틀, 스테이지 등)에서 고유 레벨 로직을 수행하기 위한 가상 함수
	 * BeforeEncounter UI가 생성된 직후, AfterEncounter UI가 생성되기 전에 호출
	 */
	virtual void InitializeLevelSpecificGameMode();
	/**
	 * 파생 게임모드(타이틀, 스테이지 등)에서 고유 레벨 로직을 수행하기 위한 가상 함수
	 * AfterEncounter UI가 생성된 직후에 호출
	 */
	virtual void PostInitializeLevelSpecificGameMode();

	/* 세이브 인디케이터 연동 헬퍼 */
private:
	/**
	 * 월드 UI 서브시스템에서 SaveIndicator 뷰모델을 조회·초기화하고 게임 데이터 저장 대리자를 바인딩함
	 */
	void BindSaveIndicatorDelegates(UBBMSaveIndicatorViewModel* SaveIndicatorVM);
	void UnbindSaveIndicatorDelegates();

	/**
	 * 월드 UI 서브시스템에서 SaveIndicator 뷰모델 인스턴스를 조회함
	 * @return 등록된 세이브 인디케이터 뷰모델 (미등록 시 nullptr)
	 */
	UBBMSaveIndicatorViewModel* GetSaveIndicatorViewModel() const;

	/**
	 * 게임 데이터 저장 시작 시 세이브 인디케이터 오픈 애니메이션을 실행함
	 */
	void HandleSaveStarted();

	/**
	 * 게임 데이터 저장 완료 시 세이브 인디케이터 클로즈 애니메이션을 실행함
	 * @param bInSuccess 저장 성공 여부
	 */
	void HandleSaveCompleted(bool bInSuccess);

	/* 스테이지 전환 훅 및 로딩 UI 연동 헬퍼 */
private:
	/* 스테이지 서브시스템의 전환 시작/준비 완료 대리자를 로딩 뷰모델과 연결함 */
	void BindStageTransitionDelegates(UBBMLoadingViewModel* LoadingVM);
	void UnbindStageTransitionDelegates();

	/* 월드 UI 서브시스템에서 Loading 뷰모델 인스턴스를 조회함 */
	UBBMLoadingViewModel* GetLoadingViewModel() const;

	/* 전환 시작 시 로딩 UI 오픈 요청을 보냄 */
	void HandleStageTransitionStarted();

	/* 전환 준비 완료 시 로딩 UI 클로즈 요청을 보내고 완료 콜백에서 CommitTransition을 실행함 */
	void HandleStageTransitionPrepared();

	/* 설정 프로퍼티 */
protected:
	/* 해당 게임모드가 적용된 레벨 진입 시 월드 UI 서브시스템에 자동 등록/생성할 UI 목록 */
	UPROPERTY(Category = "BBM|UI", EditDefaultsOnly, BlueprintReadOnly)
	TArray<FBBMWorldUIConfig> AutoCreateUIs;

	/* 내부 런타임 상태 */
private:
	/* OnSaveStartedNative 바인딩 핸들 */
	FDelegateHandle SaveStartedHandle;

	/* OnSaveCompletedNative 바인딩 핸들 */
	FDelegateHandle SaveCompletedHandle;

	/* StageSubsystem::OnTransitionStartedNative 바인딩 핸들 */
	FDelegateHandle TransitionStartedHandle;

	/* StageSubsystem::OnTransitionPreparedNative 바인딩 핸들 */
	FDelegateHandle TransitionPreparedHandle;
};
