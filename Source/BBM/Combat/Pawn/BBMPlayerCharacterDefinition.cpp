#include "Combat/Pawn/BBMPlayerCharacterDefinition.h"
#include "Combat/Pawn/BBMPlayerMerchantBase.h"

#define LOCTEXT_NAMESPACE "UBBMPlayerCharacterDefinition"

UBBMPlayerCharacterDefinition::UBBMPlayerCharacterDefinition() :
	InventoryDefinition(nullptr),
	StartRegionDefinition(nullptr)
{
	DisplayName = LOCTEXT("DefaultDisplayName", "플레이어 상인");
	TableKeyName = FName(TEXT("Player"));
	DefaultTeam = EBBMTeamType::Player;
	ActorClass = ABBMPlayerMerchantBase::StaticClass();
}

FPrimaryAssetId UBBMPlayerCharacterDefinition::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(BBMPrimaryAssetTypes::PlayerCharacter, GetFName());
}

const TSoftObjectPtr<UBBMInventoryDefinition>& UBBMPlayerCharacterDefinition::GetInventoryDefinition() const
{
	return InventoryDefinition;
}

const TSoftObjectPtr<UBBMRegionDefinition>& UBBMPlayerCharacterDefinition::GetStartRegionDefinition() const
{
	return StartRegionDefinition;
}

#undef LOCTEXT_NAMESPACE
