/*****************************************************************//**
 * @file   BBMCombatManagerSubsystem.h
 * @brief  BBM(비트 배낭 상인) 1D 타일 라인 전투 및 턴 시뮬레이션 관리 월드 서브시스템 정의
 * @details 월드 수명 주기에 맞춰 1D 타일 라인 진형/시프트, 공격/방어도/상태이상 해결, 턴 시뮬레이션 및 비주얼 연출 재생을 총괄함
 * @date   2026-11-04
 *********************************************************************/

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Engine/TimerHandle.h"
#include "Combat/BBMCombatTypes.h"
#include "GameplayTagContainer.h"
#include "ActiveGameplayEffectHandle.h"
#include "BBMCombatManagerSubsystem.generated.h"

/* 독립 전방 선언 (상단에 단독 배치) */
class ABBMCombatantBase;
class ABBMPlayerMerchantBase;
class ABBMAICombatantBase;
class ABBM1DTileMapActor;
class UBBMEncounterSubsystem;
class UBBMItemEntry;
class UDISItemStack;

/* 전투 승리 델리게이트 (UsedEquipmentStorage 보관소 장비 목록 및 보상 아이템 PAD 목록 전달) */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FBBMOnCombatVictorySignature,
	const TArray<UDISItemStack*>&, UsedEquipment,
	const TArray<FPrimaryAssetId>&, RewardItemIds
);
DECLARE_MULTICAST_DELEGATE_TwoParams(
	FBBMOnCombatVictoryNativeSignature,
	const TArray<UDISItemStack*>&, /* UsedEquipment */
	const TArray<FPrimaryAssetId>& /* RewardItemIds */
);

/* 전투 패배 델리게이트 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FBBMOnCombatDefeatSignature);
DECLARE_MULTICAST_DELEGATE(FBBMOnCombatDefeatNativeSignature);

/* 턴 시뮬레이션 완료 델리게이트 (C++ 네이티브 바인딩용, 1턴 전체 계층형 연출 결과 전달) */
DECLARE_MULTICAST_DELEGATE_OneParam(
	FBBMOnTurnSimulationFinishedNativeSignature,
	const FBBMTurnVisualResult& /* TurnResult */
);

/* 타이머 기반 비주얼 연출 윈도우 스텝 통지 델리게이트 (BeatIndex == INDEX_NONE 시 턴 종료 상태이상/정리 단계) */
DECLARE_MULTICAST_DELEGATE_ThreeParams(
	FBBMOnVisualWindowStepNativeSignature,
	int32 /* BeatIndex */,
	EBBMVisualWindow /* VisualWindow */,
	const FBBMVisualWindowResult& /* WindowResult */
);

/* 타이머 기반 턴 비주얼 연출 완료 델리게이트 */
DECLARE_MULTICAST_DELEGATE(FBBMOnTurnVisualPlaybackFinishedNativeSignature);

/**
 * BBM 1D 타일 라인 전투 시뮬레이션·상태·연출 관리 월드 서브시스템
 */
UCLASS(meta = (DisplayName = "BBM Combat Manager Subsystem"))
class BBM_API UBBMCombatManagerSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

#if WITH_AUTOMATION_TESTS
	friend class FBBMCombatManagerTest;
	friend class FBBMCombatItemEffectLifecycleTest;
#endif

	/* 생성자 및 서브시스템 라이프사이클 */
public:
	UBBMCombatManagerSubsystem();

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/* 1. 전투 상태 초기화 및 1D 타일 라인 진형/배치 관리 */
public:
	/**
	 * 현재 진행 중인 비주얼 재생과 타일맵 레인 슬롯·비트 이펙트 핸들·보상 목록을 초기화함
	 */
	UFUNCTION(Category = "BBM|CombatManager", BlueprintCallable)
	void ResetCombatState();

	/**
	 * UBBMEncounterSubsystem이 구축한 1D 타일 맵 액터 및 인카운터 서브시스템 참조를 연결함
	 * @param InTileMapActor 레인 배치·이동·점등을 요청할 대상 1D 타일 맵 액터
	 * @param InEncounterSubsystem 스폰 액터 생명 주기를 관리하는 인카운터 서브시스템 (선택)
	 */
	UFUNCTION(Category = "BBM|CombatManager|Formation", BlueprintCallable)
	void SetEncounterContext(ABBM1DTileMapActor* InTileMapActor, UBBMEncounterSubsystem* InEncounterSubsystem = nullptr);

	/**
	 * 아군(플레이어) 및 적군(몬스터 목록)을 1D 타일 맵 액터의 레인에 초기 배치 요청함
	 * @param Merchant 플레이어 상인 (아군 레인 최전방 Index 0에 배치)
	 * @param Monsters 스폰된 몬스터 목록 (적군 레인 Index 0부터 순차 배치)
	 * @param InTileMapActor 배치를 요청할 대상 1D 타일 맵 액터 (nullptr 시 기존 연결된 BattleTileMapActor 사용)
	 */
	UFUNCTION(Category = "BBM|CombatManager|Formation", BlueprintCallable)
	void InitializeBattleFormation(ABBMPlayerMerchantBase* Merchant, const TArray<ABBMAICombatantBase*>& Monsters, ABBM1DTileMapActor* InTileMapActor = nullptr);

	/**
	 * 특정 레인의 타일 슬롯에 전투원 추가 (소환수 소환 또는 적 증원군)
	 * @param Lane 대상 진영 레인
	 * @param Combatant 추가할 전투원
	 * @param PreferredSlotIndex 희망 슬롯 인덱스 (-1이면 빈 슬롯 탐색 후 추가)
	 * @return 추가 성공 여부
	 */
	UFUNCTION(Category = "BBM|CombatManager|Formation", BlueprintCallable)
	bool AddCombatantToLane(EBBMCombatLane Lane, ABBMCombatantBase* Combatant, int32 PreferredSlotIndex = -1);

	/**
	 * 상대 팀 배열과 맞닿아 있는 첫 번째 최전방 객체 반환
	 * @param Lane 대상 진영 레인
	 * @param bLivingOnly 생존자만 필터링할지 여부 (기본값: false)
	 * @return 상대 팀과 맞닿아 있는 유효한 첫 번째 전투원 포인터 (없으면 nullptr)
	 */
	UFUNCTION(Category = "BBM|CombatManager|Formation", BlueprintCallable, BlueprintPure)
	ABBMCombatantBase* GetFrontlineCombatant(EBBMCombatLane Lane, bool bLivingOnly = false) const;

	/**
	 * 상대 팀 배열과 맞닿아 있는 첫 번째 생존 최전방 객체 반환
	 * @param Lane 대상 진영 레인
	 * @return 상대 팀과 맞닿아 있는 유효한 첫 번째 전투원 포인터 (없으면 nullptr)
	 */
	UFUNCTION(Category = "BBM|CombatManager|Formation", BlueprintCallable, BlueprintPure)
	ABBMCombatantBase* GetLivingFrontlineCombatant(EBBMCombatLane Lane) const;

	/**
	 * 특정 레인에서 모든 전투원 목록 반환
	 * @param Lane 대상 진영 레인
	 * @param bLivingOnly 생존자만 필터링할지 여부 (기본값: false)
	 * @return 전투원 포인터 배열
	 */
	UFUNCTION(Category = "BBM|CombatManager|Formation", BlueprintCallable, BlueprintPure)
	TArray<ABBMCombatantBase*> GetCombatantsInLane(EBBMCombatLane Lane, bool bLivingOnly = false) const;

	/**
	 * 특정 레인에서 살아있는 모든 전투원 목록 반환
	 * @param Lane 대상 진영 레인
	 * @return 생존 전투원 포인터 배열
	 */
	UFUNCTION(Category = "BBM|CombatManager|Formation", BlueprintCallable, BlueprintPure)
	TArray<ABBMCombatantBase*> GetLivingCombatantsInLane(EBBMCombatLane Lane) const;

	/**
	 * 양측 진영(Ally / Enemy)의 모든 전투원 목록 반환
	 * @param bLivingOnly 생존자만 필터링할지 여부 (기본값: false)
	 * @return 조건에 맞는 전투원 포인터 배열
	 */
	UFUNCTION(Category = "BBM|CombatManager|Formation", BlueprintCallable, BlueprintPure)
	TArray<ABBMCombatantBase*> GetAllCombatants(bool bLivingOnly = false) const;

	/**
	 * 양측 진영(Ally / Enemy)에서 살아있는 모든 전투원 목록 반환
	 * @return 생존 전투원 포인터 배열
	 */
	UFUNCTION(Category = "BBM|CombatManager|Formation", BlueprintCallable, BlueprintPure)
	TArray<ABBMCombatantBase*> GetAllLivingCombatants() const;

	/**
	 * 특정 레인의 1D 타일 슬롯들을 전진(Frontward) 또는 후퇴(Backward) 방향으로 N칸 시프트
	 * @param Lane 대상 진영 레인
	 * @param Direction 시프트 방향 (Frontward: 상대 쪽 밀착, Backward: 후퇴/넉백)
	 * @param StepCount 이동할 칸 수
	 */
	UFUNCTION(Category = "BBM|CombatManager|Formation", BlueprintCallable)
	void ShiftLane(EBBMCombatLane Lane, EBBMLaneShiftDirection Direction, int32 StepCount = 1);

	/**
	 * 특정 레인 내 두 슬롯의 위치를 교환
	 * @param Lane 대상 진영 레인
	 * @param SlotA 교환할 슬롯 A 인덱스
	 * @param SlotB 교환할 슬롯 B 인덱스
	 */
	UFUNCTION(Category = "BBM|CombatManager|Formation", BlueprintCallable)
	void SwapSlots(EBBMCombatLane Lane, int32 SlotA, int32 SlotB);

	/* 3. 공격 및 피해 처리 (Instant Attack) */
public:
	/**
	 * 특정 객체가 상대 단일 객체를 공격하는 데미지 해결 계산 및 전투 로그 기록
	 * 1단계: 패링 체크 (피해 0) -> 2단계: TurnArmor 차감 -> 3단계: Armor 차감 -> 4단계: Health 차감
	 * @param Instigator 공격 시전자
	 * @param Target 피격 대상
	 * @param BaseDamage 기본 피해량
	 * @param bTargetParrying 대상이 현재 패링 상태인지 여부
	 * @param OutCombatLogs 전투 로그 수집 맵
	 * @return 최종적으로 대상의 Health에 적용된 실제 피해량
	 */
	float ResolveAttack(ABBMCombatantBase* Instigator, ABBMCombatantBase* Target, float BaseDamage, bool bTargetParrying, TMap<TWeakObjectPtr<ABBMCombatantBase>, FBBMCombatantActionLog>& OutCombatLogs);

	/**
	 * 특정 객체가 상대 복수 객체를 동시 공격하는 광역 데미지 해결 계산 및 전투 로그 기록
	 * @param Instigator 공격 시전자
	 * @param Targets 피격 대상 목록
	 * @param BaseDamage 기본 피해량
	 * @param OutCombatLogs 전투 로그 수집 맵
	 * @return 각 대상의 Health에 적용된 실제 피해량 배열
	 */
	TArray<float> ResolveMultiAttack(ABBMCombatantBase* Instigator, const TArray<ABBMCombatantBase*>& Targets, float BaseDamage, TMap<TWeakObjectPtr<ABBMCombatantBase>, FBBMCombatantActionLog>& OutCombatLogs);

	/* 4. 방어도 증가 관리 (지속 방어도 vs 턴 방어도) */
public:
	/**
	 * 대상 객체의 지속 방어도(Armor) 증가 및 전투 로그 기록
	 * @param Target 대상 전투원
	 * @param Amount 증가할 방어도 수치
	 * @param OutCombatLogs 전투 로그 수집 맵
	 */
	void AddPersistentArmor(ABBMCombatantBase* Target, float Amount, TMap<TWeakObjectPtr<ABBMCombatantBase>, FBBMCombatantActionLog>& OutCombatLogs);

	/**
	 * 대상 객체의 턴 방어도(TurnArmor) 증가 및 전투 로그 기록
	 * @param Target 대상 전투원
	 * @param Amount 증가할 턴 방어도 수치
	 * @param OutCombatLogs 전투 로그 수집 맵
	 */
	void AddTurnArmor(ABBMCombatantBase* Target, float Amount, TMap<TWeakObjectPtr<ABBMCombatantBase>, FBBMCombatantActionLog>& OutCombatLogs);

	/* 5. GameplayTag 기반 상태이상 관리 */
public:
	/**
	 * 대상 객체에 상태이상 태그 스택을 추가 및 전투 로그 기록
	 * @param Target 대상 전투원
	 * @param StatusTag 상태이상 태그 (BBM.Status.Poison, BBM.Status.Burn 등)
	 * @param StacksToAdd 추가할 스택 수
	 * @param OutCombatLogs 전투 로그 수집 맵
	 */
	void ApplyStatusEffect(ABBMCombatantBase* Target, const FGameplayTag& StatusTag, int32 StacksToAdd, TMap<TWeakObjectPtr<ABBMCombatantBase>, FBBMCombatantActionLog>& OutCombatLogs);

	/**
	 * 대상 객체의 특정 상태이상 태그 현재 누적 스택 수 반환
	 * @param Target 대상 전투원
	 * @param StatusTag 상태이상 태그
	 * @return 현재 누적 스택 수 (없으면 0)
	 */
	UFUNCTION(Category = "BBM|CombatManager|Status", BlueprintCallable, BlueprintPure)
	int32 GetStatusStacks(const ABBMCombatantBase* Target, const FGameplayTag& StatusTag) const;

	/* 6. 기획 표준 턴 시뮬레이션, 리롤(1턴 휴식) 및 연출 파이프라인 */
public:
	/**
	 * 전투 시작 시점의 플레이어 배낭 아이템 초기 위치 스냅샷을 수동 갱신함
	 */
	UFUNCTION(Category = "BBM|CombatManager|Simulation", BlueprintCallable)
	void CapturePlayerInitialItemPositions();

	/**
	 * 현재 배낭 인벤토리 상태로 일반 턴을 실행할 수 있는지(최대 비트 내 사용 가능 아이템 존재 여부) 반환
	 */
	UFUNCTION(Category = "BBM|CombatManager|Simulation", BlueprintCallable, BlueprintPure)
	bool CanPlayerExecuteNormalTurn() const;

	/**
	 * 1턴(최대 MaxBeatsPerTurn비트) 동안의 전체 전투 교전을 시뮬레이션하고, UI 연출용 계층형 결과 패킷 반환
	 * @param OutTurnResult 각 비트 및 턴 종료 시점의 비주얼 윈도우별 스냅샷/로그 계층형 결과
	 * @return 턴 시뮬레이션 정상 완료 여부
	 */
	bool SimulateTurn(FBBMTurnVisualResult& OutTurnResult);

	/**
	 * 리롤(1턴 휴식) 턴을 시뮬레이션하고, 턴 종료 후 UsedItemStorage 내 사용 무기와 배낭 아이템을 전투 초기 위치로 복원함
	 * @param OutTurnResult 플레이어가 빈 시퀀스로 휴식하고 적군만 행동한 계층형 연출 결과 패킷
	 * @param OutFailedToRestoreWeapons 예외적으로 복원에 실패한 무기/아이템 스택 목록
	 * @return 리롤 턴 시뮬레이션 정상 완료 여부
	 */
	UFUNCTION(Category = "BBM|CombatManager|Simulation", BlueprintCallable)
	bool ExecuteRerollTurn(FBBMTurnVisualResult& OutTurnResult, TArray<UDISItemStack*>& OutFailedToRestoreWeapons);

	/* 7-1. 타이머 기반 비트·4윈도우 비주얼 연출 재생기 */
public:
	/**
	 * 시뮬레이션 결과(FBBMTurnVisualResult)를 GetVisualWindowDurationSeconds() 간격 타이머로 재생하며 3D 바닥 타일 누적 점등을 구동함
	 * @param InTurnResult 재생할 턴 시뮬레이션 결과 패킷
	 * @return 타이머 연출 시작 성공 여부
	 */
	UFUNCTION(Category = "BBM|CombatManager|Playback", BlueprintCallable)
	bool StartTurnVisualPlayback(const FBBMTurnVisualResult& InTurnResult);

	/**
	 * 진행 중인 턴 비주얼 연출 타이머를 중단하고 필요 시 3D 타일 점등을 일괄 소등함
	 * @param bClearLitTiles true 시 ActiveTileMapActor의 바닥 타일 점등을 즉시 초기화함
	 */
	UFUNCTION(Category = "BBM|CombatManager|Playback", BlueprintCallable)
	void StopTurnVisualPlayback(bool bClearLitTiles = true);

	/* 현재 타이머 기반 턴 비주얼 연출이 재생 중인지 여부 반환 */
	UFUNCTION(Category = "BBM|CombatManager|Playback", BlueprintCallable, BlueprintPure)
	bool IsVisualPlaybackActive() const { return bIsVisualPlaybackActive; }

	/* 8. 전투 보상 아이템 관리 */
public:
	/* 전투 승리 시 지급할 보상 아이템 PAD 목록 설정 */
	UFUNCTION(Category = "BBM|CombatManager|Reward", BlueprintCallable)
	void SetPendingRewardItems(const TArray<FPrimaryAssetId>& InRewardItemIds);

	/* 전투 승리 시 지급할 보상 아이템 PAD 추가 */
	UFUNCTION(Category = "BBM|CombatManager|Reward", BlueprintCallable)
	void AddPendingRewardItem(const FPrimaryAssetId& InRewardItemId);

	/* 현재 등록된 전투 승리 보상 아이템 PAD 목록 반환 */
	UFUNCTION(Category = "BBM|CombatManager|Reward", BlueprintCallable, BlueprintPure)
	const TArray<FPrimaryAssetId>& GetPendingRewardItems() const;

	/* 현재 등록된 전투 승리 보상 아이템 PAD 목록 초기화 */
	UFUNCTION(Category = "BBM|CombatManager|Reward", BlueprintCallable)
	void ClearPendingRewardItems();

	/* 델리게이트 이벤트 */
public:
	/* 승리 시 이벤트 디스패처 (블루프린트용) */
	UPROPERTY(Category = "BBM|CombatManager|Event", BlueprintAssignable)
	FBBMOnCombatVictorySignature OnCombatVictory;

	/* 승리 시 이벤트 디스패처 (C++ 네이티브 바인딩용) */
	FBBMOnCombatVictoryNativeSignature OnCombatVictoryNative;

	/* 패배 시 이벤트 디스패처 (블루프린트용) */
	UPROPERTY(Category = "BBM|CombatManager|Event", BlueprintAssignable)
	FBBMOnCombatDefeatSignature OnCombatDefeat;

	/* 패배 시 이벤트 디스패처 (C++ 네이티브 바인딩용) */
	FBBMOnCombatDefeatNativeSignature OnCombatDefeatNative;

	/* 턴 시뮬레이션 완료 디스패처 (C++ 네이티브 바인딩용, 1턴 전체 계층형 연출 결과 통지) */
	FBBMOnTurnSimulationFinishedNativeSignature OnTurnSimulationFinishedNative;

	/* 타이머 기반 연출 윈도우 스텝 디스패처 (C++ 네이티브 바인딩용) */
	FBBMOnVisualWindowStepNativeSignature OnVisualWindowStepNative;

	/* 타이머 기반 턴 비주얼 연출 완료 디스패처 (C++ 네이티브 바인딩용) */
	FBBMOnTurnVisualPlaybackFinishedNativeSignature OnTurnVisualPlaybackFinishedNative;

	/* 헬퍼 및 내부 관리 (단위 테스트는 friend class로 검증) */
protected:
	/* 특정 레인에서 전투원 제거 */
	bool RemoveCombatantFromLane(ABBMCombatantBase* Combatant);

	/* 특정 대상 객체의 턴 방어도(TurnArmor)를 0으로 리셋 및 전투 로그 기록 */
	void ClearTurnArmor(ABBMCombatantBase* Target, TMap<TWeakObjectPtr<ABBMCombatantBase>, FBBMCombatantActionLog>& OutCombatLogs);

	/* 전투에 참여 중인 모든 객체의 턴 방어도(TurnArmor)를 0으로 일괄 초기화 및 전투 로그 기록 */
	void ClearAllTurnArmors(TMap<TWeakObjectPtr<ABBMCombatantBase>, FBBMCombatantActionLog>& OutCombatLogs);

	/* 턴 종료 상태이상 틱 처리 및 윈도우 결과 기록 */
	void ProcessTurnEndStatusTicks(TMap<TWeakObjectPtr<ABBMCombatantBase>, FBBMCombatantActionLog>& OutCombatLogs);

	/* 비트 단위 아이템 GAS GameplayEffect 적용/제거 내부 헬퍼 */
	static bool ApplyItemGrantedEffects(ABBMCombatantBase* TargetCombatant, UBBMItemEntry* ItemEntry, TArray<FActiveGameplayEffectHandle>& OutHandles);
	static void RemoveItemGrantedEffects(ABBMCombatantBase* TargetCombatant, const TArray<FActiveGameplayEffectHandle>& InHandles);

	/* 전투원 사망 시 공통 정리 처리 및 승패 검사·후속 처리 */
	void HandleCombatantDeath(ABBMCombatantBase* DeadCombatant);
	bool CheckBattleOutcome(bool& bOutCombatEnded, bool& bOutPlayerVictory);
	void ProcessBattleOutcome(bool bVictory);

	/* 일반 턴과 리롤 턴이 공유하는 단일 턴 시뮬레이션 실행 파이프라인 */
	bool ExecuteTurnSimulation(FBBMTurnVisualResult& OutTurnResult, bool bInIsRerollTurn, TArray<UDISItemStack*>* OutFailedToRestoreWeapons = nullptr);

	/* 현재 활성 플레이어 상인 인스턴스 탐색 (AllyLane 순회) */
	ABBMPlayerMerchantBase* FindActivePlayerMerchant() const;

	/* UsedItemStorage 무기 및 현재 배낭 아이템을 전투 시작 시 기록된 초기 위치로 일괄 복원 */
	int32 RestorePlayerWeaponsAndInventoryToInitialPositions(TArray<UDISItemStack*>* OutFailedToRestoreWeapons = nullptr);

	/* 타이머 틱마다 1개 비주얼 윈도우를 순차 진행시키고 3D 바닥 타일 누적 점등을 동기화함 */
	void AdvanceVisualPlaybackStep();

	/* 비트 시작 시 Effect Range 적용 및 Anim Layer 전환 태그 수집 */
	void ProcessBeatStart(int32 BeatIndex, TMap<TWeakObjectPtr<ABBMCombatantBase>, FGameplayTag>& OutStartAnimLayers);

	/* 비트 종료 시 Effect Range 해제 및 Anim Layer 해제 태그 수집 */
	void ProcessBeatEnd(int32 BeatIndex, TMap<TWeakObjectPtr<ABBMCombatantBase>, FGameplayTag>& OutEndAnimLayers);

	/* 특정 비트 및 특정 카테고리의 전투원 액션 실행 및 윈도우 결과 기록 */
	void ExecuteCombatantsActionForCategory(EBBMCombatLane Lane, int32 BeatIndex, EBBMActionCategory Category, EBBMVisualWindow Window, FBBMVisualWindowResult& InOutWindowResult);

	/* 체력이 0 이하인 전투원 검사 및 사망 처리 수행 (순수 논리 정리만 수행) */
	void CheckAndProcessDeadCombatants();

	/* 내부 프로퍼티 */
protected:
	/* 레인 배치·이동·제거 및 바닥 타일 점등을 요청할 1D 타일 맵 액터 약참조 (소유·생명주기는 UBBMEncounterSubsystem이 관리) */
	UPROPERTY(Transient)
	TWeakObjectPtr<ABBM1DTileMapActor> BattleTileMapActor;

	/* 인카운터 액터 추가·제거 생명 주기 요청 대상 서브시스템 약참조 */
	UPROPERTY(Transient)
	TWeakObjectPtr<UBBMEncounterSubsystem> EncounterSubsystemRef;

	/* 비트 진행 중 각 전투원에 부여된 Active Effect 핸들 관리 */
	TMap<TWeakObjectPtr<ABBMCombatantBase>, TArray<FActiveGameplayEffectHandle>> ActiveBeatRangeHandles;

	/* 전투 승리 시 전달할 보상 아이템 PrimaryAssetId 목록 */
	UPROPERTY(Category = "BBM|CombatManager|Reward", VisibleAnywhere, BlueprintReadWrite)
	TArray<FPrimaryAssetId> PendingRewardItemIds;

	/* 타이머 기반 비주얼 연출 재생용 캐시 패킷 및 상태 */
	UPROPERTY(Transient)
	FBBMTurnVisualResult CachedPlaybackTurnResult;

	/* 비주얼 연출 순차 재생 타이머 핸들 */
	FTimerHandle VisualPlaybackTimerHandle;

	/* 현재 비주얼 연출 타이머 활성 상태 */
	bool bIsVisualPlaybackActive = false;

	/* 현재 재생 중인 비트 결과 인덱스 (BeatResults.Num() 이상은 턴 종료 단계) */
	int32 CurrentPlaybackBeatIndex = 0;

	/* 현재 재생 중인 비트 내 윈도우 결과 인덱스 */
	int32 CurrentPlaybackWindowIndex = 0;
};
