/*****************************************************************//**
 * @file   BBMChestActorBase.cpp
 * @brief  BBM(비트 배낭 상인) 보물 상자 액터 베이스 클래스 구현
 * @date   2026-11-03
 *********************************************************************/

#include "Stage/BBMChestActorBase.h"
#include "Stage/BBMChestDefinition.h"
#include "Stage/BBMRailActorDefinition.h"
#include "Components/StaticMeshComponent.h"

ABBMChestActorBase::ABBMChestActorBase() :
	MeshComponent(nullptr),
	ChestDefinition(nullptr),
	LaneIndex(INDEX_NONE)
{
	PrimaryActorTick.bCanEverTick = false;

	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MeshComponent"));
	SetRootComponent(MeshComponent);
}

void ABBMChestActorBase::PostInitializeComponents()
{
	Super::PostInitializeComponents();

	if (ChestDefinition != nullptr)
	{
		IBBMRailActorInterface::Execute_InitializeFromDefinition(this);
	}
}

void ABBMChestActorBase::BeginPlay()
{
	Super::BeginPlay();
}

void ABBMChestActorBase::SetRailActorDefinition_Implementation(const UBBMRailActorDefinition* InDefinition)
{
	if (InDefinition == nullptr)
	{
		ChestDefinition = nullptr;
		return;
	}

	const UBBMChestDefinition* CastedChestDef = Cast<UBBMChestDefinition>(InDefinition);
	if (CastedChestDef == nullptr)
	{
		UE_LOG(LogTemp, Warning, TEXT("[ABBMChestActorBase::SetRailActorDefinition] Definition '%s' is not UBBMChestDefinition."), *InDefinition->GetName());
		return;
	}

	ChestDefinition = CastedChestDef;
	IBBMRailActorInterface::Execute_InitializeFromDefinition(this);
}

void ABBMChestActorBase::InitializeFromDefinition_Implementation()
{
	// [TODO] 보물 상자 정적 정의 기반 외형·보상 풀 초기화 연동 예정
}

int32 ABBMChestActorBase::GetLaneIndex_Implementation() const
{
	return LaneIndex;
}

void ABBMChestActorBase::SetLaneIndex_Implementation(int32 InLaneIndex)
{
	LaneIndex = FMath::Max<int32>(INDEX_NONE, InLaneIndex);
}

void ABBMChestActorBase::StartDissolve_Implementation()
{
	// [TODO] 보물 상자 디졸브 퇴장 연출 구현 예정
}

const UBBMChestDefinition* ABBMChestActorBase::GetChestDefinition() const
{
	return ChestDefinition;
}

UStaticMeshComponent* ABBMChestActorBase::GetMeshComponent() const
{
	return MeshComponent;
}
