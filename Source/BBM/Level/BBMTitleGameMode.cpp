#include "Level/BBMTitleGameMode.h"
#include "Level/BBMPlayerController.h"

#include "UI/Widget/Title/BBMTitleWidget.h"
#include "UI/Widget/Settings/BBMSettingsWidget.h"
#include "UI/Widget/Title/BBMCharacterSelectWidget.h"
#include "UI/Widget/Title/BBMCreditsWidget.h"

#include "UI/ViewModel/Title/BBMTitleViewModel.h"
#include "UI/ViewModel/Settings/BBMSettingsViewModel.h"
#include "UI/ViewModel/Title/BBMCreditsViewModel.h"
#include "UI/ViewModel/Title/BBMCharacterSelectViewModel.h"

#include "WorldUISubsystem.h"
#include "Engine/World.h"

namespace BBMTitleGameModeWidgetKeys
{
	static const FName TitleMenu(TEXT("TitleMenu"));
	static const FName Settings(TEXT("Settings"));
	static const FName CharacterSelect(TEXT("CharacterSelect"));
	static const FName Credits(TEXT("Credits"));
}

ABBMTitleGameMode::ABBMTitleGameMode()
{
	PlayerControllerClass = ABBMPlayerController::StaticClass();

	// 타이틀 레벨 시작 시 타이틀 메뉴 위젯 및 뷰모델 자동 등록

	FBBMWorldUIConfig TitleMenuConfig;
	TitleMenuConfig.WidgetKey = BBMTitleGameModeWidgetKeys::TitleMenu;
	TitleMenuConfig.CreationPhase = EBBMWidgetCreationPhase::BeforeEncounter;
	TitleMenuConfig.WidgetConfig.WidgetClass = UBBMTitleWidget::StaticClass();
	TitleMenuConfig.ViewModelConfig.ViewModelClass = UBBMTitleViewModel::StaticClass();

	AutoCreateUIs.Add(TitleMenuConfig);

	// 타이틀 레벨 시작 시 세팅 위젯 및 뷰모델 자동 등록

	FBBMWorldUIConfig SettingsConfig;
	SettingsConfig.WidgetKey = BBMTitleGameModeWidgetKeys::Settings;
	SettingsConfig.CreationPhase = EBBMWidgetCreationPhase::BeforeEncounter;
	SettingsConfig.WidgetConfig.WidgetClass = UBBMSettingsWidget::StaticClass();
	SettingsConfig.ViewModelConfig.ViewModelClass = UBBMSettingsViewModel::StaticClass();

	AutoCreateUIs.Add(SettingsConfig);

	// 타이틀 레벨 시작 시 캐릭터	선택 위젯 및 뷰모델 자동 등록

	FBBMWorldUIConfig CharacterSelectConfig;
	CharacterSelectConfig.WidgetKey = BBMTitleGameModeWidgetKeys::CharacterSelect;
	CharacterSelectConfig.CreationPhase = EBBMWidgetCreationPhase::BeforeEncounter;
	CharacterSelectConfig.WidgetConfig.WidgetClass = UBBMCharacterSelectWidget::StaticClass();
	CharacterSelectConfig.ViewModelConfig.ViewModelClass = UBBMCharacterSelectViewModel::StaticClass();

	AutoCreateUIs.Add(CharacterSelectConfig);

	// 타이틀 레벨 시작 시 크레딧 위젯 및 뷰모델 자동 등록

	FBBMWorldUIConfig CreditsConfig;
	CreditsConfig.WidgetKey = BBMTitleGameModeWidgetKeys::Credits;
	CreditsConfig.CreationPhase = EBBMWidgetCreationPhase::BeforeEncounter;
	CreditsConfig.WidgetConfig.WidgetClass = UBBMCreditsWidget::StaticClass();
	CreditsConfig.ViewModelConfig.ViewModelClass = UBBMCreditsViewModel::StaticClass();

	AutoCreateUIs.Add(CreditsConfig);
}

void ABBMTitleGameMode::InitializeLevelSpecificGameMode()
{
	Super::InitializeLevelSpecificGameMode();

	// 타이틀 화면 진입 시 타이틀 ViewModel을 통해 UI 자동 오픈
	if (UWorld* World = GetWorld())
	{
		if (UWorldUISubsystem* UISS = World->GetSubsystem<UWorldUISubsystem>())
		{
			UBBMSettingsViewModel* SettingsVM = UISS->GetViewModelAs<UBBMSettingsViewModel>(BBMTitleGameModeWidgetKeys::Settings);
			if (SettingsVM != nullptr)
			{
				SettingsVM->FinishInitialization();
			}

			UBBMCreditsViewModel* CreditsVM = UISS->GetViewModelAs<UBBMCreditsViewModel>(BBMTitleGameModeWidgetKeys::Credits);
			if (CreditsVM != nullptr)
			{
				CreditsVM->FinishInitialization();
			}

			UBBMCharacterSelectViewModel* CharacterSelectVM = UISS->GetViewModelAs<UBBMCharacterSelectViewModel>(BBMTitleGameModeWidgetKeys::CharacterSelect);
			if (CharacterSelectVM != nullptr)
			{
				CharacterSelectVM->FinishInitialization();
			}

			UBBMTitleViewModel* TitleVM = UISS->GetViewModelAs<UBBMTitleViewModel>(BBMTitleGameModeWidgetKeys::TitleMenu);
			if (TitleVM != nullptr)
			{
				TitleVM->SetSettingsViewModel(SettingsVM);
				TitleVM->SetCreditsViewModel(CreditsVM);
				TitleVM->SetCharacterSelectViewModel(CharacterSelectVM);
				TitleVM->FinishInitialization();

				TitleVM->OpenWithAnim();
			}
		}
	}
}

