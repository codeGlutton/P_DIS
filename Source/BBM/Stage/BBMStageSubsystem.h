/*****************************************************************//**
 * @file   BBMStageSubsystem.h
 * @brief  BBM(비트 배낭 상인) 5회 만남 및 지역(Region) 진행 총괄 서브시스템 클래스 정의
 * @details 런 진행 라이프사이클, 5회 만남 큐, WorldSettings 스폰 포인트 연동 및 Loading UI/비동기 저장 트랜지션을 총괄함
 * @date   2026-11-03
 *********************************************************************/

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Stage/BBMStageTypes.h"
#include "BBMStageSubsystem.generated.h"

/* 독립 전방 선언 (상단에 단독 배치) */
class UBBMRegionDefinition;
class UBBMEncounterDefinition;
class UBBMPlayerCharacterDefinition;
class UBBMRunSaveGame;
struct FStreamableHandle;

/* 델리게이트 선언 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FBBMOnEncounterChangedSignature, const UBBMEncounterDefinition*, NewEncounter);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FBBMOnRegionCompletedSignature, const UBBMRegionDefinition*, ClearedRegion);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FBBMOnStageTransitionEventSignature);

/**
 * 2단계 맵·인카운터 전환 파이프라인에서 커밋 전까지 보류되는 전환 목표 및 진행 상태
 */
USTRUCT()
struct FBBMPendingStageTransition
{
	GENERATED_BODY()

	/* 초기화 헬퍼 */
public:
	void Reset();

	/* 전환 상태 및 목표 데이터 */
public:
	/* 현재 Pending 전환 활성화 여부 */
	UPROPERTY(Transient)
	bool bIsActive = false;

	/* 주 프리로드(캐릭터/대상 지역/대상 인카운터) 완료 여부 */
	UPROPERTY(Transient)
	bool bHasMainPreloadCompleted = false;

	/* 다음 분기 지역 UI 번들 프리로드 완료 여부 */
	UPROPERTY(Transient)
	bool bHasNextRegionsUIPreloadCompleted = false;

	/* 모든 비동기 프리로드 완료 여부 */
	UPROPERTY(Transient)
	bool bHasPreloadCompleted = false;

	/* 프리로드 완료 및 지연 카운트 0 충족 후 준비 완료 알림 발송 여부 */
	UPROPERTY(Transient)
	bool bIsPrepared = false;

	/* 지역 변동이 포함되어 지역 에셋/월드 번들 프리로드가 필요한지 여부 */
	UPROPERTY(Transient)
	bool bIsRegionChanging = false;

	/* 커밋 시 StageRngStream을 PendingRngStream으로 갱신할지 여부 */
	UPROPERTY(Transient)
	bool bHasPendingRngStream = false;

	/* ContinueSavedRun 등에서 지역 정의 로드 후 1회 추가 인카운터 프리로드를 체이닝했는지 여부 */
	UPROPERTY(Transient)
	bool bHasChainedEncounterPreload = false;

	/* 커밋 시 적용할 목표 플레이어 캐릭터 정의 (유지 시 nullptr) */
	UPROPERTY(Transient)
	TObjectPtr<const UBBMPlayerCharacterDefinition> TargetPlayerDefinition = nullptr;

	/* 커밋 시 적용할 목표 지역 정의 */
	UPROPERTY(Transient)
	TObjectPtr<const UBBMRegionDefinition> TargetRegion = nullptr;

	/* 저장 복원 등 ID 기반 비동기 로드 시 사용할 플레이어 캐릭터 에셋 ID */
	UPROPERTY(Transient)
	FPrimaryAssetId TargetPlayerId;

	/* 지역 번들 프리로드 및 저장 복원 시 사용할 지역 에셋 ID */
	UPROPERTY(Transient)
	FPrimaryAssetId TargetRegionId;

	/* 커밋 후 진입할 목표 만남 번호 (1 ~ 5) */
	UPROPERTY(Transient)
	int32 TargetEncounterIndex = 0;

	/* 커밋 시 반영할 지역 5회 만남 계획 엔트리 목록 */
	UPROPERTY(Transient)
	TArray<FBBMPlannedEncounter> PendingPlannedEncounters;

	/* 커밋 시 반영할 난수 스트림 상태 */
	UPROPERTY(Transient)
	FRandomStream PendingRngStream;
};

/**
 * BBM 5회 만남 및 지역 진행 총괄 서브시스템
 * 포켓로그 스타일의 5회 만남 순회, 방 전환 및 레벨 스폰 세팅 적용, 비동기 세이브 연동을 관리함
 */
UCLASS(meta = (DisplayName = "BBM Stage Subsystem"))
class BBM_API UBBMStageSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

	/* 생성자 및 라이프사이클 */
public:
	UBBMStageSubsystem();

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/* 런 진입 및 유저 상호작용 */
public:
	/**
	 * 플레이어 캐릭터 정의를 바탕으로 신규 런 전환을 준비함 (사전에 UBBMGameDataSubsystem::ResetAndInitializeNewRun 호출을 전제)
	 * @param PlayerDef 플레이어 상인 캐릭터 정적 정의 에셋 (StartRegionDefinition 포함)
	 * @return 전환 파이프라인 시작 성공 여부
	 */
	UFUNCTION(Category = "BBM|Stage", BlueprintCallable)
	bool StartNewRun(const UBBMPlayerCharacterDefinition* PlayerDef);

	/**
	 * 외부에서 전달받은 런 세이브 데이터를 복원하여 저장된 지역·인카운터로의 2단계 전환을 시작함
	 * @param InRunSaveData 외부에서 조회해 전달한 런 세이브 데이터 (UBBMGameDataSubsystem 직접 참조 배제)
	 * @return 전환 파이프라인 시작 성공 여부
	 */
	UFUNCTION(Category = "BBM|Stage", BlueprintCallable)
	bool ContinueSavedRun(const UBBMRunSaveGame* InRunSaveData);

	/**
	 * 현재 만남을 완료하고 다음 만남(2~5) 전환을 시작하거나 5회차 완료 시 지역 클리어 이벤트를 발송함
	 */
	UFUNCTION(Category = "BBM|Stage", BlueprintCallable)
	bool AdvanceToNextEncounter();

	/**
	 * 유저가 선택한 다음 지역의 1번 만남으로 2단계 전환을 시작함
	 * @param InChosenRegion 유저가 선택한 다음 지역 정의 에셋
	 * @return 전환 파이프라인 시작 성공 여부
	 */
	UFUNCTION(Category = "BBM|Stage", BlueprintCallable)
	bool SelectNextRegion(const UBBMRegionDefinition* InChosenRegion);

	/* 전환 처리 */
public:
	/**
	 * 준비 완료(OnTransitionPrepared)된 Pending 전환을 실제 확정하고 레벨 이동 또는 인카운터 적용을 수행함
	 * @return 커밋 실행 성공 여부 (Pending/Prepared 미충족 시 false)
	 */
	UFUNCTION(Category = "BBM|Stage|Transition", BlueprintCallable)
	bool CommitTransition();

	/**
	 * 현재 진행 중이거나 커밋 대기 중인 Pending 전환 및 프리로드 핸들을 취소·초기화함
	 */
	UFUNCTION(Category = "BBM|Stage|Transition", BlueprintCallable)
	void CancelPendingTransition();

	/**
	 * 전환 준비 완료 알림(OnTransitionPrepared)을 보류할 외부 지연 카운트를 1 증가시킴
	 * @return 증가 후 현재 지연 카운트
	 */
	UFUNCTION(Category = "BBM|Stage|Transition", BlueprintCallable)
	int32 IncrementTransitionPreparationDelay();

	/**
	 * 외부 지연 카운트를 1 감소시키고, 0에 도달한 경우 전환 준비 완료 조건을 재평가함
	 * @return 감소 후 현재 지연 카운트 (0 미만으로 내려가지 않음)
	 */
	UFUNCTION(Category = "BBM|Stage|Transition", BlueprintCallable)
	int32 DecrementTransitionPreparationDelay();

	/* 확정된 현재 만남을 UBBMEncounterSubsystem을 통해 현재 레벨에 스폰/배치 후 전환 완료 이벤트를 발송함 */
	UFUNCTION(Category = "BBM|Stage", BlueprintCallable)
	void ApplyCurrentEncounterToLevel();

	/* 현재 진행 상태 조회 */
public:
	/* 현재 런에 바인딩된 플레이어 캐릭터 정적 정의 에셋 반환 */
	UFUNCTION(Category = "BBM|Stage", BlueprintCallable, BlueprintPure)
	const UBBMPlayerCharacterDefinition* GetActivePlayerDefinition() const { return ActivePlayerDefinition; }

	/* 현재 진행 중인 스테이지 난수 스트림 시드 반환 (저장 대리자 추출용) */
	UFUNCTION(Category = "BBM|Stage", BlueprintCallable, BlueprintPure)
	int32 GetStageRngSeed() const { return StageRngStream.GetCurrentSeed(); }

	/* 현재 진입 중인 지역 정적 정의 반환 */
	UFUNCTION(Category = "BBM|Stage", BlueprintCallable, BlueprintPure)
	const UBBMRegionDefinition* GetCurrentRegion() const;

	/* 현재 만남 번호 반환 (1 ~ 5) */
	UFUNCTION(Category = "BBM|Stage", BlueprintCallable, BlueprintPure)
	int32 GetCurrentEncounterIndex() const;

	/* 현재 활성화된 만남 정적 정의 에셋 반환 */
	UFUNCTION(Category = "BBM|Stage", BlueprintCallable, BlueprintPure)
	const UBBMEncounterDefinition* GetCurrentEncounter() const;

	/* 이번 지역에서 계획된 전체 5회 만남 계획 엔트리 목록 반환 */
	const TArray<FBBMPlannedEncounter>& GetPlannedEncounters() const;

	/* 현재 전환 준비 완료 보류 지연 카운트 반환 */
	UFUNCTION(Category = "BBM|Stage|Transition", BlueprintCallable, BlueprintPure)
	int32 GetTransitionPreparationDelayCount() const { return TransitionPreparationDelayCount; }

	/* 현재 준비 중이거나 커밋 대기 중인 Pending 전환 존재 여부 반환 */
	UFUNCTION(Category = "BBM|Stage|Transition", BlueprintCallable, BlueprintPure)
	bool HasPendingTransition() const { return PendingTransition.bIsActive; }

	/* Pending 전환의 프리로드 및 지연 카운트(0)가 모두 충족되어 CommitTransition 가능 상태인지 반환 */
	UFUNCTION(Category = "BBM|Stage|Transition", BlueprintCallable, BlueprintPure)
	bool IsTransitionPrepared() const { return PendingTransition.bIsActive == true && PendingTransition.bIsPrepared == true; }

	/* 다음 지역 분기 선택지 전체 소프트 레퍼런스 목록 반환 (이전 프리로드에서 UI 번들로 로드된 상태 보장) */
	UFUNCTION(Category = "BBM|Stage", BlueprintCallable, BlueprintPure)
	TArray<TSoftObjectPtr<UBBMRegionDefinition>> GetNextRegionOptions() const;

	/* 내부 헬퍼 */
protected:
	/**
	 * 현재 프리로드 핸들을 취소·초기화함
	 */
	void CancelCurrentTransition();

protected:
	/* 지정한 지역 정적 정의와 난수 스트림으로 5회 만남 계획 엔트리(에셋 소프트 참조 + 보상 시드) 목록을 생성함 (에셋 동기 로드 없음) */
	void GeneratePlannedEncountersInto(
		const UBBMRegionDefinition* InRegion,
		FRandomStream& InOutRngStream,
		TArray<FBBMPlannedEncounter>& OutPlannedEncounters
	) const;

	/* PendingTransition을 바탕으로 1단계(전환 시작 알림 + 지역/인카운터 비동기 프리로드)를 개시함 */
	bool BeginPendingTransitionPrepare();

	/* PendingTransition의 대상 에셋 ID를 모아 주 비동기 프리로드를 요청함 */
	void RequestPendingTransitionPreload();

	/* TargetRegion의 NextPossibleRegions를 UI 번들로만 제한해 비동기 프리로드를 요청함 */
	void RequestPendingNextRegionsUIPreload();

	/* 주 프리로드 완료 시 저장 복원 에셋 해석/추가 체인 후 준비 완료 평가로 진입함 */
	void HandleTransitionPreloadCompleted();

	/* 다음 분기 지역 UI 번들 프리로드 완료 시 준비 완료 평가로 진입함 */
	void HandleNextRegionsUIPreloadCompleted();

	/* 프리로드 완료 및 지연 카운트 0 여부를 검사해 조건 충족 시 OnTransitionPrepared를 1회 발송함 */
	void TryEvaluateTransitionPrepared();

	/* 스테이지 추첨 전용 내부 헬퍼 */
private:
	/* 단일 인카운터 후보 풀에서 1/N 무작위 소프트 레퍼런스 추출 */
	template<typename PoolElementType>
	static TSoftObjectPtr<UBBMEncounterDefinition> PickRandomSoftEncounterFromPool(
		const TArray<TSoftObjectPtr<PoolElementType>>& InPool,
		FRandomStream& InOutStream)
	{
		if (InPool.IsEmpty() == true)
		{
			return TSoftObjectPtr<UBBMEncounterDefinition>();
		}

		const int32 PickIndex = InOutStream.RandRange(0, InPool.Num() - 1);
		return TSoftObjectPtr<UBBMEncounterDefinition>(InPool[PickIndex].ToSoftObjectPath());
	}

	/* 델리게이트 이벤트 */
public:
	/* 방/지역 전환 시작 및 Loading UI 오픈 요청 이벤트 */
	UPROPERTY(Category = "BBM|Stage", BlueprintAssignable)
	FBBMOnStageTransitionEventSignature OnTransitionStarted;

	/* 프리로드 및 외부 지연 카운트 해소 완료 후 전환 요청(Loading UI 클로즈) 대기 알림 이벤트 */
	UPROPERTY(Category = "BBM|Stage", BlueprintAssignable)
	FBBMOnStageTransitionEventSignature OnTransitionPrepared;

	/* 전환 커밋 및 만남 레벨 스폰/적용 완료 알림 이벤트 (외부 저장 구독자 트리거용) */
	UPROPERTY(Category = "BBM|Stage", BlueprintAssignable)
	FBBMOnStageTransitionEventSignature OnTransitionFinished;

	/* C++ 전용 네이티브 전환 훅 멀티캐스트 대리자 */
	FSimpleMulticastDelegate OnTransitionStartedNative;
	FSimpleMulticastDelegate OnTransitionPreparedNative;
	FSimpleMulticastDelegate OnTransitionFinishedNative;

	/* 만남 변경 이벤트 */
	UPROPERTY(Category = "BBM|Stage", BlueprintAssignable)
	FBBMOnEncounterChangedSignature OnEncounterChanged;

	/* 5회 만남 완료 및 지역 클리어 이벤트 (다음 지역 분기 선택 UI 오픈용) */
	UPROPERTY(Category = "BBM|Stage", BlueprintAssignable)
	FBBMOnRegionCompletedSignature OnRegionCompleted;

	/* 내부 프로퍼티 */
protected:
	/* 현재 활성화된 런의 플레이어 캐릭터 정적 정의 에셋 */
	UPROPERTY(Category = "BBM|Stage", BlueprintReadOnly, Transient)
	TObjectPtr<const UBBMPlayerCharacterDefinition> ActivePlayerDefinition;

	/* 현재 진입 중인 지역 정적 정의 에셋 */
	UPROPERTY(Category = "BBM|Stage", BlueprintReadOnly, Transient)
	TObjectPtr<const UBBMRegionDefinition> CurrentRegion;

	/* 현재 만남 번호 (1 ~ 5) */
	UPROPERTY(Category = "BBM|Stage", BlueprintReadOnly, Transient)
	int32 CurrentEncounterIndex;

	/* 이번 지역에서 계획된 5회 만남 시퀀스 목록 (만남 정의 참조 + 보상 시드) */
	UPROPERTY(Category = "BBM|Stage", BlueprintReadOnly, Transient)
	TArray<FBBMPlannedEncounter> PlannedEncounters;

	/* 2단계 전환 완료 커밋 전까지 보관하는 대기 전환 컨텍스트 */
	UPROPERTY(Transient)
	FBBMPendingStageTransition PendingTransition;

	/* 전환 준비 완료(OnTransitionPrepared) 알림 발송을 보류하는 외부 지연 카운트 */
	UPROPERTY(Transient)
	int32 TransitionPreparationDelayCount = 0;

	/* 런 진행용 난수 스트림 */
	FRandomStream StageRngStream;

	/* 현재 확정된 만남의 에셋 스트리밍 핸들 */
	TSharedPtr<FStreamableHandle> CurrentEncounterStreamableHandle;

	/* Pending 전환 준비 중 주 비동기 프리로드 스트리밍 핸들 */
	TSharedPtr<FStreamableHandle> PendingTransitionStreamableHandle;

	/* 현재 지역의 NextPossibleRegions를 UI 번들로 유지하는 스트리밍 핸들 */
	TSharedPtr<FStreamableHandle> NextRegionsUIStreamableHandle;

	/* Pending 전환 준비 중 다음 지역 UI 번들 프리로드 스트리밍 핸들 */
	TSharedPtr<FStreamableHandle> PendingNextRegionsUIStreamableHandle;

#if WITH_AUTOMATION_TESTS
	friend class FBBMRegionAndEncounterTest;
	friend class FBBMFiveEncounterProgressionTest;
	friend class FBBMEncounterTypeWeightSelectionTest;
	friend class FBBMTwoStageTransitionAndDelayCountTest;
	friend class FBBMContinueSavedRunAndOptionalBundleTest;
	friend class FBBMGameModeStageHookAndSaveTest;
#endif
};
