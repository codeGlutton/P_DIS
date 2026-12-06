#include "Combat/Pawn/BBMCombatantDefinition.h"
#include "Combat/Pawn/BBMCombatantBase.h"

#define LOCTEXT_NAMESPACE "UBBMCombatantDefinition"

UBBMCombatantDefinition::UBBMCombatantDefinition() :
	TableKeyName(TEXT("Player")),
	DefaultTeam(EBBMTeamType::Player)
{
	DisplayName = LOCTEXT("DefaultDisplayName", "기본 전투원");
	ActorClass = ABBMCombatantBase::StaticClass();
}

FPrimaryAssetId UBBMCombatantDefinition::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(BBMPrimaryAssetTypes::Combatant, GetFName());
}

FName UBBMCombatantDefinition::GetTableKeyName() const
{
	return TableKeyName;
}

EBBMTeamType UBBMCombatantDefinition::GetDefaultTeam() const
{
	return DefaultTeam;
}

#undef LOCTEXT_NAMESPACE
