#include "Combat/BBM1DTileMapActor.h"
#include "Global/BBMGlobalSettings.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

ABBM1DTileMapActor::ABBM1DTileMapActor() :
	bUseGlobalArenaSettings(true),
	TileSize(FVector(100.0f, 100.0f, 10.0f)),
	CenterOffset(180.0f),
	SlotSpacing(120.0f),
	SlotsPerLane(3),
	CenterReservedTileCount(2),
	TileMesh(nullptr),
	LitOverlayColor(FLinearColor(1.0f, 0.85f, 0.2f, 1.0f)),
	UnlitOverlayColor(FLinearColor(0.15f, 0.15f, 0.2f, 0.0f)),
	LitOverlayColorParameterName(TEXT("LitOverlayColor")),
	UnlitOverlayColorParameterName(TEXT("UnlitOverlayColor")),
	TileMaterialSlotIndex(0),
	TileMaterialInstance(nullptr)
{
	PrimaryActorTick.bCanEverTick = false;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	RootComponent = SceneRoot;

	TileISMComponent = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("TileISMComponent"));
	TileISMComponent->SetupAttachment(RootComponent);
	TileISMComponent->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	TileISMComponent->SetCollisionResponseToAllChannels(ECR_Block);
	// CustomData[0]을 3D 바닥 단일 발광 보간(0.0=UnlitOverlayColor, 1.0=LitOverlayColor) 제어용으로 할당함
	TileISMComponent->NumCustomDataFloats = 1;

	// 기본 큐브 스태틱 메시 로드
	static ConstructorHelpers::FObjectFinder<UStaticMesh> DefaultCubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (DefaultCubeFinder.Succeeded() == true)
	{
		TileMesh = DefaultCubeFinder.Object;
		TileISMComponent->SetStaticMesh(TileMesh);
	}
}

void ABBM1DTileMapActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	RebuildTiles();
}

void ABBM1DTileMapActor::BeginPlay()
{
	Super::BeginPlay();
	RebuildTiles();
}

#if WITH_EDITOR
void ABBM1DTileMapActor::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	ApplyOverlayColorsToMaterial();
}
#endif

void ABBM1DTileMapActor::RebuildTiles()
{
	if (TileISMComponent == nullptr)
	{
		return;
	}

	// 스태틱 메시 동기화
	if (TileMesh != nullptr && TileISMComponent->GetStaticMesh() != TileMesh)
	{
		TileISMComponent->SetStaticMesh(TileMesh);
		TileMaterialInstance = nullptr;
	}

	TileISMComponent->ClearInstances();
	CachedAllTileTransforms.Reset();
	CachedAllyTileTransforms.Reset();
	CachedEnemyTileTransforms.Reset();
	CachedAllySlotTransforms.Reset();
	CachedEnemySlotTransforms.Reset();
	CachedTileLitStates.Reset();

	int32 TotalTileCount = 0;
	int32 AllySlots = 0;
	int32 ReservedCenter = 0;
	int32 EnemySlots = 0;

	if (bUseGlobalArenaSettings == true)
	{
		UBBMGlobalSettings::GetArenaLayoutCounts(TotalTileCount, AllySlots, ReservedCenter, EnemySlots);
		SlotsPerLane = AllySlots;
		CenterReservedTileCount = ReservedCenter;
	}
	else
	{
		AllySlots = FMath::Max(1, SlotsPerLane);
		EnemySlots = AllySlots;
		ReservedCenter = FMath::Max(0, CenterReservedTileCount);
		SlotsPerLane = AllySlots;
		CenterReservedTileCount = ReservedCenter;
		TotalTileCount = AllySlots + ReservedCenter + EnemySlots;
	}

	const FVector LineForward = GetActorForwardVector();
	const FVector CenterLocation = GetActorLocation();
	const FRotator CenterRotation = GetActorRotation();

	const FRotator FacingEnemyRotation = CenterRotation;
	const FRotator FacingAllyRotation = (CenterRotation + FRotator(0.0f, 180.0f, 0.0f)).GetNormalized();

	// 언리얼 기본 Cube(100x100x100) 기준 스케일 계산
	const FVector TileScale = FVector(
		FMath::Max(0.01f, TileSize.X / 100.0f),
		FMath::Max(0.01f, TileSize.Y / 100.0f),
		FMath::Max(0.01f, TileSize.Z / 100.0f)
	);

	if (TotalTileCount <= 0)
	{
		return;
	}

	CachedAllTileTransforms.Reserve(TotalTileCount);
	CachedAllyTileTransforms.SetNum(AllySlots);
	CachedAllySlotTransforms.SetNum(AllySlots);
	CachedEnemyTileTransforms.Reserve(EnemySlots);
	CachedEnemySlotTransforms.Reserve(EnemySlots);
	CachedTileLitStates.Init(false, TotalTileCount);

	// 중앙 대치 기준점 기준 0번 최전방 슬롯까지의 거리 동기화
	if (AllySlots > 0)
	{
		CenterOffset = (static_cast<float>(ReservedCenter + 1) * 0.5f) * SlotSpacing;
	}

	const float HalfSpanIndex = static_cast<float>(TotalTileCount - 1) * 0.5f;
	for (int32 TileIdx = 0; TileIdx < TotalTileCount; ++TileIdx)
	{
		const float SignedDist = (static_cast<float>(TileIdx) - HalfSpanIndex) * SlotSpacing;
		const FVector TileLocation = CenterLocation + (LineForward * SignedDist);
		const FTransform TileWorldTransform(CenterRotation, TileLocation, TileScale);

		const int32 InstanceIdx = TileISMComponent->AddInstance(TileWorldTransform, true);
		TileISMComponent->SetCustomDataValue(InstanceIdx, 0, 0.0f, false);
		CachedAllTileTransforms.Add(TileWorldTransform);

		if (TileIdx < AllySlots)
		{
			// 아군 레인은 중앙에 가장 가까운 우측 칸이 Slot 0(최전방)이 되도록 역순 매핑함
			const int32 AllySlotIndex = (AllySlots - 1) - TileIdx;
			CachedAllyTileTransforms[AllySlotIndex] = TileWorldTransform;

			const FVector SlotLocation = TileLocation + FVector(0.0f, 0.0f, TileSize.Z * 0.5f);
			CachedAllySlotTransforms[AllySlotIndex] = FTransform(FacingEnemyRotation, SlotLocation);
		}
		else if (TileIdx >= (AllySlots + ReservedCenter))
		{
			// 적군 레인은 중앙에 가장 가까운 좌측 칸이 Slot 0(최전방)이 되도록 순차 매핑함
			CachedEnemyTileTransforms.Add(TileWorldTransform);

			const FVector SlotLocation = TileLocation + FVector(0.0f, 0.0f, TileSize.Z * 0.5f);
			CachedEnemySlotTransforms.Add(FTransform(FacingAllyRotation, SlotLocation));
		}
	}

	ApplyOverlayColorsToMaterial();
	TileISMComponent->MarkRenderStateDirty();
}

FTransform ABBM1DTileMapActor::GetSlotTransform(EBBMCombatLane InLane, int32 InSlotIndex) const
{
	const TArray<FTransform>& TargetArray = (InLane == EBBMCombatLane::AllyLane)
		? CachedAllySlotTransforms
		: CachedEnemySlotTransforms;

	if (TargetArray.Num() == 0)
	{
		// 캐시가 비어있을 경우 안전 재구축
		const_cast<ABBM1DTileMapActor*>(this)->RebuildTiles();
	}

	const TArray<FTransform>& RecheckedArray = (InLane == EBBMCombatLane::AllyLane)
		? CachedAllySlotTransforms
		: CachedEnemySlotTransforms;

	if (RecheckedArray.IsValidIndex(InSlotIndex) == true)
	{
		return RecheckedArray[InSlotIndex];
	}

	if (RecheckedArray.Num() > 0)
	{
		const int32 ClampedIndex = FMath::Clamp(InSlotIndex, 0, RecheckedArray.Num() - 1);
		return RecheckedArray[ClampedIndex];
	}

	return GetActorTransform();
}

FTransform ABBM1DTileMapActor::GetTileTransform(EBBMCombatLane InLane, int32 InSlotIndex) const
{
	const TArray<FTransform>& TargetArray = (InLane == EBBMCombatLane::AllyLane)
		? CachedAllyTileTransforms
		: CachedEnemyTileTransforms;

	if (TargetArray.Num() == 0)
	{
		const_cast<ABBM1DTileMapActor*>(this)->RebuildTiles();
	}

	const TArray<FTransform>& RecheckedArray = (InLane == EBBMCombatLane::AllyLane)
		? CachedAllyTileTransforms
		: CachedEnemyTileTransforms;

	if (RecheckedArray.IsValidIndex(InSlotIndex) == true)
	{
		return RecheckedArray[InSlotIndex];
	}

	if (RecheckedArray.Num() > 0)
	{
		const int32 ClampedIndex = FMath::Clamp(InSlotIndex, 0, RecheckedArray.Num() - 1);
		return RecheckedArray[ClampedIndex];
	}

	return GetActorTransform();
}

FTransform ABBM1DTileMapActor::GetPhysicalTileTransform(int32 InTileIndex) const
{
	if (CachedAllTileTransforms.IsEmpty() == true)
	{
		const_cast<ABBM1DTileMapActor*>(this)->RebuildTiles();
	}

	if (CachedAllTileTransforms.IsValidIndex(InTileIndex) == true)
	{
		return CachedAllTileTransforms[InTileIndex];
	}

	return GetActorTransform();
}

void ABBM1DTileMapActor::SetBeatLitProgress(int32 InBeatIndex)
{
	int32 StartTileIndex = INDEX_NONE;
	int32 EndTileIndex = INDEX_NONE;
	if (UBBMGlobalSettings::GetCumulativeLitTileRangeForBeat(InBeatIndex, StartTileIndex, EndTileIndex) == false)
	{
		ClearAllLitTiles();
		return;
	}

	ApplyLitTileRange(StartTileIndex, EndTileIndex);
}

void ABBM1DTileMapActor::ClearAllLitTiles()
{
	ApplyLitTileRange(INDEX_NONE, INDEX_NONE);
}

bool ABBM1DTileMapActor::IsTileLit(int32 InTileIndex) const
{
	if (CachedTileLitStates.IsValidIndex(InTileIndex) == true)
	{
		return CachedTileLitStates[InTileIndex];
	}

	return false;
}

void ABBM1DTileMapActor::ApplyOverlayColorsToMaterial()
{
	if (TileISMComponent == nullptr)
	{
		return;
	}

	UMaterialInterface* CurrentMaterial = TileISMComponent->GetMaterial(TileMaterialSlotIndex);
	if (CurrentMaterial == nullptr)
	{
		return;
	}

	UMaterialInstanceDynamic* DynMaterial = Cast<UMaterialInstanceDynamic>(CurrentMaterial);
	if (DynMaterial == nullptr)
	{
		DynMaterial = TileISMComponent->CreateDynamicMaterialInstance(TileMaterialSlotIndex, CurrentMaterial);
	}

	if (DynMaterial != TileMaterialInstance)
	{
		TileMaterialInstance = DynMaterial;
	}

	if (TileMaterialInstance != nullptr)
	{
		if (LitOverlayColorParameterName.IsNone() == false)
		{
			TileMaterialInstance->SetVectorParameterValue(LitOverlayColorParameterName, LitOverlayColor);
		}

		if (UnlitOverlayColorParameterName.IsNone() == false)
		{
			TileMaterialInstance->SetVectorParameterValue(UnlitOverlayColorParameterName, UnlitOverlayColor);
		}
	}
}

void ABBM1DTileMapActor::ApplyLitTileRange(int32 InStartTileIndex, int32 InEndTileIndex)
{
	if (TileISMComponent == nullptr)
	{
		return;
	}

	const int32 InstanceCount = TileISMComponent->GetInstanceCount();
	if (InstanceCount <= 0)
	{
		return;
	}

	if (TileMaterialInstance == nullptr)
	{
		ApplyOverlayColorsToMaterial();
	}

	if (CachedTileLitStates.Num() != InstanceCount)
	{
		CachedTileLitStates.Init(false, InstanceCount);
	}

	const bool bHasValidRange = (InStartTileIndex != INDEX_NONE && InEndTileIndex != INDEX_NONE && InStartTileIndex <= InEndTileIndex);

	for (int32 TileIdx = 0; TileIdx < InstanceCount; ++TileIdx)
	{
		const bool bShouldLit = (bHasValidRange == true) && (TileIdx >= InStartTileIndex && TileIdx <= InEndTileIndex);
		CachedTileLitStates[TileIdx] = bShouldLit;
		TileISMComponent->SetCustomDataValue(TileIdx, 0, (bShouldLit == true) ? 1.0f : 0.0f, false);
	}

	TileISMComponent->MarkRenderStateDirty();
}
