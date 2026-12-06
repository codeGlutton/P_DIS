/*****************************************************************//**
 * @file   BBMRailActorInterface.h
 * @brief  BBM(비트 배낭 상인) 1D 타일 레인 배치 가능 액터 공용 인터페이스 정의
 * @details 전투원, 보물 상자, 이벤트 NPC 등 1D 레인 위에 스폰·배치·해제되는 모든 액터의 정적 정의 주입 및 레인 위치/디졸브 규약을 제공함
 * @date   2026-12-06
 *********************************************************************/

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "BBMRailActorInterface.generated.h"

/* 독립 전방 선언 (상단에 단독 배치) */
class UBBMRailActorDefinition;

UINTERFACE(BlueprintType, Blueprintable, meta = (DisplayName = "BBM Rail Actor Interface"))
class BBM_API UBBMRailActorInterface : public UInterface
{
	GENERATED_BODY()
};

/**
 * 1D 타일 레인 배치 가능 액터 공용 인터페이스
 * 정적 정의 주입·초기화, 레인 인덱스 관리 및 퇴장 디졸브 연출 훅을 정의함
 */
class BBM_API IBBMRailActorInterface
{
	GENERATED_BODY()

	/* 레인 배치 가능 액터 공용 규약 */
public:
	/* 정적 정의 에셋을 주입하고 필요 시 즉시 초기화를 동기화함 */
	UFUNCTION(Category = "BBM|RailActor", BlueprintCallable, BlueprintNativeEvent)
	void SetRailActorDefinition(const UBBMRailActorDefinition* InDefinition);

	/* 보유 중인 정적 정의 에셋 기반으로 액터 상태를 초기화함 */
	UFUNCTION(Category = "BBM|RailActor", BlueprintCallable, BlueprintNativeEvent)
	void InitializeFromDefinition();

	/* 1D 타일 레인 내 현재 슬롯 인덱스 반환 */
	UFUNCTION(Category = "BBM|RailActor", BlueprintCallable, BlueprintNativeEvent)
	int32 GetLaneIndex() const;

	/* 1D 타일 레인 내 슬롯 인덱스 설정 */
	UFUNCTION(Category = "BBM|RailActor", BlueprintCallable, BlueprintNativeEvent)
	void SetLaneIndex(int32 InLaneIndex);

	/* 퇴장·사망·해제 시 디졸브(Dissolve) 연출 시작 */
	UFUNCTION(Category = "BBM|RailActor", BlueprintCallable, BlueprintNativeEvent)
	void StartDissolve();
};
