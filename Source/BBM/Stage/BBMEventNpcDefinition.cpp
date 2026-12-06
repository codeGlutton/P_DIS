#include "Stage/BBMEventNpcDefinition.h"
#include "Stage/BBMEventNpcBase.h"

#define LOCTEXT_NAMESPACE "UBBMEventNpcDefinition"

UBBMEventNpcDefinition::UBBMEventNpcDefinition()
{
	DisplayName = LOCTEXT("DefaultEventNpcDisplayName", "이벤트 NPC");
	ActorClass = ABBMEventNpcBase::StaticClass();
}

FPrimaryAssetId UBBMEventNpcDefinition::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(BBMPrimaryAssetTypes::EventNpc, GetFName());
}

#undef LOCTEXT_NAMESPACE
