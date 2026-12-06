/*****************************************************************//**
 * @file   BBMEventNpcBase.cpp
 * @brief  BBM(비트 배낭 상인) 용사 만남 방(Event Encounter) 등장 NPC 베이스 폰 클래스 구현
 * @date   2026-11-04
 *********************************************************************/

#include "Stage/BBMEventNpcBase.h"
#include "Stage/BBMEventNpcDefinition.h"
#include "Stage/BBMRailActorDefinition.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#if WITH_EDITORONLY_DATA
#include "Components/ArrowComponent.h"
#endif

ABBMEventNpcBase::ABBMEventNpcBase() :
	CapsuleComponent(nullptr),
	Mesh(nullptr),
#if WITH_EDITORONLY_DATA
	ArrowComponent(nullptr),
#endif
	EventNpcDefinition(nullptr),
	LaneIndex(INDEX_NONE)
{
	PrimaryActorTick.bCanEverTick = false;

	// 1. 루트 캡슐 컴포넌트 생성 및 기본 크기 설정
	CapsuleComponent = CreateDefaultSubobject<UCapsuleComponent>(TEXT("CapsuleComponent"));
	CapsuleComponent->InitCapsuleSize(34.0f, 88.0f);
	CapsuleComponent->SetCollisionProfileName(UCollisionProfile::Pawn_ProfileName);
	CapsuleComponent->CanCharacterStepUpOn = ECB_No;
	CapsuleComponent->SetShouldUpdatePhysicsVolume(true);
	CapsuleComponent->SetCanEverAffectNavigation(false);
	CapsuleComponent->bDynamicObstacle = true;
	RootComponent = CapsuleComponent;

	// 2. 외형 스켈레탈 메시 컴포넌트 생성 및 캡슐 하단 정렬
	Mesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
	Mesh->SetRelativeLocation(FVector(0.0f, 0.0f, -88.0f));
	Mesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	Mesh->SetGenerateOverlapEvents(false);

#if WITH_EDITORONLY_DATA
	// 3. 에디터 전용 방향 화살표 컴포넌트 생성
	ArrowComponent = CreateDefaultSubobject<UArrowComponent>(TEXT("ArrowComponent"));
	ArrowComponent->SetupAttachment(RootComponent);
	ArrowComponent->ArrowColor = FColor(150, 200, 255);
	ArrowComponent->ArrowSize = 1.0f;
	ArrowComponent->bIsScreenSizeScaled = true;
	ArrowComponent->SetVisibility(true);
	ArrowComponent->bHiddenInGame = true;
#endif
}

void ABBMEventNpcBase::PostInitializeComponents()
{
	Super::PostInitializeComponents();

	if (EventNpcDefinition != nullptr)
	{
		IBBMRailActorInterface::Execute_InitializeFromDefinition(this);
	}
}

void ABBMEventNpcBase::SetRailActorDefinition_Implementation(const UBBMRailActorDefinition* InDefinition)
{
	if (InDefinition == nullptr)
	{
		EventNpcDefinition = nullptr;
		return;
	}

	const UBBMEventNpcDefinition* CastedNpcDef = Cast<UBBMEventNpcDefinition>(InDefinition);
	if (CastedNpcDef == nullptr)
	{
		UE_LOG(LogTemp, Warning, TEXT("[ABBMEventNpcBase::SetRailActorDefinition] Definition '%s' is not UBBMEventNpcDefinition."), *InDefinition->GetName());
		return;
	}

	EventNpcDefinition = CastedNpcDef;
	IBBMRailActorInterface::Execute_InitializeFromDefinition(this);
}

void ABBMEventNpcBase::InitializeFromDefinition_Implementation()
{
	// [TODO] 이벤트 NPC 정적 정의 기반 외형·상호작용 초기화 연동 예정
}

int32 ABBMEventNpcBase::GetLaneIndex_Implementation() const
{
	return LaneIndex;
}

void ABBMEventNpcBase::SetLaneIndex_Implementation(int32 InLaneIndex)
{
	LaneIndex = FMath::Max<int32>(INDEX_NONE, InLaneIndex);
}

void ABBMEventNpcBase::StartDissolve_Implementation()
{
	// [TODO] 이벤트 NPC 디졸브 퇴장 연출 구현 예정
}

const UBBMEventNpcDefinition* ABBMEventNpcBase::GetEventNpcDefinition() const
{
	return EventNpcDefinition;
}

UCapsuleComponent* ABBMEventNpcBase::GetCapsuleComponent() const
{
	return CapsuleComponent;
}

USkeletalMeshComponent* ABBMEventNpcBase::GetMesh() const
{
	return Mesh;
}
