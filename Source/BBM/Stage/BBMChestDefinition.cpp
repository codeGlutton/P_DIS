#include "Stage/BBMChestDefinition.h"
#include "Stage/BBMChestActorBase.h"

#define LOCTEXT_NAMESPACE "UBBMChestDefinition"

UBBMChestDefinition::UBBMChestDefinition()
{
	DisplayName = LOCTEXT("DefaultChestDisplayName", "보물 상자");
	ActorClass = ABBMChestActorBase::StaticClass();
}

FPrimaryAssetId UBBMChestDefinition::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(BBMPrimaryAssetTypes::Chest, GetFName());
}

#undef LOCTEXT_NAMESPACE
