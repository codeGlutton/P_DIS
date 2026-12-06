/*****************************************************************//**
 * @file   BBMRailActorDefinition.h
 * @brief  BBM(비트 배낭 상인) 1D 타일 레인 배치 가능 액터 공통 정적 정의 베이스 클래스
 * @details 전투원·보물 상자·이벤트 NPC 정의 에셋의 공통 부모로서 표시 이름과 스폰 대상 액터 클래스(IBBMRailActorInterface 구현 필수)를 관리함
 * @date   2026-12-06
 *********************************************************************/

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "BBMRailActorDefinition.generated.h"

/* 독립 전방 선언 (상단에 단독 배치) */
class AActor;
class FDataValidationContext;

/**
 * 1D 타일 레인 위에 스폰 가능한 액터 정적 정의 공통 추상 베이스 클래스
 */
UCLASS(Abstract, BlueprintType, Const, meta = (DisplayName = "BBM Rail Actor Definition"))
class BBM_API UBBMRailActorDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

	/* 생성자 */
public:
	UBBMRailActorDefinition();

#if WITH_EDITOR
	/* 에디터 데이터 유효성 검사 */
public:
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif

	/* Getter 헬퍼 */
public:
	/* UI 및 인게임 표기용 액터 이름 반환 */
	UFUNCTION(Category = "RailActor", BlueprintCallable, BlueprintPure)
	const FText& GetDisplayName() const;

	/* 월드에 스폰할 레일 액터 클래스(IBBMRailActorInterface 구현) 반환 */
	UFUNCTION(Category = "RailActor|Spawn", BlueprintCallable, BlueprintPure)
	TSoftClassPtr<AActor> GetActorClass() const;

	/* 공통 정적 프로퍼티 */
public:
	/* UI 및 인게임 표기용 이름 */
	UPROPERTY(Category = "RailActor", EditDefaultsOnly, BlueprintReadOnly)
	FText DisplayName;

	/* 월드에 스폰할 액터 클래스 (IBBMRailActorInterface 구현 액터만 선택 허용) */
	UPROPERTY(Category = "RailActor|Spawn", EditDefaultsOnly, BlueprintReadOnly, meta = (AssetBundles = "World", MustImplement = "/Script/BBM.BBMRailActorInterface"))
	TSoftClassPtr<AActor> ActorClass;
};
