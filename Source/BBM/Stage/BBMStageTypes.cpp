#include "Stage/BBMStageTypes.h"
#include "Stage/BBMEncounterDefinition.h"

FBBMEncounterPoolConfig::FBBMEncounterPoolConfig() :
	EncounterType(EBBMEncounterType::Combat),
	TypeWeight(1.0f)
{
}

FBBMEncounterPoolConfig::FBBMEncounterPoolConfig(EBBMEncounterType InEncounterType, float InTypeWeight) :
	EncounterType(InEncounterType),
	TypeWeight(FMath::Max(0.0f, InTypeWeight))
{
}

FBBMItemPool::FBBMItemPool() :
	ItemPoolType(EBBMItemPoolType::Hidden)
{
}

FBBMItemPool::FBBMItemPool(EBBMItemPoolType InItemPoolType) :
	ItemPoolType(InItemPoolType)
{
}

FBBMItemPoolOverride::FBBMItemPoolOverride() :
	bOverrideItemPool(false)
{
}

const TArray<TSoftObjectPtr<UBBMItemDefinition>>& FBBMItemPoolOverride::ResolveItemPool(
	const TArray<TSoftObjectPtr<UBBMItemDefinition>>& InDefaultPool) const
{
	return (bOverrideItemPool == true) ? ItemPool : InDefaultPool;
}

FBBMEncounterSpawnWeight::FBBMEncounterSpawnWeight() :
	EncounterDefinition(nullptr),
	SelectionWeight(1.0f)
{
}

FBBMEncounterSpawnWeight::FBBMEncounterSpawnWeight(const TSoftObjectPtr<UBBMEncounterDefinition>& InDef, float InWeight) :
	EncounterDefinition(InDef),
	SelectionWeight(InWeight)
{
}

FBBMEncounterSpawnWeight::FBBMEncounterSpawnWeight(const UBBMEncounterDefinition* InDef, float InWeight) :
	EncounterDefinition(const_cast<UBBMEncounterDefinition*>(InDef)),
	SelectionWeight(InWeight)
{
}

FBBMPlannedEncounter::FBBMPlannedEncounter() :
	EncounterDefinition(nullptr),
	RewardSeed(0)
{
}

FBBMPlannedEncounter::FBBMPlannedEncounter(const TSoftObjectPtr<UBBMEncounterDefinition>& InEncounterDefinition, int32 InRewardSeed) :
	EncounterDefinition(InEncounterDefinition),
	RewardSeed(InRewardSeed)
{
}

FBBMPlannedEncounter::FBBMPlannedEncounter(const UBBMEncounterDefinition* InEncounterDefinition, int32 InRewardSeed) :
	EncounterDefinition(const_cast<UBBMEncounterDefinition*>(InEncounterDefinition)),
	RewardSeed(InRewardSeed)
{
}

FBBMRuntimeEncounterData::FBBMRuntimeEncounterData() :
	EncounterDefinition(nullptr)
{
}

EBBMEncounterType FBBMRuntimeEncounterData::GetEncounterType() const
{
	if (const UBBMEncounterDefinition* LoadedDef = EncounterDefinition.Get(); LoadedDef != nullptr)
	{
		return LoadedDef->GetEncounterType();
	}

	return EBBMEncounterType::Combat;
}

FBBMRuntimeTreasureEncounterData::FBBMRuntimeTreasureEncounterData() :
	FBBMRuntimeEncounterData()
{
}

FBBMRuntimeCombatEncounterData::FBBMRuntimeCombatEncounterData() :
	FBBMRuntimeEncounterData()
{
}

FBBMRuntimeEventEncounterData::FBBMRuntimeEventEncounterData() :
	FBBMRuntimeEncounterData()
{
}

