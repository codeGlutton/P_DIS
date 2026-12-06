/*****************************************************************//**
 * @file   BBM1DTileMapActor.cpp
 * @brief  BBM(비트 배낭 상인) 1D 타일 맵 액터 구현
 * @date   2026-11-07
 *********************************************************************/

#include "Stage/BBM1DTileMapActor.h"
#include "Stage/BBMRailActorInterface.h"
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

void ABBM1DTileMapActor::InitializeLane(EBBMCombatLane InLane, const TArray<AActor*>& InActors)
{
	ClearLane(InLane);

	FBBM1DCombatLane& TargetLane = GetMutableLane(InLane);
	TargetLane.Slots.Reserve(InActors.Num());

	for (AActor* Actor : InActors)
	{
		if (IsValid(Actor) == false)
		{
			continue;
		}

		if (Actor->GetClass()->ImplementsInterface(UBBMRailActorInterface::StaticClass()) == false)
		{
			UE_LOG(LogTemp, Warning, TEXT("[ABBM1DTileMapActor::InitializeLane] Actor '%s' does not implement IBBMRailActorInterface."), *Actor->GetName());
			continue;
		}

		TargetLane.Slots.Add(Actor);
	}

	SyncLaneActorsTransformAndIndex(InLane);
}

bool ABBM1DTileMapActor::PlaceActorInLane(EBBMCombatLane InLane, AActor* InActor, int32 InPreferredSlotIndex)
{
	if (IsValid(InActor) == false)
	{
		return false;
	}

	if (InActor->GetClass()->ImplementsInterface(UBBMRailActorInterface::StaticClass()) == false)
	{
		UE_LOG(LogTemp, Warning, TEXT("[ABBM1DTileMapActor::PlaceActorInLane] Actor '%s' does not implement IBBMRailActorInterface."), *InActor->GetName());
		return false;
	}

	// 동일 액터가 양 레인에 중복 등록되지 않도록 기존 슬롯에서 먼저 정리함
	RemoveActorFromLane(InActor);

	FBBM1DCombatLane& TargetLane = GetMutableLane(InLane);

	if (InPreferredSlotIndex >= 0)
	{
		if (InPreferredSlotIndex < TargetLane.Slots.Num())
		{
			if (TargetLane.Slots[InPreferredSlotIndex].IsValid() == false)
			{
				TargetLane.Slots[InPreferredSlotIndex] = InActor;
			}
			else
			{
				TargetLane.Slots.Insert(InActor, InPreferredSlotIndex);
			}
		}
		else
		{
			while (TargetLane.Slots.Num() < InPreferredSlotIndex)
			{
				TargetLane.Slots.Add(nullptr);
			}
			TargetLane.Slots.Add(InActor);
		}
	}
	else
	{
		// 선호 인덱스 미지정 시 빈 슬롯이 있으면 재활용하고 없으면 뒤에 추가함
		int32 EmptySlotIndex = INDEX_NONE;
		for (int32 SlotIdx = 0; SlotIdx < TargetLane.Slots.Num(); ++SlotIdx)
		{
			if (TargetLane.Slots[SlotIdx].IsValid() == false)
			{
				EmptySlotIndex = SlotIdx;
				break;
			}
		}

		if (EmptySlotIndex != INDEX_NONE)
		{
			TargetLane.Slots[EmptySlotIndex] = InActor;
		}
		else
		{
			TargetLane.Slots.Add(InActor);
		}
	}

	SyncLaneActorsTransformAndIndex(InLane);
	return true;
}

bool ABBM1DTileMapActor::RemoveActorFromLane(AActor* InActor)
{
	if (InActor == nullptr)
	{
		return false;
	}

	auto TryRemoveFromLane = [this, InActor](EBBMCombatLane LaneToCheck) -> bool
	{
		FBBM1DCombatLane& TargetLane = GetMutableLane(LaneToCheck);
		for (int32 SlotIdx = 0; SlotIdx < TargetLane.Slots.Num(); ++SlotIdx)
		{
			if (TargetLane.Slots[SlotIdx].Get() == InActor)
			{
				TargetLane.Slots.RemoveAt(SlotIdx);
				if (IsValid(InActor) == true && InActor->GetClass()->ImplementsInterface(UBBMRailActorInterface::StaticClass()) == true)
				{
					IBBMRailActorInterface::Execute_SetLaneIndex(InActor, INDEX_NONE);
				}
				SyncLaneActorsTransformAndIndex(LaneToCheck);
				return true;
			}
		}
		return false;
	};

	if (TryRemoveFromLane(EBBMCombatLane::AllyLane) == true)
	{
		return true;
	}

	return TryRemoveFromLane(EBBMCombatLane::EnemyLane);
}

void ABBM1DTileMapActor::ClearLane(EBBMCombatLane InLane)
{
	FBBM1DCombatLane& TargetLane = GetMutableLane(InLane);
	for (const TWeakObjectPtr<AActor>& SlotPtr : TargetLane.Slots)
	{
		AActor* Actor = SlotPtr.Get();
		if (IsValid(Actor) == true && Actor->GetClass()->ImplementsInterface(UBBMRailActorInterface::StaticClass()) == true)
		{
			IBBMRailActorInterface::Execute_SetLaneIndex(Actor, INDEX_NONE);
		}
	}
	TargetLane.Slots.Reset();
}

void ABBM1DTileMapActor::ClearAllLanes()
{
	ClearLane(EBBMCombatLane::AllyLane);
	ClearLane(EBBMCombatLane::EnemyLane);
}

void ABBM1DTileMapActor::ShiftLane(EBBMCombatLane InLane, EBBMLaneShiftDirection InDirection, int32 InStepCount)
{
	if (InStepCount <= 0)
	{
		return;
	}

	FBBM1DCombatLane& TargetLane = GetMutableLane(InLane);
	if (TargetLane.Slots.IsEmpty() == true)
	{
		return;
	}

	if (InDirection == EBBMLaneShiftDirection::Backward)
	{
		// 후퇴: 앞쪽에 nullptr 빈 슬롯을 삽입해 전체를 뒤로 밀어냄
		for (int32 StepIdx = 0; StepIdx < InStepCount; ++StepIdx)
		{
			TargetLane.Slots.Insert(nullptr, 0);
		}
	}
	else if (InDirection == EBBMLaneShiftDirection::Frontward)
	{
		// 전진: 앞쪽 빈 슬롯을 제거해 앞으로 당김
		for (int32 StepIdx = 0; StepIdx < InStepCount && TargetLane.Slots.Num() > 0; ++StepIdx)
		{
			if (TargetLane.Slots[0].IsValid() == false)
			{
				TargetLane.Slots.RemoveAt(0);
			}
			else
			{
				break;
			}
		}
	}

	SyncLaneActorsTransformAndIndex(InLane);
}

void ABBM1DTileMapActor::SwapSlots(EBBMCombatLane InLane, int32 InSlotA, int32 InSlotB)
{
	FBBM1DCombatLane& TargetLane = GetMutableLane(InLane);
	if (TargetLane.Slots.IsValidIndex(InSlotA) == true && TargetLane.Slots.IsValidIndex(InSlotB) == true)
	{
		TargetLane.Slots.Swap(InSlotA, InSlotB);
		SyncLaneActorsTransformAndIndex(InLane);
	}
}

AActor* ABBM1DTileMapActor::GetFrontlineActor(EBBMCombatLane InLane) const
{
	const FBBM1DCombatLane& TargetLane = GetConstLane(InLane);
	for (const TWeakObjectPtr<AActor>& SlotPtr : TargetLane.Slots)
	{
		AActor* Actor = SlotPtr.Get();
		if (IsValid(Actor) == true)
		{
			return Actor;
		}
	}

	return nullptr;
}

TArray<AActor*> ABBM1DTileMapActor::GetActorsInLane(EBBMCombatLane InLane) const
{
	const FBBM1DCombatLane& TargetLane = GetConstLane(InLane);
	TArray<AActor*> ResultActors;
	ResultActors.Reserve(TargetLane.Slots.Num());

	for (const TWeakObjectPtr<AActor>& SlotPtr : TargetLane.Slots)
	{
		AActor* Actor = SlotPtr.Get();
		if (IsValid(Actor) == true)
		{
			ResultActors.Add(Actor);
		}
	}

	return ResultActors;
}

TArray<AActor*> ABBM1DTileMapActor::GetAllLaneActors() const
{
	TArray<AActor*> ResultActors;
	ResultActors.Reserve(AllyLane.Slots.Num() + EnemyLane.Slots.Num());

	for (const TWeakObjectPtr<AActor>& SlotPtr : AllyLane.Slots)
	{
		AActor* Actor = SlotPtr.Get();
		if (IsValid(Actor) == true)
		{
			ResultActors.Add(Actor);
		}
	}

	for (const TWeakObjectPtr<AActor>& SlotPtr : EnemyLane.Slots)
	{
		AActor* Actor = SlotPtr.Get();
		if (IsValid(Actor) == true)
		{
			ResultActors.Add(Actor);
		}
	}

	return ResultActors;
}

int32 ABBM1DTileMapActor::GetSlotIndexOfActor(const AActor* InActor) const
{
	if (InActor == nullptr)
	{
		return INDEX_NONE;
	}

	for (int32 SlotIdx = 0; SlotIdx < AllyLane.Slots.Num(); ++SlotIdx)
	{
		if (AllyLane.Slots[SlotIdx].Get() == InActor)
		{
			return SlotIdx;
		}
	}

	for (int32 SlotIdx = 0; SlotIdx < EnemyLane.Slots.Num(); ++SlotIdx)
	{
		if (EnemyLane.Slots[SlotIdx].Get() == InActor)
		{
			return SlotIdx;
		}
	}

	return INDEX_NONE;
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

void ABBM1DTileMapActor::RelocateAndReset(const FTransform& InCenterTransform)
{
	ClearAllLanes();
	SetActorTransform(InCenterTransform, false, nullptr, ETeleportType::TeleportPhysics);
	RebuildTiles();
	ClearAllLitTiles();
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

bool ABBM1DTileMapActor::IsTileLit(int32 InTileIndex) const
{
	if (CachedTileLitStates.IsValidIndex(InTileIndex) == true)
	{
		return CachedTileLitStates[InTileIndex];
	}

	return false;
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

void ABBM1DTileMapActor::SyncLaneActorsTransformAndIndex(EBBMCombatLane InLane)
{
	const FBBM1DCombatLane& TargetLane = GetConstLane(InLane);
	for (int32 SlotIdx = 0; SlotIdx < TargetLane.Slots.Num(); ++SlotIdx)
	{
		AActor* Actor = TargetLane.Slots[SlotIdx].Get();
		if (IsValid(Actor) == false)
		{
			continue;
		}

		if (Actor->GetClass()->ImplementsInterface(UBBMRailActorInterface::StaticClass()) == true)
		{
			IBBMRailActorInterface::Execute_SetLaneIndex(Actor, SlotIdx);
		}

		const FTransform SlotTransform = GetSlotTransform(InLane, SlotIdx);
		Actor->SetActorTransform(SlotTransform, false, nullptr, ETeleportType::TeleportPhysics);
	}
}

FBBM1DCombatLane& ABBM1DTileMapActor::GetMutableLane(EBBMCombatLane InLane)
{
	return (InLane == EBBMCombatLane::AllyLane) ? AllyLane : EnemyLane;
}

const FBBM1DCombatLane& ABBM1DTileMapActor::GetConstLane(EBBMCombatLane InLane) const
{
	return (InLane == EBBMCombatLane::AllyLane) ? AllyLane : EnemyLane;
}
