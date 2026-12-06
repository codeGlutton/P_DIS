/*****************************************************************//**
 * @file   BBMStageGameMode.h
 * @brief  BBM(비트 배낭 상인) 스테이지/인게임 레벨 전용 게임모드 클래스 정의
 * @details 인게임 레벨 진입 시 활성 런을 감지하여 초기 1번 만남 스폰 및 전투 환경을 자동 트리거함
 * @date   2026-11-06
 *********************************************************************/

#pragma once

#include "CoreMinimal.h"
#include "Level/BBMGameModeBase.h"
#include "BBMStageGameMode.generated.h"

/* 독립 전방 선언 (상단에 단독 배치) */
class UBBMStageSubsystem;

/**
 * BBM 스테이지(인게임) 전용 게임모드 클래스
 * BeforeEncounter 위젯 생성 후 인카운터(전투/이벤트/보물)를 레벨에 적용하고 AfterEncounter 위젯을 생성함
 */
UCLASS(Blueprintable, meta = (DisplayName = "BBM Stage Game Mode"))
class BBM_API ABBMStageGameMode : public ABBMGameModeBase
{
	GENERATED_BODY()

	/* 생성자 */
public:
	ABBMStageGameMode();

	/* 게임모드 라이프사이클 오버라이드 */
public:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

protected:
	virtual void InitializeLevelSpecificGameMode() override;

	/* 초기 인카운터 적용 및 런 저장 대리자 연동 헬퍼 */
private:
	UBBMStageSubsystem* GetStageSubsystem() const;
	void ApplyInitialEncounterIfActive();
	void BindStageSaveDelegate();
	void UnbindStageSaveDelegate();
	void HandleStageTransitionFinished();

	/* 내부 런타임 상태 */
private:
	/* StageSubsystem::OnTransitionFinishedNative 바인딩 핸들 */
	FDelegateHandle TransitionFinishedHandle;
};

