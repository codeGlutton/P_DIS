#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Misc/ScopeExit.h"
#include "WorldUITypes.h"
#include "UI/BBMUITypes.h"
#include "Widget/WorldLayerRootWidget.h"
#include "Widget/WorldUserWidgetBase.h"
#include "WorldWidgetTestHelpers.h"
#include "UI/Widget/Common/BBMLoadingWidget.h"
#include "UI/ViewModel/Common/BBMLoadingViewModel.h"
#include "UI/Widget/Common/BBMSaveIndicatorWidget.h"
#include "UI/ViewModel/Common/BBMSaveIndicatorViewModel.h"
#include "Global/BBMGlobalDefinition.h"
#include "Global/BBMGlobalLogic.h"
#include "Global/DISGlobalSubsystem.h"
#include "Save/BBMGameDataSubsystem.h"
#include "WorldUISubsystem.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "ViewModel/WorldViewModelBase.h"
#include "ViewModel/WorldHoldViewModelBase.h"
#include "ViewModel/SingleAnimTransition.h"
#include "ViewModel/DualAnimTransition.h"
#include "GameFramework/WorldSettings.h"
#include "GameFramework/PlayerState.h"
#include "Containers/Ticker.h"
#include "TimerManager.h"
#include "UI/ViewModel/Title/BBMTitleViewModel.h"
#include "UI/ViewModel/Settings/BBMSettingsViewModel.h"
#include "UI/ViewModel/Title/BBMCharacterSelectViewModel.h"
#include "UI/ViewModel/Title/BBMCreditsViewModel.h"
#include "Level/BBMGameModeBase.h"
#include "Level/BBMTitleGameMode.h"
#include "Level/BBMStageGameMode.h"
#include "Level/BBMPlayerController.h"
#include "GameFramework/PlayerController.h"
#include "Level/BBMCameraActorBase.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/NamedSlot.h"
#include "Animation/WidgetAnimation.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "MovieScene.h"
#include "UObject/StrongObjectPtr.h"
#include "Internationalization/Internationalization.h"
#include "Internationalization/Culture.h"
#include "Stage/BBMStageSubsystem.h"
#include "Stage/BBMRegionDefinition.h"
#include "Stage/BBMEncounterDefinition.h"
#include "Combat/Pawn/BBMPlayerCharacterDefinition.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	// 범용 테스트에서 UBBMTitleViewModel 초기화 전 필수 서브 ViewModel 3종을 주입하는 헬퍼
	void PrepareTitleSubViewModels(UObject* Outer, UWorldViewModelBase* BaseVM)
	{
		UBBMTitleViewModel* TitleVM = Cast<UBBMTitleViewModel>(BaseVM);
		if (Outer == nullptr || TitleVM == nullptr)
		{
			return;
		}

		UBBMSettingsViewModel* SettingsVM = NewObject<UBBMSettingsViewModel>(Outer);
		UBBMCharacterSelectViewModel* CharacterSelectVM = NewObject<UBBMCharacterSelectViewModel>(Outer);
		UBBMCreditsViewModel* CreditsVM = NewObject<UBBMCreditsViewModel>(Outer);

		TitleVM->SetSettingsViewModel(SettingsVM);
		TitleVM->SetCharacterSelectViewModel(CharacterSelectVM);
		TitleVM->SetCreditsViewModel(CreditsVM);
	}

	// 테스트 월드에서 GFrameCounter를 증가시키며 지정 프레임 수만큼 틱(TimerManager 포함)을 진행하는 헬퍼
	void TickTestWorldFrames(UWorld* InWorld, int32 InFrameCount, float InDeltaSeconds)
	{
		if (InWorld == nullptr || InFrameCount <= 0)
		{
			return;
		}

		for (int32 FrameIndex = 0; FrameIndex < InFrameCount; ++FrameIndex)
		{
			++GFrameCounter;
			InWorld->Tick(LEVELTICK_All, InDeltaSeconds);
		}
	}
}

struct FBBMWidgetScopedTestWorld
{
	UWorld* World = nullptr;

	FBBMWidgetScopedTestWorld()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("BBMWidgetTestWorld"));
		if (World != nullptr)
		{
			FWorldContext& WorldContext = GEngine->CreateNewWorldContext(EWorldType::Game);
			WorldContext.SetCurrentWorld(World);
			World->InitializeActorsForPlay(FURL());
		}
	}

	~FBBMWidgetScopedTestWorld()
	{
		if (World != nullptr)
		{
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
			World = nullptr;
		}
	}
};

// 1. EWorldWidgetZOrder 순차 레이어 값(0~7) 일관성 검증
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FBBMWidgetZOrderEnumTest,
	"DIS.BBM.WorldWidget.ZOrderEnumValues",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter
)

bool FBBMWidgetZOrderEnumTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Background 레이어 값은 0이어야 함"), static_cast<uint8>(EWorldWidgetZOrder::Background), 0);
	TestEqual(TEXT("Base 레이어 값은 1이어야 함"), static_cast<uint8>(EWorldWidgetZOrder::Base), 1);
	TestEqual(TEXT("Content 레이어 값은 2여야 함"), static_cast<uint8>(EWorldWidgetZOrder::Content), 2);
	TestEqual(TEXT("Popup 레이어 값은 3이어야 함"), static_cast<uint8>(EWorldWidgetZOrder::Popup), 3);
	TestEqual(TEXT("Notification 레이어 값은 4여야 함"), static_cast<uint8>(EWorldWidgetZOrder::Notification), 4);
	TestEqual(TEXT("FadeLoading 레이어 값은 5여야 함"), static_cast<uint8>(EWorldWidgetZOrder::FadeLoading), 5);
	TestEqual(TEXT("OverlayNotification 레이어 값은 6이어야 함"), static_cast<uint8>(EWorldWidgetZOrder::OverlayNotification), 6);
	TestEqual(TEXT("System 레이어 값은 7이어야 함"), static_cast<uint8>(EWorldWidgetZOrder::System), 7);

	// FWorldWidgetConfig / FWorldViewModelConfig / FBBMWorldUIConfig 기본 설정 검증
	FWorldWidgetConfig DefaultWidgetConfig;
	TestFalse(TEXT("기본 WidgetConfig의 bOverrideZOrder는 false여야 함"), DefaultWidgetConfig.bOverrideZOrder);
	TestEqual(TEXT("기본 WidgetConfig의 ZOrderLayer는 Base(1)여야 함"), DefaultWidgetConfig.ZOrderLayer, EWorldWidgetZOrder::Base);
	TestNull(TEXT("기본 WidgetConfig의 WidgetClass는 nullptr여야 함"), DefaultWidgetConfig.WidgetClass.Get());

	FWorldViewModelConfig DefaultViewModelConfig;
	TestNull(TEXT("기본 ViewModelConfig의 ViewModelClass는 nullptr여야 함"), DefaultViewModelConfig.ViewModelClass.Get());

	FBBMWorldUIConfig DefaultUIConfig;
	TestEqual(TEXT("기본 UIConfig의 WidgetKey는 NAME_None이어야 함"), DefaultUIConfig.WidgetKey, NAME_None);
	TestEqual(TEXT("기본 UIConfig의 CreationPhase는 BeforeEncounter여야 함"), DefaultUIConfig.CreationPhase, EBBMWidgetCreationPhase::BeforeEncounter);

	// EDualAnimState 열거형 값 검증
	TestEqual(TEXT("Ended 열거형 값은 0이어야 함"), static_cast<uint8>(EDualAnimState::Ended), 0);
	TestEqual(TEXT("Starting 열거형 값은 1이어야 함"), static_cast<uint8>(EDualAnimState::Starting), 1);
	TestEqual(TEXT("Started 열거형 값은 2여야 함"), static_cast<uint8>(EDualAnimState::Started), 2);
	TestEqual(TEXT("Ending 열거형 값은 3이어야 함"), static_cast<uint8>(EDualAnimState::Ending), 3);

	// EWorldWidgetAnimPlayMode 5종 및 FWorldWidgetAnimConfig 기본 설정 검증
	TestEqual(TEXT("Forward 열거형 값은 0이어야 함"), static_cast<uint8>(EWorldWidgetAnimPlayMode::Forward), 0);
	TestEqual(TEXT("Reverse 열거형 값은 1이어야 함"), static_cast<uint8>(EWorldWidgetAnimPlayMode::Reverse), 1);
	TestEqual(TEXT("PingPong 열거형 값은 2이어야 함"), static_cast<uint8>(EWorldWidgetAnimPlayMode::PingPong), 2);
	TestEqual(TEXT("RelativeForward 열거형 값은 3이어야 함"), static_cast<uint8>(EWorldWidgetAnimPlayMode::RelativeForward), 3);
	TestEqual(TEXT("RelativeReverse 열거형 값은 4이어야 함"), static_cast<uint8>(EWorldWidgetAnimPlayMode::RelativeReverse), 4);

	FWorldWidgetAnimConfig DefaultAnimConfig;
	TestEqual(TEXT("기본 AnimConfig의 AnimationName은 NAME_None이어야 함"), DefaultAnimConfig.AnimationName, NAME_None);
	TestNull(TEXT("nullptr 위젯 조회 시 GetAnimation은 nullptr여야 함"), DefaultAnimConfig.GetAnimation(nullptr));
	TestEqual(TEXT("기본 AnimConfig의 PlayMode는 RelativeForward여야 함"), DefaultAnimConfig.PlayMode, EWorldWidgetAnimPlayMode::RelativeForward);
	TestEqual(TEXT("기본 AnimConfig의 PlaybackSpeed는 1.0f여야 함"), DefaultAnimConfig.PlaybackSpeed, 1.0f);
	TestEqual(TEXT("기본 AnimConfig의 LoopCount는 1이어야 함"), DefaultAnimConfig.LoopCount, 1);

#if WITH_EDITOR
	const FProperty* LoopCountProp = FWorldWidgetAnimConfig::StaticStruct()->FindPropertyByName(GET_MEMBER_NAME_CHECKED(FWorldWidgetAnimConfig, LoopCount));
	TestNotNull(TEXT("LoopCount 프로퍼티 리플렉션 조회 성공"), LoopCountProp);
	if (LoopCountProp != nullptr)
	{
		TestTrue(TEXT("LoopCount는 Relative 계열 숨김용 EditConditionHides 메타를 가져야 함"), LoopCountProp->HasMetaData(TEXT("EditConditionHides")));
		const FString EditConditionStr = LoopCountProp->GetMetaData(TEXT("EditCondition"));
		TestTrue(TEXT("EditCondition은 RelativeForward 제외 조건을 포함해야 함"), EditConditionStr.Contains(TEXT("RelativeForward")));
		TestTrue(TEXT("EditCondition은 RelativeReverse 제외 조건을 포함해야 함"), EditConditionStr.Contains(TEXT("RelativeReverse")));
	}
#endif

	return true;
}

// 2. UWorldViewModelBase 중심 Open/Close, 상태/FieldNotify 및 UWorldUserWidgetBase 프레젠테이션 연동 검증
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FBBMUserWidgetBaseLifecycleTest,
	"DIS.BBM.WorldWidget.LifecyclePolicyAndOpenClose",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter
)

bool FBBMUserWidgetBaseLifecycleTest::RunTest(const FString& Parameters)
{
	// 0. 베이스 뷰모델 Abstract 유지 검증
	TestTrue(TEXT("UWorldViewModelBase는 Abstract 클래스여야 함"), UWorldViewModelBase::StaticClass()->HasAnyClassFlags(CLASS_Abstract));

	FBBMWidgetScopedTestWorld TestWorld;
	TestTrue(TEXT("테스트 월드가 유효해야 함"), TestWorld.World != nullptr);
	if (TestWorld.World == nullptr)
	{
		return false;
	}

	UWorldUserWidgetBase* Widget = CreateWidget<UWorldUserWidgetBase>(TestWorld.World, UWorldUserWidgetBase::StaticClass());
	TestNotNull(TEXT("위젯 생성 성공 검증"), Widget);
	UBBMTitleViewModel* ViewModel = NewObject<UBBMTitleViewModel>(TestWorld.World);
	TestNotNull(TEXT("구체 파생 ViewModel 생성 성공 검증"), ViewModel);
	if (Widget == nullptr || ViewModel == nullptr)
	{
		return false;
	}

	PrepareTitleSubViewModels(TestWorld.World, ViewModel);
	ViewModel->FinishInitialization();

	// FieldNotify 통지 기록용 델리게이트 등록
	int32 IsOpenNotifyCount = 0;
	int32 IsShowingNotifyCount = 0;
	TArray<EDualAnimState> NotifiedOpenStates;
	FDelegateHandle IsOpenDelegateHandle = ViewModel->AddFieldValueChangedDelegate(
		UWorldViewModelBase::FFieldNotificationClassDescriptor::IsOpen,
		UWorldViewModelBase::FFieldValueChangedDelegate::CreateLambda([ViewModel, &IsOpenNotifyCount](UObject* InObject, UE::FieldNotification::FFieldId InFieldId)
		{
			if (InObject == ViewModel)
			{
				++IsOpenNotifyCount;
			}
		})
	);
	FDelegateHandle IsShowingDelegateHandle = ViewModel->AddFieldValueChangedDelegate(
		UWorldViewModelBase::FFieldNotificationClassDescriptor::IsShowing,
		UWorldViewModelBase::FFieldValueChangedDelegate::CreateLambda([ViewModel, &IsShowingNotifyCount](UObject* InObject, UE::FieldNotification::FFieldId InFieldId)
		{
			if (InObject == ViewModel)
			{
				++IsShowingNotifyCount;
			}
		})
	);
	FDelegateHandle OpenStateDelegateHandle = ViewModel->AddFieldValueChangedDelegate(
		UWorldViewModelBase::FFieldNotificationClassDescriptor::GetOpenState,
		UWorldViewModelBase::FFieldValueChangedDelegate::CreateLambda([ViewModel, &NotifiedOpenStates](UObject* InObject, UE::FieldNotification::FFieldId InFieldId)
		{
			if (InObject == ViewModel)
			{
				NotifiedOpenStates.Add(ViewModel->GetOpenState());
			}
		})
	);

	// 1. 초기 상태 및 단일 ViewModel 연결 검증
	TestFalse(TEXT("초기 상태에서 ViewModel IsOpen은 false여야 함"), ViewModel->IsOpen());
	TestFalse(TEXT("초기 상태에서 ViewModel IsShowing은 false여야 함"), ViewModel->IsShowing());
	TestEqual(TEXT("초기 상태에서 ViewModel OpenState는 Ended여야 함"), ViewModel->GetOpenState(), EDualAnimState::Ended);
	TestEqual(TEXT("기본 ZOrder는 Base여야 함"), Widget->GetDefaultZOrderLayer(), EWorldWidgetZOrder::Base);
	TestNull(TEXT("연결 전 위젯의 단일 ViewModel은 nullptr여야 함"), Widget->GetViewModel());

	Widget->SetViewModelInstance(ViewModel);
	TestEqual(TEXT("연결 후 위젯의 단일 ViewModel 일치 검증"), Widget->GetViewModel(), Cast<UWorldViewModelBase>(ViewModel));

	// 2. ViewModel Open 및 Close 호출과 FieldNotify 즉시 반영 검증
	ViewModel->Open();
	TestTrue(TEXT("Open() 호출 후 IsOpen은 true여야 함"), ViewModel->IsOpen());
	TestTrue(TEXT("Open() 호출 후 IsShowing은 true여야 함"), ViewModel->IsShowing());
	TestEqual(TEXT("Open() 호출 후 OpenState는 Started여야 함"), ViewModel->GetOpenState(), EDualAnimState::Started);
	TestEqual(TEXT("Open() 호출 시 IsOpen FieldNotify 1회 발생"), IsOpenNotifyCount, 1);
	TestEqual(TEXT("Open() 호출 시 IsShowing FieldNotify 1회 발생"), IsShowingNotifyCount, 1);
	TestEqual(TEXT("Open() 호출 시 위젯 가시성이 SelfHitTestInvisible이어야 함"), Widget->GetVisibility(), ESlateVisibility::SelfHitTestInvisible);

	ViewModel->Close();
	TestFalse(TEXT("Close() 호출 후 IsOpen은 false여야 함"), ViewModel->IsOpen());
	TestFalse(TEXT("Close() 호출 후 IsShowing은 false여야 함"), ViewModel->IsShowing());
	TestEqual(TEXT("Close() 호출 후 OpenState는 Ended여야 함"), ViewModel->GetOpenState(), EDualAnimState::Ended);
	TestEqual(TEXT("Close() 호출 시 IsOpen FieldNotify 2회 누적"), IsOpenNotifyCount, 2);
	TestEqual(TEXT("Close() 호출 시 IsShowing FieldNotify 2회 누적"), IsShowingNotifyCount, 2);
	TestEqual(TEXT("Close() 호출 시 위젯 가시성이 Collapsed여야 함"), Widget->GetVisibility(), ESlateVisibility::Collapsed);
	TestTrue(TEXT("OpenState FieldNotify 전이 이력 존재 검증"), NotifiedOpenStates.Num() >= 4);
	if (NotifiedOpenStates.Num() >= 4)
	{
		TestEqual(TEXT("전환 1단계는 Starting"), NotifiedOpenStates[0], EDualAnimState::Starting);
		TestEqual(TEXT("전환 2단계는 Started"), NotifiedOpenStates[1], EDualAnimState::Started);
		TestEqual(TEXT("전환 3단계는 Ending"), NotifiedOpenStates[2], EDualAnimState::Ending);
		TestEqual(TEXT("전환 4단계는 Ended"), NotifiedOpenStates[3], EDualAnimState::Ended);
	}

	// 3. 애니메이션이 없는 상태에서 OpenWithAnim 즉시 완료 검증
	bool bOpenCallbackFired = false;
	ViewModel->OpenWithAnim(FWorldUIOnWidgetAnimFinishedSignature::CreateLambda([&bOpenCallbackFired](bool bInterrupted)
	{
		bOpenCallbackFired = (bInterrupted == false);
	}));
	TestTrue(TEXT("OpenWithAnim 호출 시 애니메이션이 없으면 즉시 완료 대리자 호출됨"), bOpenCallbackFired);
	TestTrue(TEXT("OpenWithAnim 호출 후 IsOpen은 true여야 함"), ViewModel->IsOpen());
	TestEqual(TEXT("OpenWithAnim 완료 후 OpenState는 Started여야 함"), ViewModel->GetOpenState(), EDualAnimState::Started);

	// 4. 애니메이션이 없는 상태에서 CloseWithAnim 즉시 완료 검증
	bool bCloseCallbackFired = false;
	ViewModel->CloseWithAnim(FWorldUIOnWidgetAnimFinishedSignature::CreateLambda([&bCloseCallbackFired](bool bInterrupted)
	{
		bCloseCallbackFired = (bInterrupted == false);
	}));
	TestTrue(TEXT("CloseWithAnim 호출 시 애니메이션이 없으면 즉시 완료 대리자 호출됨"), bCloseCallbackFired);
	TestFalse(TEXT("CloseWithAnim 호출 후 IsOpen은 false여야 함"), ViewModel->IsOpen());
	TestEqual(TEXT("CloseWithAnim 완료 후 OpenState는 Ended여야 함"), ViewModel->GetOpenState(), EDualAnimState::Ended);

	// 5. View가 없는 헤드리스 상태에서도 OpenWithAnim/CloseWithAnim 즉시 완료 검증
	Widget->SetViewModelInstance(nullptr);
	bool bHeadlessOpenFired = false;
	ViewModel->OpenWithAnim(FWorldUIOnWidgetAnimFinishedSignature::CreateLambda([&bHeadlessOpenFired](bool bInterrupted)
	{
		bHeadlessOpenFired = (bInterrupted == false);
	}));
	TestTrue(TEXT("헤드리스 OpenWithAnim 즉시 완료 검증"), bHeadlessOpenFired);
	TestTrue(TEXT("헤드리스 OpenWithAnim 후 IsOpen은 true"), ViewModel->IsOpen());

	bool bHeadlessCloseFired = false;
	ViewModel->CloseWithAnim(FWorldUIOnWidgetAnimFinishedSignature::CreateLambda([&bHeadlessCloseFired](bool bInterrupted)
	{
		bHeadlessCloseFired = (bInterrupted == false);
	}));
	TestTrue(TEXT("헤드리스 CloseWithAnim 즉시 완료 검증"), bHeadlessCloseFired);
	TestFalse(TEXT("헤드리스 CloseWithAnim 후 IsOpen은 false"), ViewModel->IsOpen());

	ViewModel->RemoveFieldValueChangedDelegate(UWorldViewModelBase::FFieldNotificationClassDescriptor::IsOpen, IsOpenDelegateHandle);
	ViewModel->RemoveFieldValueChangedDelegate(UWorldViewModelBase::FFieldNotificationClassDescriptor::IsShowing, IsShowingDelegateHandle);
	ViewModel->RemoveFieldValueChangedDelegate(UWorldViewModelBase::FFieldNotificationClassDescriptor::GetOpenState, OpenStateDelegateHandle);

	return true;
}

// 3. UWorldUISubsystem 위젯/ViewModel 독립 등록, 조회, 교체, 분리 제거 및 일괄 클리어 검증
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FBBMWorldUISubsystemTest,
	"DIS.BBM.WorldWidget.SubsystemRegisterAndQuery",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter
)

bool FBBMWorldUISubsystemTest::RunTest(const FString& Parameters)
{
	FBBMWidgetScopedTestWorld TestWorld;
	TestTrue(TEXT("테스트 월드가 유효해야 함"), TestWorld.World != nullptr);
	if (TestWorld.World == nullptr)
	{
		return false;
	}

	UWorldUISubsystem* UISS = TestWorld.World->GetSubsystem<UWorldUISubsystem>();
	TestNotNull(TEXT("UWorldUISubsystem 획득 성공 검증"), UISS);
	if (UISS == nullptr)
	{
		return false;
	}

	TestEqual(TEXT("초기 등록 위젯 수는 0이어야 함"), UISS->GetRegisteredWidgetCount(), 0);
	TestEqual(TEXT("초기 등록 ViewModel 수는 0이어야 함"), UISS->GetRegisteredViewModelCount(), 0);

	// 1. 유효하지 않은 인자 방어 검사 (위젯/ViewModel 및 Abstract 클래스 방어)
	FWorldWidgetConfig InvalidWidgetConfig;
	TestNull(TEXT("nullptr 위젯 클래스 전달 시 nullptr 반환"), UISS->CreateAndRegisterWidgetByConfig(TEXT("Invalid"), InvalidWidgetConfig));

	FWorldWidgetConfig ValidWidgetConfig;
	ValidWidgetConfig.WidgetClass = UWorldUserWidgetBase::StaticClass();
	TestNull(TEXT("NAME_None 위젯 키 전달 시 nullptr 반환"), UISS->CreateAndRegisterWidgetByConfig(NAME_None, ValidWidgetConfig));

	FWorldViewModelConfig InvalidVMConfig1;
	TestNull(TEXT("nullptr ViewModel 클래스 전달 시 nullptr 반환"), UISS->CreateAndRegisterViewModelByConfig(TEXT("InvalidVM"), InvalidVMConfig1));

	FWorldViewModelConfig InvalidVMConfig2;
	InvalidVMConfig2.ViewModelClass = UWorldViewModelBase::StaticClass();
	TestNull(TEXT("Abstract ViewModel 베이스 클래스 전달 시 nullptr 반환"), UISS->CreateAndRegisterViewModelByConfig(TEXT("AbstractVM"), InvalidVMConfig2));

	FWorldViewModelConfig ValidVMConfig;
	ValidVMConfig.ViewModelClass = UBBMTitleViewModel::StaticClass();
	TestNull(TEXT("NAME_None ViewModel 키 전달 시 nullptr 반환"), UISS->CreateAndRegisterViewModelByConfig(NAME_None, ValidVMConfig));

	// 2. 순수 위젯과 순수 ViewModel 독립 생성 및 수동 연결 검증
	const FName HUDKey(TEXT("MainHUD"));
	FWorldWidgetConfig HUDWidgetConfig;
	HUDWidgetConfig.WidgetClass = UWorldUserWidgetBase::StaticClass();
	UWorldUserWidgetBase* HUDWidget = UISS->CreateAndRegisterWidgetByConfig(HUDKey, HUDWidgetConfig);
	TestNotNull(TEXT("MainHUD 위젯 등록 성공"), HUDWidget);
	TestEqual(TEXT("위젯 단독 생성 시 ViewModel 개수는 0이어야 함"), UISS->GetRegisteredViewModelCount(), 0);

	FWorldViewModelConfig HUDVMConfig;
	HUDVMConfig.ViewModelClass = UBBMTitleViewModel::StaticClass();
	UWorldViewModelBase* HUDViewModel = UISS->CreateAndRegisterViewModelByConfig(HUDKey, HUDVMConfig);
	TestNotNull(TEXT("MainHUD ViewModel 등록 성공"), HUDViewModel);
	TestEqual(TEXT("등록된 위젯 수는 1이어야 함"), UISS->GetRegisteredWidgetCount(), 1);
	TestEqual(TEXT("등록된 ViewModel 수는 1이어야 함"), UISS->GetRegisteredViewModelCount(), 1);

	if (HUDWidget != nullptr && HUDViewModel != nullptr)
	{
		PrepareTitleSubViewModels(TestWorld.World, HUDViewModel);
		HUDViewModel->FinishInitialization();
		TestEqual(TEXT("ZOrder 미지정 시 클래스 기본값(Base) 유지"), HUDWidget->GetDefaultZOrderLayer(), EWorldWidgetZOrder::Base);
		TestNull(TEXT("수동 연결 전 위젯의 ViewModel은 nullptr"), HUDWidget->GetViewModel());

		HUDWidget->SetViewModelInstance(HUDViewModel);
		HUDViewModel->Open();
		TestTrue(TEXT("ViewModel Open 후 열림 상태 확인"), HUDViewModel->IsOpen());
		TestEqual(TEXT("ViewModel Open 후 위젯 가시성 확인"), HUDWidget->GetVisibility(), ESlateVisibility::SelfHitTestInvisible);
	}

	TestEqual(TEXT("GetWidget으로 등록된 위젯 조회 일치"), UISS->GetWidget(HUDKey), HUDWidget);
	TestEqual(TEXT("GetWidgetAs 템플릿 조회 일치"), UISS->GetWidgetAs<UWorldUserWidgetBase>(HUDKey), HUDWidget);
	TestEqual(TEXT("GetViewModel로 등록된 ViewModel 조회 일치"), UISS->GetViewModel(HUDKey), HUDViewModel);
	TestEqual(TEXT("GetViewModelAs 템플릿 조회 일치"), UISS->GetViewModelAs<UBBMTitleViewModel>(HUDKey), Cast<UBBMTitleViewModel>(HUDViewModel));

	// 3. 동일 키 위젯 중복 등록 시 기존 위젯만 교체되며 ViewModel은 유지됨 검증
	FWorldWidgetConfig NewHUDConfig;
	NewHUDConfig.WidgetClass = UWorldUserWidgetBase::StaticClass();
	NewHUDConfig.bOverrideZOrder = true;
	NewHUDConfig.ZOrderLayer = EWorldWidgetZOrder::Notification;
	UWorldUserWidgetBase* NewHUDWidget = UISS->CreateAndRegisterWidgetByConfig(HUDKey, NewHUDConfig);
	TestNotNull(TEXT("새 위젯 교체 등록 성공"), NewHUDWidget);
	if (NewHUDWidget != nullptr && HUDWidget != nullptr)
	{
		TestNotEqual(TEXT("기존 위젯과 다른 새 인스턴스여야 함"), HUDWidget, NewHUDWidget);
		TestFalse(TEXT("교체된 이전 위젯은 레이어에서 분리되었어야 함"), HUDWidget->IsInLayer());
		TestNull(TEXT("교체된 이전 위젯의 ViewModel 참조는 해제되었어야 함"), HUDWidget->GetViewModel());
		TestEqual(TEXT("명시적으로 지정된 ZOrderLayer(Notification)가 적용되어야 함"), NewHUDWidget->GetDefaultZOrderLayer(), EWorldWidgetZOrder::Notification);
		TestEqual(TEXT("동일 키 교체 후에도 총 등록 위젯 수는 1이어야 함"), UISS->GetRegisteredWidgetCount(), 1);
		TestEqual(TEXT("위젯만 교체 시 기존 ViewModel 수는 1로 유지되어야 함"), UISS->GetRegisteredViewModelCount(), 1);
		TestEqual(TEXT("조회 시 새로 등록된 위젯이 반환되어야 함"), UISS->GetWidget(HUDKey), NewHUDWidget);
	}

	// 4. RemoveWidget / RemoveViewModel / RemoveUI 분리 제거 검증
	TestTrue(TEXT("RemoveWidget 단독 제거 성공"), UISS->RemoveWidget(HUDKey));
	TestNull(TEXT("RemoveWidget 후 GetWidget은 nullptr"), UISS->GetWidget(HUDKey));
	TestEqual(TEXT("RemoveWidget 후 등록 위젯 수는 0이어야 함"), UISS->GetRegisteredWidgetCount(), 0);
	TestNotNull(TEXT("RemoveWidget 이후에도 동일 키의 ViewModel은 유지되어야 함"), UISS->GetViewModel(HUDKey));
	TestFalse(TEXT("이미 제거된 위젯 키를 다시 제거하면 false 반환"), UISS->RemoveWidget(HUDKey));

	TestTrue(TEXT("RemoveViewModel 단독 제거 성공"), UISS->RemoveViewModel(HUDKey));
	TestNull(TEXT("RemoveViewModel 후 GetViewModel은 nullptr"), UISS->GetViewModel(HUDKey));
	TestEqual(TEXT("RemoveViewModel 후 등록 ViewModel 수는 0이어야 함"), UISS->GetRegisteredViewModelCount(), 0);
	TestFalse(TEXT("이미 제거된 ViewModel 키를 다시 제거하면 false 반환"), UISS->RemoveViewModel(HUDKey));

	const FName PairKey(TEXT("PairUI"));
	UWorldUserWidgetBase* PairWidget = UISS->CreateAndRegisterWidgetByConfig(PairKey, ValidWidgetConfig);
	UWorldViewModelBase* PairVM = UISS->CreateAndRegisterViewModelByConfig(PairKey, ValidVMConfig);
	if (PairWidget != nullptr && PairVM != nullptr)
	{
		PrepareTitleSubViewModels(TestWorld.World, PairVM);
		PairVM->FinishInitialization();
		PairWidget->SetViewModelInstance(PairVM);
		PairVM->Open();
	}
	TestTrue(TEXT("RemoveUI 쌍 제거 성공"), UISS->RemoveUI(PairKey));
	TestNull(TEXT("RemoveUI 후 위젯 조회 불가"), UISS->GetWidget(PairKey));
	TestNull(TEXT("RemoveUI 후 ViewModel 조회 불가"), UISS->GetViewModel(PairKey));
	TestFalse(TEXT("RemoveUI 후 PairVM 논리 상태도 닫혀야 함"), PairVM != nullptr ? PairVM->IsOpen() : true);

	// 5. 다중 등록 및 ClearAllWidgets / ClearAllViewModels 분리 정리 검증
	FWorldWidgetConfig ConfigA;
	ConfigA.WidgetClass = UWorldUserWidgetBase::StaticClass();
	ConfigA.bOverrideZOrder = true;
	ConfigA.ZOrderLayer = EWorldWidgetZOrder::Base;
	UISS->CreateAndRegisterWidgetByConfig(TEXT("WidgetA"), ConfigA);
	if (UWorldViewModelBase* WidgetAVM = UISS->CreateAndRegisterViewModelByConfig(TEXT("WidgetA"), ValidVMConfig); WidgetAVM != nullptr)
	{
		PrepareTitleSubViewModels(TestWorld.World, WidgetAVM);
		WidgetAVM->FinishInitialization();
	}

	FWorldWidgetConfig ConfigB;
	ConfigB.WidgetClass = UWorldUserWidgetBase::StaticClass();
	ConfigB.bOverrideZOrder = true;
	ConfigB.ZOrderLayer = EWorldWidgetZOrder::Popup;
	UISS->CreateAndRegisterWidgetByConfig(TEXT("WidgetB"), ConfigB);
	if (UWorldViewModelBase* WidgetBVM = UISS->CreateAndRegisterViewModelByConfig(TEXT("WidgetB"), ValidVMConfig); WidgetBVM != nullptr)
	{
		PrepareTitleSubViewModels(TestWorld.World, WidgetBVM);
		WidgetBVM->FinishInitialization();
	}

	FWorldWidgetConfig ConfigC;
	ConfigC.WidgetClass = UWorldUserWidgetBase::StaticClass();
	ConfigC.bOverrideZOrder = true;
	ConfigC.ZOrderLayer = EWorldWidgetZOrder::FadeLoading;
	UISS->CreateAndRegisterWidgetByConfig(TEXT("WidgetC"), ConfigC);

	TestEqual(TEXT("다중 등록 후 위젯 수는 3이어야 함"), UISS->GetRegisteredWidgetCount(), 3);
	TestEqual(TEXT("다중 등록 후 ViewModel 수는 2여야 함"), UISS->GetRegisteredViewModelCount(), 2);

	UISS->ClearAllWidgets();
	TestEqual(TEXT("ClearAllWidgets 호출 후 위젯 수는 0이어야 함"), UISS->GetRegisteredWidgetCount(), 0);
	TestEqual(TEXT("ClearAllWidgets 호출 후에도 ViewModel 수는 2로 유지되어야 함"), UISS->GetRegisteredViewModelCount(), 2);
	TestNull(TEXT("Clear 후 WidgetA 위젯 조회 불가"), UISS->GetWidget(TEXT("WidgetA")));
	TestNotNull(TEXT("ClearAllWidgets 후 WidgetA ViewModel은 조회 가능"), UISS->GetViewModel(TEXT("WidgetA")));

	UISS->ClearAllViewModels();
	TestEqual(TEXT("ClearAllViewModels 호출 후 ViewModel 수는 0이어야 함"), UISS->GetRegisteredViewModelCount(), 0);
	TestNull(TEXT("ClearAllViewModels 후 WidgetA ViewModel 조회 불가"), UISS->GetViewModel(TEXT("WidgetA")));
	TestNull(TEXT("ClearAllViewModels 후 WidgetB ViewModel 조회 불가"), UISS->GetViewModel(TEXT("WidgetB")));

	return true;
}

// 4. 게임모드 계층 구조(Hierarchy) 및 기본 설정 검증
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FBBMGameModeHierarchyTest,
	"DIS.BBM.GameMode.HierarchyAndPhase",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter
)

bool FBBMGameModeHierarchyTest::RunTest(const FString& Parameters)
{
	// 1. 상속 계층 검증
	TestTrue(
		TEXT("ABBMTitleGameMode는 ABBMGameModeBase를 상속해야 함"),
		ABBMTitleGameMode::StaticClass()->IsChildOf(ABBMGameModeBase::StaticClass())
	);

	TestTrue(
		TEXT("ABBMStageGameMode는 ABBMGameModeBase를 상속해야 함"),
		ABBMStageGameMode::StaticClass()->IsChildOf(ABBMGameModeBase::StaticClass())
	);

	// 2. ABBMGameModeBase 기본 CDO 설정 검증 (베이스 클래스는 폰/컨트롤러 비움)
	const ABBMGameModeBase* GameModeBaseCDO = GetDefault<ABBMGameModeBase>();
	TestNotNull(TEXT("GameModeBase CDO가 유효해야 함"), GameModeBaseCDO);
	if (GameModeBaseCDO != nullptr)
	{
		TestNull(TEXT("ABBMGameModeBase의 PlayerControllerClass는 nullptr여야 함"), GameModeBaseCDO->PlayerControllerClass.Get());
		TestNull(TEXT("ABBMGameModeBase의 DefaultPawnClass는 nullptr여야 함"), GameModeBaseCDO->DefaultPawnClass.Get());
	}

	// 3. ABBMTitleGameMode 기본 CDO 설정 검증 (타이틀은 폰을 비우고 ABBMPlayerController 사용)
	const ABBMTitleGameMode* TitleGameModeCDO = GetDefault<ABBMTitleGameMode>();
	TestNotNull(TEXT("TitleGameMode CDO가 유효해야 함"), TitleGameModeCDO);
	if (TitleGameModeCDO != nullptr)
	{
		TestEqual(
			TEXT("ABBMTitleGameMode의 PlayerControllerClass는 ABBMPlayerController여야 함"),
			TitleGameModeCDO->PlayerControllerClass.Get(),
			ABBMPlayerController::StaticClass()
		);
		TestNull(TEXT("ABBMTitleGameMode의 DefaultPawnClass는 nullptr여야 함"), TitleGameModeCDO->DefaultPawnClass.Get());
	}

	// 4. ABBMStageGameMode 기본 CDO 설정 검증 (스테이지만 컨트롤러와 카메라 폰 설정)
	const ABBMStageGameMode* StageGameModeCDO = GetDefault<ABBMStageGameMode>();
	TestNotNull(TEXT("StageGameMode CDO가 유효해야 함"), StageGameModeCDO);
	if (StageGameModeCDO != nullptr)
	{
		TestEqual(
			TEXT("ABBMStageGameMode의 PlayerControllerClass는 ABBMPlayerController여야 함"),
			StageGameModeCDO->PlayerControllerClass.Get(),
			ABBMPlayerController::StaticClass()
		);

		TestEqual(
			TEXT("ABBMStageGameMode의 DefaultPawnClass는 ABBMCameraActorBase여야 함"),
			StageGameModeCDO->DefaultPawnClass.Get(),
			ABBMCameraActorBase::StaticClass()
		);
	}

	return true;
}

// 4-1. PC 환경에서 ABBMGameModeBase::InitializeLevelSpecificGameMode() 마우스 커서 표시 검증
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FBBMGameModeDesktopCursorTest,
	"DIS.BBM.WorldWidget.GameModeDesktopCursor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter
)

bool FBBMGameModeDesktopCursorTest::RunTest(const FString& Parameters)
{
	UGameInstance* TestGameInstance = NewObject<UGameInstance>(GEngine);
	TestNotNull(TEXT("테스트용 UGameInstance 생성 성공"), TestGameInstance);
	if (TestGameInstance == nullptr)
	{
		return false;
	}

	TestGameInstance->InitializeStandalone();
	UWorld* TestWorld = TestGameInstance->GetWorld();
	TestNotNull(TEXT("테스트 월드가 유효해야 함"), TestWorld);
	if (TestWorld == nullptr)
	{
		TestGameInstance->Shutdown();
		return false;
	}

	ON_SCOPE_EXIT
	{
		TestGameInstance->Shutdown();
		GEngine->DestroyWorldContext(TestWorld);
		TestWorld->DestroyWorld(false);
	};

	TestWorld->InitializeActorsForPlay(FURL());

	APlayerController* TestPC = TestWorld->SpawnActor<APlayerController>();
	TestNotNull(TEXT("기본 APlayerController 스폰 성공"), TestPC);
	if (TestPC == nullptr)
	{
		return false;
	}

	TestFalse(TEXT("초기 기본 APlayerController의 마우스 커서는 비표시 상태여야 함"), TestPC->ShouldShowMouseCursor());

	ABBMTitleGameMode* TitleGameMode = TestWorld->SpawnActor<ABBMTitleGameMode>();
	TestNotNull(TEXT("테스트용 ABBMTitleGameMode 스폰 성공"), TitleGameMode);
	if (TitleGameMode == nullptr)
	{
		return false;
	}

	TestEqual(TEXT("World->GetFirstPlayerController()가 스폰한 PC를 반환해야 함"), TestWorld->GetFirstPlayerController(), TestPC);

	TitleGameMode->DispatchBeginPlay(true);

#if PLATFORM_DESKTOP
	TestTrue(TEXT("PC 환경에서는 InitializeLevelSpecificGameMode() 이후 마우스 커서가 표시되어야 함"), TestPC->ShouldShowMouseCursor());
#else
	TestFalse(TEXT("비PC 환경에서는 기본 APlayerController 마우스 커서가 자동 활성화되지 않아야 함"), TestPC->ShouldShowMouseCursor());
#endif

	return true;
}

// 5. OpenState 파생 IsOpen/IsShowing FieldNotify 및 Opening/Closing/Open/Closed 콜백 누적/즉시실행/스냅 검증
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FBBMViewModelTransitionCallbackQueueTest,
	"DIS.BBM.WorldWidget.ViewModelTransitionCallbackQueue",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter
)

bool FBBMViewModelTransitionCallbackQueueTest::RunTest(const FString& Parameters)
{
	FBBMWidgetScopedTestWorld TestWorld;
	TestTrue(TEXT("테스트 월드가 유효해야 함"), TestWorld.World != nullptr);
	if (TestWorld.World == nullptr)
	{
		return false;
	}

	UBBMTitleViewModel* ViewModel = NewObject<UBBMTitleViewModel>(TestWorld.World);
	TestNotNull(TEXT("테스트용 ViewModel 생성 성공"), ViewModel);
	if (ViewModel == nullptr)
	{
		return false;
	}

	PrepareTitleSubViewModels(TestWorld.World, ViewModel);
	ViewModel->FinishInitialization();

	int32 IsOpenNotifyCount = 0;
	int32 IsShowingNotifyCount = 0;
	FDelegateHandle IsOpenHandle = ViewModel->AddFieldValueChangedDelegate(
		UWorldViewModelBase::FFieldNotificationClassDescriptor::IsOpen,
		UWorldViewModelBase::FFieldValueChangedDelegate::CreateLambda([ViewModel, &IsOpenNotifyCount](UObject* InObject, UE::FieldNotification::FFieldId InFieldId)
		{
			if (InObject == ViewModel)
			{
				++IsOpenNotifyCount;
			}
		})
	);
	FDelegateHandle IsShowingHandle = ViewModel->AddFieldValueChangedDelegate(
		UWorldViewModelBase::FFieldNotificationClassDescriptor::IsShowing,
		UWorldViewModelBase::FFieldValueChangedDelegate::CreateLambda([ViewModel, &IsShowingNotifyCount](UObject* InObject, UE::FieldNotification::FFieldId InFieldId)
		{
			if (InObject == ViewModel)
			{
				++IsShowingNotifyCount;
			}
		})
	);

	// 비동기 애니메이션 재생을 모사하는 프레젠테이션 핸들러 바인딩
	int32 OpenHandlerCallCount = 0;
	int32 CloseHandlerCallCount = 0;
	UDualAnimTransition* OpenCloseTransition = ViewModel->GetOpenCloseTransition();
	TestNotNull(TEXT("OpenCloseTransition 서브 모듈 유효"), OpenCloseTransition);
	if (OpenCloseTransition == nullptr)
	{
		return false;
	}

	OpenCloseTransition->BindPresentationHandlers(
		TestWorld.World,
		FWorldUIOnPresentationTransitionRequestedSignature::CreateLambda([OpenCloseTransition, &OpenHandlerCallCount](bool bWithAnim)
		{
			++OpenHandlerCallCount;
			if (bWithAnim == false)
			{
				OpenCloseTransition->NotifyStartTransitionFinished();
			}
		}),
		FWorldUIOnPresentationTransitionRequestedSignature::CreateLambda([OpenCloseTransition, &CloseHandlerCallCount](bool bWithAnim)
		{
			++CloseHandlerCallCount;
			if (bWithAnim == false)
			{
				OpenCloseTransition->NotifyEndTransitionFinished();
			}
		})
	);

	// 1. Closed 상태에서 CloseWithAnim 요청 시 CloseHandler 재실행 없이 콜백만 즉시 처리
	bool bClosedImmediateCallbackFired = false;
	ViewModel->CloseWithAnim(FWorldUIOnWidgetAnimFinishedSignature::CreateLambda([&bClosedImmediateCallbackFired](bool bInterrupted)
	{
		bClosedImmediateCallbackFired = (bInterrupted == false);
	}));
	TestTrue(TEXT("Closed 상태에서 CloseWithAnim 콜백은 즉시 실행되어야 함"), bClosedImmediateCallbackFired);
	TestEqual(TEXT("Closed 상태에서 CloseWithAnim 호출 시 CloseHandler가 호출되면 안 됨"), CloseHandlerCallCount, 0);
	TestFalse(TEXT("Closed 상태에서 IsOpen은 false여야 함"), ViewModel->IsOpen());
	TestFalse(TEXT("Closed 상태에서 IsShowing은 false여야 함"), ViewModel->IsShowing());

	// 2. Opening 진입 및 Opening 중 OpenWithAnim 다중 호출 시 콜백만 누적 검증
	TArray<int32> OpenCallbackOrder;
	ViewModel->OpenWithAnim(FWorldUIOnWidgetAnimFinishedSignature::CreateLambda([&OpenCallbackOrder](bool bInterrupted)
	{
		if (bInterrupted == false)
		{
			OpenCallbackOrder.Add(1);
		}
	}));
	TestEqual(TEXT("첫 OpenWithAnim 후 OpenState는 Starting이어야 함"), ViewModel->GetOpenState(), EDualAnimState::Starting);
	TestTrue(TEXT("Opening 상태에서 IsOpen은 true여야 함"), ViewModel->IsOpen());
	TestTrue(TEXT("Opening 상태에서 IsShowing은 true여야 함"), ViewModel->IsShowing());
	TestEqual(TEXT("Ended->Starting 전이 시 IsOpen FieldNotify 1회"), IsOpenNotifyCount, 1);
	TestEqual(TEXT("Ended->Starting 전이 시 IsShowing FieldNotify 1회"), IsShowingNotifyCount, 1);
	TestEqual(TEXT("OpenHandler는 1회 호출되어야 함"), OpenHandlerCallCount, 1);
	TestEqual(TEXT("애니메이션 완료 전까지 Open 콜백은 아직 실행되면 안 됨"), OpenCallbackOrder.Num(), 0);

	ViewModel->OpenWithAnim(FWorldUIOnWidgetAnimFinishedSignature::CreateLambda([&OpenCallbackOrder](bool bInterrupted)
	{
		if (bInterrupted == false)
		{
			OpenCallbackOrder.Add(2);
		}
	}));
	ViewModel->OpenWithAnim(FWorldUIOnWidgetAnimFinishedSignature::CreateLambda([&OpenCallbackOrder](bool bInterrupted)
	{
		if (bInterrupted == false)
		{
			OpenCallbackOrder.Add(3);
		}
	}));
	TestEqual(TEXT("Opening 중 추가 OpenWithAnim 호출 시 OpenHandler는 재호출되지 않아야 함"), OpenHandlerCallCount, 1);
	TestEqual(TEXT("추가 요청 시점에도 애니메이션 완료 전까지 콜백 미실행"), OpenCallbackOrder.Num(), 0);

	// 3. Open 완료 통지 시 누적 콜백 일괄 순차 실행 및 파생 FieldNotify 중복 미발생 검증
	OpenCloseTransition->NotifyStartTransitionFinished();
	TestEqual(TEXT("완료 후 OpenState는 Started여야 함"), ViewModel->GetOpenState(), EDualAnimState::Started);
	TestEqual(TEXT("Starting->Started 전이 시 IsOpen FieldNotify 추가 발생 없음"), IsOpenNotifyCount, 1);
	TestEqual(TEXT("Starting->Started 전이 시 IsShowing FieldNotify 추가 발생 없음"), IsShowingNotifyCount, 1);
	TestEqual(TEXT("누적된 Open 콜백 3개가 모두 실행되어야 함"), OpenCallbackOrder.Num(), 3);
	if (OpenCallbackOrder.Num() == 3)
	{
		TestEqual(TEXT("콜백 1 순서 일치"), OpenCallbackOrder[0], 1);
		TestEqual(TEXT("콜백 2 순서 일치"), OpenCallbackOrder[1], 2);
		TestEqual(TEXT("콜백 3 순서 일치"), OpenCallbackOrder[2], 3);
	}

	// 4. Open 상태에서 OpenWithAnim 요청 시 재실행 없이 즉시 콜백 처리 검증
	bool bOpenImmediateCallbackFired = false;
	ViewModel->OpenWithAnim(FWorldUIOnWidgetAnimFinishedSignature::CreateLambda([&bOpenImmediateCallbackFired](bool bInterrupted)
	{
		bOpenImmediateCallbackFired = (bInterrupted == false);
	}));
	TestTrue(TEXT("Open 상태에서 OpenWithAnim 콜백은 즉시 실행되어야 함"), bOpenImmediateCallbackFired);
	TestEqual(TEXT("Open 상태에서 OpenWithAnim 호출 시 OpenHandler가 재호출되면 안 됨"), OpenHandlerCallCount, 1);

	// 5. Closing 진입 시 IsOpen == false, IsShowing == true 및 Closing 중 CloseWithAnim 콜백 누적 검증
	TArray<int32> CloseCallbackOrder;
	ViewModel->CloseWithAnim(FWorldUIOnWidgetAnimFinishedSignature::CreateLambda([&CloseCallbackOrder](bool bInterrupted)
	{
		if (bInterrupted == false)
		{
			CloseCallbackOrder.Add(1);
		}
	}));
	TestEqual(TEXT("첫 CloseWithAnim 후 OpenState는 Ending이어야 함"), ViewModel->GetOpenState(), EDualAnimState::Ending);
	TestFalse(TEXT("Closing 상태에서 IsOpen은 false여야 함"), ViewModel->IsOpen());
	TestTrue(TEXT("Closing 상태에서 IsShowing은 여전히 true여야 함"), ViewModel->IsShowing());
	TestEqual(TEXT("Started->Ending 전이 시 IsOpen FieldNotify 2회 누적"), IsOpenNotifyCount, 2);
	TestEqual(TEXT("Started->Ending 전이 시 IsShowing FieldNotify는 1회 유지"), IsShowingNotifyCount, 1);
	TestEqual(TEXT("CloseHandler는 1회 호출되어야 함"), CloseHandlerCallCount, 1);

	ViewModel->CloseWithAnim(FWorldUIOnWidgetAnimFinishedSignature::CreateLambda([&CloseCallbackOrder](bool bInterrupted)
	{
		if (bInterrupted == false)
		{
			CloseCallbackOrder.Add(2);
		}
	}));
	TestEqual(TEXT("Closing 중 추가 CloseWithAnim 호출 시 CloseHandler는 재호출되지 않아야 함"), CloseHandlerCallCount, 1);
	TestEqual(TEXT("완료 전 Close 콜백 미실행"), CloseCallbackOrder.Num(), 0);

	// 6. Close 완료 통지 시 IsShowing == false, IsShowing FieldNotify 발송 및 누적 콜백 순차 실행 검증
	OpenCloseTransition->NotifyEndTransitionFinished();
	TestEqual(TEXT("완료 후 OpenState는 Ended여야 함"), ViewModel->GetOpenState(), EDualAnimState::Ended);
	TestFalse(TEXT("Closed 상태에서 IsOpen은 false여야 함"), ViewModel->IsOpen());
	TestFalse(TEXT("Closed 상태에서 IsShowing은 false여야 함"), ViewModel->IsShowing());
	TestEqual(TEXT("Ending->Ended 전이 시 IsOpen FieldNotify는 2회 유지"), IsOpenNotifyCount, 2);
	TestEqual(TEXT("Ending->Ended 전이 시 IsShowing FieldNotify 2회 누적"), IsShowingNotifyCount, 2);
	TestEqual(TEXT("누적된 Close 콜백 2개가 모두 실행되어야 함"), CloseCallbackOrder.Num(), 2);
	if (CloseCallbackOrder.Num() == 2)
	{
		TestEqual(TEXT("Close 콜백 1 순서 일치"), CloseCallbackOrder[0], 1);
		TestEqual(TEXT("Close 콜백 2 순서 일치"), CloseCallbackOrder[1], 2);
	}

	// 7. Opening 중 무애님 Open() 호출(옵션 B) 시 즉시 스냅 및 누적 콜백 일괄 호출 검증
	int32 SnapOpenCount = 0;
	ViewModel->OpenWithAnim(FWorldUIOnWidgetAnimFinishedSignature::CreateLambda([&SnapOpenCount](bool bInterrupted)
	{
		if (bInterrupted == false)
		{
			++SnapOpenCount;
		}
	}));
	ViewModel->OpenWithAnim(FWorldUIOnWidgetAnimFinishedSignature::CreateLambda([&SnapOpenCount](bool bInterrupted)
	{
		if (bInterrupted == false)
		{
			++SnapOpenCount;
		}
	}));
	TestEqual(TEXT("Opening 스냅 전 콜백 수 0"), SnapOpenCount, 0);
	ViewModel->Open();
	TestEqual(TEXT("Opening 중 무애님 Open() 호출 시 즉시 Started 상태 확정"), ViewModel->GetOpenState(), EDualAnimState::Started);
	TestEqual(TEXT("Opening 중 무애님 Open() 호출 시 누적 콜백 2개 모두 호출"), SnapOpenCount, 2);

	// 8. Closing 중 무애님 Close() 호출(옵션 B) 시 즉시 스냅 및 누적 콜백 일괄 호출 검증
	int32 SnapCloseCount = 0;
	ViewModel->CloseWithAnim(FWorldUIOnWidgetAnimFinishedSignature::CreateLambda([&SnapCloseCount](bool bInterrupted)
	{
		if (bInterrupted == false)
		{
			++SnapCloseCount;
		}
	}));
	ViewModel->CloseWithAnim(FWorldUIOnWidgetAnimFinishedSignature::CreateLambda([&SnapCloseCount](bool bInterrupted)
	{
		if (bInterrupted == false)
		{
			++SnapCloseCount;
		}
	}));
	TestEqual(TEXT("Closing 스냅 전 콜백 수 0"), SnapCloseCount, 0);
	ViewModel->Close();
	TestEqual(TEXT("Closing 중 무애님 Close() 호출 시 즉시 Ended 상태 확정"), ViewModel->GetOpenState(), EDualAnimState::Ended);
	TestEqual(TEXT("Closing 중 무애님 Close() 호출 시 누적 콜백 2개 모두 호출"), SnapCloseCount, 2);

	OpenCloseTransition->ClearPresentationHandlers(TestWorld.World);
	ViewModel->RemoveFieldValueChangedDelegate(UWorldViewModelBase::FFieldNotificationClassDescriptor::IsOpen, IsOpenHandle);
	ViewModel->RemoveFieldValueChangedDelegate(UWorldViewModelBase::FFieldNotificationClassDescriptor::IsShowing, IsShowingHandle);

	return true;
}

// 6. USingleAnimTransition 단독 상태, FieldNotify, 다중 콜백 누적, Clear 및 핸드셰이크 검증
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FBBMSingleAnimTransitionTest,
	"DIS.BBM.WorldWidget.SingleAnimTransition",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter
)

bool FBBMSingleAnimTransitionTest::RunTest(const FString& Parameters)
{
	FBBMWidgetScopedTestWorld TestWorld;
	TestTrue(TEXT("테스트 월드가 유효해야 함"), TestWorld.World != nullptr);
	if (TestWorld.World == nullptr)
	{
		return false;
	}

	USingleAnimTransition* SingleTransition = NewObject<USingleAnimTransition>(TestWorld.World);
	TestNotNull(TEXT("USingleAnimTransition 생성 성공"), SingleTransition);
	if (SingleTransition == nullptr)
	{
		return false;
	}

	TestEqual(TEXT("초기 State는 Idle이어야 함"), SingleTransition->GetState(), ESingleAnimState::Idle);
	TestFalse(TEXT("초기 IsPlaying은 false여야 함"), SingleTransition->IsPlaying());

	int32 StateNotifyCount = 0;
	int32 IsPlayingNotifyCount = 0;
	FDelegateHandle StateHandle = SingleTransition->AddFieldValueChangedDelegate(
		USingleAnimTransition::FFieldNotificationClassDescriptor::State,
		USingleAnimTransition::FFieldValueChangedDelegate::CreateLambda([SingleTransition, &StateNotifyCount](UObject* InObject, UE::FieldNotification::FFieldId InFieldId)
		{
			if (InObject == SingleTransition)
			{
				++StateNotifyCount;
			}
		})
	);
	FDelegateHandle PlayingHandle = SingleTransition->AddFieldValueChangedDelegate(
		USingleAnimTransition::FFieldNotificationClassDescriptor::IsPlaying,
		USingleAnimTransition::FFieldValueChangedDelegate::CreateLambda([SingleTransition, &IsPlayingNotifyCount](UObject* InObject, UE::FieldNotification::FFieldId InFieldId)
		{
			if (InObject == SingleTransition)
			{
				++IsPlayingNotifyCount;
			}
		})
	);

	int32 HandlerCallCount = 0;
	SingleTransition->BindPresentationHandler(
		TestWorld.World,
		FWorldUIOnPresentationTransitionRequestedSignature::CreateLambda([SingleTransition, &HandlerCallCount](bool bWithAnim)
		{
			++HandlerCallCount;
			if (bWithAnim == false)
			{
				SingleTransition->NotifyAnimFinished();
			}
		})
	);

	// 1. 비동기 실행 중 다중 콜백 누적 및 NotifyAnimFinished 일괄 실행 검증
	TArray<int32> CallbackOrder;
	SingleTransition->Execute(true, FWorldUIOnWidgetAnimFinishedSignature::CreateLambda([&CallbackOrder](bool bInterrupted)
	{
		if (bInterrupted == false)
		{
			CallbackOrder.Add(1);
		}
	}));
	TestEqual(TEXT("Execute 후 State는 Playing이어야 함"), SingleTransition->GetState(), ESingleAnimState::Playing);
	TestTrue(TEXT("Execute 후 IsPlaying은 true여야 함"), SingleTransition->IsPlaying());
	TestEqual(TEXT("HandlerCallCount 1회"), HandlerCallCount, 1);
	TestEqual(TEXT("State FieldNotify 1회"), StateNotifyCount, 1);
	TestEqual(TEXT("IsPlaying FieldNotify 1회"), IsPlayingNotifyCount, 1);

	SingleTransition->Execute(true, FWorldUIOnWidgetAnimFinishedSignature::CreateLambda([&CallbackOrder](bool bInterrupted)
	{
		if (bInterrupted == false)
		{
			CallbackOrder.Add(2);
		}
	}));
	TestEqual(TEXT("Playing 중 재실행 시 Handler는 추가 호출되지 않아야 함"), HandlerCallCount, 1);
	TestEqual(TEXT("완료 전 콜백 미실행"), CallbackOrder.Num(), 0);

	SingleTransition->NotifyAnimFinished();
	TestEqual(TEXT("NotifyAnimFinished 후 State는 Idle이어야 함"), SingleTransition->GetState(), ESingleAnimState::Idle);
	TestFalse(TEXT("NotifyAnimFinished 후 IsPlaying은 false여야 함"), SingleTransition->IsPlaying());
	TestEqual(TEXT("State FieldNotify 2회 누적"), StateNotifyCount, 2);
	TestEqual(TEXT("IsPlaying FieldNotify 2회 누적"), IsPlayingNotifyCount, 2);
	TestEqual(TEXT("누적된 콜백 2개 모두 순차 실행"), CallbackOrder.Num(), 2);
	if (CallbackOrder.Num() == 2)
	{
		TestEqual(TEXT("콜백 1 순서"), CallbackOrder[0], 1);
		TestEqual(TEXT("콜백 2 순서"), CallbackOrder[1], 2);
	}

	// 2. Playing 중 무애님 Execute(false) 호출 시 즉시 스냅 및 누적 콜백 일괄 호출 검증
	int32 SnapCount = 0;
	SingleTransition->Execute(true, FWorldUIOnWidgetAnimFinishedSignature::CreateLambda([&SnapCount](bool bInterrupted)
	{
		if (bInterrupted == false)
		{
			++SnapCount;
		}
	}));
	SingleTransition->Execute(false, FWorldUIOnWidgetAnimFinishedSignature::CreateLambda([&SnapCount](bool bInterrupted)
	{
		if (bInterrupted == false)
		{
			++SnapCount;
		}
	}));
	TestEqual(TEXT("무애님 스냅 후 State는 Idle"), SingleTransition->GetState(), ESingleAnimState::Idle);
	TestEqual(TEXT("무애님 스냅 후 누적+신규 콜백 2개 실행"), SnapCount, 2);

	// 3. Clear() vs ClearPendingCallbacks() 구분: Clear()는 bInterrupted=true 통지, ClearPendingCallbacks()는 무음 폐기
	int32 ClearCallbackCount = 0;
	bool bObservedInterruptedOnClear = false;
	SingleTransition->Execute(true, FWorldUIOnWidgetAnimFinishedSignature::CreateLambda([&ClearCallbackCount, &bObservedInterruptedOnClear](bool bInterrupted)
	{
		++ClearCallbackCount;
		bObservedInterruptedOnClear = bInterrupted;
	}));
	TestEqual(TEXT("Clear 전 Playing 상태"), SingleTransition->GetState(), ESingleAnimState::Playing);
	SingleTransition->Clear();
	TestEqual(TEXT("Clear 후 Idle 복귀"), SingleTransition->GetState(), ESingleAnimState::Idle);
	TestEqual(TEXT("Playing 중 Clear 시 콜백이 1회 호출되어야 함"), ClearCallbackCount, 1);
	TestTrue(TEXT("Clear 호출 시 콜백 bInterrupted는 true여야 함"), bObservedInterruptedOnClear);
	SingleTransition->NotifyAnimFinished();
	TestEqual(TEXT("Clear 이후 추가 NotifyAnimFinished 시 중복 호출되지 않아야 함"), ClearCallbackCount, 1);

	bool bDiscardedCallbackFired = false;
	SingleTransition->Execute(true, FWorldUIOnWidgetAnimFinishedSignature::CreateLambda([&bDiscardedCallbackFired](bool /*bInterrupted*/)
	{
		bDiscardedCallbackFired = true;
	}));
	SingleTransition->ClearPendingCallbacks();
	TestEqual(TEXT("ClearPendingCallbacks 후에도 Playing 상태는 유지되어야 함"), SingleTransition->GetState(), ESingleAnimState::Playing);
	SingleTransition->NotifyAnimFinished();
	TestFalse(TEXT("ClearPendingCallbacks로 비운 콜백은 실행되면 안 됨"), bDiscardedCallbackFired);

	// 4. Playing 중 ClearPresentationHandler 호출 시 타 소유자 방어 및 즉시 완료 스냅 검증
	bool bClearedWhilePlayingFired = false;
	bool bClearedWhilePlayingInterrupted = true;
	SingleTransition->Execute(true, FWorldUIOnWidgetAnimFinishedSignature::CreateLambda([&bClearedWhilePlayingFired, &bClearedWhilePlayingInterrupted](bool bInterrupted)
	{
		bClearedWhilePlayingFired = true;
		bClearedWhilePlayingInterrupted = bInterrupted;
	}));
	TestEqual(TEXT("ClearPresentationHandler 전 Playing 상태"), SingleTransition->GetState(), ESingleAnimState::Playing);

	UObject* WrongOwner = NewObject<USingleAnimTransition>(TestWorld.World);
	SingleTransition->ClearPresentationHandler(WrongOwner);
	TestTrue(TEXT("타 소유자 해제 시도 시 기존 바인딩 유지"), SingleTransition->IsPresentationHandlerBound());
	TestEqual(TEXT("타 소유자 해제 시도 시 Playing 상태 유지"), SingleTransition->GetState(), ESingleAnimState::Playing);
	TestFalse(TEXT("타 소유자 해제 시도 시 대기 콜백 미실행"), bClearedWhilePlayingFired);

	SingleTransition->ClearPresentationHandler(TestWorld.World);
	TestFalse(TEXT("소유자 해제 후 핸들러 바인딩 해제"), SingleTransition->IsPresentationHandlerBound());
	TestEqual(TEXT("Playing 중 핸들러 해제 시 Idle로 즉시 완료 확정"), SingleTransition->GetState(), ESingleAnimState::Idle);
	TestTrue(TEXT("Playing 중 핸들러 해제 시 대기 콜백 즉시 실행"), bClearedWhilePlayingFired);
	TestFalse(TEXT("핸들러 해제 완료 스냅 시 bInterrupted는 false여야 함"), bClearedWhilePlayingInterrupted);

	// 5. 핸들러 미바인딩(헤드리스) 시 즉시 완료 처리 검증
	bool bHeadlessFired = false;
	SingleTransition->Execute(true, FWorldUIOnWidgetAnimFinishedSignature::CreateLambda([&bHeadlessFired](bool bInterrupted)
	{
		bHeadlessFired = (bInterrupted == false);
	}));
	TestTrue(TEXT("핸들러 미바인딩 시 즉시 완료 콜백 호출"), bHeadlessFired);
	TestEqual(TEXT("핸들러 미바인딩 완료 후 Idle 복귀"), SingleTransition->GetState(), ESingleAnimState::Idle);

	SingleTransition->RemoveFieldValueChangedDelegate(USingleAnimTransition::FFieldNotificationClassDescriptor::State, StateHandle);
	SingleTransition->RemoveFieldValueChangedDelegate(USingleAnimTransition::FFieldNotificationClassDescriptor::IsPlaying, PlayingHandle);

	return true;
}

// 7. UDualAnimTransition 단독 콜백-상태 확정 순서 및 반대 방향 상호 취소 검증
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FBBMDualAnimTransitionTest,
	"DIS.BBM.WorldWidget.DualAnimTransition",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter
)

bool FBBMDualAnimTransitionTest::RunTest(const FString& Parameters)
{
	FBBMWidgetScopedTestWorld TestWorld;
	TestTrue(TEXT("테스트 월드가 유효해야 함"), TestWorld.World != nullptr);
	if (TestWorld.World == nullptr)
	{
		return false;
	}

	UDualAnimTransition* DualTransition = NewObject<UDualAnimTransition>(TestWorld.World);
	TestNotNull(TEXT("UDualAnimTransition 생성 성공"), DualTransition);
	if (DualTransition == nullptr)
	{
		return false;
	}

	TestEqual(TEXT("초기 State는 Ended"), DualTransition->GetState(), EDualAnimState::Ended);
	TestFalse(TEXT("초기 IsStarted는 false"), DualTransition->IsStarted());
	TestFalse(TEXT("초기 IsActive는 false"), DualTransition->IsActive());

	DualTransition->BindPresentationHandlers(
		TestWorld.World,
		FWorldUIOnPresentationTransitionRequestedSignature::CreateLambda([DualTransition](bool bWithAnim)
		{
			if (bWithAnim == false)
			{
				DualTransition->NotifyStartTransitionFinished();
			}
		}),
		FWorldUIOnPresentationTransitionRequestedSignature::CreateLambda([DualTransition](bool bWithAnim)
		{
			if (bWithAnim == false)
			{
				DualTransition->NotifyEndTransitionFinished();
			}
		})
	);

	// 1. 콜백 실행 시점에 이미 State == Started 및 OnStartedNative 완료가 선행되어 있는지 검증
	bool bFinishHookBeforeCallback = false;
	bool bObservedStartedInsideCallback = false;
	DualTransition->OnStartedNative.AddLambda([&bFinishHookBeforeCallback](bool bInterrupted)
	{
		if (bInterrupted == false)
		{
			bFinishHookBeforeCallback = true;
		}
	});

	DualTransition->StartWithAnim(FWorldUIOnWidgetAnimFinishedSignature::CreateLambda([DualTransition, &bFinishHookBeforeCallback, &bObservedStartedInsideCallback](bool bInterrupted)
	{
		bObservedStartedInsideCallback = (bInterrupted == false)
			&& (bFinishHookBeforeCallback == true)
			&& (DualTransition->GetState() == EDualAnimState::Started)
			&& (DualTransition->IsStarted() == true);
	}));
	TestEqual(TEXT("비동기 Start 진행 중 State는 Starting"), DualTransition->GetState(), EDualAnimState::Starting);
	DualTransition->NotifyStartTransitionFinished();
	TestTrue(TEXT("콜백 실행 시점에는 OnStartedNative 및 Started 상태 확정이 완료되어 있어야 함"), bObservedStartedInsideCallback);

	// 2. Ending 도중 Start 전환 요청 시 End 훅/대기 콜백에 bInterrupted == true로 통지되는지 검증
	int32 CanceledEndCallCount = 0;
	bool bCanceledEndInterrupted = false;
	bool bEndedHookInterrupted = false;
	DualTransition->OnEndedNative.AddLambda([&bEndedHookInterrupted](bool bInterrupted)
	{
		bEndedHookInterrupted = bInterrupted;
	});
	DualTransition->EndWithAnim(FWorldUIOnWidgetAnimFinishedSignature::CreateLambda([&CanceledEndCallCount, &bCanceledEndInterrupted](bool bInterrupted)
	{
		++CanceledEndCallCount;
		bCanceledEndInterrupted = bInterrupted;
	}));
	TestEqual(TEXT("Ending 진입 확인"), DualTransition->GetState(), EDualAnimState::Ending);
	TestFalse(TEXT("Ending 중 IsStarted는 false"), DualTransition->IsStarted());
	TestTrue(TEXT("Ending 중 IsActive는 true"), DualTransition->IsActive());

	DualTransition->Start();
	TestEqual(TEXT("Ending 중 즉시 Start 시 Started 상태 확정"), DualTransition->GetState(), EDualAnimState::Started);
	TestTrue(TEXT("반대 전환으로 중단 시 OnEndedNative(true)가 호출되어야 함"), bEndedHookInterrupted);
	TestEqual(TEXT("반대 전환으로 중단된 End 콜백이 1회 호출되어야 함"), CanceledEndCallCount, 1);
	TestTrue(TEXT("반대 전환으로 중단된 End 콜백 bInterrupted는 true여야 함"), bCanceledEndInterrupted);
	DualTransition->NotifyEndTransitionFinished();
	TestEqual(TEXT("중단된 End의 추가 완료 통지 시 중복 호출되면 안 됨"), CanceledEndCallCount, 1);

	// 3. Clear 호출 시 양방향 초기화 검증
	DualTransition->Clear();
	TestEqual(TEXT("Clear 후 State는 Ended"), DualTransition->GetState(), EDualAnimState::Ended);
	TestFalse(TEXT("Clear 후 IsActive는 false"), DualTransition->IsActive());

	// 4. Starting/Ending 중 ClearPresentationHandlers 호출 시 완료 확정 및 Started 안정 상태 보존 검증
	bool bSnapStartedByClear = false;
	DualTransition->StartWithAnim(FWorldUIOnWidgetAnimFinishedSignature::CreateLambda([&bSnapStartedByClear](bool bInterrupted)
	{
		bSnapStartedByClear = (bInterrupted == false);
	}));
	TestEqual(TEXT("ClearPresentationHandlers 전 Starting 확인"), DualTransition->GetState(), EDualAnimState::Starting);
	DualTransition->ClearPresentationHandlers(TestWorld.World);
	TestEqual(TEXT("Starting 중 핸들러 해제 시 Started 확정"), DualTransition->GetState(), EDualAnimState::Started);
	TestTrue(TEXT("Starting 중 핸들러 해제 시 대기 콜백 실행"), bSnapStartedByClear);

	// 안정 상태(Started)에서 재차 핸들러 해제를 호출해도 Ended로 덮어쓰지 않아야 함
	DualTransition->ClearPresentationHandlers(TestWorld.World);
	TestEqual(TEXT("안정 상태 Started는 핸들러 해제 시 유지되어야 함"), DualTransition->GetState(), EDualAnimState::Started);

	// 다시 바인딩 후 Ending 중 ClearPresentationHandlers 호출 시 Ended 확정 검증
	DualTransition->BindPresentationHandlers(
		TestWorld.World,
		FWorldUIOnPresentationTransitionRequestedSignature::CreateLambda([](bool) {}),
		FWorldUIOnPresentationTransitionRequestedSignature::CreateLambda([](bool) {})
	);
	bool bSnapEndedByClear = false;
	DualTransition->EndWithAnim(FWorldUIOnWidgetAnimFinishedSignature::CreateLambda([&bSnapEndedByClear](bool bInterrupted)
	{
		bSnapEndedByClear = (bInterrupted == false);
	}));
	TestEqual(TEXT("ClearPresentationHandlers 전 Ending 확인"), DualTransition->GetState(), EDualAnimState::Ending);
	DualTransition->ClearPresentationHandlers(TestWorld.World);
	TestEqual(TEXT("Ending 중 핸들러 해제 시 Ended 확정"), DualTransition->GetState(), EDualAnimState::Ended);
	TestTrue(TEXT("Ending 중 핸들러 해제 시 대기 콜백 실행"), bSnapEndedByClear);
	TestFalse(TEXT("Ending 완료 확정 후 IsActive는 false"), DualTransition->IsActive());

	// 5. OnStartingNative / OnEndingNative 의 bWithAnim 파라미터 전달 정합성 검증
	TArray<bool> RecordedStartWithAnimArgs;
	TArray<bool> RecordedEndWithAnimArgs;
	DualTransition->OnStartingNative.AddLambda([&RecordedStartWithAnimArgs](bool bWithAnim)
	{
		RecordedStartWithAnimArgs.Add(bWithAnim);
	});
	DualTransition->OnEndingNative.AddLambda([&RecordedEndWithAnimArgs](bool bWithAnim)
	{
		RecordedEndWithAnimArgs.Add(bWithAnim);
	});

	DualTransition->BindPresentationHandlers(
		TestWorld.World,
		FWorldUIOnPresentationTransitionRequestedSignature::CreateLambda([DualTransition](bool bWithAnim)
		{
			if (bWithAnim == false)
			{
				DualTransition->NotifyStartTransitionFinished();
			}
		}),
		FWorldUIOnPresentationTransitionRequestedSignature::CreateLambda([DualTransition](bool bWithAnim)
		{
			if (bWithAnim == false)
			{
				DualTransition->NotifyEndTransitionFinished();
			}
		})
	);

	DualTransition->StartWithAnim();
	DualTransition->NotifyStartTransitionFinished();
	DualTransition->EndWithAnim();
	DualTransition->NotifyEndTransitionFinished();
	DualTransition->Start();
	DualTransition->End();

	TestEqual(TEXT("OnStartingNative 호출 횟수는 2회여야 함"), RecordedStartWithAnimArgs.Num(), 2);
	if (RecordedStartWithAnimArgs.Num() == 2)
	{
		TestTrue(TEXT("StartWithAnim 시 OnStartingNative(true) 전달"), RecordedStartWithAnimArgs[0]);
		TestFalse(TEXT("Start 시 OnStartingNative(false) 전달"), RecordedStartWithAnimArgs[1]);
	}

	TestEqual(TEXT("OnEndingNative 호출 횟수는 2회여야 함"), RecordedEndWithAnimArgs.Num(), 2);
	if (RecordedEndWithAnimArgs.Num() == 2)
	{
		TestTrue(TEXT("EndWithAnim 시 OnEndingNative(true) 전달"), RecordedEndWithAnimArgs[0]);
		TestFalse(TEXT("End 시 OnEndingNative(false) 전달"), RecordedEndWithAnimArgs[1]);
	}

	return true;
}

// 6. FWorldWidgetAnimConfig의 WBGC 상속 계층 기반 애니메이션 탐색 및 캐시 무효화 검증
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FWorldWidgetAnimConfigCacheTest,
	"DIS.BBM.WorldWidget.AnimConfigCacheLookup",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter
)

bool FWorldWidgetAnimConfigCacheTest::RunTest(const FString& Parameters)
{
	FBBMWidgetScopedTestWorld TestWorld;
	TestTrue(TEXT("테스트 월드가 유효해야 함"), TestWorld.World != nullptr);
	if (TestWorld.World == nullptr)
	{
		return false;
	}

	TArray<TStrongObjectPtr<UObject>> KeepAliveObjects;

	auto CreateTestWBGC = [&KeepAliveObjects](UClass* SuperClass, const TCHAR* ClassName) -> UWidgetBlueprintGeneratedClass*
	{
		UWidgetBlueprintGeneratedClass* NewWBGC = NewObject<UWidgetBlueprintGeneratedClass>(GetTransientPackage(), ClassName);
		NewWBGC->SetSuperStruct(SuperClass);
		NewWBGC->ClassWithin = UObject::StaticClass();
		NewWBGC->Bind();
		NewWBGC->StaticLink(true);
		NewWBGC->GetDefaultObject(true);
		NewWBGC->UpdateCustomPropertyListForPostConstruction();
		KeepAliveObjects.Emplace(NewWBGC);
		return NewWBGC;
	};

	auto CreateTestWidgetAnim = [&KeepAliveObjects](UWidgetBlueprintGeneratedClass* OwnerWBGC, const FName& MovieSceneName) -> UWidgetAnimation*
	{
		const FName AnimObjName = FName(*FString::Printf(TEXT("%s_INST"), *MovieSceneName.ToString()));
		UWidgetAnimation* Anim = NewObject<UWidgetAnimation>(OwnerWBGC, AnimObjName);
		UMovieScene* MovieScene = NewObject<UMovieScene>(Anim, MovieSceneName);
		Anim->MovieScene = MovieScene;
		OwnerWBGC->Animations.Add(Anim);
		KeepAliveObjects.Emplace(Anim);
		KeepAliveObjects.Emplace(MovieScene);
		return Anim;
	};

	UWidgetBlueprintGeneratedClass* ParentWBGC = CreateTestWBGC(UWorldUserWidgetBase::StaticClass(), TEXT("BBMTestParentWBGC"));
	UWidgetBlueprintGeneratedClass* ChildWBGC = CreateTestWBGC(ParentWBGC, TEXT("BBMTestChildWBGC"));
	UWidgetBlueprintGeneratedClass* OtherWBGC = CreateTestWBGC(UWorldUserWidgetBase::StaticClass(), TEXT("BBMTestOtherWBGC"));

	UWidgetAnimation* ParentFadeAnim = CreateTestWidgetAnim(ParentWBGC, FName(TEXT("ParentFade")));
	UWidgetAnimation* ParentAltAnim = CreateTestWidgetAnim(ParentWBGC, FName(TEXT("ParentAlt")));
	UWidgetAnimation* OtherFadeAnim = CreateTestWidgetAnim(OtherWBGC, FName(TEXT("ParentFade")));

	UWorldUserWidgetBase* NativeWidget = NewObject<UWorldUserWidgetBase>(TestWorld.World);
	UWorldUserWidgetBase* ParentWidgetA = NewObject<UWorldUserWidgetBase>(TestWorld.World, ParentWBGC);
	UWorldUserWidgetBase* ParentWidgetB = NewObject<UWorldUserWidgetBase>(TestWorld.World, ParentWBGC);
	UWorldUserWidgetBase* ChildWidget = NewObject<UWorldUserWidgetBase>(TestWorld.World, ChildWBGC);
	UWorldUserWidgetBase* OtherWidget = NewObject<UWorldUserWidgetBase>(TestWorld.World, OtherWBGC);

	KeepAliveObjects.Emplace(NativeWidget);
	KeepAliveObjects.Emplace(ParentWidgetA);
	KeepAliveObjects.Emplace(ParentWidgetB);
	KeepAliveObjects.Emplace(ChildWidget);
	KeepAliveObjects.Emplace(OtherWidget);

	FWorldWidgetAnimConfig Config;

	// 1. 빈 이름 / nullptr / 비-WBGC 위젯 방어 검증
	TestNull(TEXT("AnimationName이 NAME_None이면 nullptr 반환"), Config.GetAnimation(ParentWidgetA));
	TestNull(TEXT("AnimationName이 NAME_None이면 GetOwnerWidget도 nullptr 반환"), Config.GetOwnerWidget(ParentWidgetA));
	Config.AnimationName = FName(TEXT("ParentFade"));
	TestNull(TEXT("nullptr 위젯 전달 시 nullptr 반환"), Config.GetAnimation(nullptr));
	TestNull(TEXT("nullptr 위젯 전달 시 GetOwnerWidget은 nullptr 반환"), Config.GetOwnerWidget(nullptr));
	TestNull(TEXT("비-WBGC 네이티브 위젯 전달 시 nullptr 반환"), Config.GetAnimation(NativeWidget));

	// 2. 최초 탐색 및 동일 TargetWidget 캐시 히트 / 타 인스턴스 캐시 미스 검증
	TestEqual(TEXT("최초 조회 시 ParentFadeAnim 탐색 성공"), Config.GetAnimation(ParentWidgetA), ParentFadeAnim);
	TestEqual(TEXT("최초 조회 시 OwnerWidget은 ParentWidgetA"), Config.GetOwnerWidget(ParentWidgetA), static_cast<UUserWidget*>(ParentWidgetA));

	// WBGC->Animations를 임시로 비워 TargetWidget 기준 캐시 히트/미스 여부를 직접 검증
	TArray<TObjectPtr<UWidgetAnimation>> SavedParentAnims = ParentWBGC->Animations;
	ParentWBGC->Animations.Empty();

	TestEqual(TEXT("동일 TargetWidget(ParentWidgetA) 재호출 시 캐시 히트 유지"), Config.GetAnimation(ParentWidgetA), ParentFadeAnim);
	TestEqual(TEXT("동일 TargetWidget 재호출 시 OwnerWidget 캐시 히트 유지"), Config.GetOwnerWidget(ParentWidgetA), static_cast<UUserWidget*>(ParentWidgetA));
	TestNull(TEXT("다른 위젯 인스턴스(ParentWidgetB)는 TargetWidget 불일치로 캐시 미스 발생"), Config.GetAnimation(ParentWidgetB));

	ParentWBGC->Animations = MoveTemp(SavedParentAnims);
	TestEqual(TEXT("복구 후 ParentWidgetB 재탐색 성공"), Config.GetAnimation(ParentWidgetB), ParentFadeAnim);
	TestEqual(TEXT("ParentWidgetB 탐색 시 OwnerWidget은 ParentWidgetB"), Config.GetOwnerWidget(ParentWidgetB), static_cast<UUserWidget*>(ParentWidgetB));

	// 3. 캐시 무효화 후 ChildWidget에서 GetSuperClass() 순회로 부모 애님 탐색 검증
	Config.InvalidateCachedAnimation();
	TestEqual(TEXT("캐시 무효화 후 ChildWidget에서 부모 WBGC 애님 계층 탐색 성공"), Config.GetAnimation(ChildWidget), ParentFadeAnim);
	TestEqual(TEXT("ChildWidget 탐색 시 OwnerWidget은 ChildWidget"), Config.GetOwnerWidget(ChildWidget), static_cast<UUserWidget*>(ChildWidget));

	// 4. 타 WBGC 위젯 진입 시 재탐색·재캐싱 검증
	TestEqual(TEXT("타 WBGC 위젯 전달 시 OtherFadeAnim으로 재캐싱되어야 함"), Config.GetAnimation(OtherWidget), OtherFadeAnim);
	TestEqual(TEXT("타 WBGC 위젯 탐색 시 OwnerWidget은 OtherWidget"), Config.GetOwnerWidget(OtherWidget), static_cast<UUserWidget*>(OtherWidget));

	// 5. AnimationName 변경 시 MovieScene 이름 불일치로 재탐색 검증
	Config.AnimationName = FName(TEXT("ParentAlt"));
	TestNull(TEXT("OtherWidget에는 ParentAlt 애님이 없으므로 nullptr 반환"), Config.GetAnimation(OtherWidget));
	TestEqual(TEXT("ParentWidgetA에서 변경된 이름 ParentAlt 탐색 성공"), Config.GetAnimation(ParentWidgetA), ParentAltAnim);

	// 6. 하위 위젯 트리(일반 자식 + NamedSlot) 내 다른 UUserWidget 애님 탐색 및 CachedTargetWidget/CachedOwnerWidget 검증
	UWidgetBlueprintGeneratedClass* FrameWBGC = CreateTestWBGC(UWorldUserWidgetBase::StaticClass(), TEXT("BBMTestFrameWBGC"));
	UWidgetBlueprintGeneratedClass* SlotInnerWBGC = CreateTestWBGC(UWorldUserWidgetBase::StaticClass(), TEXT("BBMTestSlotInnerWBGC"));
	UWidgetAnimation* FrameOpenAnim = CreateTestWidgetAnim(FrameWBGC, FName(TEXT("FrameOpen")));
	UWidgetAnimation* SlotInnerAnim = CreateTestWidgetAnim(SlotInnerWBGC, FName(TEXT("SlotInnerPulse")));

	UWorldUserWidgetBase* HostWidget = NewObject<UWorldUserWidgetBase>(TestWorld.World, OtherWBGC);
	UWorldUserWidgetBase* FrameWidget = NewObject<UWorldUserWidgetBase>(HostWidget, FrameWBGC);
	UWorldUserWidgetBase* SlotInnerWidget = NewObject<UWorldUserWidgetBase>(HostWidget, SlotInnerWBGC);
	KeepAliveObjects.Emplace(HostWidget);
	KeepAliveObjects.Emplace(FrameWidget);
	KeepAliveObjects.Emplace(SlotInnerWidget);

	HostWidget->WidgetTree = NewObject<UWidgetTree>(HostWidget, TEXT("HostWidgetTree"));
	UCanvasPanel* HostRoot = HostWidget->WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("HostRoot"));
	HostWidget->WidgetTree->RootWidget = HostRoot;
	HostRoot->AddChild(FrameWidget);

	FrameWidget->WidgetTree = NewObject<UWidgetTree>(FrameWidget, TEXT("FrameWidgetTree"));
	UCanvasPanel* FrameRoot = FrameWidget->WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("FrameRoot"));
	UNamedSlot* FrameNamedSlot = FrameWidget->WidgetTree->ConstructWidget<UNamedSlot>(UNamedSlot::StaticClass(), TEXT("ContentSlot"));
	FrameWidget->WidgetTree->RootWidget = FrameRoot;
	FrameRoot->AddChild(FrameNamedSlot);
	FrameWidget->SetContentForSlot(FName(TEXT("ContentSlot")), SlotInnerWidget);

	// 6-1. FrameWidget 소유 애님 탐색 및 캐시 히트 검증
	FWorldWidgetAnimConfig TreeConfig;
	TreeConfig.AnimationName = FName(TEXT("FrameOpen"));
	TestEqual(TEXT("호스트 위젯 기준 탐색 시 자식 FrameWidget의 FrameOpen 애님을 찾아야 함"), TreeConfig.GetAnimation(HostWidget), FrameOpenAnim);
	TestEqual(TEXT("자식 애님의 GetOwnerWidget은 호스트가 아닌 실제 소유자 FrameWidget이어야 함"), TreeConfig.GetOwnerWidget(HostWidget), static_cast<UUserWidget*>(FrameWidget));

	TArray<TObjectPtr<UWidgetAnimation>> SavedFrameAnims = FrameWBGC->Animations;
	FrameWBGC->Animations.Empty();
	TestEqual(TEXT("TargetWidget(HostWidget) 일치 시 하위 애님·OwnerWidget도 캐시 히트 유지"), TreeConfig.GetAnimation(HostWidget), FrameOpenAnim);
	TestEqual(TEXT("캐시 히트 상태에서 GetOwnerWidget도 FrameWidget 유지"), TreeConfig.GetOwnerWidget(HostWidget), static_cast<UUserWidget*>(FrameWidget));
	FrameWBGC->Animations = MoveTemp(SavedFrameAnims);

	// 6-2. NamedSlot 내부에 배치된 하위 UUserWidget 애님 탐색 및 ViewModel 해제 시 비설정 애님 유지 검증
	TreeConfig.AnimationName = FName(TEXT("SlotInnerPulse"));
	TestEqual(TEXT("NamedSlot 내부 위젯(SlotInnerWidget)의 SlotInnerPulse 애님까지 재귀 탐색 성공"), TreeConfig.GetAnimation(HostWidget), SlotInnerAnim);
	TestEqual(TEXT("NamedSlot 내부 애님의 GetOwnerWidget은 SlotInnerWidget이어야 함"), TreeConfig.GetOwnerWidget(HostWidget), static_cast<UUserWidget*>(SlotInnerWidget));

	// OpenAnimConfig/CloseAnimConfig에 연결되지 않은 하위 위젯 애니메이션은 ViewModel 해제 시에도 강제 정지되지 않음을 검증
	UBBMTitleViewModel* DummyVM = NewObject<UBBMTitleViewModel>(TestWorld.World);
	KeepAliveObjects.Emplace(DummyVM);
	HostWidget->SetViewModelInstance(DummyVM);
	FrameWidget->PlayAnimation(FrameOpenAnim, 0.0f, 0, EUMGSequencePlayMode::Forward, 1.0f);
	SlotInnerWidget->PlayAnimation(SlotInnerAnim, 0.0f, 0, EUMGSequencePlayMode::Forward, 1.0f);
	TestTrue(TEXT("뷰모델 해제 전 FrameWidget 애니메이션이 재생/활성 상태여야 함"), FrameWidget->IsAnimationPlaying(FrameOpenAnim));
	TestTrue(TEXT("뷰모델 해제 전 SlotInnerWidget 애니메이션이 재생/활성 상태여야 함"), SlotInnerWidget->IsAnimationPlaying(SlotInnerAnim));

	HostWidget->SetViewModelInstance(nullptr);
	TestNull(TEXT("뷰모델 해제 후 HostWidget GetViewModel()은 nullptr여야 함"), HostWidget->GetViewModel());
	TestTrue(TEXT("Open/CloseAnimConfig에 미지정된 FrameWidget 애님은 강제 정지되지 않아야 함"), FrameWidget->IsAnimationPlaying(FrameOpenAnim));
	TestTrue(TEXT("Open/CloseAnimConfig에 미지정된 SlotInnerWidget 애님은 강제 정지되지 않아야 함"), SlotInnerWidget->IsAnimationPlaying(SlotInnerAnim));

	return true;
}

// 9. 루트 레이어 위젯(UCanvasPanel), AddToLayer, BringToLayerTop, PersistentViewport 재오픈 승격 및 자동 ZOrder 정규화 검증
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FBBMWorldUILayerManagementTest,
	"DIS.BBM.WorldWidget.LayerAndZOrderNormalization",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter
)

bool FBBMWorldUILayerManagementTest::RunTest(const FString& Parameters)
{
	// 1. EWorldWidgetZOrder 8개 레이어별 독립 UCanvasPanel 및 루트 ZOrder(0~7) 생성 검증
	{
		FBBMWidgetScopedTestWorld ProbeWorld;
		TestTrue(TEXT("프로브 테스트 월드가 유효해야 함"), ProbeWorld.World != nullptr);
		if (ProbeWorld.World == nullptr)
		{
			return false;
		}

		const TArray<EWorldWidgetZOrder> ExpectedLayers = {
			EWorldWidgetZOrder::Background,
			EWorldWidgetZOrder::Base,
			EWorldWidgetZOrder::Content,
			EWorldWidgetZOrder::Popup,
			EWorldWidgetZOrder::Notification,
			EWorldWidgetZOrder::FadeLoading,
			EWorldWidgetZOrder::OverlayNotification,
			EWorldWidgetZOrder::System
		};

		TSet<UPanelWidget*> DistinctLayerCanvases;
		UWorldUserWidgetBase* ProbeWidget = CreateWidget<UWorldUserWidgetBase>(ProbeWorld.World, UWorldUserWidgetBase::StaticClass());
		TestNotNull(TEXT("프로브 위젯 생성 성공"), ProbeWidget);
		if (ProbeWidget == nullptr)
		{
			return false;
		}

		for (const EWorldWidgetZOrder Layer : ExpectedLayers)
		{
			TestTrue(TEXT("각 EWorldWidgetZOrder 레이어로 AddToLayer 성공해야 함"), ProbeWidget->AddToLayer(Layer));
			TestTrue(TEXT("AddToLayer 후 IsInLayer는 true여야 함"), ProbeWidget->IsInLayer());

			UCanvasPanel* LayerCanvas = Cast<UCanvasPanel>(ProbeWidget->GetParent());
			TestNotNull(TEXT("레이어에 추가된 위젯의 부모는 UCanvasPanel이어야 함"), LayerCanvas);
			if (LayerCanvas != nullptr)
			{
				TestFalse(TEXT("각 EWorldWidgetZOrder 레이어는 서로 다른 UCanvasPanel 인스턴스여야 함"), DistinctLayerCanvases.Contains(LayerCanvas));
				DistinctLayerCanvases.Add(LayerCanvas);

				const UCanvasPanelSlot* LayerSlot = Cast<UCanvasPanelSlot>(LayerCanvas->Slot);
				TestNotNull(TEXT("레이어 캔버스는 루트 캔버스 슬롯에 배치되어 있어야 함"), LayerSlot);
				if (LayerSlot != nullptr)
				{
					TestEqual(TEXT("레이어 캔버스 루트 ZOrder는 열거형 정수값(0~7)과 일치해야 함"), LayerSlot->GetZOrder(), static_cast<int32>(Layer));
					TestEqual(TEXT("레이어 캔버스는 전체 화면 앵커를 가져야 함"), LayerSlot->GetAnchors(), FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
				}
			}

			ProbeWidget->RemoveFromParent();
			TestFalse(TEXT("RemoveFromParent 후 IsInLayer는 false여야 함"), ProbeWidget->IsInLayer());
		}

		TestEqual(TEXT("총 8개의 독립 레이어 캔버스가 확인되어야 함"), DistinctLayerCanvases.Num(), ExpectedLayers.Num());

		// 로딩 위젯과 세이브 인디케이터 위젯의 기본 레이어 및 수명 주기 정책 검증
		UBBMLoadingWidget* LoadingWidget = CreateWidget<UBBMLoadingWidget>(ProbeWorld.World, UBBMLoadingWidget::StaticClass());
		UBBMSaveIndicatorWidget* SaveIndicatorWidget = CreateWidget<UBBMSaveIndicatorWidget>(ProbeWorld.World, UBBMSaveIndicatorWidget::StaticClass());
		TestNotNull(TEXT("UBBMLoadingWidget 생성 성공"), LoadingWidget);
		TestNotNull(TEXT("UBBMSaveIndicatorWidget 생성 성공"), SaveIndicatorWidget);
		if (LoadingWidget != nullptr && SaveIndicatorWidget != nullptr)
		{
			TestEqual(TEXT("LoadingWidget 수명 주기 정책은 PersistentViewport여야 함"), LoadingWidget->GetLifecyclePolicy(), EWorldWidgetLifecyclePolicy::PersistentViewport);
			TestEqual(TEXT("LoadingWidget 기본 ZOrder는 FadeLoading이어야 함"), LoadingWidget->GetDefaultZOrderLayer(), EWorldWidgetZOrder::FadeLoading);
			TestEqual(TEXT("SaveIndicatorWidget 수명 주기 정책은 PersistentViewport여야 함"), SaveIndicatorWidget->GetLifecyclePolicy(), EWorldWidgetLifecyclePolicy::PersistentViewport);
			TestEqual(TEXT("SaveIndicatorWidget 기본 ZOrder는 OverlayNotification이어야 함"), SaveIndicatorWidget->GetDefaultZOrderLayer(), EWorldWidgetZOrder::OverlayNotification);
		}
	}

	FBBMWidgetScopedTestWorld TestWorld;
	TestTrue(TEXT("테스트 월드가 유효해야 함"), TestWorld.World != nullptr);
	if (TestWorld.World == nullptr)
	{
		return false;
	}

	UWorldUISubsystem* UISS = TestWorld.World->GetSubsystem<UWorldUISubsystem>();
	TestNotNull(TEXT("UWorldUISubsystem 획득 성공 검증"), UISS);
	if (UISS == nullptr)
	{
		return false;
	}

	// 2. AddToLayer 슬롯 레이아웃, ZOrder 순차 증가 및 중복 부착 방지 검증
	FWorldWidgetConfig PopupConfig;
	PopupConfig.WidgetClass = UWorldUserWidgetBase::StaticClass();
	PopupConfig.bOverrideZOrder = true;
	PopupConfig.ZOrderLayer = EWorldWidgetZOrder::Popup;

	FWorldViewModelConfig VMConfig;
	VMConfig.ViewModelClass = UBBMTitleViewModel::StaticClass();

	UWorldUserWidgetBase* PopupA = UISS->CreateAndRegisterWidgetByConfig(TEXT("PopupA"), PopupConfig);
	UWorldUserWidgetBase* PopupB = UISS->CreateAndRegisterWidgetByConfig(TEXT("PopupB"), PopupConfig);
	UWorldUserWidgetBase* PopupC = UISS->CreateAndRegisterWidgetByConfig(TEXT("PopupC"), PopupConfig);
	UWorldViewModelBase* VMA = UISS->CreateAndRegisterViewModelByConfig(TEXT("PopupA"), VMConfig);
	UWorldViewModelBase* VMB = UISS->CreateAndRegisterViewModelByConfig(TEXT("PopupB"), VMConfig);

	TestNotNull(TEXT("PopupA 생성 성공"), PopupA);
	TestNotNull(TEXT("PopupB 생성 성공"), PopupB);
	TestNotNull(TEXT("PopupC 생성 성공"), PopupC);
	if (PopupA == nullptr || PopupB == nullptr || PopupC == nullptr || VMA == nullptr || VMB == nullptr)
	{
		return false;
	}

	PrepareTitleSubViewModels(TestWorld.World, VMA);
	PrepareTitleSubViewModels(TestWorld.World, VMB);
	VMA->FinishInitialization();
	VMB->FinishInitialization();
	PopupA->SetViewModelInstance(VMA);
	PopupB->SetViewModelInstance(VMB);

	TestFalse(TEXT("최초 부착 전 PopupA IsInLayer는 false여야 함"), PopupA->IsInLayer());

	// PersistentViewport 최초 Open 시 ApplyOpenViewportPresentation에서 AddToLayer 처리
	VMA->Open();
	VMB->Open();

	TestTrue(TEXT("Open 후 PopupA IsInLayer는 true여야 함"), PopupA->IsInLayer());
	TestTrue(TEXT("Open 후 PopupB IsInLayer는 true여야 함"), PopupB->IsInLayer());
	TestEqual(TEXT("PopupA와 PopupB는 동일한 Popup UCanvasPanel 부모를 공유해야 함"), PopupA->GetParent(), PopupB->GetParent());

	const UCanvasPanelSlot* SlotA = Cast<UCanvasPanelSlot>(PopupA->Slot);
	const UCanvasPanelSlot* SlotB = Cast<UCanvasPanelSlot>(PopupB->Slot);
	TestNotNull(TEXT("PopupA 슬롯은 UCanvasPanelSlot이어야 함"), SlotA);
	TestNotNull(TEXT("PopupB 슬롯은 UCanvasPanelSlot이어야 함"), SlotB);
	if (SlotA == nullptr || SlotB == nullptr)
	{
		return false;
	}

	TestEqual(TEXT("AddToLayer 후 슬롯 Anchors는 전체 스트레치여야 함"), SlotA->GetAnchors(), FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
	TestEqual(TEXT("AddToLayer 후 슬롯 Offsets는 0이어야 함"), SlotA->GetOffsets(), FMargin(0.0f));
	TestEqual(TEXT("AddToLayer 후 슬롯 Alignment는 0,0이어야 함"), SlotA->GetAlignment(), FVector2D(0.0f, 0.0f));
	TestFalse(TEXT("AddToLayer 후 슬롯 AutoSize는 false여야 함"), SlotA->GetAutoSize());
	TestEqual(TEXT("첫 번째 위젯 ZOrder는 0이어야 함"), SlotA->GetZOrder(), 0);
	TestEqual(TEXT("두 번째 위젯 ZOrder는 1이어야 함"), SlotB->GetZOrder(), 1);

	// 이미 올라간 위젯은 동일/타 레이어로 재추가 불가, RemoveFromParent 후에만 재부착 가능
	TestFalse(TEXT("이미 레이어에 있는 위젯은 같은 레이어 재추가 불가"), PopupA->AddToLayer(EWorldWidgetZOrder::Popup));
	TestFalse(TEXT("이미 레이어에 있는 위젯은 다른 레이어 이동 추가 불가"), PopupA->AddToLayer(EWorldWidgetZOrder::Content));

	TestTrue(TEXT("PopupC 레이어 추가 성공"), PopupC->AddToLayer(EWorldWidgetZOrder::Content));
	TestTrue(TEXT("PopupC 레이어 부착 확인"), PopupC->IsInLayer());
	PopupC->RemoveFromParent();
	TestFalse(TEXT("RemoveFromParent 후 PopupC IsInLayer는 false여야 함"), PopupC->IsInLayer());

	// 3. PersistentViewport 닫았다 다시 열 때 최상단 승격(BringToLayerTop) 검증
	VMA->Close();
	TestEqual(TEXT("Close 후 PersistentViewport 위젯은 Collapsed여야 함"), PopupA->GetVisibility(), ESlateVisibility::Collapsed);
	TestTrue(TEXT("Close 후에도 PersistentViewport 위젯은 레이어에 남아 있어야 함"), PopupA->IsInLayer());

	VMA->Open();
	TestEqual(TEXT("재오픈 후 가시성이 SelfHitTestInvisible로 복구되어야 함"), PopupA->GetVisibility(), ESlateVisibility::SelfHitTestInvisible);
	TestEqual(TEXT("재오픈 후 PopupA ZOrder가 2로 승격되어야 함"), SlotA->GetZOrder(), 2);

	// 이미 최상단인 위젯에 BringToLayerTop 재호출 시 카운터 불변 검증 (다음 추가 슬롯이 3이어야 함)
	TestTrue(TEXT("이미 최상단인 위젯 BringToLayerTop 호출은 true 반환"), PopupA->BringToLayerTop());
	TestTrue(TEXT("PopupC를 Popup 레이어에 추가"), PopupC->AddToLayer(EWorldWidgetZOrder::Popup));
	const UCanvasPanelSlot* SlotC = Cast<UCanvasPanelSlot>(PopupC->Slot);
	TestNotNull(TEXT("PopupC 슬롯 유효 검증"), SlotC);
	if (SlotC == nullptr)
	{
		return false;
	}
	TestEqual(TEXT("이미 최상단 재호출 후 추가된 PopupC ZOrder는 3이어야 함"), SlotC->GetZOrder(), 3);

#if WITH_EDITOR
	// 4. ZOrder 임계치 도달 시 순서 유지 압축 정규화(예: 1,2,3 -> 0,1,2 후 최상단 3 할당) 검증
	UISS->SetLayerZOrderMaxThresholdForTesting(4);
	// 현재 ZOrder: PopupB(1) < PopupA(2) < PopupC(3), 다음 할당값 == Threshold(4)
	TestTrue(TEXT("임계치 도달 상태에서 PopupB BringToLayerTop 성공"), PopupB->BringToLayerTop());
	TestEqual(TEXT("정규화 후 PopupA ZOrder는 1이어야 함"), SlotA->GetZOrder(), 1);
	TestEqual(TEXT("정규화 후 PopupC ZOrder는 2여야 함"), SlotC->GetZOrder(), 2);
	TestEqual(TEXT("정규화 직후 최상단 승격된 PopupB ZOrder는 3이어야 함"), SlotB->GetZOrder(), 3);
#endif

	// 5. UWorldUISubsystem이 없는 위젯에서 AddToLayer 호출 시 경고 로그 + false 반환 검증
	AddExpectedMessagePlain(TEXT("UWorldUISubsystem is unavailable"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
	UWorldUserWidgetBase* OrphanWidget = NewObject<UWorldUserWidgetBase>(GetTransientPackage());
	TestNotNull(TEXT("고립 위젯 생성 성공"), OrphanWidget);
	if (OrphanWidget != nullptr)
	{
		TestFalse(TEXT("서브시스템 없는 환경에서 AddToLayer는 false를 반환해야 함"), OrphanWidget->AddToLayer(EWorldWidgetZOrder::Base));
	}

	return true;
}

// 9. UWorldUserWidgetBase 언어(Culture) 변경 알림 opt-in, NativeConstruct/NativeDestruct 바인딩·해제 및 초기 동기화 검증
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FBBMUserWidgetCultureChangedHookTest,
	"DIS.BBM.WorldWidget.CultureChangedHook",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter
)

bool FBBMUserWidgetCultureChangedHookTest::RunTest(const FString& Parameters)
{
	if (FInternationalization::IsAvailable() == false)
	{
		return false;
	}

	FInternationalization& I18n = FInternationalization::Get();
	const FString OriginalCultureName = I18n.GetCurrentLanguage()->GetName();
	ON_SCOPE_EXIT
	{
		FInternationalization::Get().SetCurrentLanguage(OriginalCultureName);
	};

	FBBMWidgetScopedTestWorld TestWorld;
	TestTrue(TEXT("테스트 월드가 유효해야 함"), TestWorld.World != nullptr);
	if (TestWorld.World == nullptr)
	{
		return false;
	}

	// 시작 기준 언어를 ko-KR로 통일하여 en <-> ko-KR 전환 경계를 결정적으로 검증
	TestTrue(TEXT("초기 테스트 언어 ko-KR 설정 성공"), I18n.SetCurrentLanguage(TEXT("ko-KR")));

	// 1. 기본값(bListenCultureChanged == false) 비활성 검증
	UWorldUserWidgetCultureTestProbe* OptOutWidget = CreateWidget<UWorldUserWidgetCultureTestProbe>(TestWorld.World, UWorldUserWidgetCultureTestProbe::StaticClass());
	TestNotNull(TEXT("OptOut 테스트 위젯 생성 성공"), OptOutWidget);
	if (OptOutWidget == nullptr)
	{
		return false;
	}

	TestFalse(TEXT("기본 bListenCultureChanged는 false여야 함"), OptOutWidget->IsListeningCultureChanged());
	TestFalse(TEXT("기본 bSyncCultureOnConstruct는 false여야 함"), OptOutWidget->ShouldSyncCultureOnConstruct());
	TestTrue(TEXT("OptOut 위젯 레이어 부착 성공"), OptOutWidget->AddToLayer(EWorldWidgetZOrder::Base));

	// 헤드리스 테스트 월드에서는 Viewport가 없어 LayerRoot Slate 트리가 자동 생성되지 않으므로 TakeWidget()으로 SObjectWidget(NativeConstruct/NativeDestruct) 수명 주기 활성화
	UWorldLayerRootWidget* LayerRoot = (OptOutWidget->GetParent() != nullptr) ? OptOutWidget->GetParent()->GetTypedOuter<UWorldLayerRootWidget>() : nullptr;
	TestNotNull(TEXT("LayerRootWidget 조회 성공"), LayerRoot);
	if (LayerRoot == nullptr)
	{
		return false;
	}

	TSharedPtr<SWidget> LayerRootSlate = LayerRoot->TakeWidget();
	ON_SCOPE_EXIT
	{
		LayerRootSlate.Reset();
	};

	TestEqual(TEXT("OptOut 위젯은 Construct 시 0회 호출이어야 함"), OptOutWidget->GetCultureChangedCallCount(), 0);

	TestTrue(TEXT("언어 en 전환 성공"), I18n.SetCurrentLanguage(TEXT("en")));
	TestEqual(TEXT("OptOut 위젯은 언어 변경 시에도 0회 호출이어야 함"), OptOutWidget->GetCultureChangedCallCount(), 0);
	OptOutWidget->RemoveFromParent();

	// 2. bListenCultureChanged == true, bSyncCultureOnConstruct == false (변경 시에만 수신 + Destruct 해제 + 재부착 중복 방지)
	UWorldUserWidgetCultureTestProbe* ListenOnlyWidget = CreateWidget<UWorldUserWidgetCultureTestProbe>(TestWorld.World, UWorldUserWidgetCultureTestProbe::StaticClass());
	TestNotNull(TEXT("ListenOnly 테스트 위젯 생성 성공"), ListenOnlyWidget);
	if (ListenOnlyWidget == nullptr)
	{
		return false;
	}

	ListenOnlyWidget->SetCultureHookOptionsForTest(true, false);
	TestTrue(TEXT("IsListeningCultureChanged는 true여야 함"), ListenOnlyWidget->IsListeningCultureChanged());
	TestFalse(TEXT("ShouldSyncCultureOnConstruct는 false여야 함"), ListenOnlyWidget->ShouldSyncCultureOnConstruct());

	// NativeConstruct 이전 언어 변경은 미수신
	TestTrue(TEXT("언어 ko-KR 전환 성공"), I18n.SetCurrentLanguage(TEXT("ko-KR")));
	TestEqual(TEXT("NativeConstruct 이전 언어 변경은 수신하지 않아야 함"), ListenOnlyWidget->GetCultureChangedCallCount(), 0);

	// NativeConstruct 시 초기 호출 없이 바인딩만 수행
	TestTrue(TEXT("ListenOnly 위젯 레이어 부착 성공"), ListenOnlyWidget->AddToLayer(EWorldWidgetZOrder::Base));
	TestEqual(TEXT("bSyncCultureOnConstruct == false 시 NativeConstruct 직후 호출 횟수는 0이어야 함"), ListenOnlyWidget->GetCultureChangedCallCount(), 0);

	TestTrue(TEXT("부착 상태에서 en 전환 성공"), I18n.SetCurrentLanguage(TEXT("en")));
	TestEqual(TEXT("부착 상태에서 언어 변경 시 1회 호출되어야 함"), ListenOnlyWidget->GetCultureChangedCallCount(), 1);
	if (ListenOnlyWidget->GetReceivedCultures().IsValidIndex(0) == true)
	{
		TestEqual(TEXT("전달된 언어 코드는 en이어야 함"), ListenOnlyWidget->GetReceivedCultures()[0], FString(TEXT("en")));
	}

	// NativeDestruct 이후 언어 변경은 미수신
	ListenOnlyWidget->RemoveFromParent();
	TestTrue(TEXT("분리 상태에서 ko-KR 전환 성공"), I18n.SetCurrentLanguage(TEXT("ko-KR")));
	TestEqual(TEXT("NativeDestruct 이후에는 추가 호출되지 않아야 함"), ListenOnlyWidget->GetCultureChangedCallCount(), 1);

	// 재부착(NativeConstruct 재실행) 시 중복 바인딩 없이 1회만 수신
	ListenOnlyWidget->ResetCultureTracking();
	TestTrue(TEXT("ListenOnly 위젯 재부착 성공"), ListenOnlyWidget->AddToLayer(EWorldWidgetZOrder::Base));
	TestEqual(TEXT("재부착 직후 호출 횟수는 0이어야 함"), ListenOnlyWidget->GetCultureChangedCallCount(), 0);

	TestTrue(TEXT("재부착 상태에서 en 전환 성공"), I18n.SetCurrentLanguage(TEXT("en")));
	TestEqual(TEXT("재부착 후 언어 변경 시 중복 없이 정확히 1회만 호출되어야 함"), ListenOnlyWidget->GetCultureChangedCallCount(), 1);
	ListenOnlyWidget->RemoveFromParent();

	// 3. bListenCultureChanged == true, bSyncCultureOnConstruct == true (Construct 시 즉시 초기 동기화 + 분리 중 변경 후 재부착 시 재동기화)
	UWorldUserWidgetCultureTestProbe* SyncOnConstructWidget = CreateWidget<UWorldUserWidgetCultureTestProbe>(TestWorld.World, UWorldUserWidgetCultureTestProbe::StaticClass());
	TestNotNull(TEXT("SyncOnConstruct 테스트 위젯 생성 성공"), SyncOnConstructWidget);
	if (SyncOnConstructWidget == nullptr)
	{
		return false;
	}

	SyncOnConstructWidget->SetCultureHookOptionsForTest(true, true);
	TestTrue(TEXT("ShouldSyncCultureOnConstruct는 true여야 함"), SyncOnConstructWidget->ShouldSyncCultureOnConstruct());

	// 생성 후 부착 전 언어 변경 시에도 미수신 상태 유지
	TestTrue(TEXT("부착 전 ko-KR 전환 성공"), I18n.SetCurrentLanguage(TEXT("ko-KR")));
	TestEqual(TEXT("부착 전에는 아직 미호출이어야 함"), SyncOnConstructWidget->GetCultureChangedCallCount(), 0);

	// 최초 NativeConstruct 시 현재 언어(ko-KR)로 즉시 1회 동기화
	TestTrue(TEXT("SyncOnConstruct 위젯 레이어 부착 성공"), SyncOnConstructWidget->AddToLayer(EWorldWidgetZOrder::Base));
	TestEqual(TEXT("bSyncCultureOnConstruct == true 시 NativeConstruct 직후 1회 즉시 호출되어야 함"), SyncOnConstructWidget->GetCultureChangedCallCount(), 1);
	if (SyncOnConstructWidget->GetReceivedCultures().IsValidIndex(0) == true)
	{
		TestEqual(TEXT("Construct 초기 동기화 언어 코드는 ko-KR이어야 함"), SyncOnConstructWidget->GetReceivedCultures()[0], FString(TEXT("ko-KR")));
	}

	// DynamicDetach(RemoveFromParent) 중 언어가 변경되었다가 재부착되면 새 언어로 즉시 재동기화
	SyncOnConstructWidget->RemoveFromParent();
	TestTrue(TEXT("분리 중 en 전환 성공"), I18n.SetCurrentLanguage(TEXT("en")));
	TestEqual(TEXT("분리 중에는 호출 횟수가 증가하지 않아야 함"), SyncOnConstructWidget->GetCultureChangedCallCount(), 1);

	TestTrue(TEXT("SyncOnConstruct 위젯 재부착 성공"), SyncOnConstructWidget->AddToLayer(EWorldWidgetZOrder::Base));
	TestEqual(TEXT("재부착 시 새 언어로 즉시 재동기화(누적 2회)되어야 함"), SyncOnConstructWidget->GetCultureChangedCallCount(), 2);
	if (SyncOnConstructWidget->GetReceivedCultures().IsValidIndex(1) == true)
	{
		TestEqual(TEXT("재부착 동기화 언어 코드는 en이어야 함"), SyncOnConstructWidget->GetReceivedCultures()[1], FString(TEXT("en")));
	}
	SyncOnConstructWidget->RemoveFromParent();

	// 4. NativeDestruct 미경유 BeginDestroy 직접 호출 경로 안전 정리 검증
	UWorldUserWidgetCultureTestProbe* BeginDestroyProbe = CreateWidget<UWorldUserWidgetCultureTestProbe>(TestWorld.World, UWorldUserWidgetCultureTestProbe::StaticClass());
	TestNotNull(TEXT("BeginDestroy 테스트 위젯 생성 성공"), BeginDestroyProbe);
	if (BeginDestroyProbe == nullptr)
	{
		return false;
	}

	BeginDestroyProbe->SetCultureHookOptionsForTest(true, false);
	BeginDestroyProbe->NativeConstruct();
	TestTrue(TEXT("BeginDestroy 직전 ko-KR 전환 성공"), I18n.SetCurrentLanguage(TEXT("ko-KR")));
	TestEqual(TEXT("BeginDestroy 직전에는 1회 수신되어야 함"), BeginDestroyProbe->GetCultureChangedCallCount(), 1);

	BeginDestroyProbe->ConditionalBeginDestroy();
	TestTrue(TEXT("NativeDestruct 미경유 BeginDestroy 이후 en 전환 시 댕글링 없이 정상 동작해야 함"), I18n.SetCurrentLanguage(TEXT("en")));

	return true;
}

// 13. ABBMGameModeBase SaveIndicator 자동 등록 및 UBBMGameDataSubsystem 저장 시작/완료 대리자 연동 검증
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FBBMGameModeSaveIndicatorTest,
	"DIS.BBM.WorldWidget.GameModeSaveIndicator",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter
)

bool FBBMGameModeSaveIndicatorTest::RunTest(const FString& Parameters)
{
	UGameInstance* TestGameInstance = NewObject<UGameInstance>(GEngine);
	TestNotNull(TEXT("테스트용 UGameInstance 생성 성공"), TestGameInstance);
	if (TestGameInstance == nullptr)
	{
		return false;
	}

	TestGameInstance->InitializeStandalone();
	UWorld* TestWorld = TestGameInstance->GetWorld();
	TestNotNull(TEXT("테스트 월드가 유효해야 함"), TestWorld);
	if (TestWorld == nullptr)
	{
		TestGameInstance->Shutdown();
		return false;
	}

	ON_SCOPE_EXIT
	{
		TestGameInstance->Shutdown();
		GEngine->DestroyWorldContext(TestWorld);
		TestWorld->DestroyWorld(false);
	};

	TestWorld->InitializeActorsForPlay(FURL());

	APlayerController* TestPC = TestWorld->SpawnActor<APlayerController>();
	TestNotNull(TEXT("기본 APlayerController 스폰 성공"), TestPC);
	if (TestPC == nullptr)
	{
		return false;
	}

	ABBMTitleGameMode* TitleGameMode = TestWorld->SpawnActor<ABBMTitleGameMode>();
	TestNotNull(TEXT("테스트용 ABBMTitleGameMode 스폰 성공"), TitleGameMode);
	if (TitleGameMode == nullptr)
	{
		return false;
	}

	TitleGameMode->DispatchBeginPlay(true);

	UWorldUISubsystem* UISS = TestWorld->GetSubsystem<UWorldUISubsystem>();
	TestNotNull(TEXT("UWorldUISubsystem 획득 성공"), UISS);
	if (UISS == nullptr)
	{
		return false;
	}

	UBBMSaveIndicatorWidget* SaveIndicatorWidget = UISS->GetWidgetAs<UBBMSaveIndicatorWidget>(TEXT("SaveIndicator"));
	UBBMSaveIndicatorViewModel* SaveIndicatorVM = UISS->GetViewModelAs<UBBMSaveIndicatorViewModel>(TEXT("SaveIndicator"));
	TestNotNull(TEXT("SaveIndicator 위젯이 AutoCreateUIs로 자동 등록되어야 함"), SaveIndicatorWidget);
	TestNotNull(TEXT("SaveIndicator 뷰모델이 AutoCreateUIs로 자동 등록되어야 함"), SaveIndicatorVM);
	if (SaveIndicatorWidget == nullptr || SaveIndicatorVM == nullptr)
	{
		return false;
	}

	TestNull(TEXT("미등록 위젯 키 조회는 nullptr를 반환해야 함"), UISS->GetViewModelAs<UBBMSaveIndicatorViewModel>(TEXT("NonExistentSaveIndicator")));
	TestFalse(TEXT("초기 SaveIndicator IsOpen은 false여야 함"), SaveIndicatorVM->IsOpen());

	UBBMGameDataSubsystem* GameDataSubsystem = TestGameInstance->GetSubsystem<UBBMGameDataSubsystem>();
	TestNotNull(TEXT("UBBMGameDataSubsystem 획득 성공"), GameDataSubsystem);
	if (GameDataSubsystem == nullptr)
	{
		return false;
	}

	// 저장 시작 시 OpenWithAnim(최소 유지 시간 1.0초), 완료 시 최소 유지 시간 경과 후 CloseWithAnim 전환 검증
	GameDataSubsystem->OnSaveStartedNative.Broadcast();
	TestTrue(TEXT("OnSaveStartedNative 브로드캐스트 후 SaveIndicator IsOpen은 true여야 함"), SaveIndicatorVM->IsOpen());

	GameDataSubsystem->OnSaveCompletedNative.Broadcast(true);
	TestTrue(TEXT("최소 유지 시간(1.0초) 경과 전에는 OnSaveCompletedNative(true) 직후에도 SaveIndicator IsOpen은 true여야 함"), SaveIndicatorVM->IsOpen());
	FTSTicker::GetCoreTicker().Tick(1.1f);
	TestFalse(TEXT("최소 유지 시간 경과 후 SaveIndicator IsOpen은 false여야 함"), SaveIndicatorVM->IsOpen());

	GameDataSubsystem->OnSaveStartedNative.Broadcast();
	TestTrue(TEXT("재차 저장 시작 시 SaveIndicator IsOpen은 true여야 함"), SaveIndicatorVM->IsOpen());

	GameDataSubsystem->OnSaveCompletedNative.Broadcast(false);
	FTSTicker::GetCoreTicker().Tick(1.1f);
	TestFalse(TEXT("OnSaveCompletedNative(false) 실패 완료 후 최소 유지 시간 경과 시 SaveIndicator IsOpen은 false여야 함"), SaveIndicatorVM->IsOpen());

	// EndPlay(Destroy) 이후 대리자 안전 해제 검증
	TitleGameMode->Destroy();
	GameDataSubsystem->OnSaveStartedNative.Broadcast();
	TestFalse(TEXT("게임모드 파괴(EndPlay) 후 저장 시작 브로드캐스트에도 대리자 해제로 IsOpen은 false를 유지해야 함"), SaveIndicatorVM->IsOpen());

	return true;
}

// 14. UWorldHoldViewModelBase 최소 유지 시간, 단일 예약 덮어쓰기 및 일시정지/배율·실시간 티커 분기 검증
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FBBMHoldViewModelMinDurationTest,
	"DIS.BBM.WorldWidget.HoldViewModelMinDuration",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter
)

bool FBBMHoldViewModelMinDurationTest::RunTest(const FString& Parameters)
{
	FBBMWidgetScopedTestWorld TestWorld;
	TestTrue(TEXT("테스트 월드가 유효해야 함"), TestWorld.World != nullptr);
	if (TestWorld.World == nullptr)
	{
		return false;
	}

	AWorldSettings* WorldSettings = TestWorld.World->GetWorldSettings();
	TestNotNull(TEXT("테스트 월드 WorldSettings가 유효해야 함"), WorldSettings);
	if (WorldSettings == nullptr)
	{
		return false;
	}

	// 1. 월드 타이머 모드 (bApplyWorldPauseAndTimeDilation == true): 일시정지 정지 및 타임 딜레이션 배율 반영 검증
	UWorldHoldViewModelTestProbe* WorldTimerVM = NewObject<UWorldHoldViewModelTestProbe>(TestWorld.World);
	TestNotNull(TEXT("월드 타이머 모드 테스트용 ViewModel 생성 성공"), WorldTimerVM);
	if (WorldTimerVM == nullptr)
	{
		return false;
	}

	WorldTimerVM->SetHoldOptionsForTest(1.0f, true);
	WorldTimerVM->FinishInitialization();

	WorldTimerVM->RequestToOpenWithAnim();
	TestTrue(TEXT("RequestToOpenWithAnim 호출 시 즉시 IsOpen은 true여야 함"), WorldTimerVM->IsOpen());
	TestTrue(TEXT("MinHoldDuration > 0이면 오픈 직후 타이머가 활성 상태여야 함"), WorldTimerVM->IsHoldDurationActive());

	// 첫 프레임 틱은 Pending 타이머를 Active로 승격하고, 이후 0.3초 경과 후 RequestToCloseWithAnim 연속 호출 시 단일 슬롯 덮어쓰기 확인
	TickTestWorldFrames(TestWorld.World, 4, 0.1f);
	TestTrue(TEXT("0.3초 경과 후에도 최소 유지 시간 타이머가 활성 상태여야 함"), WorldTimerVM->IsHoldDurationActive());

	int32 FirstCloseCallCount = 0;
	int32 SecondCloseCallCount = 0;
	WorldTimerVM->RequestToCloseWithAnim(FWorldUIOnWidgetAnimFinishedSignature::CreateLambda([&FirstCloseCallCount](bool /*bInterrupted*/)
	{
		++FirstCloseCallCount;
	}));
	TestTrue(TEXT("대기 중 RequestToCloseWithAnim 호출 시 닫히지 않고 유지되어야 함"), WorldTimerVM->IsOpen());
	TestTrue(TEXT("대기 중 예약 요청 존재 여부는 true여야 함"), WorldTimerVM->HasPendingTransitionRequest());

	WorldTimerVM->RequestToCloseWithAnim(FWorldUIOnWidgetAnimFinishedSignature::CreateLambda([&SecondCloseCallCount](bool /*bInterrupted*/)
	{
		++SecondCloseCallCount;
	}));
	TestEqual(TEXT("예약 덮어쓰기 시 첫 번째 대리자는 즉시 실행되지 않아야 함"), FirstCloseCallCount, 0);

	// 일시정지 상태에서는 장시간 틱에도 만료되지 않아야 함
	APlayerState* PauserPlayerState = TestWorld.World->SpawnActor<APlayerState>();
	TestNotNull(TEXT("일시정지 테스트용 PlayerState 스폰 성공"), PauserPlayerState);
	if (PauserPlayerState != nullptr)
	{
		WorldSettings->SetPauserPlayerState(PauserPlayerState);
		TickTestWorldFrames(TestWorld.World, 15, 0.1f);
		TestTrue(TEXT("일시정지 상태에서는 최소 유지 시간 타이머가 만료되지 않아야 함"), WorldTimerVM->IsHoldDurationActive());
		TestTrue(TEXT("일시정지 중에는 여전히 오픈 상태가 유지되어야 함"), WorldTimerVM->IsOpen());
		TestEqual(TEXT("일시정지 중에는 예약 콜백이 실행되지 않아야 함"), SecondCloseCallCount, 0);
		WorldSettings->SetPauserPlayerState(nullptr);
	}

	// 일시정지 해제 후 TimeDilation 2.0배 적용 시 0.4초(체감 0.8초, 누적 1.1초) 틱으로 만료 검증
	WorldSettings->SetTimeDilation(2.0f);
	TickTestWorldFrames(TestWorld.World, 4, 0.1f);
	TestFalse(TEXT("최소 유지 시간 만료 후 IsHoldDurationActive는 false여야 함"), WorldTimerVM->IsHoldDurationActive());
	TestFalse(TEXT("만료 후 예약 요청 슬롯은 비워져야 함"), WorldTimerVM->HasPendingTransitionRequest());
	TestFalse(TEXT("만료 후 예약된 CloseWithAnim이 실행되어 IsOpen은 false여야 함"), WorldTimerVM->IsOpen());
	TestEqual(TEXT("덮어쓰기로 폐기된 첫 번째 대리자는 호출되지 않아야 함"), FirstCloseCallCount, 0);
	TestEqual(TEXT("마지막으로 예약된 두 번째 대리자만 1회 호출되어야 함"), SecondCloseCallCount, 1);

	// 2. 코어 티커 실시간 모드 (bApplyWorldPauseAndTimeDilation == false): 일시정지·감속 무관 실행 + RequestToOpenWithAnim 덮어쓰기 취소 검증
	UWorldHoldViewModelTestProbe* CoreTickerVM = NewObject<UWorldHoldViewModelTestProbe>(TestWorld.World);
	TestNotNull(TEXT("코어 티커 실시간 모드 테스트용 ViewModel 생성 성공"), CoreTickerVM);
	if (CoreTickerVM == nullptr)
	{
		return false;
	}

	CoreTickerVM->SetHoldOptionsForTest(0.5f, false);
	CoreTickerVM->FinishInitialization();

	if (PauserPlayerState != nullptr)
	{
		WorldSettings->SetPauserPlayerState(PauserPlayerState);
	}
	WorldSettings->SetTimeDilation(0.1f);

	CoreTickerVM->RequestToOpenWithAnim();
	TestTrue(TEXT("실시간 모드 오픈 직후 홀드 상태여야 함"), CoreTickerVM->IsHoldDurationActive());

	int32 CancelledCloseCount = 0;
	int32 OverrideOpenCount = 0;
	CoreTickerVM->RequestToCloseWithAnim(FWorldUIOnWidgetAnimFinishedSignature::CreateLambda([&CancelledCloseCount](bool /*bInterrupted*/)
	{
		++CancelledCloseCount;
	}));
	CoreTickerVM->RequestToOpenWithAnim(FWorldUIOnWidgetAnimFinishedSignature::CreateLambda([&OverrideOpenCount](bool bInterrupted)
	{
		if (bInterrupted == false)
		{
			++OverrideOpenCount;
		}
	}));

	FTSTicker::GetCoreTicker().Tick(0.6f);
	TestFalse(TEXT("코어 티커 만료 시 일시정지/감속과 무관하게 홀드가 종료되어야 함"), CoreTickerVM->IsHoldDurationActive());
	TestTrue(TEXT("RequestToOpenWithAnim으로 덮어쓴 뒤 만료되면 계속 오픈 상태여야 함"), CoreTickerVM->IsOpen());
	TestEqual(TEXT("덮어쓰기로 취소된 Close 콜백은 실행되지 않아야 함"), CancelledCloseCount, 0);
	TestEqual(TEXT("덮어쓴 RequestToOpenWithAnim 콜백이 만료 시 1회 실행되어야 함"), OverrideOpenCount, 1);

	// 만료 이후에는 RequestToCloseWithAnimDynamic이 지연 없이 즉시 실행되어야 함
	FWorldUIOnWidgetAnimFinishedDynamicSignature DynamicCloseDelegate;
	DynamicCloseDelegate.BindDynamic(CoreTickerVM, &UWorldHoldViewModelTestProbe::HandleDynamicAnimFinished);
	CoreTickerVM->RequestToCloseWithAnimDynamic(DynamicCloseDelegate);
	TestFalse(TEXT("최소 유지 시간 만료 후 RequestToCloseWithAnimDynamic은 즉시 닫혀야 함"), CoreTickerVM->IsOpen());
	TestEqual(TEXT("즉시 실행된 Dynamic 콜백은 1회 호출되어야 함"), CoreTickerVM->GetDynamicCallbackCount(), 1);

	// 3. 경계·방어 경로: MinHoldDuration == 0 / 직접 Close() 강제 종료 / Non-World Fallback / 파괴 안전성
	WorldSettings->SetPauserPlayerState(nullptr);
	WorldSettings->SetTimeDilation(1.0f);

	UWorldHoldViewModelTestProbe* GuardVM = NewObject<UWorldHoldViewModelTestProbe>(TestWorld.World);
	TestNotNull(TEXT("경계/방어 테스트용 ViewModel 생성 성공"), GuardVM);
	if (GuardVM == nullptr)
	{
		return false;
	}

	// MinHoldDuration <= 0.0f 시 즉시 실행 검증
	GuardVM->SetHoldOptionsForTest(0.0f, false);
	GuardVM->FinishInitialization();
	GuardVM->RequestToOpen();
	TestFalse(TEXT("MinHoldDuration == 0이면 홀드 타이머가 활성화되지 않아야 함"), GuardVM->IsHoldDurationActive());
	GuardVM->RequestToClose();
	TestFalse(TEXT("MinHoldDuration == 0이면 RequestToClose 즉시 닫혀야 함"), GuardVM->IsOpen());

	// 대기 중 직접 Close() 호출 시 타이머 및 예약 요청 해제 검증
	int32 StalePendingCount = 0;
	GuardVM->SetHoldOptionsForTest(0.5f, false);
	GuardVM->RequestToOpen();
	TestTrue(TEXT("재오픈 후 홀드 타이머가 활성화되어야 함"), GuardVM->IsHoldDurationActive());
	GuardVM->RequestToCloseWithAnim(FWorldUIOnWidgetAnimFinishedSignature::CreateLambda([&StalePendingCount](bool /*bInterrupted*/)
	{
		++StalePendingCount;
	}));
	GuardVM->Close();
	TestFalse(TEXT("직접 Close() 호출 시 홀드 타이머가 즉시 해제되어야 함"), GuardVM->IsHoldDurationActive());
	TestFalse(TEXT("직접 Close() 호출 시 예약 슬롯도 즉시 비워져야 함"), GuardVM->HasPendingTransitionRequest());
	FTSTicker::GetCoreTicker().Tick(0.6f);
	TestEqual(TEXT("직접 Close() 후 만료 시각이 지나도 폐기된 예약 콜백은 호출되지 않아야 함"), StalePendingCount, 0);

	// World 없는 환경에서 bApplyWorldPauseAndTimeDilation == true 폴백 검증
	UWorldHoldViewModelTestProbe* TransientVM = NewObject<UWorldHoldViewModelTestProbe>(GetTransientPackage());
	TestNotNull(TEXT("Non-World ViewModel 생성 성공"), TransientVM);
	if (TransientVM != nullptr)
	{
		TransientVM->SetHoldOptionsForTest(1.0f, true);
		TransientVM->FinishInitialization();
		TransientVM->RequestToOpen();
		TestFalse(TEXT("World가 없으면 월드 타이머 모드여도 고착 없이 타이머 비활성 폴백이어야 함"), TransientVM->IsHoldDurationActive());
		TransientVM->RequestToClose();
		TestFalse(TEXT("World 부재 시 RequestToClose가 즉시 닫혀야 함"), TransientVM->IsOpen());
	}

	// 코어 티커 대기 중 객체 파괴(ConditionalBeginDestroy) 시 댕글링 크래시 없음 검증
	UWorldHoldViewModelTestProbe* DestroyProbeVM = NewObject<UWorldHoldViewModelTestProbe>(TestWorld.World);
	TestNotNull(TEXT("소멸 안전성 테스트용 ViewModel 생성 성공"), DestroyProbeVM);
	if (DestroyProbeVM != nullptr)
	{
		DestroyProbeVM->SetHoldOptionsForTest(0.5f, false);
		DestroyProbeVM->FinishInitialization();
		DestroyProbeVM->RequestToOpen();
		DestroyProbeVM->RequestToClose();
		DestroyProbeVM->ConditionalBeginDestroy();
		FTSTicker::GetCoreTicker().Tick(0.6f);
		TestTrue(TEXT("소멸 이후 코어 티커 진행 시 크래시 없이 완료되어야 함"), true);
	}

	return true;
}

// 16. UBBMGlobalLogic의 Definition 단위 LoadingTips 등록·중복 방지·DLC 해제 및 랜덤 조회 검증
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FBBMGlobalLoadingTipsTest,
	"DIS.BBM.WorldWidget.GlobalLoadingTips",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter
)

bool FBBMGlobalLoadingTipsTest::RunTest(const FString& Parameters)
{
	UGameInstance* TestGameInstance = NewObject<UGameInstance>(GEngine);
	TestNotNull(TEXT("테스트용 UGameInstance 생성 성공"), TestGameInstance);
	if (TestGameInstance == nullptr)
	{
		return false;
	}

	TestGameInstance->InitializeStandalone();
	UWorld* TestWorld = TestGameInstance->GetWorld();
	TestNotNull(TEXT("테스트 월드가 유효해야 함"), TestWorld);
	if (TestWorld == nullptr)
	{
		TestGameInstance->Shutdown();
		return false;
	}

	ON_SCOPE_EXIT
	{
		TestGameInstance->Shutdown();
		GEngine->DestroyWorldContext(TestWorld);
		TestWorld->DestroyWorld(false);
	};

	UBBMGlobalLogic* GlobalLogic = UDISGlobalSubsystem::GetLogic<UBBMGlobalLogic>(TestWorld);
	TestNotNull(TEXT("UDISGlobalSubsystem에서 UBBMGlobalLogic 조회 성공"), GlobalLogic);
	if (GlobalLogic == nullptr)
	{
		return false;
	}

	// 방어 코드 및 초기 빈 상태 검증
	TestFalse(TEXT("nullptr Definition 등록 시 false를 반환해야 함"), GlobalLogic->RegisterBBMGlobalDefinition(nullptr));
	TestFalse(TEXT("nullptr Definition 해제 시 false를 반환해야 함"), GlobalLogic->UnregisterBBMGlobalDefinition(nullptr));
	TestEqual(TEXT("초기 등록된 LoadingTips 개수는 0이어야 함"), GlobalLogic->GetLoadingTips().Num(), 0);
	TestTrue(TEXT("등록된 Tip이 없을 때 GetRandomLoadingTip은 빈 텍스트여야 함"), GlobalLogic->GetRandomLoadingTip().IsEmpty());

	const FText CoreTipA = FText::FromString(TEXT("CoreTipAlpha"));
	const FText CoreTipB = FText::FromString(TEXT("CoreTipBeta"));
	const FText DlcTipA = FText::FromString(TEXT("DlcTipGamma"));

	UBBMGlobalDefinition* CoreDefinition = NewObject<UBBMGlobalDefinition>(GetTransientPackage());
	UBBMGlobalDefinition* DlcDefinition = NewObject<UBBMGlobalDefinition>(GetTransientPackage());
	TestNotNull(TEXT("CoreDefinition 생성 성공"), CoreDefinition);
	TestNotNull(TEXT("DlcDefinition 생성 성공"), DlcDefinition);
	if (CoreDefinition == nullptr || DlcDefinition == nullptr)
	{
		return false;
	}

	// 빈 문자열 포함 등록 시 빈 항목 필터링 및 동일 Definition 중복 등록 방지 검증
	CoreDefinition->LoadingTips.Add(CoreTipA);
	CoreDefinition->LoadingTips.Add(FText::GetEmpty());
	CoreDefinition->LoadingTips.Add(CoreTipB);
	TestTrue(TEXT("CoreDefinition 등록 성공"), GlobalLogic->RegisterBBMGlobalDefinition(CoreDefinition));
	TestEqual(TEXT("빈 팁 필터링 후 등록 개수는 2여야 함"), GlobalLogic->GetLoadingTips().Num(), 2);

	TestTrue(TEXT("동일 CoreDefinition 재등록 시 오류 없이 true 반환"), GlobalLogic->RegisterBBMGlobalDefinition(CoreDefinition));
	TestEqual(TEXT("중복 등록된 팁은 추가로 누적되지 않아야 함"), GlobalLogic->GetLoadingTips().Num(), 2);

	// DLC 추가 등록 및 GetRandomLoadingTip 유효성 검증
	DlcDefinition->LoadingTips.Add(DlcTipA);
	TestTrue(TEXT("DlcDefinition 등록 성공"), GlobalLogic->RegisterBBMGlobalDefinition(DlcDefinition));
	TestEqual(TEXT("DLC 팁 누적 후 전체 개수는 3이어야 함"), GlobalLogic->GetLoadingTips().Num(), 3);

	auto ContainsIdenticalText = [](const TArray<FText>& InTexts, const FText& InCandidate) -> bool
	{
		for (const FText& Entry : InTexts)
		{
			if (Entry.IdenticalTo(InCandidate) == true)
			{
				return true;
			}
		}
		return false;
	};

	const TArray<FText> ExpectedAllTips = { CoreTipA, CoreTipB, DlcTipA };
	for (int32 SampleIndex = 0; SampleIndex < 16; ++SampleIndex)
	{
		const FText SampleTip = GlobalLogic->GetRandomLoadingTip();
		TestFalse(TEXT("무작위 조회된 팁은 비어있지 않아야 함"), SampleTip.IsEmpty());
		TestTrue(TEXT("무작위 팁은 현재 등록된 팁 풀에 포함되어야 함"), ContainsIdenticalText(ExpectedAllTips, SampleTip));
	}

	// DLC 1종 해제 시 해당 DLC 팁만 제거되고 코어 팁이 유지되는지 검증
	TestTrue(TEXT("DlcDefinition 해제 성공"), GlobalLogic->UnregisterBBMGlobalDefinition(DlcDefinition));
	TestEqual(TEXT("DLC 해제 후 남은 팁 개수는 2여야 함"), GlobalLogic->GetLoadingTips().Num(), 2);
	TestFalse(TEXT("해제된 DlcTip은 목록에 남지 않아야 함"), ContainsIdenticalText(GlobalLogic->GetLoadingTips(), DlcTipA));
	TestTrue(TEXT("CoreTipA는 유지되어야 함"), ContainsIdenticalText(GlobalLogic->GetLoadingTips(), CoreTipA));
	TestTrue(TEXT("CoreTipB는 유지되어야 함"), ContainsIdenticalText(GlobalLogic->GetLoadingTips(), CoreTipB));

	// 코어 해제 및 Deinitialize 정리 검증
	TestTrue(TEXT("CoreDefinition 해제 성공"), GlobalLogic->UnregisterBBMGlobalDefinition(CoreDefinition));
	TestEqual(TEXT("모든 Definition 해제 후 팁 개수는 0이어야 함"), GlobalLogic->GetLoadingTips().Num(), 0);
	TestTrue(TEXT("팁 소진 후 GetRandomLoadingTip은 빈 텍스트여야 함"), GlobalLogic->GetRandomLoadingTip().IsEmpty());

	TestTrue(TEXT("Deinitialize 테스트용 재등록 성공"), GlobalLogic->RegisterBBMGlobalDefinition(CoreDefinition));
	GlobalLogic->Deinitialize();
	TestEqual(TEXT("Deinitialize 호출 후 LoadingTips 캐시가 완전히 비워져야 함"), GlobalLogic->GetLoadingTips().Num(), 0);

	return true;
}

// 17. UBBMLoadingViewModel 오픈 시 랜덤 팁 갱신·FieldNotify·빈 폴백 및 ABBMGameModeBase Loading 자동 등록 검증
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FBBMLoadingViewModelAndGameModeTest,
	"DIS.BBM.WorldWidget.LoadingViewModelAndGameMode",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter
)

bool FBBMLoadingViewModelAndGameModeTest::RunTest(const FString& Parameters)
{
	// 1. GlobalLogic 부재(Non-World Outer) 환경에서 폴백 및 UWorldHoldViewModelBase 상속 검증
	UBBMLoadingViewModel* StandaloneVM = NewObject<UBBMLoadingViewModel>(GetTransientPackage());
	TestNotNull(TEXT("독립 UBBMLoadingViewModel 생성 성공"), StandaloneVM);
	if (StandaloneVM == nullptr)
	{
		return false;
	}

	TestTrue(TEXT("UBBMLoadingViewModel은 UWorldHoldViewModelBase를 상속해야 함"), StandaloneVM->IsA<UWorldHoldViewModelBase>());
	StandaloneVM->FinishInitialization();
	StandaloneVM->OpenWithAnim();
	TestTrue(TEXT("GlobalLogic 미존재 시 OpenWithAnim 후 CurrentTip은 빈 텍스트 폴백이어야 함"), StandaloneVM->GetCurrentTip().IsEmpty());

	// 2. GameMode BeforeEncounter 자동 등록 및 GlobalLogic 연동 검증
	UGameInstance* TestGameInstance = NewObject<UGameInstance>(GEngine);
	TestNotNull(TEXT("테스트용 UGameInstance 생성 성공"), TestGameInstance);
	if (TestGameInstance == nullptr)
	{
		return false;
	}

	TestGameInstance->InitializeStandalone();
	UWorld* TestWorld = TestGameInstance->GetWorld();
	TestNotNull(TEXT("테스트 월드가 유효해야 함"), TestWorld);
	if (TestWorld == nullptr)
	{
		TestGameInstance->Shutdown();
		return false;
	}

	ON_SCOPE_EXIT
	{
		TestGameInstance->Shutdown();
		GEngine->DestroyWorldContext(TestWorld);
		TestWorld->DestroyWorld(false);
	};

	TestWorld->InitializeActorsForPlay(FURL());

	APlayerController* TestPC = TestWorld->SpawnActor<APlayerController>();
	TestNotNull(TEXT("기본 APlayerController 스폰 성공"), TestPC);
	if (TestPC == nullptr)
	{
		return false;
	}

	ABBMTitleGameMode* TitleGameMode = TestWorld->SpawnActor<ABBMTitleGameMode>();
	TestNotNull(TEXT("테스트용 ABBMTitleGameMode 스폰 성공"), TitleGameMode);
	if (TitleGameMode == nullptr)
	{
		return false;
	}

	TitleGameMode->DispatchBeginPlay(true);

	UWorldUISubsystem* UISS = TestWorld->GetSubsystem<UWorldUISubsystem>();
	TestNotNull(TEXT("UWorldUISubsystem 획득 성공"), UISS);
	if (UISS == nullptr)
	{
		return false;
	}

	UBBMLoadingWidget* LoadingWidget = UISS->GetWidgetAs<UBBMLoadingWidget>(TEXT("Loading"));
	UBBMLoadingViewModel* LoadingVM = UISS->GetViewModelAs<UBBMLoadingViewModel>(TEXT("Loading"));
	TestNotNull(TEXT("Loading 위젯이 ABBMGameModeBase::AutoCreateUIs로 자동 등록되어야 함"), LoadingWidget);
	TestNotNull(TEXT("Loading 뷰모델이 ABBMGameModeBase::AutoCreateUIs로 자동 등록되어야 함"), LoadingVM);
	if (LoadingWidget == nullptr || LoadingVM == nullptr)
	{
		return false;
	}

	TestFalse(TEXT("초기 Loading IsOpen은 false여야 함"), LoadingVM->IsOpen());

	int32 TipNotifyCount = 0;
	const FDelegateHandle TipNotifyHandle = LoadingVM->AddFieldValueChangedDelegate(
		UBBMLoadingViewModel::FFieldNotificationClassDescriptor::CurrentTip,
		INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateLambda([&TipNotifyCount](UObject* /*InObject*/, UE::FieldNotification::FFieldId /*InFieldId*/)
		{
			++TipNotifyCount;
		})
	);
	ON_SCOPE_EXIT
	{
		if (IsValid(LoadingVM) == true)
		{
			LoadingVM->RemoveFieldValueChangedDelegate(
				UBBMLoadingViewModel::FFieldNotificationClassDescriptor::CurrentTip,
				TipNotifyHandle
			);
		}
	};

	// Tip 미등록 상태 오픈 시 빈 텍스트 유지 및 불필요한 FieldNotify 미발생 검증
	LoadingVM->OpenWithAnim();
	TestTrue(TEXT("OpenWithAnim 이후 IsOpen은 true여야 함"), LoadingVM->IsOpen());
	TestTrue(TEXT("팁 풀 부재 시 CurrentTip은 빈 텍스트여야 함"), LoadingVM->GetCurrentTip().IsEmpty());
	TestEqual(TEXT("동일 빈 텍스트 유지 시 CurrentTip FieldNotify는 발생하지 않아야 함"), TipNotifyCount, 0);
	LoadingVM->CloseWithAnim();
	TestFalse(TEXT("CloseWithAnim 이후 IsOpen은 false여야 함"), LoadingVM->IsOpen());

	// GlobalLogic에 Tip 등록 후 RequestToOpenWithAnim 호출 시 CurrentTip 갱신 및 FieldNotify 검증
	UBBMGlobalLogic* GlobalLogic = UDISGlobalSubsystem::GetLogic<UBBMGlobalLogic>(TestWorld);
	TestNotNull(TEXT("UBBMGlobalLogic 획득 성공"), GlobalLogic);
	if (GlobalLogic == nullptr)
	{
		return false;
	}

	const FText TipAlpha = FText::FromString(TEXT("LoadingTipAlpha"));
	const FText TipBeta = FText::FromString(TEXT("LoadingTipBeta"));
	UBBMGlobalDefinition* TestDefinition = NewObject<UBBMGlobalDefinition>(GetTransientPackage());
	TestNotNull(TEXT("테스트용 UBBMGlobalDefinition 생성 성공"), TestDefinition);
	if (TestDefinition == nullptr)
	{
		return false;
	}

	TestDefinition->LoadingTips.Add(TipAlpha);
	TestDefinition->LoadingTips.Add(TipBeta);
	TestTrue(TEXT("테스트 LoadingTips 등록 성공"), GlobalLogic->RegisterBBMGlobalDefinition(TestDefinition));

	LoadingVM->RequestToOpenWithAnim();
	TestTrue(TEXT("RequestToOpenWithAnim 이후 IsOpen은 true여야 함"), LoadingVM->IsOpen());
	TestFalse(TEXT("팁 등록 후 오픈 시 CurrentTip이 비어있지 않아야 함"), LoadingVM->GetCurrentTip().IsEmpty());
	TestTrue(
		TEXT("갱신된 CurrentTip은 등록된 팁 중 하나여야 함"),
		LoadingVM->GetCurrentTip().IdenticalTo(TipAlpha) == true || LoadingVM->GetCurrentTip().IdenticalTo(TipBeta) == true
	);
	TestEqual(TEXT("유효 팁으로 전환 시 CurrentTip FieldNotify가 1회 발생해야 함"), TipNotifyCount, 1);

	// 팁 해제 후 재오픈 시 빈 텍스트로 초기화되는지 검증
	LoadingVM->RequestToCloseWithAnim();
	TestFalse(TEXT("RequestToCloseWithAnim 이후 IsOpen은 false여야 함"), LoadingVM->IsOpen());
	TestTrue(TEXT("테스트 LoadingTips 해제 성공"), GlobalLogic->UnregisterBBMGlobalDefinition(TestDefinition));

	LoadingVM->OpenWithAnim();
	TestTrue(TEXT("팁 해제 후 재오픈 시 CurrentTip이 빈 텍스트로 초기화되어야 함"), LoadingVM->GetCurrentTip().IsEmpty());
	TestEqual(TEXT("빈 텍스트로 복귀 시 CurrentTip FieldNotify가 추가 발생해야 함"), TipNotifyCount, 2);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FBBMSaveIndicatorTransitionDelayTest,
	"DIS.BBM.WorldWidget.SaveIndicatorTransitionDelay",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter
)

bool FBBMSaveIndicatorTransitionDelayTest::RunTest(const FString& Parameters)
{
	// 1. GameInstance 없는 고립 월드에서 호출 시 안전하게 무시(No-op)되는지 검증
	UWorld* OrphanWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("BBMSaveIndicatorNoGIWorld"));
	TestNotNull(TEXT("GameInstance 없는 고립 월드 생성 성공"), OrphanWorld);
	if (OrphanWorld == nullptr)
	{
		return false;
	}

	{
		FWorldContext& OrphanContext = GEngine->CreateNewWorldContext(EWorldType::Game);
		OrphanContext.SetCurrentWorld(OrphanWorld);
		OrphanWorld->InitializeActorsForPlay(FURL());

		ON_SCOPE_EXIT
		{
			GEngine->DestroyWorldContext(OrphanWorld);
			OrphanWorld->DestroyWorld(false);
		};

		UBBMSaveIndicatorViewModel* OrphanVM = NewObject<UBBMSaveIndicatorViewModel>(OrphanWorld);
		OrphanVM->FinishInitialization();
		OrphanVM->OpenWithAnim();
		OrphanVM->CloseWithAnim();
	}

	// 2. GameInstance 및 UBBMStageSubsystem 보유 월드에서 오픈/완료/중단/중복 호출 지연 카운트 검증
	UGameInstance* TestGameInstance = NewObject<UGameInstance>(GEngine);
	TestNotNull(TEXT("테스트용 UGameInstance 생성 성공"), TestGameInstance);
	if (TestGameInstance == nullptr)
	{
		return false;
	}

	TestGameInstance->InitializeStandalone();
	UWorld* TestWorld = TestGameInstance->GetWorld();
	TestNotNull(TEXT("테스트 월드가 유효해야 함"), TestWorld);
	if (TestWorld == nullptr)
	{
		TestGameInstance->Shutdown();
		return false;
	}

	ON_SCOPE_EXIT
	{
		TestGameInstance->Shutdown();
		GEngine->DestroyWorldContext(TestWorld);
		TestWorld->DestroyWorld(false);
	};

	TestWorld->InitializeActorsForPlay(FURL());

	UBBMStageSubsystem* StageSubsystem = TestGameInstance->GetSubsystem<UBBMStageSubsystem>();
	TestNotNull(TEXT("UBBMStageSubsystem 획득 성공"), StageSubsystem);
	if (StageSubsystem == nullptr)
	{
		return false;
	}

	UBBMCombatEncounterDefinition* CombatDef = NewObject<UBBMCombatEncounterDefinition>();
	UBBMCombatEncounterDefinition* BossDef = NewObject<UBBMCombatEncounterDefinition>();
	CombatDef->EncounterType = EBBMEncounterType::Combat;
	BossDef->EncounterType = EBBMEncounterType::BossCombat;

	UBBMRegionDefinition* RegionA = NewObject<UBBMRegionDefinition>();
	RegionA->EncounterPools[0].EncountersPool.Add(CombatDef);
	RegionA->BossEncountersPool.Add(BossDef);

	UBBMPlayerCharacterDefinition* PlayerDef = NewObject<UBBMPlayerCharacterDefinition>();
	PlayerDef->StartRegionDefinition = RegionA;

	UBBMSaveIndicatorViewModel* SaveIndicatorVM = NewObject<UBBMSaveIndicatorViewModel>(TestWorld);
	SaveIndicatorVM->FinishInitialization();

	UDualAnimTransition* OpenCloseTransition = SaveIndicatorVM->GetOpenCloseTransition();
	TestNotNull(TEXT("OpenCloseTransition 인스턴스 획득 성공"), OpenCloseTransition);
	if (OpenCloseTransition == nullptr)
	{
		return false;
	}

	// 2-1. 프레젠테이션 핸들러 미바인딩 시 즉시 완료되어 지연 카운트가 0으로 복귀하는지 검증
	SaveIndicatorVM->OpenWithAnim();
	TestEqual(TEXT("프레젠테이션 핸들러 미바인딩 오픈 시 즉시 완료되어 지연 카운트는 0이어야 함"), StageSubsystem->GetTransitionPreparationDelayCount(), 0);
	SaveIndicatorVM->CloseWithAnim();

	// 2-2. 비동기 오픈 애니메이션 진행 중 지연 카운트 +1 유지 -> Stage 전환 준비 보류 -> 완료 시 0 복귀 및 준비 완료 검증
	UBBMRegionDefinition* DummyPresentationOwner = NewObject<UBBMRegionDefinition>(TestWorld);
	int32 StartHandlerCallCount = 0;
	int32 EndHandlerCallCount = 0;
	OpenCloseTransition->BindPresentationHandlers(
		DummyPresentationOwner,
		FWorldUIOnPresentationTransitionRequestedSignature::CreateLambda([&StartHandlerCallCount](bool /*bInWithAnim*/)
		{
			++StartHandlerCallCount;
		}),
		FWorldUIOnPresentationTransitionRequestedSignature::CreateLambda([&EndHandlerCallCount](bool /*bInWithAnim*/)
		{
			++EndHandlerCallCount;
		})
	);

	int32 TransitionPreparedCount = 0;
	const FDelegateHandle PreparedHandle = StageSubsystem->OnTransitionPreparedNative.AddLambda([&TransitionPreparedCount]()
	{
		++TransitionPreparedCount;
	});
	ON_SCOPE_EXIT
	{
		if (IsValid(StageSubsystem) == true)
		{
			StageSubsystem->OnTransitionPreparedNative.Remove(PreparedHandle);
		}
		if (IsValid(OpenCloseTransition) == true && IsValid(DummyPresentationOwner) == true)
		{
			OpenCloseTransition->ClearPresentationHandlers(DummyPresentationOwner);
		}
	};

	SaveIndicatorVM->OpenWithAnim();
	TestEqual(TEXT("비동기 오픈 시작 핸들러 1회 호출"), StartHandlerCallCount, 1);
	TestEqual(TEXT("오픈 애니메이션 시작 직후 지연 카운트는 1이어야 함"), StageSubsystem->GetTransitionPreparationDelayCount(), 1);
	TestEqual(TEXT("오픈 애니메이션 중 OpenState는 Starting이어야 함"), SaveIndicatorVM->GetOpenState(), EDualAnimState::Starting);

	// 이미 점유 중일 때 중복 OpenWithAnim/Open 호출에도 지연 카운트가 1을 유지하는지 검증
	SaveIndicatorVM->OpenWithAnim();
	SaveIndicatorVM->Open();
	TestEqual(TEXT("중복 오픈 요청 시 지연 카운트가 중복 증가하지 않고 1을 유지해야 함"), StageSubsystem->GetTransitionPreparationDelayCount(), 1);

	TestTrue(TEXT("세이브 인디케이터 오픈 중 StartNewRun 개시 성공"), StageSubsystem->StartNewRun(PlayerDef));
	TestTrue(TEXT("StartNewRun Pending 전환이 활성 상태여야 함"), StageSubsystem->HasPendingTransition());
	TestFalse(TEXT("오픈 애니메이션 완료 전에는 IsTransitionPrepared가 false여야 함"), StageSubsystem->IsTransitionPrepared());
	TestEqual(TEXT("오픈 애니메이션 완료 전에는 OnTransitionPreparedNative가 보류되어야 함"), TransitionPreparedCount, 0);
	TestFalse(TEXT("준비 보류 중 CommitTransition은 false여야 함"), StageSubsystem->CommitTransition());

	OpenCloseTransition->NotifyStartTransitionFinished();
	TestEqual(TEXT("오픈 애니메이션 완료 후 지연 카운트는 0으로 감소해야 함"), StageSubsystem->GetTransitionPreparationDelayCount(), 0);
	TestTrue(TEXT("지연 카운트 0 도달 즉시 IsTransitionPrepared가 true로 재평가되어야 함"), StageSubsystem->IsTransitionPrepared());
	TestEqual(TEXT("지연 카운트 0 도달 시 OnTransitionPreparedNative가 1회 발송되어야 함"), TransitionPreparedCount, 1);
	TestTrue(TEXT("준비 완료 후 CommitTransition 성공"), StageSubsystem->CommitTransition());

	// 2-3. 클로즈 완료 후 재오픈 -> 오픈 도중 CloseWithAnim으로 중단 시 bInterrupted 해제 검증
	SaveIndicatorVM->CloseWithAnim();
	OpenCloseTransition->NotifyEndTransitionFinished();
	TestEqual(TEXT("클로즈 완료 후 EndHandler 1회 호출"), EndHandlerCallCount, 1);

	SaveIndicatorVM->OpenWithAnim();
	TestEqual(TEXT("재오픈 시작 후 지연 카운트는 1이어야 함"), StageSubsystem->GetTransitionPreparationDelayCount(), 1);

	SaveIndicatorVM->CloseWithAnim();
	TestEqual(TEXT("오픈 도중 CloseWithAnim으로 중단 시 OnFinishOpening(true)로 지연 카운트가 0으로 복귀해야 함"), StageSubsystem->GetTransitionPreparationDelayCount(), 0);

	OpenCloseTransition->NotifyEndTransitionFinished();

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
