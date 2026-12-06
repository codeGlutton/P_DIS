/*****************************************************************//**
 * @file   BBMStageTypes.h
 * @brief  BBM(비트 배낭 상인) 지역 및 만남 관련 타입 정의
 * @date   2026-11-03
 *********************************************************************/

#pragma once

#include "CoreMinimal.h"
#include "BBMStageTypes.generated.h"

/* 독립 전방 선언 (상단에 단독 배치) */
class AActor;
class UBBMEncounterDefinition;
class UBBMItemDefinition;

/**
 * 1D 타일 레인 진영(레인) 식별 열거형
 */
UENUM(BlueprintType)
enum class EBBMCombatLane : uint8
{
	/* 아군 진영 (플레이어 상인, 소환수, 아군 동료 등) */
	AllyLane = 0 UMETA(DisplayName = "Ally Lane"),

	/* 적군 진영 (몬스터, 보스, 상자, 이벤트 NPC 등) */
	EnemyLane = 1 UMETA(DisplayName = "Enemy Lane")
};

/**
 * 1D 레인 타일 시프트(이동/넉백) 방향 열거형
 */
UENUM(BlueprintType)
enum class EBBMLaneShiftDirection : uint8
{
	/* 전진 (상대 진영 쪽으로 다가감) */
	Frontward = 0 UMETA(DisplayName = "Frontward (Advance)"),

	/* 후퇴 / 넉백 (상대 진영의 반대, 뒤쪽으로 밀려남) */
	Backward = 1 UMETA(DisplayName = "Backward (Knockback / Retreat)")
};

/**
 * 1D 타일 레인 배치 슬롯 구조체
 * 인덱스 0이 중앙 대치 영역과 가장 맞닿아 있는 최전방(Frontline)임
 */
USTRUCT(BlueprintType)
struct BBM_API FBBM1DCombatLane
{
	GENERATED_BODY()

	/* 함수 먼저 선언 */
public:
	FBBM1DCombatLane()
	{
	}

	/* 멤버 변수 */
public:
	/* 타일 슬롯 배열 (IBBMRailActorInterface 구현 액터 약참조) */
	UPROPERTY(Category = "Formation", VisibleAnywhere)
	TArray<TWeakObjectPtr<AActor>> Slots;
};

/**
 * 만남(Encounter) 유형
 */
UENUM(BlueprintType)
enum class EBBMEncounterType : uint8
{
	/* 일반 몬스터 전투 */
	Combat UMETA(DisplayName = "Combat"),

	/* 지역 최종 보스 전투 */
	BossCombat UMETA(DisplayName = "Boss Combat"),

	/* 모험가와의 조우 (상점, 대화, 퀘스트 등) */
	Event UMETA(DisplayName = "Event / Adventure"),

	/* 보물 상자 발견 */
	Treasure UMETA(DisplayName = "Treasure")
};

/**
 * 지역 및 레일 액터가 참조하는 아이템 풀 카테고리 열거형
 */
UENUM(BlueprintType)
enum class EBBMItemPoolType : uint8
{
	/* 상자 및 숨겨진 이벤트에서 등장하는 아이템 풀 */
	Hidden = 0 UMETA(DisplayName = "Hidden Items"),

	/* 몬스터 처치 시 드롭되는 아이템 풀 */
	Drop = 1 UMETA(DisplayName = "Drop Items"),

	/* 용사(이벤트 NPC) 및 추가 거래에서 유입되는 외부 아이템 풀 */
	External = 2 UMETA(DisplayName = "External Items")
};

/**
 * 지역 내 단일 만남 유형의 출현 가중치 및 후보 풀 통합 설정 구조체
 */
USTRUCT(BlueprintType)
struct BBM_API FBBMEncounterPoolConfig
{
	GENERATED_BODY()

	/* 생성자 */
public:
	FBBMEncounterPoolConfig();
	FBBMEncounterPoolConfig(EBBMEncounterType InEncounterType, float InTypeWeight = 1.0f);

	/* 멤버 변수 */
public:
	/* 해당 풀 엔트리가 담당하는 만남 유형 (에디터 읽기 전용) */
	UPROPERTY(Category = "Region|Encounters", VisibleAnywhere, BlueprintReadOnly)
	EBBMEncounterType EncounterType;

	/* 해당 만남 유형의 출현 가중치 (기본값: 1.0) */
	UPROPERTY(Category = "Region|Encounters", EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0.0"))
	float TypeWeight;

	/* 해당 만남 유형의 후보 만남 정적 정의 목록 (Optional 번들 분리) */
	UPROPERTY(Category = "Region|Encounters", EditAnywhere, BlueprintReadOnly, meta = (AssetBundles = "Optional"))
	TArray<TSoftObjectPtr<UBBMEncounterDefinition>> EncountersPool;
};

/**
 * 지역 내 용도별 아이템 풀 엔트리 구조체
 */
USTRUCT(BlueprintType)
struct BBM_API FBBMItemPool
{
	GENERATED_BODY()

	/* 생성자 */
public:
	FBBMItemPool();
	explicit FBBMItemPool(EBBMItemPoolType InItemPoolType);

	/* 멤버 변수 */
public:
	/* 해당 풀 엔트리가 담당하는 아이템 풀 카테고리 (에디터 읽기 전용) */
	UPROPERTY(Category = "Region|Items", VisibleAnywhere, BlueprintReadOnly)
	EBBMItemPoolType ItemPoolType;

	/* 해당 용도의 지역 기본 아이템 풀 (Optional 번들 분리) */
	UPROPERTY(Category = "Region|Items", EditAnywhere, BlueprintReadOnly, meta = (AssetBundles = "Optional"))
	TArray<TSoftObjectPtr<UBBMItemDefinition>> Items;
};

/**
 * 상자·이벤트 NPC·적 전투원 정의가 지역 기본 아이템 풀을 선택적으로 대체하기 위한 오버라이드 구조체
 */
USTRUCT(BlueprintType)
struct BBM_API FBBMItemPoolOverride
{
	GENERATED_BODY()

	/* 생성자 및 풀 해석 헬퍼 */
public:
	FBBMItemPoolOverride();

	/* 오버라이드 활성 여부에 따라 커스텀 풀 또는 전달받은 지역 기본 풀 반환 */
	const TArray<TSoftObjectPtr<UBBMItemDefinition>>& ResolveItemPool(
		const TArray<TSoftObjectPtr<UBBMItemDefinition>>& InDefaultPool
	) const;

	/* 멤버 변수 */
public:
	/* true 설정 시 지역 기본 풀 대신 아래 ItemPool을 사용함 */
	UPROPERTY(Category = "Items|Override", EditAnywhere, BlueprintReadOnly)
	bool bOverrideItemPool;

	/* 지역 기본 아이템 풀을 대체할 커스텀 아이템 풀 (Optional 번들 분리) */
	UPROPERTY(Category = "Items|Override", EditAnywhere, BlueprintReadOnly, meta = (EditCondition = "bOverrideItemPool", AssetBundles = "Optional"))
	TArray<TSoftObjectPtr<UBBMItemDefinition>> ItemPool;
};

/**
 * 지역 만남 풀에서 특정 만남의 스폰 가중치를 설정하는 구조체
 */
USTRUCT(BlueprintType)
struct BBM_API FBBMEncounterSpawnWeight
{
	GENERATED_BODY()

	/* 함수 먼저 선언 */
public:
	FBBMEncounterSpawnWeight();
	FBBMEncounterSpawnWeight(const TSoftObjectPtr<UBBMEncounterDefinition>& InDef, float InWeight = 1.0f);
	FBBMEncounterSpawnWeight(const UBBMEncounterDefinition* InDef, float InWeight = 1.0f);

	/* 멤버 변수 */
public:
	/* 스폰 후보 만남 정적 정의 에셋 (풀 후보이므로 번들 미지정) */
	UPROPERTY(Category = "Encounter", EditAnywhere, BlueprintReadOnly)
	TSoftObjectPtr<UBBMEncounterDefinition> EncounterDefinition;

	/* 만남 선택 가중치 (기본값 1.0, 높을수록 선정 확률 증가) */
	UPROPERTY(Category = "Encounter", EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0.0"))
	float SelectionWeight;
};

/**
 * 스테이지 진행 계획용 단일 만남 엔트리 구조체 (에셋 소프트 참조 + 결정론적 보상 시드)
 * 다형성 런타임 데이터 사전 생성 없이 스테이지 큐·프리로드·런 저장을 경량화함
 */
USTRUCT(BlueprintType)
struct BBM_API FBBMPlannedEncounter
{
	GENERATED_BODY()

	/* 함수 먼저 선언 */
public:
	FBBMPlannedEncounter();
	FBBMPlannedEncounter(const TSoftObjectPtr<UBBMEncounterDefinition>& InEncounterDefinition, int32 InRewardSeed = 0);
	FBBMPlannedEncounter(const UBBMEncounterDefinition* InEncounterDefinition, int32 InRewardSeed = 0);

	/* 유효한 만남 정적 정의가 할당되어 있는지 반환 */
	bool IsValid() const { return EncounterDefinition.IsNull() == false; }

	/* 멤버 변수 */
public:
	/* 계획된 만남 정적 정의 에셋 참조 (런타임 선정 데이터이므로 번들 등록) */
	UPROPERTY(Category = "Encounter", EditAnywhere, BlueprintReadWrite, meta = (AssetBundles = "Data"))
	TSoftObjectPtr<UBBMEncounterDefinition> EncounterDefinition;

	/* 해당 만남 진입 시 UBBMEncounterSubsystem 보상 난수 스트림 초기화에 사용할 시드 */
	UPROPERTY(Category = "Encounter", EditAnywhere, BlueprintReadWrite)
	int32 RewardSeed;
};

/**
 * 만남 런타임 기본 데이터 구조체 (베이스)
 * EncounterType은 중복으로 두지 않고 EncounterDefinition을 통해 편의 조회하며, 보상·요구 추첨용 시드 스트림을 보관함
 */
USTRUCT(BlueprintType)
struct BBM_API FBBMRuntimeEncounterData
{
	GENERATED_BODY()

	/* 함수 먼저 선언 */
public:
	FBBMRuntimeEncounterData();
	virtual ~FBBMRuntimeEncounterData() = default;

	/* 만남 유형 편의 조회 헬퍼 (EncounterDefinition으로부터 조회) */
	EBBMEncounterType GetEncounterType() const;

	/* 멤버 변수 */
public:
	/* 만남 정적 정의 에셋 참조 (런타임 선정 데이터이므로 번들 등록) */
	UPROPERTY(Category = "Encounter", EditAnywhere, BlueprintReadWrite, meta = (AssetBundles = "Data"))
	TSoftObjectPtr<UBBMEncounterDefinition> EncounterDefinition;

	/* 해당 만남 내부(보물 상자/몬스터/NPC 생성 시) 보상 및 요구 추첨에 사용할 난수 스트림 */
	UPROPERTY(Category = "Encounter", EditAnywhere, BlueprintReadWrite)
	FRandomStream RewardRandomStream;
};

/**
 * [보물 방] 런타임 데이터 구조체
 */
USTRUCT(BlueprintType)
struct BBM_API FBBMRuntimeTreasureEncounterData : public FBBMRuntimeEncounterData
{
	GENERATED_BODY()

	/* 함수 먼저 선언 */
public:
	FBBMRuntimeTreasureEncounterData();
};

/**
 * [전투 방] 런타임 데이터 구조체 (일반 및 보스 전투 공통)
 */
USTRUCT(BlueprintType)
struct BBM_API FBBMRuntimeCombatEncounterData : public FBBMRuntimeEncounterData
{
	GENERATED_BODY()

	/* 함수 먼저 선언 */
public:
	FBBMRuntimeCombatEncounterData();
};

/**
 * [용사 만남 방] 런타임 데이터 구조체
 */
USTRUCT(BlueprintType)
struct BBM_API FBBMRuntimeEventEncounterData : public FBBMRuntimeEncounterData
{
	GENERATED_BODY()

	/* 함수 먼저 선언 */
public:
	FBBMRuntimeEventEncounterData();
};

