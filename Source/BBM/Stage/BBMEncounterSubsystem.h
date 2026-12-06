/*****************************************************************//**
 * @file   BBMEncounterSubsystem.h
 * @brief  BBM(비트 배낭 상인) 단일 인카운터 월드 스폰·배치·정리 총괄 월드 서브시스템 정의
 * @details 월드 수명 주기에 맞춰 ABBMWorldSettings 기반 카메라·기준점 조회, 1D 타일맵 및 인카운터 액터 스폰·생명주기를 총괄함
 * @date   2026-12-05
 *********************************************************************/

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "StructUtils/InstancedStruct.h"
#include "Stage/BBMStageTypes.h"
#include "BBMEncounterSubsystem.generated.h"

/* 독립 전방 선언 (상단에 단독 배치) */
class AActor;
class ABBM1DTileMapActor;
class ABBMPlayerMerchantBase;
class UBBMEncounterDefinition;
class UBBMItemDefinition;
class UBBMPlayerCharacterDefinition;
class UBBMRegionDefinition;
class IAssetRegistry;
struct FStreamableHandle;

/* 비동기 아이템 추첨·로드 완료 델리게이트 */
DECLARE_DYNAMIC_DELEGATE_OneParam(FBBMOnEncounterItemLoadedSignature, UBBMItemDefinition*, LoadedItem);
DECLARE_DYNAMIC_DELEGATE_OneParam(FBBMOnEncounterItemsLoadedSignature, const TArray<UBBMItemDefinition*>&, LoadedItems);

/**
 * BBM 단일 인카운터 월드 오케스트레이션 서브시스템
 * 룸 진입 시 카메라 텔레포트, 타일맵·상인 재사용, 통합 레일 액터 스폰 및 생명 주기를 관리함
 */
UCLASS(meta = (DisplayName = "BBM Encounter Subsystem"))
class BBM_API UBBMEncounterSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

	/* 생성자 및 서브시스템 라이프사이클 */
public:
	UBBMEncounterSubsystem();

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/* 인카운터 액터 라이프사이클 관리 */
public:
	/**
	 * 지역 정적 정의·계획된 만남 엔트리·플레이어 정의를 기반으로 다형성 런타임 만남 데이터를 생성하고 타일맵·상인·레일 액터를 스폰/배치함
	 * @param InRegionDef 현재 지역 정적 정의 에셋 (타일맵 클래스·아이템 풀·희귀도 가중치 참조, 테스트 시 nullptr 가능)
	 * @param InPlannedEncounter 계획된 만남 엔트리 (만남 정의 소프트 참조 및 결정론적 보상 시드 포함)
	 * @param InPlayerDef 플레이어 상인 정적 정의 에셋 (최초 스폰 시 활용, 없으면 기존 상인 재활용)
	 * @return 인카운터 초기화 성공 여부
	 */
	UFUNCTION(Category = "BBM|Encounter", BlueprintCallable)
	bool SetupEncounter(
		const UBBMRegionDefinition* InRegionDef,
		const FBBMPlannedEncounter& InPlannedEncounter,
		const UBBMPlayerCharacterDefinition* InPlayerDef = nullptr
	);

	/* 현재 만남의 일회성 스폰 액터·비동기 아이템 핸들을 정리하고 타일맵 레인/조명 및 전투 상태를 초기화함 */
	UFUNCTION(Category = "BBM|Encounter", BlueprintCallable)
	void ClearCurrentEncounter();

	/* 외부(전투 서브시스템 등)에서 스폰된 액터의 인카운터 생명 주기 추적 등록을 요청함 */
	UFUNCTION(Category = "BBM|Encounter", BlueprintCallable)
	void RegisterEncounterActor(AActor* InActor);

	/* 외부 요청으로 인카운터 추적 목록에서 액터를 해제하고 필요 시 파괴함 */
	UFUNCTION(Category = "BBM|Encounter", BlueprintCallable)
	bool UnregisterEncounterActor(AActor* InActor, bool bInDestroyActor = true);

	/* 현재 레벨에서 활성화된 플레이어 상인 반환 */
	UFUNCTION(Category = "BBM|Encounter", BlueprintCallable, BlueprintPure)
	ABBMPlayerMerchantBase* GetActivePlayerMerchant() const { return ActivePlayerMerchant; }

	/* 현재 인카운터에서 관리 중인 1D 타일 맵 액터 반환 */
	UFUNCTION(Category = "BBM|Encounter", BlueprintCallable, BlueprintPure)
	ABBM1DTileMapActor* GetActiveTileMapActor() const { return ActiveTileMapActor; }

	/* 현재 인카운터가 참조 중인 지역 정적 정의 반환 */
	UFUNCTION(Category = "BBM|Encounter", BlueprintCallable, BlueprintPure)
	const UBBMRegionDefinition* GetCurrentRegionDefinition() const { return CurrentRegionDefinition; }

	/* 현재 활성화된 만남의 기본 런타임 데이터 포인터 반환 */
	const FBBMRuntimeEncounterData* GetCurrentRuntimeEncounterData() const;

	/* 현재 활성화된 만남의 파생 런타임 데이터 포인터 반환 템플릿 */
	template<typename T>
	const T* GetCurrentRuntimeEncounterDataAs() const
	{
		return CurrentRuntimeEncounter.GetPtr<T>();
	}

	/* 인카운터 내 랜덤 아이템 추첨 및 비동기 로드 인터페이스 */
public:
	/**
	 * 아이템 풀 카테고리(Hidden/Drop/External)와 레일 액터 오버라이드를 조합해 유효 아이템 풀을 반환함
	 * @param InPoolType 오버라이드 비활성 시 참조할 지역 기본 아이템 풀 카테고리
	 * @param InPoolOverride 레일 액터 정의가 소유한 커스텀 오버라이드 설정
	 * @return 적용할 아이템 정의 소프트 레퍼런스 풀
	 */
	const TArray<TSoftObjectPtr<UBBMItemDefinition>>& ResolveEffectiveItemPool(
		EBBMItemPoolType InPoolType,
		const FBBMItemPoolOverride& InPoolOverride
	) const;

	/**
	 * 아이템 풀에서 에셋 동기 로드 없이(메모리 또는 AssetRegistry 메타데이터) 희귀도 가중치 기반으로 단일 아이템 소프트 레퍼런스를 추첨함
	 * @param InPool 추첨 대상 아이템 풀
	 * @param InWeights 적용할 희귀도 가중치 맵 (미등록 희귀도는 가중치 0%로 배제)
	 * @param InOutStream 난수 스트림 (추첨마다 내부 상태가 전진함)
	 * @return 추첨된 아이템 정의 소프트 레퍼런스 (추첨 실패 시 null)
	 */
	UFUNCTION(Category = "BBM|Encounter|Item", BlueprintCallable)
	TSoftObjectPtr<UBBMItemDefinition> PickRandomItem(
		const TArray<TSoftObjectPtr<UBBMItemDefinition>>& InPool,
		const TMap<FGameplayTag, float>& InWeights,
		FRandomStream& InOutStream
	) const;

	/**
	 * 아이템 풀에서 에셋 동기 로드 없이 희귀도 가중치 기반으로 중복 없이 N개 아이템 소프트 레퍼런스를 추첨함
	 * @param InPool 추첨 대상 아이템 풀
	 * @param InWeights 적용할 희귀도 가중치 맵
	 * @param InCount 추첨할 개수
	 * @param InOutStream 난수 스트림 (추첨마다 내부 상태가 전진함)
	 * @return 추첨된 아이템 정의 소프트 레퍼런스 배열 (최대 InCount개)
	 */
	UFUNCTION(Category = "BBM|Encounter|Item", BlueprintCallable)
	TArray<TSoftObjectPtr<UBBMItemDefinition>> PickRandomItemsWithoutDuplicates(
		const TArray<TSoftObjectPtr<UBBMItemDefinition>>& InPool,
		const TMap<FGameplayTag, float>& InWeights,
		int32 InCount,
		FRandomStream& InOutStream
	) const;

	/**
	 * InitializeFromDefinition() 등 인카운터 수명 주기 중 호출해 유효 아이템 풀에서 N개 아이템을 결정하고 비동기 로드함 (C++ 콜백용)
	 * @param InRequester 요청 주체 오브젝트 (파괴 시 콜백 안전 취소)
	 * @param InPoolType 지역 기본 아이템 풀 카테고리 (Hidden / Drop / External)
	 * @param InPoolOverride 레일 액터 정의의 오버라이드 설정
	 * @param InCount 결정 및 로드할 아이템 개수
	 * @param bInAllowDuplicates 동일 아이템 중복 추첨 허용 여부
	 * @param InOnLoaded 비동기 로드 완료 시 로드된 UBBMItemDefinition 포인터 배열을 전달받을 콜백
	 */
	void RequestRandomItemsAsync(
		UObject* InRequester,
		EBBMItemPoolType InPoolType,
		const FBBMItemPoolOverride& InPoolOverride,
		int32 InCount,
		bool bInAllowDuplicates,
		TFunction<void(TArray<UBBMItemDefinition*>)> InOnLoaded
	);

	/* 단일 아이템 결정 + 비동기 로드 편의 래퍼 (C++ 콜백용) */
	void RequestRandomItemAsync(
		UObject* InRequester,
		EBBMItemPoolType InPoolType,
		const FBBMItemPoolOverride& InPoolOverride,
		TFunction<void(UBBMItemDefinition*)> InOnLoaded
	);

	/* 블루프린트 InitializeFromDefinition 등에서 호출 가능한 복수 아이템 결정 + 비동기 로드 요청 */
	UFUNCTION(Category = "BBM|Encounter|Item", BlueprintCallable, meta = (DisplayName = "Request Random Items Async"))
	void RequestRandomItemsAsyncBP(
		UObject* InRequester,
		EBBMItemPoolType InPoolType,
		const FBBMItemPoolOverride& InPoolOverride,
		int32 InCount,
		bool bInAllowDuplicates,
		FBBMOnEncounterItemsLoadedSignature InOnLoaded
	);

	/* 블루프린트 InitializeFromDefinition 등에서 호출 가능한 단일 아이템 결정 + 비동기 로드 요청 */
	UFUNCTION(Category = "BBM|Encounter|Item", BlueprintCallable, meta = (DisplayName = "Request Random Item Async"))
	void RequestRandomItemAsyncBP(
		UObject* InRequester,
		EBBMItemPoolType InPoolType,
		const FBBMItemPoolOverride& InPoolOverride,
		FBBMOnEncounterItemLoadedSignature InOnLoaded
	);

	/* 내부 헬퍼 */
private:
	/* EncounterDef의 SpawnSettingKey로 ABBMWorldSettings에서 메인 카메라 이동 및 룸 기준 트랜스폼 계산 */
	FTransform ResolveCenterTransformAndMoveCamera(UWorld* InWorld, const UBBMEncounterDefinition* InEncounterDef) const;

	/* 1D 타일 맵 액터 재사용(위치·레인·점등 초기화) 또는 신규 스폰 */
	void SpawnOrReuseTileMapActor(UWorld* InWorld, const FTransform& InCenterTransform, TSubclassOf<ABBM1DTileMapActor> InTileMapClass);

	/* 플레이어 상인 최초 스폰(세이브 역방향 복원 포함) 또는 기존 상인 재활용 후 아군 레인 0번 배치 */
	void SpawnOrReusePlayerMerchant(UWorld* InWorld, const FTransform& InCenterTransform, const UBBMPlayerCharacterDefinition* InPlayerDef);

	/* 현재 지역 희귀도 가중치(미설정 시 기본 4대 희귀도 가중치 폴백) 조회 */
	TMap<FGameplayTag, float> ResolveEffectiveRarityWeights() const;

	/* 공용 희귀도 버킷 2단계 무작위 아이템 소프트 레퍼런스 추첨 루틴 (동기 로드 0건) */
	static TArray<TSoftObjectPtr<UBBMItemDefinition>> PickRandomItemsInternal(
		const TArray<TSoftObjectPtr<UBBMItemDefinition>>& InPool,
		const TMap<FGameplayTag, float>& InWeights,
		int32 InCount,
		bool bInAllowDuplicates,
		FRandomStream& InOutStream
	);

	/* 에셋 동기 로드 없이 메모리 객체 또는 AssetRegistry 메타데이터에서 아이템 희귀도 태그 조회 */
	static FGameplayTag ResolveItemRarityTag(
		const TSoftObjectPtr<UBBMItemDefinition>& InSoftItem,
		IAssetRegistry*& InOutCachedAssetRegistry
	);

	/* 유효 가중치가 양수인 아이템들을 희귀도별 버킷으로 1회 분류함 */
	static void BuildItemsByRarityBuckets(
		const TArray<TSoftObjectPtr<UBBMItemDefinition>>& InPool,
		const TMap<FGameplayTag, float>& InWeights,
		TMap<FGameplayTag, TArray<TSoftObjectPtr<UBBMItemDefinition>>>& OutItemsByRarity
	);

	/* 희귀도 버킷에서 가중치 룰렛 후 1/N 무작위 아이템을 추첨하고 당첨 희귀도 태그를 반환함 */
	static TSoftObjectPtr<UBBMItemDefinition> PickOneFromRarityBuckets(
		const TMap<FGameplayTag, TArray<TSoftObjectPtr<UBBMItemDefinition>>>& InItemsByRarity,
		const TMap<FGameplayTag, float>& InWeights,
		FRandomStream& InOutStream,
		FGameplayTag& OutSelectedRarityTag
	);

	/* 내부 프로퍼티 */
private:
	/* 현재 레벨에서 활성화된 플레이어 상인 (인카운터 전환 시 파괴되지 않고 재사용됨) */
	UPROPERTY(Transient)
	TObjectPtr<ABBMPlayerMerchantBase> ActivePlayerMerchant;

	/* 현재 레벨에서 활성화된 1D 타일 맵 액터 (인카운터 전환 시 재사용됨) */
	UPROPERTY(Transient)
	TObjectPtr<ABBM1DTileMapActor> ActiveTileMapActor;

	/* 현재 만남에서 스폰되어 생명 주기를 관리 중인 인카운터 액터 목록 (종료 시 일괄 파괴) */
	UPROPERTY(Transient)
	TArray<TWeakObjectPtr<AActor>> SpawnedEncounterActors;

	/* 현재 만남에서 참조 중인 지역 정적 정의 에셋 */
	UPROPERTY(Transient)
	TObjectPtr<const UBBMRegionDefinition> CurrentRegionDefinition;

	/* 현재 활성화된 만남의 다형성 런타임 데이터 (파생 타입 상태 및 보상 난수 스트림 단일 소유) */
	UPROPERTY(Transient)
	TInstancedStruct<FBBMRuntimeEncounterData> CurrentRuntimeEncounter;

	/* 인카운터 진행 중 요청된 비동기 아이템 로드 스트리밍 핸들 (종료 시 취소·해제) */
	TArray<TSharedPtr<FStreamableHandle>> ActiveItemStreamableHandles;

#if WITH_AUTOMATION_TESTS
	friend class FBBMEncounterSubsystemAndCameraSetupTest;
#endif
};
