/*****************************************************************//**
 * @file   BBMPlayerMerchantBase.h
 * @brief  BBM(비트 배낭 상인) 플레이어 상인 베이스 폰 클래스 정의
 * @details 주인공 상인 캐릭터의 기본 골격을 정의하며 배낭 인벤토리 컴포넌트(UBBMInventoryComponent) 및 플레이어 정적 정의를 관리함
 * @date   2026-11-03
 *********************************************************************/

#pragma once

#include "CoreMinimal.h"
#include "Combat/Pawn/BBMCombatantBase.h"
#include "BBMPlayerMerchantBase.generated.h"

/* 독립 전방 선언 (상단에 단독 배치) */
class UBBMInventoryComponent;
class UBBMInventory;
class UBBMPlayerCharacterDefinition;
class UBBMRunSaveGame;

/**
 * BBM 플레이어 상인 베이스 폰 클래스
 * 비트 배낭 상인의 주인공 캐릭터 클래스로, 배낭 인벤토리 래퍼 컴포넌트를 소유하고 플레이어 전용 정의(UBBMPlayerCharacterDefinition)를 기반으로 초기화됨
 */
UCLASS(BlueprintType, Blueprintable, meta = (DisplayName = "BBM Player Merchant Base"))
class BBM_API ABBMPlayerMerchantBase : public ABBMCombatantBase
{
	GENERATED_BODY()

	/* 생성자 */
public:
	ABBMPlayerMerchantBase();

	/* ABBMCombatantBase 가상 함수 오버라이드 */
public:
	virtual void InitializeFromDefinition_Implementation() override;

	/* 이번 턴에 실행할 최대 비트 행동 시퀀스 갱신 (인벤토리 기반 합성 후 캐시 저장) */
	virtual void UpdateBeatSequence() override;

	/* 이번 턴에 실행할 최대 비트 행동 시퀀스 반환 (캐시된 시퀀스 반환) */
	virtual const FBBMBeatSequence& GetCurrentBeatSequence() const override;

	/* 비트 행동 시퀀스 생성, 초기화 및 캐시 관리 */
public:
	/**
	 * 소유한 배낭 인벤토리의 ExtractionOrder에 따라 정렬된 아이템들을 순차 누적하여 이번 턴 행동 시퀀스를 합성하고 캐시를 갱신
	 * @return 누적 합성되어 캐시된 행동 시퀀스 (최대 비트 초과 분은 자동 오버플로우 제외)
	 */
	UFUNCTION(Category = "BBM|Beat", BlueprintCallable)
	FBBMBeatSequence GenerateBeatSequenceFromInventory();

	/**
	 * 리롤(1턴 휴식) 등을 위해 이번 턴 플레이어 행동 시퀀스를 빈 비트 시퀀스로 초기화함
	 */
	UFUNCTION(Category = "BBM|Beat", BlueprintCallable)
	void ClearBeatSequence();

	/**
	 * 현재 배낭 인벤토리에 최대 비트 수 이내에서 실행 가능한 전투 아이템이 1개 이상 있는지 확인함
	 */
	UFUNCTION(Category = "BBM|Beat", BlueprintCallable, BlueprintPure)
	bool HasUsableCombatItemsInInventory() const;

	/* 인벤토리 및 플레이어 정의 접근자 */
public:
	/* 배낭 인벤토리 래퍼 컴포넌트 반환 */
	UFUNCTION(Category = "BBM|Inventory", BlueprintCallable, BlueprintPure)
	UBBMInventoryComponent* GetInventoryComponent() const;

	/* 래퍼 컴포넌트 내 실제 배낭 인벤토리 런타임 인스턴스 반환 */
	UFUNCTION(Category = "BBM|Inventory", BlueprintCallable, BlueprintPure)
	UBBMInventory* GetInventory() const;

	/* 플레이어 전용 정적 정의 에셋(UBBMPlayerCharacterDefinition) 반환 */
	UFUNCTION(Category = "BBM|Character", BlueprintCallable, BlueprintPure)
	const UBBMPlayerCharacterDefinition* GetPlayerCharacterDefinition() const;

	/* 인벤토리 초기화 실행 */
public:
	/* 소유한 CombatantDefinition으로부터 인벤토리 정의를 추출하여 인벤토리 컴포넌트 초기화 */
	UFUNCTION(Category = "BBM|Inventory", BlueprintCallable)
	void InitializeInventoryFromDefinition();

	/* 골드(재화) 관리 */
public:
	/* 플레이어 소지 골드 반환 */
	UFUNCTION(Category = "BBM|Gold", BlueprintCallable, BlueprintPure)
	int32 GetGold() const;

	/* 플레이어 소지 골드 직접 설정 */
	UFUNCTION(Category = "BBM|Gold", BlueprintCallable)
	void SetGold(int32 InGold);

	/* 플레이어 소지 골드 증감 */
	UFUNCTION(Category = "BBM|Gold", BlueprintCallable)
	void AddGold(int32 InAmount);

	/* 세이브 데이터 복원 */
public:
	/**
	 * 런 세이브 데이터(UBBMRunSaveGame)를 바탕으로 체력, 골드, 배낭 인벤토리 슬롯 및 보관 장비를 복원
	 * @param RunData 복원할 런 세이브 데이터 객체
	 * @return 복원 성공 여부
	 */
	UFUNCTION(Category = "BBM|Save", BlueprintCallable)
	bool ApplyRunSaveData(const UBBMRunSaveGame* RunData);

	/* 컴포넌트 및 프로퍼티 */
protected:
	/* 플레이어 전용 배낭 인벤토리 래퍼 컴포넌트 */
	UPROPERTY(Category = "BBM|Inventory", VisibleAnywhere, BlueprintReadOnly)
	TObjectPtr<UBBMInventoryComponent> InventoryComponent;

	/* 플레이어 소지 골드 */
	UPROPERTY(Category = "BBM|Gold", VisibleAnywhere, BlueprintReadOnly)
	int32 CurrentGold;
};
