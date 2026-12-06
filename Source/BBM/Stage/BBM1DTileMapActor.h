/*****************************************************************//**
 * @file   BBM1DTileMapActor.h
 * @brief  BBM(비트 배낭 상인) 1D 타일 맵 액터 정의
 * @details BBMGlobalSettings 또는 수동 설정 기반으로 좌측(아군)·중앙(완충 제한 영역)·우측(적군) 물리 1D 바닥 타일 인스턴스를 구축하고,
 *          1D 레인(AllyLane/EnemyLane) 액터 배치·이동·제거 및 머티리얼 파라미터 오버레이 색상 기반 우→좌 누적 점등을 관리함
 * @date   2026-11-07
 *********************************************************************/

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Stage/BBMStageTypes.h"
#include "BBM1DTileMapActor.generated.h"

/* 독립 전방 선언 */
class UInstancedStaticMeshComponent;
class USceneComponent;
class UStaticMesh;
class UMaterialInstanceDynamic;

/**
 * 1D 라인 인카운터·전투 공용 물리 바닥 타일 맵 액터
 * 좌측 아군·중앙 제한 영역·우측 적군/인카운터 칸의 물리 타일 인스턴스와 1D 레인 슬롯(배치·이동·제거)을 소유·관리함
 */
UCLASS(Blueprintable, meta = (DisplayName = "BBM 1D Tile Map Actor"))
class BBM_API ABBM1DTileMapActor : public AActor
{
	GENERATED_BODY()

#if WITH_AUTOMATION_TESTS
	friend class FBBM1DTileMapActorTest;
	friend class FBBMGlobalArenaAndBeatSettingsTest;
	friend class FBBMTileOverlayAndVisualPlaybackTimerTest;
	friend class FBBMCombatManagerCenterPointLayoutTest;
#endif

	/* 생성자 */
public:
	ABBM1DTileMapActor();

	/* AActor 라이프사이클 */
protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

	/* 타일 슬롯 정보 조회 인터페이스 */
public:
	/**
	 * 특정 레인 및 슬롯에 해당하는 액터 배치 트랜스폼 반환 (타일 상단 표면 위치 및 진영 방향 회전)
	 * @param InLane 아군(Ally) 또는 적군(Enemy) 레인
	 * @param InSlotIndex 슬롯 인덱스 (0: 최전방, 1: 중열, 2: 후열)
	 * @return 액터 스폰/배치용 트랜스폼
	 */
	UFUNCTION(Category = "BBM|TileMap", BlueprintCallable, BlueprintPure)
	FTransform GetSlotTransform(EBBMCombatLane InLane, int32 InSlotIndex) const;

	/* 지정된 레인의 최대 슬롯 수 반환 */
	UFUNCTION(Category = "BBM|TileMap", BlueprintCallable, BlueprintPure)
	int32 GetSlotCount(EBBMCombatLane InLane) const { return SlotsPerLane; }

	/* 1D 레인 액터 배치·이동·제거·조회 인터페이스 */
public:
	/* 지정된 레인 전체를 전달받은 액터 목록 순서(Index 0부터)로 초기화 배치 */
	UFUNCTION(Category = "BBM|TileMap|Formation", BlueprintCallable)
	void InitializeLane(EBBMCombatLane InLane, const TArray<AActor*>& InActors);

	/* 지정된 레인의 희망 슬롯(또는 빈 자리/-1)에 IBBMRailActorInterface 구현 액터를 배치 */
	UFUNCTION(Category = "BBM|TileMap|Formation", BlueprintCallable)
	bool PlaceActorInLane(EBBMCombatLane InLane, AActor* InActor, int32 InPreferredSlotIndex = -1);

	/* 양 레인에서 지정된 액터를 찾아 슬롯에서 제거하고 LaneIndex를 INDEX_NONE으로 초기화 */
	UFUNCTION(Category = "BBM|TileMap|Formation", BlueprintCallable)
	bool RemoveActorFromLane(AActor* InActor);

	/* 지정된 레인의 모든 슬롯을 비움 */
	UFUNCTION(Category = "BBM|TileMap|Formation", BlueprintCallable)
	void ClearLane(EBBMCombatLane InLane);

	/* 아군 및 적군 양 레인의 모든 슬롯을 일괄 비움 */
	UFUNCTION(Category = "BBM|TileMap|Formation", BlueprintCallable)
	void ClearAllLanes();

	/* 지정된 레인의 슬롯들을 전진(Frontward) 또는 후퇴(Backward) 방향으로 이동시키고 위치·인덱스를 동기화 */
	UFUNCTION(Category = "BBM|TileMap|Formation", BlueprintCallable)
	void ShiftLane(EBBMCombatLane InLane, EBBMLaneShiftDirection InDirection, int32 InStepCount = 1);

	/* 지정된 레인 내 두 슬롯의 액터 위치를 교환하고 트랜스폼·인덱스를 동기화 */
	UFUNCTION(Category = "BBM|TileMap|Formation", BlueprintCallable)
	void SwapSlots(EBBMCombatLane InLane, int32 InSlotA, int32 InSlotB);

	/* 지정된 레인의 가장 앞쪽 유효 액터 반환 */
	UFUNCTION(Category = "BBM|TileMap|Formation", BlueprintCallable, BlueprintPure)
	AActor* GetFrontlineActor(EBBMCombatLane InLane) const;

	/* 지정된 레인에 배치된 모든 유효 액터 목록 반환 */
	UFUNCTION(Category = "BBM|TileMap|Formation", BlueprintCallable, BlueprintPure)
	TArray<AActor*> GetActorsInLane(EBBMCombatLane InLane) const;

	/* 양 레인(Ally / Enemy)에 배치된 모든 유효 액터 목록 반환 */
	UFUNCTION(Category = "BBM|TileMap|Formation", BlueprintCallable, BlueprintPure)
	TArray<AActor*> GetAllLaneActors() const;

	/* 지정된 액터의 현재 레인 내 슬롯 인덱스 반환 (미배치 시 INDEX_NONE) */
	UFUNCTION(Category = "BBM|TileMap|Formation", BlueprintCallable, BlueprintPure)
	int32 GetSlotIndexOfActor(const AActor* InActor) const;

	/* 3D 바닥 누적 점등 및 머티리얼 오버레이 색상 제어 인터페이스 */
public:
	/**
	 * 지정된 비트 인덱스(0-based)에 맞춰 물리 바닥 타일을 우→좌 누적 점등함 (범위 외 값 전달 시 전체 소등)
	 * @param InBeatIndex 현재 진행 중인 비트 인덱스 (0 ~ MaxBeatsPerTurn - 1, -1 전달 시 소등)
	 */
	UFUNCTION(Category = "BBM|TileMap", BlueprintCallable)
	void SetBeatLitProgress(int32 InBeatIndex);

	/* 모든 물리 바닥 타일 점등을 일괄 초기화(소등)함 */
	UFUNCTION(Category = "BBM|TileMap", BlueprintCallable)
	void ClearAllLitTiles();

	/* 재사용 시 타일맵을 지정된 중심 트랜스폼으로 이동하고 레인·타일 캐시·점등을 일괄 초기화함 */
	UFUNCTION(Category = "BBM|TileMap", BlueprintCallable)
	void RelocateAndReset(const FTransform& InCenterTransform);

	/* 타일 ISM의 Dynamic Material Instance를 보장하고 LitOverlayColor / UnlitOverlayColor 파라미터를 최신화함 */
	UFUNCTION(Category = "BBM|TileMap|Material", BlueprintCallable)
	void ApplyOverlayColorsToMaterial();

	/* 내부 헬퍼 및 테스트 검증용 접근자 (단위 테스트는 friend class로 검증) */
protected:
	/* 타일 인스턴스 및 슬롯 트랜스폼 재구축 */
	void RebuildTiles();

	/* 좌→우 전체 물리 타일 인덱스(0 ~ TotalTileCount - 1)의 월드 트랜스폼 반환 */
	FTransform GetPhysicalTileTransform(int32 InTileIndex) const;

	/* 중앙 제한(완충) 영역 타일 칸 수 반환 */
	int32 GetCenterReservedTileCount() const { return CenterReservedTileCount; }

	/* 생성된 전체 물리 1D 타일 인스턴스 총 개수 반환 */
	int32 GetTotalTileCount() const { return CachedAllTileTransforms.Num(); }

	/* 타일 ISM 컴포넌트 반환 */
	UInstancedStaticMeshComponent* GetTileISMComponent() const { return TileISMComponent; }

	/* 특정 물리 타일 인덱스(좌→우 0-based)가 현재 점등 상태인지 반환 */
	bool IsTileLit(int32 InTileIndex) const;

	/* 타일 ISM에 바인딩된 Dynamic Material Instance 반환 */
	UMaterialInstanceDynamic* GetTileMaterialInstance() const { return TileMaterialInstance; }

	/* 지정된 타일 인덱스 범위 [InStartTileIndex, InEndTileIndex]만 CustomData[0]=1.0f(Lit)로 갱신 */
	void ApplyLitTileRange(int32 InStartTileIndex, int32 InEndTileIndex);

	/* 레인 내 모든 유효 액터의 월드 트랜스폼과 IBBMRailActorInterface::SetLaneIndex를 현재 슬롯과 동기화 */
	void SyncLaneActorsTransformAndIndex(EBBMCombatLane InLane);

	/* 가변 레인 참조 반환 */
	FBBM1DCombatLane& GetMutableLane(EBBMCombatLane InLane);

	/* 상수 레인 참조 반환 */
	const FBBM1DCombatLane& GetConstLane(EBBMCombatLane InLane) const;

	/* 타일 설정 프로퍼티 */
public:
	/* true 시 UBBMGlobalSettings의 비트 배수 및 중앙 제한 칸 설정을 자동 동기화함 */
	UPROPERTY(Category = "BBM|TileMap", EditAnywhere, BlueprintReadWrite)
	bool bUseGlobalArenaSettings;

	/* 직육면체 타일의 크기 (가로 X, 세로 Y, 두께 Z, 센티미터 단위) */
	UPROPERTY(Category = "BBM|TileMap", EditAnywhere, BlueprintReadWrite)
	FVector TileSize;

	/* 중앙선(대치 중심점)에서 0번 최전방 슬롯 타일 중심까지의 거리 (기본값: 180.0f) */
	UPROPERTY(Category = "BBM|TileMap", EditAnywhere, BlueprintReadWrite)
	float CenterOffset;

	/* 슬롯 중심 간 간격 (기본값: 120.0f) */
	UPROPERTY(Category = "BBM|TileMap", EditAnywhere, BlueprintReadWrite)
	float SlotSpacing;

	/* 레인당 슬롯 수 (기본 규격: 아군 3칸, 적군 3칸) */
	UPROPERTY(Category = "BBM|TileMap", EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "1", EditCondition = "!bUseGlobalArenaSettings"))
	int32 SlotsPerLane;

	/* 아군-적군 사이 중앙 제한(완충) 영역 타일 칸 수 (기본 규격: 2칸) */
	UPROPERTY(Category = "BBM|TileMap", EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0", EditCondition = "!bUseGlobalArenaSettings"))
	int32 CenterReservedTileCount;

	/* 타일 렌더링에 사용할 스태틱 메시 (미지정 시 엔진 기본 Cube 사용) */
	UPROPERTY(Category = "BBM|TileMap", EditAnywhere, BlueprintReadWrite)
	TObjectPtr<UStaticMesh> TileMesh;

	/* 머티리얼 오버레이 점등 설정 프로퍼티 */
public:
	/* 타일 점등(Lit) 상태일 때 적용할 머티리얼 오버레이 색상 */
	UPROPERTY(Category = "BBM|TileMap|Material", EditAnywhere, BlueprintReadWrite)
	FLinearColor LitOverlayColor;

	/* 타일 소등(Unlit) 상태일 때 적용할 기본 머티리얼 오버레이 색상 */
	UPROPERTY(Category = "BBM|TileMap|Material", EditAnywhere, BlueprintReadWrite)
	FLinearColor UnlitOverlayColor;

	/* 머티리얼 내 점등(Lit) 오버레이 색상 Vector Parameter 이름 */
	UPROPERTY(Category = "BBM|TileMap|Material", EditAnywhere, BlueprintReadWrite)
	FName LitOverlayColorParameterName;

	/* 머티리얼 내 소등(Unlit) 오버레이 색상 Vector Parameter 이름 */
	UPROPERTY(Category = "BBM|TileMap|Material", EditAnywhere, BlueprintReadWrite)
	FName UnlitOverlayColorParameterName;

	/* 타일 스태틱 메시에서 오버레이 머티리얼 파라미터를 제어할 슬롯 인덱스 */
	UPROPERTY(Category = "BBM|TileMap|Material", EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0"))
	int32 TileMaterialSlotIndex;

	/* 1D 레인 배치 상태 */
protected:
	/* 아군 1D 라인 레인 */
	UPROPERTY(Category = "BBM|TileMap|Formation", VisibleAnywhere)
	FBBM1DCombatLane AllyLane;

	/* 적군·인카운터 1D 라인 레인 */
	UPROPERTY(Category = "BBM|TileMap|Formation", VisibleAnywhere)
	FBBM1DCombatLane EnemyLane;

	/* 컴포넌트 */
protected:
	/* 루트 씬 컴포넌트 */
	UPROPERTY(Category = "BBM|TileMap", VisibleAnywhere, BlueprintReadOnly)
	TObjectPtr<USceneComponent> SceneRoot;

	/* 직육면체 타일 인스턴스 렌더링 컴포넌트 (CustomData[0]: 0.0=UnlitOverlayColor, 1.0=LitOverlayColor) */
	UPROPERTY(Category = "BBM|TileMap", VisibleAnywhere, BlueprintReadOnly)
	TObjectPtr<UInstancedStaticMeshComponent> TileISMComponent;

	/* 동적 머티리얼 인스턴스 (오버레이 색상 Vector Parameter 동기화 대상) */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> TileMaterialInstance;

	/* 내부 캐시된 트랜스폼 및 점등 상태 */
private:
	UPROPERTY(Transient)
	TArray<FTransform> CachedAllTileTransforms;

	UPROPERTY(Transient)
	TArray<FTransform> CachedAllyTileTransforms;

	UPROPERTY(Transient)
	TArray<FTransform> CachedEnemyTileTransforms;

	UPROPERTY(Transient)
	TArray<FTransform> CachedAllySlotTransforms;

	UPROPERTY(Transient)
	TArray<FTransform> CachedEnemySlotTransforms;

	/* 각 물리 타일 인덱스별 현재 점등 상태(false=Off, true=Lit) */
	TArray<bool> CachedTileLitStates;
};
