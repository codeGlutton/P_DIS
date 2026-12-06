/*****************************************************************//**
 * @file   BBMCombatantDefinition.h
 * @brief  BBM(비트 배낭 상인) 전투원 기본 정적 정의 데이터 에셋 클래스 정의
 * @details UBBMRailActorDefinition을 상속해 GAS CurveTable 행 파싱 키 이름(TableKeyName)과 기본 소속 팀(DefaultTeam)을 추가로 관리함
 * @date   2026-11-03
 *********************************************************************/

#pragma once

#include "CoreMinimal.h"
#include "Stage/BBMRailActorDefinition.h"
#include "Combat/Team/BBMTeamTypes.h"
#include "BBMCombatantDefinition.generated.h"

/**
 * BBM 전투원 에셋 식별자 네임스페이스
 */
namespace BBMPrimaryAssetTypes
{
	/* BBM 전투원 정의 에셋 식별자 ("BBMCombatant") */
	constexpr const TCHAR* Combatant = TEXT("BBMCombatant");
}

/**
 * BBM 전투원 기본 정적 정의 데이터 에셋 클래스
 * 주인공 상인, 소환수 동료, 적 몬스터의 공통 전투 정적 정보를 관리함
 */
UCLASS(BlueprintType, Const, meta = (DisplayName = "BBM Combatant Definition"))
class BBM_API UBBMCombatantDefinition : public UBBMRailActorDefinition
{
	GENERATED_BODY()

	/* 생성자 */
public:
	UBBMCombatantDefinition();

	/* PrimaryAssetId 오버라이드 */
public:
	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

	/* Getter 헬퍼 */
public:
	/* GAS 스탯 CurveTable 행 파싱 키 이름 반환 */
	FName GetTableKeyName() const;

	/* 기본 소속 팀 반환 */
	EBBMTeamType GetDefaultTeam() const;

	/* 전투원 정적 프로퍼티 */
public:
	/* GAS CompositeCurveTable 내 스탯 행 파싱 키 이름 (예: Player, Goblin, Boss 등) */
	UPROPERTY(Category = "Combatant|Stats", EditDefaultsOnly, BlueprintReadOnly)
	FName TableKeyName;

	/* 전투원의 기본 소속 팀 */
	UPROPERTY(Category = "Combatant|Team", EditDefaultsOnly, BlueprintReadOnly)
	EBBMTeamType DefaultTeam;
};
