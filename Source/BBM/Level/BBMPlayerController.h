/*****************************************************************//**
 * @file   BBMPlayerController.h
 * @brief  BBM(비트 배낭 상인) 기본 플레이어 컨트롤러 클래스 정의
 * @details IMC 등록 및 전투 디버그 치트/단축키 지원
 * @date   2026-11-06
 *********************************************************************/

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "BBMPlayerController.generated.h"

/**
 * BBM 기본 플레이어 컨트롤러 클래스
 * F3~F4 키 입력 및 bbm.* 콘솔 명령어를 통해 전투 디버그 시뮬레이션 테스트를 가능하게 함
 */
UCLASS(Blueprintable, meta = (DisplayName = "BBM Player Controller"))
class BBM_API ABBMPlayerController : public APlayerController
{
	GENERATED_BODY()

	/* 생성자 */
public:
	ABBMPlayerController();

	/* APlayerController 라이프사이클 오버라이드 */
public:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;

#if WITH_EDITOR || !UE_BUILD_SHIPPING
	/* 콘솔 커맨드 ProcessConsoleExec 오버라이드 (bbm.* 명령어 파싱) */
	virtual bool ProcessConsoleExec(const TCHAR* Cmd, FOutputDevice& Ar, UObject* Executor) override;
#endif

	/* 디버그 치트 인터페이스 */
public:
#if WITH_EDITOR || !UE_BUILD_SHIPPING
	/**
	 * F3 키 / bbm.SimulateTurn: 전투 1턴 시뮬레이션 즉시 실행
	 */
	UFUNCTION(Exec, Category = "BBM|Debug")
	void SimulateCombatTurn();

	/**
	 * F4 키 / bbm.Win: 적 전체 체력을 0으로 만들어 강제 승리 유도
	 */
	UFUNCTION(Exec, Category = "BBM|Debug")
	void ForceWinCombat();
#endif

	/* 입력 이벤트 핸들러 */
protected:
#if WITH_EDITOR || !UE_BUILD_SHIPPING
	void OnF3Pressed();
	void OnF4Pressed();
#endif
};

