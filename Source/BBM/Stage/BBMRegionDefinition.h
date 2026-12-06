/*****************************************************************//**
 * @file   BBMRegionDefinition.h
 * @brief  BBM(비트 배낭 상인) 지역(Region) 정적 정의 데이터 에셋 클래스 정의
 * @details 5회 만남 풀, 로드할 레벨, 다음 연결 지역 분기를 관리하는 정적 정의 에셋
 * @date   2026-11-03
 *********************************************************************/

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "Stage/BBMStageTypes.h"
#include "BBMRegionDefinition.generated.h"

/* 독립 전방 선언 (상단에 단독 배치) */
class UWorld;
class UBBMCombatEncounterDefinition;
class UBBMItemDefinition;
class UBBMGlobalLogic;
class ABBM1DTileMapActor;
class FDataValidationContext;

/**
 * BBM 지역 에셋 식별자 네임스페이스
 */
namespace BBMPrimaryAssetTypes
{
	/* BBM 지역 정의 에셋 식별자 ("BBMRegion") */
	constexpr const TCHAR* Region = TEXT("BBMRegion");
}

/**
 * BBM 지역(Region) 정적 정의 데이터 에셋 클래스
 * 특정 지역의 레벨 참조, 5회 만남 후보 풀, 5회차 보스 만남 풀, 다음 진입 가능한 연결 지역 후보를 정의함
 */
UCLASS(BlueprintType, Const, meta = (DisplayName = "BBM Region Definition"))
class BBM_API UBBMRegionDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

	/* 생성자 */
public:
	UBBMRegionDefinition();

	/* PrimaryAssetId 오버라이드 */
public:
	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

#if WITH_EDITOR
	/* 에디터 데이터 유효성 검사 (보스 혼입, 중복 타입, 빈 슬롯, 타입 불일치 점검) */
public:
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif

	/* 다음 지역 분기 및 유효 설정 조회 헬퍼 */
public:
	/**
	 * 다음 지역 분기 선택지 전체 소프트 레퍼런스 목록 반환 (에셋 비로드 유지)
	 * @return 유저 선택지용 다음 지역 에셋 소프트 레퍼런스 전체 목록
	 */
	UFUNCTION(Category = "BBM|Region", BlueprintCallable, BlueprintPure)
	TArray<TSoftObjectPtr<UBBMRegionDefinition>> GetNextRegionOptions() const;

	/**
	 * 해당 지역의 유효 희귀도 가중치 맵 반환 (미설정 시 기본 4대 희귀도 가중치 사용)
	 * @return 적용할 희귀도별 가중치 맵
	 */
	UFUNCTION(Category = "BBM|Region|Item", BlueprintCallable, BlueprintPure)
	TMap<FGameplayTag, float> GetEffectiveRarityWeights() const;

	/* 기본 4대 희귀도 가중치 맵 반환 (Common 70%, Rare 20%, Epic 8%, Legendary 2%) */
	static TMap<FGameplayTag, float> GetDefaultRarityWeights();

	/**
	 * 해당 지역의 유효 NPC 요구 아이템 타입 풀 반환 (미설정 시 GlobalLogic 리프 태그 사용)
	 * @param InGlobalLogic 전역 로직 서브오브젝트
	 * @return 적용할 NPC 요구 아이템 타입 태그 목록
	 */
	UFUNCTION(Category = "BBM|Region|NPC", BlueprintCallable, BlueprintPure)
	TArray<FGameplayTag> GetEffectiveNpcItemTypePool(const UBBMGlobalLogic* InGlobalLogic) const;

	/**
	 * 특정 희귀도 태그의 가중치 조회 (미등록 시 0.0f 반환)
	 * @param InRarityTag 희귀도 태그
	 * @param InWeights 가중치 맵
	 * @return 적용 가중치
	 */
	UFUNCTION(Category = "BBM|Region|Item", BlueprintCallable, BlueprintPure)
	static float GetRarityWeight(const FGameplayTag& InRarityTag, const TMap<FGameplayTag, float>& InWeights);

	/* Getter 헬퍼 */
public:
	/* 지역 표시명 반환 */
	const FText& GetRegionName() const;

	/* 지역 레벨 소프트 레퍼런스 반환 */
	const TSoftObjectPtr<UWorld>& GetLevelReference() const;

	/* 해당 지역에서 사용할 1D 전투 타일 맵 액터 클래스 소프트 레퍼런스 반환 */
	const TSoftClassPtr<ABBM1DTileMapActor>& GetTileMapActorClass() const { return TileMapActorClass; }

	/* 일반 만남(1~4회차) 통합 가중치·후보 풀 목록 반환 */
	const TArray<FBBMEncounterPoolConfig>& GetEncounterPools() const { return EncounterPools; }

	/* 특정 만남 유형에 해당하는 통합 풀 설정 구조체 포인터 반환 (미등록 시 nullptr) */
	const FBBMEncounterPoolConfig* FindEncounterPoolConfig(EBBMEncounterType InType) const;

	/* 특정 만남 유형에 해당하는 후보 만남 풀 반환 (미등록 시 빈 배열) */
	const TArray<TSoftObjectPtr<UBBMEncounterDefinition>>& GetEncountersPoolByType(EBBMEncounterType InType) const;

	/* 등록된 5회차 보스 만남 후보 풀 반환 */
	const TArray<TSoftObjectPtr<UBBMCombatEncounterDefinition>>& GetBossEncountersPool() const;

	/* 유효 인카운터 타입 가중치 맵 반환 (EncounterPools 기준, 비어있을 시 기본 Combat 60%, Event 20%, Treasure 20%) */
	UFUNCTION(Category = "BBM|Region|Encounters", BlueprintCallable, BlueprintPure)
	TMap<EBBMEncounterType, float> GetEffectiveEncounterTypeWeights() const;

	/* 다음 이동 가능한 지역 후보 소프트 레퍼런스 목록 반환 */
	const TArray<TSoftObjectPtr<UBBMRegionDefinition>>& GetNextPossibleRegions() const;

	/* 용도별 아이템 풀 전체 목록 반환 */
	const TArray<FBBMItemPool>& GetItemPools() const { return ItemPools; }

	/* 지정한 아이템 풀 카테고리(Hidden / Drop / External)에 해당하는 지역 아이템 풀 반환 */
	const TArray<TSoftObjectPtr<UBBMItemDefinition>>& GetItemPool(EBBMItemPoolType InPoolType) const;

	/* 프로퍼티 */
public:
	/* 지역 명칭 */
	UPROPERTY(Category = "Region", EditDefaultsOnly, BlueprintReadOnly)
	FText RegionName;

	/* 해당 지역에서 사용할 레벨(맵) 소프트 오브젝트 레퍼런스 (World 번들) */
	UPROPERTY(Category = "Region", EditDefaultsOnly, BlueprintReadOnly, meta = (AssetBundles = "World"))
	TSoftObjectPtr<UWorld> LevelReference;

	/* 해당 지역에서 사용할 1D 전투 타일 맵 액터 클래스 소프트 레퍼런스 (World 번들, 미설정 시 기본 ABBM1DTileMapActor 사용) */
	UPROPERTY(Category = "Region|Combat", EditDefaultsOnly, BlueprintReadOnly, meta = (AssetBundles = "World"))
	TSoftClassPtr<ABBM1DTileMapActor> TileMapActorClass;

	/* 일반 만남(1~4회차) 유형별 출현 가중치 및 후보 만남 풀 목록 (크기 고정, BossCombat 제외, Optional 번들 분리) */
	UPROPERTY(Category = "Region|Encounters", EditDefaultsOnly, BlueprintReadOnly, EditFixedSize, meta = (AssetBundles = "Optional", TitleProperty = "EncounterType"))
	TArray<FBBMEncounterPoolConfig> EncounterPools;

	/* 5회차에 등장할 보스 만남 후보 풀 (Optional 번들 분리) */
	UPROPERTY(Category = "Region|Encounters", EditDefaultsOnly, BlueprintReadOnly, meta = (AssetBundles = "Optional"))
	TArray<TSoftObjectPtr<UBBMCombatEncounterDefinition>> BossEncountersPool;

	/* 5회 만남 클리어 시 유저 분기 선택지로 제시 가능한 다음 지역 후보 목록 (Optional 번들 분리, 필요 시 동기/비동기 로드) */
	UPROPERTY(Category = "Region|Progression", EditDefaultsOnly, BlueprintReadOnly, meta = (AssetBundles = "Optional"))
	TArray<TSoftObjectPtr<UBBMRegionDefinition>> NextPossibleRegions;

	/* 용도별(Hidden / Drop / External) 지역 아이템 풀 목록 (크기 고정, Optional 번들 분리) */
	UPROPERTY(Category = "Region|Items", EditDefaultsOnly, BlueprintReadOnly, EditFixedSize, meta = (AssetBundles = "Optional", TitleProperty = "ItemPoolType"))
	TArray<FBBMItemPool> ItemPools;

	/* 희귀도별 등장 확률 가중치 맵 (비어있으면 GlobalLogic 기본값 사용, 미등록 등급은 0% 취급) */
	UPROPERTY(Category = "Region|Items", EditDefaultsOnly, BlueprintReadOnly)
	TMap<FGameplayTag, float> RarityWeights;

	/* NPC들이 요구/선호하는 아이템 타입 태그 풀 (비어있으면 GlobalLogic의 리프 태그 목록 사용) */
	UPROPERTY(Category = "Region|NPC", EditDefaultsOnly, BlueprintReadOnly)
	TArray<FGameplayTag> NpcDesiredItemTypePool;
};
