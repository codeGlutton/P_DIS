# 06. UI 프레임워크 · 위젯 · MVVM 뷰모델 (`WorldUI`, `ExtensionWidget`, `BBM/UI`)

월드 UI 레이어 프레임워크, 범용 Slate/UMG 확장 위젯, BBM 호스트 위젯·뷰모델 및 UI 콘텐츠 에셋 명세임.

## 1. 월드 UI 수명주기 및 전환 프레임워크 (`Plugins/WorldUI/`)
- **공용 타입 (`WorldUITypes`)**: `EWorldWidgetZOrder`(0~7), `EWorldWidgetLifecyclePolicy`, `EWorldWidgetAnimPlayMode`, `FWorldWidgetAnimConfig`, `ESingleAnimState`, `EDualAnimState`, `FWorldWidgetConfig`, `FWorldViewModelConfig`
- **위젯 계층 (`Widget/`)**: `UWorldUISubsystem`(월드 전역 위젯/ViewModel 수명주기 및 ZOrder 레이어 관리), `UWorldLayerRootWidget`(`FWorldUILayerState`), `UWorldUserWidgetBase`(단일 ViewModel 프레젠테이션 베이스, opt-in 언어 변경 수신 훅 `bListenCultureChanged`·`bSyncCultureOnConstruct`·`OnCultureChanged`/`BP_OnCultureChanged`)
- **뷰모델 계층 (`ViewModel/`)**: `UWorldViewModelBase`, `UWorldHoldViewModelBase`(`MinHoldDuration`·`bApplyWorldPauseAndTimeDilation` 기반 `RequestToOpen*`/`RequestToClose*` 단일 덮어쓰기 예약), 양방향 MVVM 전환 모듈(`USingleAnimTransition`, `UDualAnimTransition`)

## 2. 범용 Slate/UMG 확장 위젯 (`Plugins/ExtensionWidget/`)
- **런타임 (`Widgets/`, `Components/`, `Types/`)**: `SBorder`→`SRichScrollBar`/`URichScrollBar`, `SPanel`→`SRichScrollTrack`, `URichVerticalBox`/`URichHorizontalBox`, `URichSlider`, `URichComboBoxKey`, `URichInputKeySelector`, `URichCheckBox`, `URichListView`(`UListView` 브릿지) — 동적/고정 썸 크기, 양단 화살표, 역순 렌더링·HitTest 패널, FieldNotify 선 대입 양방향 바인딩 지원

## 3. BBM 호스트 위젯 및 MVVM 뷰모델 (`Source/BBM/UI/`)
- **공용 UI 타입 (`BBMUITypes.h`)**: `EBBMWidgetCreationPhase`, `FBBMWorldUIConfig`, `FBBMCreditCategory`
- **위젯 (`Widget/{Common,Settings,Title}/`)**:
  - `Common/`: `UBBMLoadingWidget`, `UBBMSaveIndicatorWidget`(레거시 `UBBMSaveWidget` → `CoreRedirects`), `UBBMTabEntryWidget`, `UBBMButtonTabEntryWidget`, `UBBMComboBoxTextEntryWidget`
  - `Settings/`: `UBBMSettingsWidget`, `UBBMKeyMappingEntryWidget`, `UBBMKeyMappingCategoryEntryWidget`
  - `Title/`: `UBBMTitleWidget`(`LogoImageName`·`OnCultureChanged` L10N 로고 즉시 교체), `UBBMCharacterSelectWidget`, `UBBMCreditsWidget`, `UBBMCreditEntryWidget`
- **뷰모델 (`ViewModel/{Common,Settings,Title}/`)**:
  - `Common/`: `UBBMSaveIndicatorViewModel`(`ABBMGameModeBase`에서 `AutoCreateUIs` 및 `UBBMGameDataSubsystem::OnSaveStartedNative`/`OnSaveCompletedNative` 연동, `OnStartOpening`/`OnFinishOpening`·`EndViewModel`에서 `UBBMStageSubsystem` 전환 준비 지연 카운트 증가/해제), `UBBMLoadingViewModel`(`UWorldHoldViewModelBase` 파생, `ABBMGameModeBase`에서 `BeforeEncounter` `"Loading"` 자동 등록 및 `UBBMStageSubsystem::OnTransitionStartedNative`/`OnTransitionPreparedNative` → `RequestToOpenWithAnim`/`RequestToCloseWithAnim(CommitTransition)` 연동, 오픈 시 `UBBMGlobalLogic::GetRandomLoadingTip()` 갱신), `UBBMTabViewModelBase`, `UBBMTabEntryViewModel`, `UBBMComboBoxTextViewModel`, `UBBMComboBoxTextEntryViewModel`
  - `Settings/`: `UBBMSettingsViewModel`(오디오·그래픽·언어/창모드/해상도 콤보 3종, 키매핑 스냅샷/Apply/Reset, 열린 상태 `OnFinishOpening`~`OnStartClosing` 전용 동기화·푸시 가드), `UBBMKeyMappingEntryViewModel`, `UBBMKeyMappingCategoryEntryViewModel`
  - `Title/`: `UBBMTitleViewModel`(`ContinueGame` → `UBBMStageSubsystem::ContinueSavedRun`), `UBBMCharacterSelectViewModel`(`StartNewGame`), `UBBMCreditsViewModel`, `UBBMCreditEntryViewModel`

## 4. BBM UI 콘텐츠 및 리소스 (`Plugins/GameFeatures/BBMGameFeatureCore/Content/`)
- **폰트 (`Asset/Font/`)**: `Font_Pretendard`, `FF_Pretendard_Regular/Medium/Bold`, `FF_BM_JUA`, `FF_LilitaOne_Regular`
- **UI 텍스처·머티리얼 (`Asset/UI/`)**: `Background/`, `Buttons/`, `Frames/`, `FX/`, `Icons/`, `Logo/`, `Portraits/`, `ProgressBar/`, `Props/`, `Scrollbar/`, `Slider/`, `Materials/M_UI_PortraitRing`
- **위젯 블루프린트 (`UI/`)**: `WBP_Title`, `WBP_CharacterSelect`, `Entry/WBP_CharSelectRosterEntry`, `WBP_Settings`, `WBP_Credits`, `WBP_Loading`, `WBP_Save`, `ST_BBMGameFeatureCore_UI`
