/*****************************************************************//**
 * @file   BBMChestActorBase.h
 * @brief  BBM(비트 배낭 상인) 보물 상자 액터 베이스 클래스 정의
 * @details 보물 만남(Treasure Encounter)에서 1D 타일 레인 위에 생성될 보물 상자 액터의 공통 기반이며 IBBMRailActorInterface를 구현함
 * @date   2026-11-03
 *********************************************************************/

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Stage/BBMRailActorInterface.h"
#include "BBMChestActorBase.generated.h"

/* 독립 전방 선언 (상단에 단독 배치) */
class UStaticMeshComponent;
class UBBMChestDefinition;
class UBBMRailActorDefinition;

/**
 * BBM 보물 상자 베이스 액터 클래스
 * 보물 만남 룸 진입 시 레인 위에 스폰되어 플레이어와의 상호작용 및 전리품(아이템/골드) 지급을 처리함
 */
UCLASS(Blueprintable, meta = (DisplayName = "BBM Chest Actor Base"))
class BBM_API ABBMChestActorBase : public AActor, public IBBMRailActorInterface
{
	GENERATED_BODY()

	/* 생성자 및 라이프사이클 */
public:
	ABBMChestActorBase();

	virtual void PostInitializeComponents() override;
	virtual void BeginPlay() override;

	/* IBBMRailActorInterface 구현 */
public:
	virtual void SetRailActorDefinition_Implementation(const UBBMRailActorDefinition* InDefinition) override;
	virtual void InitializeFromDefinition_Implementation() override;
	virtual int32 GetLaneIndex_Implementation() const override;
	virtual void SetLaneIndex_Implementation(int32 InLaneIndex) override;
	virtual void StartDissolve_Implementation() override;

	/* 정적 정의 및 컴포넌트 접근자 */
public:
	/* 보물 상자 정적 정의 에셋 반환 */
	UFUNCTION(Category = "BBM|Chest", BlueprintCallable, BlueprintPure)
	const UBBMChestDefinition* GetChestDefinition() const;

	/* 스태틱 메시 컴포넌트 반환 */
	UFUNCTION(Category = "BBM|Chest", BlueprintCallable, BlueprintPure)
	UStaticMeshComponent* GetMeshComponent() const;

	/* 컴포넌트 및 상태 프로퍼티 */
protected:
	/* 보물 상자 외형 스태틱 메시 컴포넌트 (루트) */
	UPROPERTY(Category = "Components", VisibleAnywhere, BlueprintReadOnly, meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStaticMeshComponent> MeshComponent;

	/* 보물 상자 정적 정의 에셋 */
	UPROPERTY(Category = "BBM|Chest", EditAnywhere, BlueprintReadWrite, meta = (ExposeOnSpawn = "true", AssetBundles = "Data"))
	TObjectPtr<const UBBMChestDefinition> ChestDefinition;

	/* 1D 타일 레인 배치 인덱스 */
	UPROPERTY(Category = "BBM|Chest|Formation", EditAnywhere, BlueprintReadWrite)
	int32 LaneIndex;
};
