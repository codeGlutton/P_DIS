/*****************************************************************//**
 * @file   BBMChestDefinition.h
 * @brief  BBM(비트 배낭 상인) 보물 상자 정적 정의 데이터 에셋 클래스 정의
 * @date   2026-12-06
 *********************************************************************/

#pragma once

#include "CoreMinimal.h"
#include "Stage/BBMRailActorDefinition.h"
#include "Stage/BBMStageTypes.h"
#include "BBMChestDefinition.generated.h"

/**
 * BBM 보물 상자 에셋 식별자 네임스페이스
 */
namespace BBMPrimaryAssetTypes
{
	/* BBM 보물 상자 정의 에셋 식별자 ("BBMChest") */
	constexpr const TCHAR* Chest = TEXT("BBMChest");
}

/**
 * BBM 보물 상자 정적 정의 데이터 에셋 클래스
 */
UCLASS(BlueprintType, Const, meta = (DisplayName = "BBM Chest Definition"))
class BBM_API UBBMChestDefinition : public UBBMRailActorDefinition
{
	GENERATED_BODY()

	/* 생성자 */
public:
	UBBMChestDefinition();

	/* PrimaryAssetId 오버라이드 */
public:
	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

	/* Getter 헬퍼 */
public:
	/* 지역 ItemPools(Hidden) 기본 풀을 대체할 커스텀 아이템 풀 오버라이드 설정 반환 */
	const FBBMItemPoolOverride& GetItemPoolOverride() const { return ItemPoolOverride; }

	/* 상자 아이템 프로퍼티 */
public:
	/* 보물 상자 등장 아이템 풀 오버라이드 설정 (비활성 시 지역 ItemPools(Hidden) 사용, Optional 번들 분리) */
	UPROPERTY(Category = "Chest|Items", EditDefaultsOnly, BlueprintReadOnly, meta = (AssetBundles = "Optional"))
	FBBMItemPoolOverride ItemPoolOverride;
};
