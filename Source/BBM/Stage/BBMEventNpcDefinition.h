/*****************************************************************//**
 * @file   BBMEventNpcDefinition.h
 * @brief  BBM(비트 배낭 상인) 이벤트 NPC 정적 정의 데이터 에셋 클래스 정의
 * @date   2026-12-06
 *********************************************************************/

#pragma once

#include "CoreMinimal.h"
#include "Stage/BBMRailActorDefinition.h"
#include "Stage/BBMStageTypes.h"
#include "BBMEventNpcDefinition.generated.h"

/**
 * BBM 이벤트 NPC 에셋 식별자 네임스페이스
 */
namespace BBMPrimaryAssetTypes
{
	/* BBM 이벤트 NPC 정의 에셋 식별자 ("BBMEventNpc") */
	constexpr const TCHAR* EventNpc = TEXT("BBMEventNpc");
}

/**
 * BBM 이벤트 NPC 정적 정의 데이터 에셋 클래스
 */
UCLASS(BlueprintType, Const, meta = (DisplayName = "BBM Event NPC Definition"))
class BBM_API UBBMEventNpcDefinition : public UBBMRailActorDefinition
{
	GENERATED_BODY()

	/* 생성자 */
public:
	UBBMEventNpcDefinition();

	/* PrimaryAssetId 오버라이드 */
public:
	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

	/* Getter 헬퍼 */
public:
	/* 지역 ItemPools(External) 기본 풀을 대체할 커스텀 아이템 풀 오버라이드 설정 반환 */
	const FBBMItemPoolOverride& GetItemPoolOverride() const { return ItemPoolOverride; }

	/* 이벤트 NPC 아이템 프로퍼티 */
public:
	/* 용사가 소지·제시할 아이템 풀 오버라이드 설정 (비활성 시 지역 ItemPools(External) 사용, Optional 번들 분리) */
	UPROPERTY(Category = "EventNpc|Items", EditDefaultsOnly, BlueprintReadOnly, meta = (AssetBundles = "Optional"))
	FBBMItemPoolOverride ItemPoolOverride;
};
