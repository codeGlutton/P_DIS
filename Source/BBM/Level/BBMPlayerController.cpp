#include "Level/BBMPlayerController.h"
#include "Save/BBMGameDataSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"

#if WITH_EDITOR || !UE_BUILD_SHIPPING
#include "Combat/Pawn/BBMCombatantBase.h"
#include "Combat/BBMCombatManagerSubsystem.h"
#include "Combat/BBMCombatTypes.h"
#include "Combat/GAS/BBMAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "InputCoreTypes.h"
#endif

ABBMPlayerController::ABBMPlayerController()
{
	bShowMouseCursor = true;
	bEnableClickEvents = true;
	bEnableMouseOverEvents = true;
}

void ABBMPlayerController::BeginPlay()
{
	Super::BeginPlay();
}

void ABBMPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	UGameInstance* GameInstance = GetGameInstance();
	if (GameInstance != nullptr)
	{
		UBBMGameDataSubsystem* GameDataSS = GameInstance->GetSubsystem<UBBMGameDataSubsystem>();
		if (GameDataSS != nullptr)
		{
			GameDataSS->RegisterIMCs(GetLocalPlayer());
		}
	}

#if WITH_EDITOR || !UE_BUILD_SHIPPING
	if (InputComponent != nullptr)
	{
		InputComponent->BindKey(EKeys::F3, IE_Pressed, this, &ABBMPlayerController::OnF3Pressed);
		InputComponent->BindKey(EKeys::F4, IE_Pressed, this, &ABBMPlayerController::OnF4Pressed);
	}
#endif
}

#if WITH_EDITOR || !UE_BUILD_SHIPPING
bool ABBMPlayerController::ProcessConsoleExec(const TCHAR* Cmd, FOutputDevice& Ar, UObject* Executor)
{
	if (FParse::Command(&Cmd, TEXT("bbm.SimulateTurn")) == true)
	{
		SimulateCombatTurn();
		return true;
	}
	if (FParse::Command(&Cmd, TEXT("bbm.Win")) == true)
	{
		ForceWinCombat();
		return true;
	}

	return Super::ProcessConsoleExec(Cmd, Ar, Executor);
}

void ABBMPlayerController::SimulateCombatTurn()
{
	UWorld* World = GetWorld();
	if (World == nullptr)
	{
		return;
	}

	UBBMCombatManagerSubsystem* CombatMgr = World->GetSubsystem<UBBMCombatManagerSubsystem>();
	if (CombatMgr == nullptr)
	{
		UE_LOG(LogTemp, Warning, TEXT("[ABBMPlayerController::SimulateCombatTurn] CombatManagerSubsystem is null."));
		return;
	}

	FBBMTurnVisualResult TurnResult;
	const bool bResult = CombatMgr->SimulateTurn(TurnResult);
	UE_LOG(LogTemp, Log, TEXT("[ABBMPlayerController::SimulateCombatTurn] SimulateTurn Result=%s, BeatResults Count=%d"),
		(bResult == true) ? TEXT("True") : TEXT("False"), TurnResult.BeatResults.Num());
}

void ABBMPlayerController::ForceWinCombat()
{
	UWorld* World = GetWorld();
	if (World == nullptr)
	{
		return;
	}

	UBBMCombatManagerSubsystem* CombatMgr = World->GetSubsystem<UBBMCombatManagerSubsystem>();
	if (CombatMgr == nullptr)
	{
		UE_LOG(LogTemp, Warning, TEXT("[ABBMPlayerController::ForceWinCombat] CombatManagerSubsystem is null."));
		return;
	}

	TArray<ABBMCombatantBase*> Enemies = CombatMgr->GetLivingCombatantsInLane(EBBMCombatLane::EnemyLane);
	for (ABBMCombatantBase* Enemy : Enemies)
	{
		if (Enemy != nullptr && Enemy->GetAbilitySystemComponent() != nullptr)
		{
			Enemy->GetAbilitySystemComponent()->SetNumericAttributeBase(UBBMAttributeSet::GetHealthAttribute(), 0.0f);
		}
	}

	FBBMTurnVisualResult TurnResult;
	CombatMgr->SimulateTurn(TurnResult);
	UE_LOG(LogTemp, Log, TEXT("[ABBMPlayerController::ForceWinCombat] Set %d enemies health to 0 and triggered SimulateTurn."), Enemies.Num());
}

void ABBMPlayerController::OnF3Pressed()
{
	SimulateCombatTurn();
}

void ABBMPlayerController::OnF4Pressed()
{
	ForceWinCombat();
}
#endif
