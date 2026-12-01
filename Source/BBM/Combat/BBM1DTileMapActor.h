/*****************************************************************//**
 * @file   BBM1DTileMapActor.h
 * @brief  BBM(비트 배낭 상인) 1D 타일 맵 액터 정의
 * @details BBMGlobalSettings 또는 수동 설정 기반으로 좌측(아군)·중앙(완충 제한 영역)·우측(적군) 물리 1D 바닥 타일 인스턴스를 구축하고,
 *          배치 트랜스폼과 머티리얼 파라미터 오버레이 색상 기반 우→좌 누적 점등을 관리함
 * @date   2026-11-07
 *********************************************************************/

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Combat/BBMCombatTypes.h"
#include "BBM1DTileMapActor.generated.h"

/* 독립 전방 선언 */
class UInstancedStaticMeshComponent;
class USceneComponent;
class UStaticMesh;
class UMaterialInstanceDynamic;

/**
 * 1D 라인 전투용 물리 바닥 타일 맵 액터
 * 기본 설정 기준 좌측 아군(3칸) + 중앙 제한 영역(2칸) + 우측 적군(3칸) = 총 8칸 직육면체 타일 인스턴스 및 슬롯 트랜스폼을 관리함
 */
UCLASS(Blueprintable, meta = (DisplayName = "BBM 1D Tile Map Actor"))
class BBM_API ABBM1DTileMapActor : public AActor
{
	GENERATED_BODY()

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

	/* 타일 및 슬롯 인터페이스 */
public:
	/**
	 * 타일 인스턴스 및 슬롯 트랜스폼을 재구축
	 */
	UFUNCTION(Category = "BBM|Combat|TileMap", BlueprintCallable)
	void RebuildTiles();

	/**
	 * 특정 레인 및 슬롯에 해당하는 전투원 배치 트랜스폼 반환 (타일 상단 표면 위치 및 진영 방향 회전)
	 * @param InLane 아군(Ally) 또는 적군(Enemy) 레인
	 * @param InSlotIndex 슬롯 인덱스 (0: 최전방, 1: 중열, 2: 후열)
	 * @return 전투원 스폰/배치용 트랜스폼
	 */
	UFUNCTION(Category = "BBM|Combat|TileMap", BlueprintCallable, BlueprintPure)
	FTransform GetSlotTransform(EBBMCombatLane InLane, int32 InSlotIndex) const;

	/**
	 * 특정 레인 및 슬롯에 해당하는 바닥 타일 인스턴스 메시 트랜스폼 반환
	 * @param InLane 아군 또는 적군 레인
	 * @param InSlotIndex 슬롯 인덱스
	 * @return 바닥 타일 메시의 월드 트랜스폼
	 */
	UFUNCTION(Category = "BBM|Combat|TileMap", BlueprintCallable, BlueprintPure)
	FTransform GetTileTransform(EBBMCombatLane InLane, int32 InSlotIndex) const;

	/**
	 * 좌→우 전체 물리 타일 인덱스(0 ~ TotalTileCount - 1)에 해당하는 바닥 타일 트랜스폼 반환
	 * @param InTileIndex 좌측 끝 기준 0-based 물리 타일 인덱스
	 * @return 바닥 타일 메시의 월드 트랜스폼
	 */
	UFUNCTION(Category = "BBM|Combat|TileMap", BlueprintCallable, BlueprintPure)
	FTransform GetPhysicalTileTransform(int32 InTileIndex) const;

	/* 지정된 레인의 최대 슬롯 수 반환 */
	UFUNCTION(Category = "BBM|Combat|TileMap", BlueprintCallable, BlueprintPure)
	int32 GetSlotCount(EBBMCombatLane InLane) const { return SlotsPerLane; }

	/* 중앙 제한(완충) 영역에 배치된 타일 칸 수 반환 */
	UFUNCTION(Category = "BBM|Combat|TileMap", BlueprintCallable, BlueprintPure)
	int32 GetCenterReservedTileCount() const { return CenterReservedTileCount; }

	/* 생성된 전체 물리 1D 전장 타일 인스턴스 총 개수 반환 */
	UFUNCTION(Category = "BBM|Combat|TileMap", BlueprintCallable, BlueprintPure)
	int32 GetTotalTileCount() const { return CachedAllTileTransforms.Num(); }

	/* 타일 ISM 컴포넌트 반환 */
	UFUNCTION(Category = "BBM|Combat|TileMap", BlueprintCallable, BlueprintPure)
	UInstancedStaticMeshComponent* GetTileISMComponent() const { return TileISMComponent; }

	/* 3D 바닥 누적 점등 및 머티리얼 오버레이 색상 제어 인터페이스 */
public:
	/**
	 * 지정된 비트 인덱스(0-based)에 맞춰 물리 바닥 타일을 우→좌 누적 점등함 (범위 외 값 전달 시 전체 소등)
	 * @param InBeatIndex 현재 진행 중인 비트 인덱스 (0 ~ MaxBeatsPerTurn - 1, -1 전달 시 소등)
	 */
	UFUNCTION(Category = "BBM|Combat|TileMap", BlueprintCallable)
	void SetBeatLitProgress(int32 InBeatIndex);

	/* 모든 물리 바닥 타일 점등을 일괄 초기화(소등)함 */
	UFUNCTION(Category = "BBM|Combat|TileMap", BlueprintCallable)
	void ClearAllLitTiles();

	/* 특정 물리 타일 인덱스(좌→우 0-based)가 현재 점등 상태인지 반환 */
	UFUNCTION(Category = "BBM|Combat|TileMap", BlueprintCallable, BlueprintPure)
	bool IsTileLit(int32 InTileIndex) const;

	/**
	 * 타일 ISM의 Dynamic Material Instance를 보장하고 LitOverlayColor / UnlitOverlayColor 파라미터를 최신화함
	 */
	UFUNCTION(Category = "BBM|Combat|TileMap|Material", BlueprintCallable)
	void ApplyOverlayColorsToMaterial();

	/* 타일 ISM에 바인딩된 Dynamic Material Instance 반환 */
	UFUNCTION(Category = "BBM|Combat|TileMap|Material", BlueprintCallable, BlueprintPure)
	UMaterialInstanceDynamic* GetTileMaterialInstance() const { return TileMaterialInstance; }

	/* 내부 헬퍼 */
protected:
	/* 지정된 타일 인덱스 범위 [InStartTileIndex, InEndTileIndex]만 CustomData[0]=1.0f(Lit)로 갱신하는 공용 헬퍼 */
	void ApplyLitTileRange(int32 InStartTileIndex, int32 InEndTileIndex);

	/* 타일 설정 프로퍼티 */
public:
	/* true 시 UBBMGlobalSettings의 비트 배수 및 중앙 제한 칸 설정을 자동 동기화함 */
	UPROPERTY(Category = "BBM|Combat|TileMap", EditAnywhere, BlueprintReadWrite)
	bool bUseGlobalArenaSettings;

	/* 직육면체 타일의 크기 (가로 X, 세로 Y, 두께 Z, 센티미터 단위) */
	UPROPERTY(Category = "BBM|Combat|TileMap", EditAnywhere, BlueprintReadWrite)
	FVector TileSize;

	/* 중앙선(대치 중심점)에서 0번 최전방 슬롯 타일 중심까지의 거리 (기본값: 180.0f) */
	UPROPERTY(Category = "BBM|Combat|TileMap", EditAnywhere, BlueprintReadWrite)
	float CenterOffset;

	/* 슬롯 중심 간 간격 (기본값: 120.0f) */
	UPROPERTY(Category = "BBM|Combat|TileMap", EditAnywhere, BlueprintReadWrite)
	float SlotSpacing;

	/* 레인당 슬롯 수 (기본 규격: 아군 3칸, 적군 3칸) */
	UPROPERTY(Category = "BBM|Combat|TileMap", EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "1", EditCondition = "!bUseGlobalArenaSettings"))
	int32 SlotsPerLane;

	/* 아군-적군 사이 중앙 제한(완충) 영역 타일 칸 수 (기본 규격: 2칸) */
	UPROPERTY(Category = "BBM|Combat|TileMap", EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0", EditCondition = "!bUseGlobalArenaSettings"))
	int32 CenterReservedTileCount;

	/* 타일 렌더링에 사용할 스태틱 메시 (미지정 시 엔진 기본 Cube 사용) */
	UPROPERTY(Category = "BBM|Combat|TileMap", EditAnywhere, BlueprintReadWrite)
	TObjectPtr<UStaticMesh> TileMesh;

	/* 머티리얼 오버레이 점등 설정 프로퍼티 (BP 파생 클래스에서 색상 및 파라미터 이름 커스터마이징 가능) */
public:
	/* 타일 점등(Lit) 상태일 때 적용할 머티리얼 오버레이 색상 */
	UPROPERTY(Category = "BBM|Combat|TileMap|Material", EditAnywhere, BlueprintReadWrite)
	FLinearColor LitOverlayColor;

	/* 타일 소등(Unlit) 상태일 때 적용할 기본 머티리얼 오버레이 색상 */
	UPROPERTY(Category = "BBM|Combat|TileMap|Material", EditAnywhere, BlueprintReadWrite)
	FLinearColor UnlitOverlayColor;

	/* 머티리얼 내 점등(Lit) 오버레이 색상 Vector Parameter 이름 */
	UPROPERTY(Category = "BBM|Combat|TileMap|Material", EditAnywhere, BlueprintReadWrite)
	FName LitOverlayColorParameterName;

	/* 머티리얼 내 소등(Unlit) 오버레이 색상 Vector Parameter 이름 */
	UPROPERTY(Category = "BBM|Combat|TileMap|Material", EditAnywhere, BlueprintReadWrite)
	FName UnlitOverlayColorParameterName;

	/* 타일 스태틱 메시에서 오버레이 머티리얼 파라미터를 제어할 슬롯 인덱스 */
	UPROPERTY(Category = "BBM|Combat|TileMap|Material", EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0"))
	int32 TileMaterialSlotIndex;

	/* 컴포넌트 */
protected:
	/* 루트 씬 컴포넌트 */
	UPROPERTY(Category = "BBM|Combat|TileMap", VisibleAnywhere, BlueprintReadOnly)
	TObjectPtr<USceneComponent> SceneRoot;

	/* 직육면체 타일 인스턴스 렌더링 컴포넌트 (CustomData[0]: 0.0=UnlitOverlayColor, 1.0=LitOverlayColor) */
	UPROPERTY(Category = "BBM|Combat|TileMap", VisibleAnywhere, BlueprintReadOnly)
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
