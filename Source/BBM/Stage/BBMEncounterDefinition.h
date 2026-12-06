/*****************************************************************//**
 * @file   BBMEncounterDefinition.h
 * @brief  BBM(비트 배낭 상인) 만남(Encounter) 정적 정의 데이터 에셋 클래스 계층 정의
 * @details 전투, 보물 상자, 모험가 조우 등 모든 만남의 공통 스폰 정의 배열(RailActorDefinitions)과 유형별 데이터 검증(IsDataValid)을 관리함
 * @date   2026-11-03
 *********************************************************************/

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Stage/BBMStageTypes.h"
#include "BBMEncounterDefinition.generated.h"

/* 독립 전방 선언 (상단에 단독 배치) */
class UBBMRailActorDefinition;
class FDataValidationContext;

/**
 * BBM 만남 에셋 식별자 네임스페이스
 */
namespace BBMPrimaryAssetTypes
{
	/* BBM 만남 정의 에셋 식별자 ("BBMEncounter") */
	constexpr const TCHAR* Encounter = TEXT("BBMEncounter");
}

/**
 * BBM 만남(Encounter) 정적 정의 베이스 데이터 에셋 클래스
 * 모든 만남(전투, 보물, 모험가 조우)의 공통 속성(표시 이름, 스폰 키, 만남 유형, 레일 배치 액터 목록)을 정의함
 */
UCLASS(BlueprintType, Const, meta = (DisplayName = "BBM Encounter Definition"))
class BBM_API UBBMEncounterDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

	/* 생성자 */
public:
	UBBMEncounterDefinition();

	/* PrimaryAssetId 오버라이드 */
public:
	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

#if WITH_EDITOR
	/* 에디터 데이터 유효성 검사 (상대 레인 최대 슬롯 초과 및 빈 항목 검사) */
public:
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif

	/* Getter 헬퍼 */
public:
	/* 만남 유형 반환 */
	EBBMEncounterType GetEncounterType() const;

	/* 월드 세팅에서 참조할 스폰/카메라 Key 반환 */
	const FName& GetSpawnSettingKey() const;

	/* 만남 표시 이름 반환 */
	const FText& GetDisplayName() const;

	/* 1D 타일 레인(EnemyLane)에 스폰할 레일 액터 정적 정의 목록 반환 */
	const TArray<TSoftObjectPtr<UBBMRailActorDefinition>>& GetRailActorDefinitions() const;

	/* 프로퍼티 */
public:
	/* 만남 유형 (전투, 보스, 이벤트, 보물) */
	UPROPERTY(Category = "Encounter", EditDefaultsOnly, BlueprintReadOnly)
	EBBMEncounterType EncounterType;

	/* WorldSettings의 SpawnSettings에서 조회할 스폰 및 카메라 Key 이름 */
	UPROPERTY(Category = "Encounter", EditDefaultsOnly, BlueprintReadOnly)
	FName SpawnSettingKey;

	/* UI에 표시될 만남 명칭 */
	UPROPERTY(Category = "Encounter", EditDefaultsOnly, BlueprintReadOnly)
	FText DisplayName;

	/* 1D 타일 레인 위에 순차 스폰할 레일 액터 정적 정의 목록 */
	UPROPERTY(Category = "Encounter", EditDefaultsOnly, BlueprintReadOnly, meta = (AssetBundles = "Data"))
	TArray<TSoftObjectPtr<UBBMRailActorDefinition>> RailActorDefinitions;
};

/**
 * BBM 전투 만남(Combat Encounter) 정적 정의 데이터 에셋 클래스
 * 데이터 검증에서 최소 1개 이상의 UBBMAICombatantDefinition 포함 여부를 검사함
 */
UCLASS(BlueprintType, Const, meta = (DisplayName = "BBM Combat Encounter Definition"))
class BBM_API UBBMCombatEncounterDefinition : public UBBMEncounterDefinition
{
	GENERATED_BODY()

	/* 생성자 */
public:
	UBBMCombatEncounterDefinition();

#if WITH_EDITOR
	/* AI 전투원 1개 이상 포함 여부 및 타 타입 혼입 검증 */
public:
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};

/**
 * BBM 보물 만남(Treasure Encounter) 정적 정의 데이터 에셋 클래스
 * 데이터 검증에서 최소 1개 이상의 UBBMChestDefinition 포함 여부를 검사함
 */
UCLASS(BlueprintType, Const, meta = (DisplayName = "BBM Treasure Encounter Definition"))
class BBM_API UBBMTreasureEncounterDefinition : public UBBMEncounterDefinition
{
	GENERATED_BODY()

	/* 생성자 */
public:
	UBBMTreasureEncounterDefinition();

#if WITH_EDITOR
	/* 보물 상자 정의 1개 이상 포함 여부 및 타 타입 혼입 검증 */
public:
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};

/**
 * BBM 모험가/사람 조우 만남(Event Encounter) 정적 정의 데이터 에셋 클래스
 * 데이터 검증에서 최소 1개 이상의 UBBMEventNpcDefinition 포함 여부를 검사함
 */
UCLASS(BlueprintType, Const, meta = (DisplayName = "BBM Event Encounter Definition"))
class BBM_API UBBMEventEncounterDefinition : public UBBMEncounterDefinition
{
	GENERATED_BODY()

	/* 생성자 */
public:
	UBBMEventEncounterDefinition();

#if WITH_EDITOR
	/* 이벤트 NPC 정의 1개 이상 포함 여부 및 타 타입 혼입 검증 */
public:
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};
