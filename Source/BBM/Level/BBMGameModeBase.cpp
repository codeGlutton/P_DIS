#include "Level/BBMGameModeBase.h"
#include "Save/BBMGameDataSubsystem.h"
#include "Stage/BBMStageSubsystem.h"
#include "UI/ViewModel/Common/BBMLoadingViewModel.h"
#include "UI/ViewModel/Common/BBMSaveIndicatorViewModel.h"
#include "UI/Widget/Common/BBMLoadingWidget.h"
#include "UI/Widget/Common/BBMSaveIndicatorWidget.h"
#include "WorldUISubsystem.h"
#include "Widget/WorldUserWidgetBase.h"
#include "ViewModel/WorldViewModelBase.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

namespace BBMGameModeWidgetKeys
{
	static const FName SaveIndicator(TEXT("SaveIndicator"));
	static const FName Loading(TEXT("Loading"));
}

ABBMGameModeBase::ABBMGameModeBase()
{
	// 베이스 게임모드는 폰 및 플레이어 컨트롤러를 기본적으로 비워둠 (파생 클래스에서 필요 시 지정)
	PlayerControllerClass = nullptr;
	DefaultPawnClass = nullptr;

	// 모든 레벨에서 공통 사용하는 세이브 인디케이터 UI를 자동 생성 목록에 등록함
	FBBMWorldUIConfig SaveIndicatorConfig;
	SaveIndicatorConfig.WidgetKey = BBMGameModeWidgetKeys::SaveIndicator;
	SaveIndicatorConfig.CreationPhase = EBBMWidgetCreationPhase::BeforeEncounter;
	SaveIndicatorConfig.WidgetConfig.WidgetClass = UBBMSaveIndicatorWidget::StaticClass();
	SaveIndicatorConfig.ViewModelConfig.ViewModelClass = UBBMSaveIndicatorViewModel::StaticClass();
	AutoCreateUIs.Add(SaveIndicatorConfig);

	// 모든 레벨에서 공통 사용하는 로딩 UI를 자동 생성 목록에 등록함
	FBBMWorldUIConfig LoadingConfig;
	LoadingConfig.WidgetKey = BBMGameModeWidgetKeys::Loading;
	LoadingConfig.CreationPhase = EBBMWidgetCreationPhase::BeforeEncounter;
	LoadingConfig.WidgetConfig.WidgetClass = UBBMLoadingWidget::StaticClass();
	LoadingConfig.ViewModelConfig.ViewModelClass = UBBMLoadingViewModel::StaticClass();
	AutoCreateUIs.Add(LoadingConfig);
}

void ABBMGameModeBase::BeginPlay()
{
	Super::BeginPlay();

	// 1단계: 인카운터 초기화 전 처리 실행 훅
	PreInitializeLevelSpecificGameMode();

	// 2단계: 인카운터 초기화 전 UI 생성 (예: FadeLoading 위젯 등)
	CreateWorldUIsByPhase(EBBMWidgetCreationPhase::BeforeEncounter);

	// 3단계: 레벨 특화 게임모드 초기화 실행 (스테이지 게임모드에서 인카운터 배치 실행)
	InitializeLevelSpecificGameMode();

	// 4단계: 인카운터 초기화 후 UI 생성 (예: 인게임 전투 HUD 등)
	CreateWorldUIsByPhase(EBBMWidgetCreationPhase::AfterEncounter);

	// 5단계: 인카운터 초기화 후 처리 실행 훅
	PostInitializeLevelSpecificGameMode();
}

void ABBMGameModeBase::CreateWorldUIsByPhase(EBBMWidgetCreationPhase Phase)
{
	UWorld* World = GetWorld();
	if (World == nullptr)
	{
		return;
	}

	UWorldUISubsystem* UISS = World->GetSubsystem<UWorldUISubsystem>();
	if (UISS == nullptr)
	{
		return;
	}

	for (const FBBMWorldUIConfig& Config : AutoCreateUIs)
	{
		if (Config.CreationPhase != Phase || Config.WidgetKey == NAME_None)
		{
			continue;
		}

		UWorldUserWidgetBase* CreatedWidget = nullptr;
		if (Config.WidgetConfig.WidgetClass != nullptr)
		{
			CreatedWidget = UISS->CreateAndRegisterWidgetByConfig(Config.WidgetKey, Config.WidgetConfig);
		}

		UWorldViewModelBase* CreatedViewModel = nullptr;
		if (Config.ViewModelConfig.ViewModelClass != nullptr)
		{
			CreatedViewModel = UISS->CreateAndRegisterViewModelByConfig(Config.WidgetKey, Config.ViewModelConfig);
		}

		// 위젯과 ViewModel이 모두 생성된 경우에만 수동 바인딩 연결
		if (CreatedWidget != nullptr && CreatedViewModel != nullptr)
		{
			CreatedWidget->SetViewModelInstance(CreatedViewModel);
		}
	}
}

void ABBMGameModeBase::PreInitializeLevelSpecificGameMode()
{
#if PLATFORM_DESKTOP
	// PC 환경에서는 타이틀 및 인게임 레벨 진입 시 마우스 커서를 표시함
	UWorld* World = GetWorld();
	if (World != nullptr)
	{
		APlayerController* PlayerController = World->GetFirstPlayerController();
		if (PlayerController != nullptr)
		{
			PlayerController->SetShowMouseCursor(true);
		}
	}
#endif
}

void ABBMGameModeBase::InitializeLevelSpecificGameMode()
{
	if (UWorld* World = GetWorld())
	{
		if (UWorldUISubsystem* UISS = World->GetSubsystem<UWorldUISubsystem>())
		{
			UBBMSaveIndicatorViewModel* SaveIndicatorVM = GetSaveIndicatorViewModel();
			if (SaveIndicatorVM != nullptr)
			{
				SaveIndicatorVM->FinishInitialization();
				BindSaveIndicatorDelegates(SaveIndicatorVM);
			}

			UBBMLoadingViewModel* LoadingVM = UISS->GetViewModelAs<UBBMLoadingViewModel>(BBMGameModeWidgetKeys::Loading);
			if (LoadingVM != nullptr)
			{
				LoadingVM->FinishInitialization();
				BindStageTransitionDelegates(LoadingVM);
			}
		}
	}
}

void ABBMGameModeBase::PostInitializeLevelSpecificGameMode()
{
}

void ABBMGameModeBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnbindSaveIndicatorDelegates();
	UnbindStageTransitionDelegates();

	Super::EndPlay(EndPlayReason);
}

void ABBMGameModeBase::BindSaveIndicatorDelegates(UBBMSaveIndicatorViewModel* SaveIndicatorVM)
{
	// 재호출 시 중복 바인딩을 방지하기 위해 기존 세이브 대리자 연결을 먼저 해제함
	UnbindSaveIndicatorDelegates();

	if (SaveIndicatorVM == nullptr)
	{
		UE_LOG(LogTemp, Warning, TEXT("[BBMGameModeBase] SaveIndicator 뷰모델을 찾을 수 없어 저장 알림 바인딩을 건너뜀"));
		return;
	}

	UGameInstance* GameInstance = GetGameInstance();
	if (GameInstance == nullptr)
	{
		UE_LOG(LogTemp, Warning, TEXT("[BBMGameModeBase] GameInstance가 유효하지 않아 저장 알림 대리자 바인딩을 건너뜀"));
		return;
	}

	UBBMGameDataSubsystem* GameDataSubsystem = GameInstance->GetSubsystem<UBBMGameDataSubsystem>();
	if (GameDataSubsystem == nullptr)
	{
		UE_LOG(LogTemp, Warning, TEXT("[BBMGameModeBase] UBBMGameDataSubsystem을 찾을 수 없어 저장 알림 대리자 바인딩을 건너뜀"));
		return;
	}

	SaveStartedHandle = GameDataSubsystem->OnSaveStartedNative.AddUObject(this, &ABBMGameModeBase::HandleSaveStarted);
	SaveCompletedHandle = GameDataSubsystem->OnSaveCompletedNative.AddUObject(this, &ABBMGameModeBase::HandleSaveCompleted);
}

void ABBMGameModeBase::UnbindSaveIndicatorDelegates()
{
	UGameInstance* GameInstance = GetGameInstance();
	if (GameInstance == nullptr)
	{
		UE_LOG(LogTemp, Warning, TEXT("[BBMGameModeBase] GameInstance가 유효하지 않아 저장 알림 대리자 바인딩을 건너뜀"));
		return;
	}

	UBBMGameDataSubsystem* GameDataSubsystem = GameInstance->GetSubsystem<UBBMGameDataSubsystem>();
	if (GameDataSubsystem == nullptr)
	{
		UE_LOG(LogTemp, Warning, TEXT("[BBMGameModeBase] UBBMGameDataSubsystem을 찾을 수 없어 저장 알림 대리자 바인딩을 건너뜀"));
		return;
	}

	if (GameDataSubsystem != nullptr)
	{
		if (SaveStartedHandle.IsValid() == true)
		{
			GameDataSubsystem->OnSaveStartedNative.Remove(SaveStartedHandle);
		}
		if (SaveCompletedHandle.IsValid() == true)
		{
			GameDataSubsystem->OnSaveCompletedNative.Remove(SaveCompletedHandle);
		}
	}

	SaveStartedHandle.Reset();
	SaveCompletedHandle.Reset();
}

UBBMSaveIndicatorViewModel* ABBMGameModeBase::GetSaveIndicatorViewModel() const
{
	UWorld* World = GetWorld();
	if (World == nullptr)
	{
		return nullptr;
	}

	UWorldUISubsystem* WorldUISubsystem = World->GetSubsystem<UWorldUISubsystem>();
	if (WorldUISubsystem == nullptr)
	{
		return nullptr;
	}

	return WorldUISubsystem->GetViewModelAs<UBBMSaveIndicatorViewModel>(BBMGameModeWidgetKeys::SaveIndicator);
}

void ABBMGameModeBase::HandleSaveStarted()
{
	UBBMSaveIndicatorViewModel* SaveIndicatorVM = GetSaveIndicatorViewModel();
	if (SaveIndicatorVM == nullptr)
	{
		UE_LOG(LogTemp, Warning, TEXT("[BBMGameModeBase] SaveIndicator 뷰모델을 찾을 수 없어 세이브 인디케이터 전환을 건너뜀"));
		return;
	}

	SaveIndicatorVM->RequestToOpenWithAnim();
}

void ABBMGameModeBase::HandleSaveCompleted(bool bInSuccess)
{
	UBBMSaveIndicatorViewModel* SaveIndicatorVM = GetSaveIndicatorViewModel();
	if (SaveIndicatorVM == nullptr)
	{
		UE_LOG(LogTemp, Warning, TEXT("[BBMGameModeBase] SaveIndicator 뷰모델을 찾을 수 없어 세이브 인디케이터 전환을 건너뜀"));
		return;
	}

	SaveIndicatorVM->RequestToCloseWithAnim();
}

void ABBMGameModeBase::BindStageTransitionDelegates(UBBMLoadingViewModel* LoadingVM)
{
	UnbindStageTransitionDelegates();

	UGameInstance* GameInstance = GetGameInstance();
	if (GameInstance == nullptr)
	{
		return;
	}

	UBBMStageSubsystem* StageSubsystem = GameInstance->GetSubsystem<UBBMStageSubsystem>();
	if (StageSubsystem == nullptr)
	{
		return;
	}

	TransitionStartedHandle = StageSubsystem->OnTransitionStartedNative.AddUObject(
		this,
		&ABBMGameModeBase::HandleStageTransitionStarted
	);
	TransitionPreparedHandle = StageSubsystem->OnTransitionPreparedNative.AddUObject(
		this,
		&ABBMGameModeBase::HandleStageTransitionPrepared
	);
}

void ABBMGameModeBase::UnbindStageTransitionDelegates()
{
	if (UGameInstance* GameInstance = GetGameInstance())
	{
		if (UBBMStageSubsystem* StageSubsystem = GameInstance->GetSubsystem<UBBMStageSubsystem>())
		{
			if (TransitionStartedHandle.IsValid() == true)
			{
				StageSubsystem->OnTransitionStartedNative.Remove(TransitionStartedHandle);
			}
			if (TransitionPreparedHandle.IsValid() == true)
			{
				StageSubsystem->OnTransitionPreparedNative.Remove(TransitionPreparedHandle);
			}
		}
	}

	TransitionStartedHandle.Reset();
	TransitionPreparedHandle.Reset();
}

UBBMLoadingViewModel* ABBMGameModeBase::GetLoadingViewModel() const
{
	UWorld* World = GetWorld();
	if (World == nullptr)
	{
		return nullptr;
	}

	UWorldUISubsystem* WorldUISubsystem = World->GetSubsystem<UWorldUISubsystem>();
	if (WorldUISubsystem == nullptr)
	{
		return nullptr;
	}

	return WorldUISubsystem->GetViewModelAs<UBBMLoadingViewModel>(BBMGameModeWidgetKeys::Loading);
}

void ABBMGameModeBase::HandleStageTransitionStarted()
{
	UBBMLoadingViewModel* LoadingVM = GetLoadingViewModel();
	if (LoadingVM != nullptr)
	{
		LoadingVM->RequestToOpenWithAnim();
	}
}

void ABBMGameModeBase::HandleStageTransitionPrepared()
{
	auto CommitTransition = [this](){
		if (UGameInstance* GameInstance = GetGameInstance())
		{
			if (UBBMStageSubsystem* StageSubsystem = GameInstance->GetSubsystem<UBBMStageSubsystem>())
			{
				StageSubsystem->CommitTransition();
			}
		}
	};

	UBBMLoadingViewModel* LoadingVM = GetLoadingViewModel();
	if (LoadingVM == nullptr)
	{
		CommitTransition();
		return;
	}

	// 로딩 UI 닫기(FadeOut) 완료 시점에 실제 준비된 전환 커밋을 실행함
	LoadingVM->RequestToCloseWithAnim(FWorldUIOnWidgetAnimFinishedSignature::CreateWeakLambda(this, [CommitTransition](bool bInterrupted)
	{
		if (bInterrupted == false)
		{
			CommitTransition();
		}
	}));
}
