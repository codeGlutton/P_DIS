/*****************************************************************//**
 * @file   BBMGlobalLogic.h
 * @brief  BBM(비트 배낭 상인) 전역 로직 서브오브젝트 클래스
 * @date   2026-10-28
 *********************************************************************/

#pragma once

#include "CoreMinimal.h"
#include "Global/DISGlobalLogic.h"
#include "Item/BBMItemGroupTypes.h"
#include "Item/BBMItemProfileTypes.h"
#include "UObject/ObjectKey.h"
#include "BBMGlobalLogic.generated.h"

/* 독립 전방 선언 (상단에 단독 배치) */
class UBBMGlobalDefinition;

/**
 * BBM(비트 배낭 상인) 전용 전역 로직 서브오브젝트
 * 기본 DIS 전역 로직 외에 아이템 그룹 프로파일 레지스트리를 추가 관리함
 */
UCLASS(Blueprintable, BlueprintType, DisplayName = "BBM Global Logic")
class BBM_API UBBMGlobalLogic : public UDISGlobalLogic
{
	GENERATED_BODY()

public:
	UBBMGlobalLogic();

	/* 라이프사이클 */
public:
	virtual void Deinitialize() override;

	/* 아이템 타입 및 희귀도 기본값 쿼리 */
public:
	/* 아이템 타입 태그에 해석된 BBM 전투 사용 규칙 반환 (미지정 시 기본값 Unlimited 반환) */
	UFUNCTION(Category = "BBM|Item", BlueprintCallable, BlueprintPure)
	EBBMItemUsageRule GetItemUsageRule(const FGameplayTag& ItemTypeTag) const;

	/* 등록된 아이템 타입 중 부모 태그를 제외한 최종 자식(Leaf) 태그 목록 반환 */
	UFUNCTION(Category = "BBM|Item", BlueprintCallable, BlueprintPure)
	TArray<FGameplayTag> GetLeafItemTypeTags() const;

	/* 아이템 그룹 프로파일 동적 등록 및 해제 */
public:
	/* 아이템 그룹 프로파일 등록 */
	UFUNCTION(Category = "BBM|Item|Group", BlueprintCallable)
	bool RegisterItemGroupProfile(const FGameplayTag& GroupTag, const FBBMItemGroupProfile& Profile);

	/* 아이템 그룹 프로파일 해제 */
	UFUNCTION(Category = "BBM|Item|Group", BlueprintCallable)
	bool UnregisterItemGroupProfile(const FGameplayTag& GroupTag);

	/* 아이템 그룹 프로파일 조회 */
	UFUNCTION(Category = "BBM|Item|Group", BlueprintCallable, BlueprintPure)
	const FBBMItemGroupProfile& GetItemGroupProfile(const FGameplayTag& GroupTag) const;

	/* 특정 그룹 태그의 프로파일 등록 여부 확인 */
	UFUNCTION(Category = "BBM|Item|Group", BlueprintCallable, BlueprintPure)
	bool HasItemGroupProfile(const FGameplayTag& GroupTag) const;

	/* UBBMGlobalDefinition 에셋 내 그룹 프로파일 및 로딩 팁 일괄 등록·해제 */
public:
	/* UBBMGlobalDefinition 에셋 내 그룹 프로파일 및 로딩 팁 일괄 등록 */
	UFUNCTION(Category = "BBM|Global", BlueprintCallable)
	bool RegisterBBMGlobalDefinition(const UBBMGlobalDefinition* BBMDefinition);

	/* UBBMGlobalDefinition 에셋 내 그룹 프로파일 및 로딩 팁 일괄 해제 */
	UFUNCTION(Category = "BBM|Global", BlueprintCallable)
	bool UnregisterBBMGlobalDefinition(const UBBMGlobalDefinition* BBMDefinition);

	/* 로딩 팁 조회 API */
public:
	/* 현재 등록된 모든 로딩 팁 배열 반환 */
	UFUNCTION(Category = "BBM|Global|Loading", BlueprintCallable, BlueprintPure)
	const TArray<FText>& GetLoadingTips() const { return RegisteredLoadingTips; }

	/* 등록된 로딩 팁 중 하나를 무작위로 반환 (없으면 빈 텍스트 반환) */
	UFUNCTION(Category = "BBM|Global|Loading", BlueprintCallable, BlueprintPure)
	FText GetRandomLoadingTip() const;

	/* 내부 헬퍼 */
protected:
	/* 그룹별 팁 맵을 기반으로 평탄화된 RegisteredLoadingTips 캐시를 재구성함 */
	void RebuildRegisteredLoadingTips();

	/* 프로파일 및 팁 보관 데이터 */
protected:
	/* 런타임에 동적으로 등록된 아이템 그룹 프로파일 맵 */
	UPROPERTY(Transient)
	TMap<FGameplayTag, FBBMItemGroupProfile> RegisteredItemGroupProfiles;

	/* 미등록 시 반환할 기본 폴백 프로파일 */
	UPROPERTY(Transient)
	FBBMItemGroupProfile FallbackGroupProfile;

	/* 현재 등록된 모든 DLC/전역 정의의 로딩 팁 평탄화 캐시 */
	UPROPERTY(Transient)
	TArray<FText> RegisteredLoadingTips;

	/* Definition 에셋 키 단위로 추적하는 로딩 팁 그룹 맵 (중복 등록 방지 및 DLC 해제용) */
	TMap<TObjectKey<const UBBMGlobalDefinition>, TArray<FText>> RegisteredLoadingTipGroups;
};
