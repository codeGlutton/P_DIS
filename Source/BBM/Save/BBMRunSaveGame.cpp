#include "Save/BBMRunSaveGame.h"

const FString UBBMRunSaveGame::SlotName = TEXT("BBMCurrentRun");

UBBMRunSaveGame::UBBMRunSaveGame()
{
	ResetRunData();
}

void UBBMRunSaveGame::ResetRunData()
{
	bHasActiveRun = false;
	PlayerCharacterId = FPrimaryAssetId();
	CurrentHealth = 100.0f;
	MaxHealth = 100.0f;
	CurrentGold = 0;
	SavedInventorySlots.Empty();
	ArchivedEquipments.Empty();
	CurrentRegionId = FPrimaryAssetId();
	CurrentEncounterIndex = 0;
	SavedPlannedEncounters.Empty();
	RngSeed = 0;
}

