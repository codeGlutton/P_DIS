#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "GameFramework/Actor.h"
#include "Level/BBMWorldSettings.h"
#include "Level/BBMSpawnTypes.h"
#include "Stage/BBMStageTypes.h"
#include "Stage/BBMEncounterDefinition.h"
#include "Stage/BBMRegionDefinition.h"
#include "Stage/BBMStageSubsystem.h"
#include "Stage/BBMEncounterSubsystem.h"
#include "Stage/BBM1DTileMapActor.h"
#include "Stage/BBMRailActorInterface.h"
#include "Stage/BBMChestDefinition.h"
#include "Stage/BBMEventNpcDefinition.h"
#include "Misc/DataValidation.h"
#include "Engine/Level.h"
#include "DISAssetBundles.h"
#include "Engine/AssetManager.h"
#include "Global/BBMGlobalLogic.h"
#include "Level/BBMStageGameMode.h"
#include "GameFramework/PlayerController.h"
#include "WorldUISubsystem.h"
#include "UI/ViewModel/Common/BBMLoadingViewModel.h"
#include "Misc/ScopeExit.h"
#include "Item/BBMItemProfileTypes.h"
#include "Save/BBMGameDataSubsystem.h"
#include "Save/BBMUserSaveGame.h"
#include "Save/BBMRunSaveGame.h"
#include "Combat/Pawn/BBMPlayerCharacterDefinition.h"
#include "Combat/Pawn/BBMPlayerMerchantBase.h"
#include "Combat/Pawn/BBMAICombatantDefinition.h"
#include "Combat/GAS/BBMAttributeSet.h"
#include "Inventory/BBMInventoryDefinition.h"
#include "Inventory/BBMInventoryComponent.h"
#include "Inventory/BBMInventory.h"
#include "Item/BBMItemDefinition.h"
#include "Item/BBMItemEntry.h"
#include "Item/DISItemStack.h"
#include "Subsystems/SubsystemCollection.h"
#include "Engine/GameInstance.h"
#include "Misc/FileHelper.h"
#include "HAL/PlatformFileManager.h"

#if WITH_DEV_AUTOMATION_TESTS

// 테스트 월드 생명주기 관리 스코프 구조체
struct FBBMStageScopedTestWorld
{
	FBBMStageScopedTestWorld()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("BBMStageTestWorld"));
		if (World != nullptr)
		{
			FWorldContext& WorldContext = GEngine->CreateNewWorldContext(EWorldType::Game);
			WorldContext.SetCurrentWorld(World);
			World->InitializeActorsForPlay(FURL());
		}
	}

	~FBBMStageScopedTestWorld()
	{
		if (World != nullptr)
		{
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
			World = nullptr;
		}
	}

	UWorld* World = nullptr;
};

// 1. ABBMWorldSettings 스폰 및 카메라 포인트 등록/조회 검증
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FBBMWorldSettingsSpawnTest,
	"DIS.BBM.Stage.WorldSettingsSpawnQuery",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter
)

bool FBBMWorldSettingsSpawnTest::RunTest(const FString& Parameters)
{
	FBBMStageScopedTestWorld TestWorld;
	TestTrue(TEXT("테스트 월드가 유효해야 함"), TestWorld.World != nullptr);
	if (TestWorld.World == nullptr)
	{
		return false;
	}

	// 1. ABBMWorldSettings 생성 및 테스트 스폰 포인트 액터 스폰
	ABBMWorldSettings* WorldSettings = NewObject<ABBMWorldSettings>(TestWorld.World);
	TestNotNull(TEXT("WorldSettings 생성 검증"), WorldSettings);
	if (WorldSettings == nullptr)
	{
		return false;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AActor* CamA = TestWorld.World->SpawnActor<AActor>(AActor::StaticClass(), FVector(100, 0, 0), FRotator::ZeroRotator, SpawnParams);
	AActor* SpawnA = TestWorld.World->SpawnActor<AActor>(AActor::StaticClass(), FVector(100, 200, 0), FRotator::ZeroRotator, SpawnParams);

	AActor* CamB = TestWorld.World->SpawnActor<AActor>(AActor::StaticClass(), FVector(500, 0, 0), FRotator::ZeroRotator, SpawnParams);
	AActor* SpawnB = TestWorld.World->SpawnActor<AActor>(AActor::StaticClass(), FVector(500, 200, 0), FRotator::ZeroRotator, SpawnParams);

	TestNotNull(TEXT("CamA 유효 검증"), CamA);
	TestNotNull(TEXT("SpawnA 유효 검증"), SpawnA);

	// 2. 스폰 설정 등록
	const FName RoomKeyA = FName(TEXT("ForestRoomA"));
	const FName RoomKeyB = FName(TEXT("ForestRoomB"));

	WorldSettings->SetSpawnSetting(RoomKeyA, FBBMRoomSpawnSetting(CamA, SpawnA));
	WorldSettings->SetSpawnSetting(RoomKeyB, FBBMRoomSpawnSetting(CamB, SpawnB));

	// 3. 존재 확인 및 액터 조회 검증
	TestTrue(TEXT("RoomKeyA 존재 검증"), WorldSettings->HasSpawnSetting(RoomKeyA));
	TestTrue(TEXT("RoomKeyB 존재 검증"), WorldSettings->HasSpawnSetting(RoomKeyB));
	TestFalse(TEXT("미등록 키는 존재하지 않아야 함"), WorldSettings->HasSpawnSetting(FName(TEXT("NonExistentRoom"))));

	TestEqual(TEXT("RoomKeyA 메인 카메라 액터 일치 검증"), WorldSettings->GetMainCameraPoint(RoomKeyA), CamA);
	TestEqual(TEXT("RoomKeyA 시작 포인트 액터 일치 검증"), WorldSettings->GetRoomStartPoint(RoomKeyA), SpawnA);
	TestEqual(TEXT("RoomKeyB 메인 카메라 액터 일치 검증"), WorldSettings->GetMainCameraPoint(RoomKeyB), CamB);
	TestEqual(TEXT("RoomKeyB 시작 포인트 액터 일치 검증"), WorldSettings->GetRoomStartPoint(RoomKeyB), SpawnB);

	// 4. 전체 키 목록 및 무작위 키 선택 검증
	TArray<FName> AllKeys = WorldSettings->GetAllSpawnSettingNames();
	TestEqual(TEXT("등록된 스폰 세팅 키 수량은 2개여야 함"), AllKeys.Num(), 2);

	FRandomStream FixedStream(12345);
	const FName PickedKey = WorldSettings->GetRandomRoomSpawnSettingName(FixedStream);
	TestTrue(TEXT("랜덤 선택된 키는 등록된 키 중 하나여야 함"), PickedKey == RoomKeyA || PickedKey == RoomKeyB);

	return true;
}

// 2. UBBMRegionDefinition 5회 만남 시퀀스 생성 및 분기 선택지 검증
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FBBMRegionAndEncounterTest,
	"DIS.BBM.Stage.RegionAndEncounterGeneration",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter
)

bool FBBMRegionAndEncounterTest::RunTest(const FString& Parameters)
{
	// 1. 만남 정적 정의 에셋 파생 3종 구성 (전투, 이벤트, 보물)
	UBBMCombatEncounterDefinition* CombatEnc = NewObject<UBBMCombatEncounterDefinition>();
	CombatEnc->DisplayName = FText::FromString(TEXT("일반 몬스터 전투"));
	CombatEnc->SpawnSettingKey = FName(TEXT("CombatRoom"));

	UBBMEventNpcDefinition* EventNpcDef = NewObject<UBBMEventNpcDefinition>();
	UBBMEventEncounterDefinition* EventEnc = NewObject<UBBMEventEncounterDefinition>();
	EventEnc->DisplayName = FText::FromString(TEXT("모험가 조우"));
	EventEnc->SpawnSettingKey = FName(TEXT("EventRoom"));
	EventEnc->RailActorDefinitions.Add(EventNpcDef);

	UBBMChestDefinition* ChestDef = NewObject<UBBMChestDefinition>();
	UBBMTreasureEncounterDefinition* TreasureEnc = NewObject<UBBMTreasureEncounterDefinition>();
	TreasureEnc->DisplayName = FText::FromString(TEXT("보물 상자"));
	TreasureEnc->SpawnSettingKey = FName(TEXT("TreasureRoom"));
	TreasureEnc->RailActorDefinitions.Add(ChestDef);

	// 확정 보스 전투 만남 (BossCombat 타입)
	UBBMCombatEncounterDefinition* BossEnc = NewObject<UBBMCombatEncounterDefinition>();
	BossEnc->EncounterType = EBBMEncounterType::BossCombat;
	BossEnc->DisplayName = FText::FromString(TEXT("지역 보스"));
	BossEnc->SpawnSettingKey = FName(TEXT("BossRoom"));

	// 공통 레일 액터 정의 배열 검증
	TestEqual(TEXT("보물 상자 정의 수량 일치 검증"), TreasureEnc->GetRailActorDefinitions().Num(), 1);
	TestEqual(TEXT("이벤트 NPC 정의 수량 일치 검증"), EventEnc->GetRailActorDefinitions().Num(), 1);

	// 2. 지역 정의 에셋 구성 (TArray + EditFixedSize 통합 인카운터 풀 및 보스 풀)
	UBBMRegionDefinition* TestRegion = NewObject<UBBMRegionDefinition>();
	TestRegion->RegionName = FText::FromString(TEXT("초심자의 숲"));
	TestRegion->EncounterPools[0].EncountersPool.Add(CombatEnc);
	TestRegion->EncounterPools[1].EncountersPool.Add(EventEnc);
	TestRegion->EncounterPools[2].EncountersPool.Add(TreasureEnc);
	TestRegion->BossEncountersPool.Add(BossEnc);

	// 다음 분기 지역 3종 등록 (소프트 레퍼런스 방식)
	UBBMRegionDefinition* NextA = NewObject<UBBMRegionDefinition>();
	NextA->RegionName = FText::FromString(TEXT("수정 동굴"));
	UBBMRegionDefinition* NextB = NewObject<UBBMRegionDefinition>();
	NextB->RegionName = FText::FromString(TEXT("어둠의 늪지"));
	UBBMRegionDefinition* NextC = NewObject<UBBMRegionDefinition>();
	NextC->RegionName = FText::FromString(TEXT("폐허 도시"));

	TestRegion->NextPossibleRegions.Add(NextA);
	TestRegion->NextPossibleRegions.Add(NextB);
	TestRegion->NextPossibleRegions.Add(NextC);

	// 3. UBBMStageSubsystem 일원화 5회 만남 시퀀스 생성 검증 (TSoftObjectPtr 저장 및 비로드 유지)
	UGameInstance* TempGI = NewObject<UGameInstance>();
	UBBMStageSubsystem* TempStageSubsystem = NewObject<UBBMStageSubsystem>(TempGI);
	FSubsystemCollection<UGameInstanceSubsystem> TempSubsystems;
	TempStageSubsystem->Initialize(TempSubsystems);

	FRandomStream Stream(42);
	TArray<FBBMPlannedEncounter> GeneratedEncounters;
	TempStageSubsystem->GeneratePlannedEncountersInto(TestRegion, Stream, GeneratedEncounters);

	TestEqual(TEXT("생성된 만남 시퀀스는 정확히 5개여야 함"), GeneratedEncounters.Num(), 5);
	if (GeneratedEncounters.Num() == 5)
	{
		// 1~4회차는 풀 내에 존재하는 일반 만남이어야 함
		for (int32 i = 0; i < 4; ++i)
		{
			const FBBMPlannedEncounter& EncEntry = GeneratedEncounters[i];
			TestTrue(TEXT("1~4회차 만남은 일반 풀 내 에셋이어야 함"),
				EncEntry.EncounterDefinition.Get() == CombatEnc ||
				EncEntry.EncounterDefinition.Get() == EventEnc ||
				EncEntry.EncounterDefinition.Get() == TreasureEnc);
			TestTrue(TEXT("1~4회차 만남 보상 시드는 양수여야 함"), EncEntry.RewardSeed > 0);
		}

		// 5회차는 보스 만남이어야 함 (GDD 포켓로그식 보스 확정 등장)
		const FBBMPlannedEncounter& BossEntry = GeneratedEncounters[4];
		TestTrue(TEXT("5회차 만남은 설정된 BossEnc여야 함"), BossEntry.EncounterDefinition.Get() == BossEnc);
		TestNotNull(TEXT("5회차 보스 포인터 유효"), BossEntry.EncounterDefinition.Get());
		if (BossEntry.EncounterDefinition.Get() != nullptr)
		{
			TestEqual(TEXT("5회차 만남 유형은 BossCombat이어야 함"), BossEntry.EncounterDefinition.Get()->GetEncounterType(), EBBMEncounterType::BossCombat);
		}
	}

	// 4. 다음 지역 분기 선택지 전체 목록 반환 검증 (UBBMRegionDefinition & UBBMStageSubsystem 위임)
	const TArray<TSoftObjectPtr<UBBMRegionDefinition>> RegionOptions = TestRegion->GetNextRegionOptions();
	TestEqual(TEXT("UBBMRegionDefinition::GetNextRegionOptions는 모든 유효 지역(3개)을 반환해야 함"), RegionOptions.Num(), 3);

	TempStageSubsystem->CurrentRegion = TestRegion;
	const TArray<TSoftObjectPtr<UBBMRegionDefinition>> Options = TempStageSubsystem->GetNextRegionOptions();
	TestEqual(TEXT("등록된 모든 다음 지역 선택지(3개)가 반환되어야 함"), Options.Num(), 3);
	TestTrue(TEXT("선택지 소프트 포인터는 모두 유효해야 함"), Options[0].IsNull() == false && Options[1].IsNull() == false && Options[2].IsNull() == false);
	TestTrue(TEXT("선택지는 서로 다른 지역이어야 함"), Options[0] != Options[1] && Options[1] != Options[2] && Options[0] != Options[2]);

	return true;
}

// 3. UBBMPlayerCharacterDefinition 시작 지역(StartRegion) 연동 검증
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FBBMPlayerStartRegionTest,
	"DIS.BBM.Stage.PlayerCharacterStartRegion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter
)

bool FBBMPlayerStartRegionTest::RunTest(const FString& Parameters)
{
	UBBMRegionDefinition* MerchantTown = NewObject<UBBMRegionDefinition>();
	MerchantTown->RegionName = FText::FromString(TEXT("상인의 고향 마을"));

	UBBMRegionDefinition* WarriorVillage = NewObject<UBBMRegionDefinition>();
	WarriorVillage->RegionName = FText::FromString(TEXT("전사의 요새"));

	// 캐릭터 A: 상인
	UBBMPlayerCharacterDefinition* PlayerMerchantDef = NewObject<UBBMPlayerCharacterDefinition>();
	PlayerMerchantDef->StartRegionDefinition = MerchantTown;

	// 캐릭터 B: 전사 상인
	UBBMPlayerCharacterDefinition* PlayerWarriorDef = NewObject<UBBMPlayerCharacterDefinition>();
	PlayerWarriorDef->StartRegionDefinition = WarriorVillage;

	TestTrue(TEXT("캐릭터 A 시작 지역 일치 검증"), PlayerMerchantDef->GetStartRegionDefinition().Get() == MerchantTown);
	TestTrue(TEXT("캐릭터 B 시작 지역 일치 검증"), PlayerWarriorDef->GetStartRegionDefinition().Get() == WarriorVillage);
	TestTrue(TEXT("캐릭터 종류마다 시작 지역이 달라야 함"), PlayerMerchantDef->GetStartRegionDefinition() != PlayerWarriorDef->GetStartRegionDefinition());

	return true;
}

// 4. UBBMGameDataSubsystem 런타임 데이터 추출 및 직렬화 무결성 검증
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FBBMGameDataExtractionTest,
	"DIS.BBM.Stage.GameDataExtractionAndSave",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter
)

bool FBBMGameDataExtractionTest::RunTest(const FString& Parameters)
{
	FBBMStageScopedTestWorld TestWorld;
	TestTrue(TEXT("테스트 월드가 유효해야 함"), TestWorld.World != nullptr);
	if (TestWorld.World == nullptr)
	{
		return false;
	}

	// 1. 플레이어 상인 스폰 및 인벤토리 구성
	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ABBMPlayerMerchantBase* Merchant = TestWorld.World->SpawnActor<ABBMPlayerMerchantBase>(
		ABBMPlayerMerchantBase::StaticClass(),
		FVector::ZeroVector,
		FRotator::ZeroRotator,
		SpawnParams
	);

	TestNotNull(TEXT("Merchant 스폰 검증"), Merchant);
	if (Merchant == nullptr)
	{
		return false;
	}

	UBBMInventoryDefinition* InvenDef = NewObject<UBBMInventoryDefinition>();
	InvenDef->DefaultCapacity = 8;
	InvenDef->LineBreakTileCount = 4;

	UBBMPlayerCharacterDefinition* PlayerDef = NewObject<UBBMPlayerCharacterDefinition>();
	PlayerDef->InventoryDefinition = InvenDef;
	PlayerDef->ActorClass = ABBMPlayerMerchantBase::StaticClass();
	Merchant->SetCombatantDefinition(PlayerDef);

	UBBMInventory* Inventory = Merchant->GetInventory();
	TestNotNull(TEXT("Inventory 유효 검증"), Inventory);
	if (Inventory == nullptr)
	{
		return false;
	}

	// 1x1 아이템 배치
	UBBMItemDefinition* ItemDef = NewObject<UBBMItemDefinition>();
	TArray<FIntPoint> ShapePoints;
	ShapePoints.Add(FIntPoint(0, 0));
	ItemDef->Shape = FDISTileShape(ShapePoints);

	UBBMItemEntry* Entry = NewObject<UBBMItemEntry>();
	Entry->InitializeEntry(ItemDef);
	UDISItemStack* Stack = NewObject<UDISItemStack>();
	Stack->PushEntry(Entry);

	Inventory->SetSlotItemStack(2, Stack);

	// 2. UBBMGameDataSubsystem 인스턴스 생성 및 데이터 추출 실행
	UGameInstance* GameInstanceA = NewObject<UGameInstance>();
	UBBMGameDataSubsystem* GameDataSubsystem = NewObject<UBBMGameDataSubsystem>(GameInstanceA);
	FSubsystemCollection<UGameInstanceSubsystem> SubsystemCollectionA;
	GameDataSubsystem->Initialize(SubsystemCollectionA);

	const FPrimaryAssetId RegionId(TEXT("BBMRegion"), TEXT("TestForest"));
	TArray<FBBMPlannedEncounter> PlannedEncounters;
	PlannedEncounters.Emplace(TSoftObjectPtr<UBBMEncounterDefinition>(FSoftObjectPath(TEXT("/Game/Test/Enc1.Enc1"))), 101);
	PlannedEncounters.Emplace(TSoftObjectPtr<UBBMEncounterDefinition>(FSoftObjectPath(TEXT("/Game/Test/Enc2.Enc2"))), 202);

	GameDataSubsystem->ExtractLevelData(
		Merchant,
		RegionId,
		2,
		PlannedEncounters,
		9999
	);

	// 3. 추출된 CurrentRunData 검증
	UBBMRunSaveGame* RunData = GameDataSubsystem->GetCurrentRunData();
	TestNotNull(TEXT("CurrentRunData 유효 검증"), RunData);
	if (RunData != nullptr)
	{
		TestTrue(TEXT("진행 중인 런으로 마킹되어야 함"), RunData->bHasActiveRun);
		TestEqual(TEXT("지역 식별자 일치 검증"), RunData->CurrentRegionId, RegionId);
		TestEqual(TEXT("다음 만남 인덱스 번호는 2여야 함"), RunData->CurrentEncounterIndex, 2);
		TestEqual(TEXT("계획된 만남 시퀀스 수량 일치"), RunData->SavedPlannedEncounters.Num(), 2);
		if (RunData->SavedPlannedEncounters.Num() == 2)
		{
			TestEqual(TEXT("첫 번째 저장 만남의 보상 시드 일치"), RunData->SavedPlannedEncounters[0].RewardSeed, 101);
			TestEqual(TEXT("두 번째 저장 만남의 보상 시드 일치"), RunData->SavedPlannedEncounters[1].RewardSeed, 202);
		}
		TestEqual(TEXT("난수 시드 일치"), RunData->RngSeed, 9999);

		TestEqual(TEXT("저장된 인벤토리 슬롯 수량 검증"), RunData->SavedInventorySlots.Num(), 1);
		if (RunData->SavedInventorySlots.Num() > 0)
		{
			TestEqual(TEXT("슬롯 2에 아이템이 저장되어야 함"), RunData->SavedInventorySlots[0].SlotIndex, 2);
			TestEqual(TEXT("스택 수량은 1이어야 함"), RunData->SavedInventorySlots[0].StackCount, 1);
		}
	}

	// 4. 유저 세팅 데이터 검증
	UBBMUserSaveGame* UserData = GameDataSubsystem->GetUserSaveData();
	TestNotNull(TEXT("UserSaveData 유효 검증"), UserData);
	if (UserData != nullptr)
	{
		UserData->SettingsData.MasterVolume = 0.5f;
		TestEqual(TEXT("마스터 볼륨 설정 일치"), UserData->GetSettingsData().MasterVolume, 0.5f);
	}

	// 5. 런 데이터 삭제 검증
	GameDataSubsystem->ClearCurrentRunData();
	TestFalse(TEXT("클리어 후 bHasActiveRun은 false여야 함"), GameDataSubsystem->HasActiveRun());

	// 6. 안전 백업(.bak) 및 복구(.sav) 메커니즘 검증
	const FString TestSlot = TEXT("TestBBMBackupSlot");
	const FString SavPath = UBBMGameDataSubsystem::GetSaveFilePath(TestSlot);
	const FString BakPath = UBBMGameDataSubsystem::GetBackupFilePath(TestSlot);
	IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();

	// 사전 정리
	if (PlatformFile.FileExists(*SavPath) == true) { PlatformFile.DeleteFile(*SavPath); }
	if (PlatformFile.FileExists(*BakPath) == true) { PlatformFile.DeleteFile(*BakPath); }

	// 가상 .sav 파일 생성 (더미 세이브 데이터 저장)
	FFileHelper::SaveStringToFile(TEXT("OriginalSaveData"), *SavPath);
	TestTrue(TEXT(".sav 파일 생성 검증"), PlatformFile.FileExists(*SavPath));

	// 저장 전 백업 복제: 기존 파일이 있다면 .bak 파일로 복제
	const bool bBackupSuccess = UBBMGameDataSubsystem::PrepareBackupBeforeSave(TestSlot);
	TestTrue(TEXT("백업 복제 성공 검증"), bBackupSuccess);
	TestTrue(TEXT("기존 .sav는 그대로 보존되어야 함"), PlatformFile.FileExists(*SavPath));
	TestTrue(TEXT(".bak 백업 파일이 생성되어 있어야 함"), PlatformFile.FileExists(*BakPath));

	// 로드 시 복구 시뮬레이션: 비정상 종료 등으로 .sav 파일이 유실/손상된 상황 조성
	PlatformFile.DeleteFile(*SavPath);
	TestFalse(TEXT(".sav 파일 유실 상황 검증"), PlatformFile.FileExists(*SavPath));

	// 로드 시 복구 메커니즘: 기존 파일(.sav)이 없다면 .bak 파일을 복사 후 .sav로 복구
	const bool bRestoreSuccess = UBBMGameDataSubsystem::RestoreFromBackupIfNeeded(TestSlot);
	TestTrue(TEXT("백업 복구 성공 검증"), bRestoreSuccess);
	TestTrue(TEXT("복구 후 .sav 파일이 다시 생성되어 있어야 함"), PlatformFile.FileExists(*SavPath));
	TestTrue(TEXT("복사 복구이므로 .bak 파일도 보존되어야 함"), PlatformFile.FileExists(*BakPath));

	FString RestoredContent;
	FFileHelper::LoadFileToString(RestoredContent, *SavPath);
	TestEqual(TEXT("복구된 세이브 내용 무결성 검증"), RestoredContent, FString(TEXT("OriginalSaveData")));

	// 사후 정리
	PlatformFile.DeleteFile(*SavPath);
	PlatformFile.DeleteFile(*BakPath);

	return true;
}

// 5. UBBMStageSubsystem 5회 만남 순회 및 지역 완료 분기 검증
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FBBMFiveEncounterProgressionTest,
	"DIS.BBM.Stage.FiveEncounterProgression",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter
)

bool FBBMFiveEncounterProgressionTest::RunTest(const FString& Parameters)
{
	// 1. 만남 에셋 및 지역 에셋 구성
	UBBMCombatEncounterDefinition* EncCombat = NewObject<UBBMCombatEncounterDefinition>();
	EncCombat->EncounterType = EBBMEncounterType::Combat;

	UBBMCombatEncounterDefinition* EncBoss = NewObject<UBBMCombatEncounterDefinition>();
	EncBoss->EncounterType = EBBMEncounterType::BossCombat;

	UBBMRegionDefinition* RegionA = NewObject<UBBMRegionDefinition>();
	RegionA->RegionName = FText::FromString(TEXT("지역 1"));
	RegionA->EncounterPools[0].EncountersPool.Add(EncCombat);
	RegionA->BossEncountersPool.Add(EncBoss);

	UBBMRegionDefinition* RegionB = NewObject<UBBMRegionDefinition>();
	RegionB->RegionName = FText::FromString(TEXT("지역 2"));
	RegionB->EncounterPools[0].EncountersPool.Add(EncCombat);
	RegionB->BossEncountersPool.Add(EncBoss);

	RegionA->NextPossibleRegions.Add(RegionB);

	UBBMPlayerCharacterDefinition* PlayerDef = NewObject<UBBMPlayerCharacterDefinition>();
	PlayerDef->StartRegionDefinition = RegionA;

	// 2. UBBMStageSubsystem 인스턴스 생성 및 런 시작
	UGameInstance* GameInstanceB = NewObject<UGameInstance>();
	UBBMStageSubsystem* StageSubsystem = NewObject<UBBMStageSubsystem>(GameInstanceB);
	FSubsystemCollection<UGameInstanceSubsystem> SubsystemCollectionB;
	StageSubsystem->Initialize(SubsystemCollectionB);

	const bool bStartSuccess = StageSubsystem->StartNewRun(PlayerDef);
	TestTrue(TEXT("신규 런 시작 전환 개시 성공 검증"), bStartSuccess);
	TestTrue(TEXT("커밋 전까지는 Pending 전환 상태여야 함"), StageSubsystem->HasPendingTransition());
	TestTrue(TEXT("프리로드 완료 후 커밋 대기(Prepared) 상태여야 함"), StageSubsystem->IsTransitionPrepared());
	TestNull(TEXT("커밋 전에는 CurrentRegion이 확정되지 않아야 함"), StageSubsystem->GetCurrentRegion());
	TestTrue(TEXT("신규 런 전환 커밋 성공 검증"), StageSubsystem->CommitTransition());
	TestFalse(TEXT("커밋 후에는 Pending 상태가 해제되어야 함"), StageSubsystem->HasPendingTransition());
	TestTrue(TEXT("현재 지역은 RegionA여야 함"), StageSubsystem->GetCurrentRegion() == RegionA);
	TestEqual(TEXT("초기 만남 번호는 1이어야 함"), StageSubsystem->GetCurrentEncounterIndex(), 1);
	TestNotNull(TEXT("현재 만남 에셋 유효 검증"), StageSubsystem->GetCurrentEncounter());
	TestEqual(TEXT("계획된 만남 수량은 5개여야 함"), StageSubsystem->GetPlannedEncounters().Num(), 5);

	// 3. 다음 만남 순차 전진 (1 -> 2 -> 3 -> 4 -> 5)
	for (int32 TargetIndex = 2; TargetIndex <= 5; ++TargetIndex)
	{
		TestFalse(TEXT("5회 만남 전까지는 지역 미완료 상태여야 함"), StageSubsystem->GetCurrentEncounterIndex() > 5);
		TestTrue(TEXT("AdvanceToNextEncounter 개시 성공"), StageSubsystem->AdvanceToNextEncounter());
		TestTrue(TEXT("전환 개시 직후 Pending 전환 상태여야 함"), StageSubsystem->HasPendingTransition());
		TestEqual(TEXT("커밋 전에는 이전 만남 번호가 유지되어야 함"), StageSubsystem->GetCurrentEncounterIndex(), TargetIndex - 1);
		TestTrue(TEXT("다음 만남 전환 커밋 성공 검증"), StageSubsystem->CommitTransition());
		TestEqual(TEXT("커밋 후 목표 만남 번호로 갱신되어야 함"), StageSubsystem->GetCurrentEncounterIndex(), TargetIndex);
	}

	TestEqual(TEXT("5회차 만남 도달 검증"), StageSubsystem->GetCurrentEncounterIndex(), 5);
	TestTrue(TEXT("5회차 만남은 보스여야 함"), StageSubsystem->GetCurrentEncounter() == EncBoss);
	TestFalse(TEXT("5회차 진행 중에는 여전히 지역 미완료"), StageSubsystem->GetCurrentEncounterIndex() > 5);

	// 5회차 완료 후 호출 시 전환 없이 지역 완료(> 5) 처리 검증
	TestFalse(TEXT("5회차 완료 후 AdvanceToNextEncounter는 전환 없이 false여야 함"), StageSubsystem->AdvanceToNextEncounter());
	TestFalse(TEXT("5회차 완료 후에는 Pending 전환이 활성화되지 않아야 함"), StageSubsystem->HasPendingTransition());
	TestTrue(TEXT("5회차 완료 후 지역 완료 상태(> 5)여야 함"), StageSubsystem->GetCurrentEncounterIndex() > 5);

	// 4. 다음 지역 분기 선택 및 진입 검증 (TSoftObjectPtr 반환)
	const TArray<TSoftObjectPtr<UBBMRegionDefinition>> NextOptions = StageSubsystem->GetNextRegionOptions();
	TestEqual(TEXT("다음 지역 후보 수량은 1개(RegionB)여야 함"), NextOptions.Num(), 1);
	TestTrue(TEXT("다음 지역 후보는 RegionB여야 함"), NextOptions[0].Get() == RegionB);

	const bool bSelectRegionSuccess = StageSubsystem->SelectNextRegion(NextOptions[0].Get());
	TestTrue(TEXT("다음 지역 진입 전환 개시 성공 검증"), bSelectRegionSuccess);
	TestTrue(TEXT("SelectNextRegion 직후 Pending 상태여야 함"), StageSubsystem->HasPendingTransition());
	TestTrue(TEXT("커밋 전까지는 기존 지역(RegionA)이 유지되어야 함"), StageSubsystem->GetCurrentRegion() == RegionA);
	TestTrue(TEXT("다음 지역 전환 커밋 성공 검증"), StageSubsystem->CommitTransition());
	TestTrue(TEXT("현재 지역이 RegionB로 갱신되어야 함"), StageSubsystem->GetCurrentRegion() == RegionB);
	TestEqual(TEXT("새 지역 진입 시 만남 번호는 1로 리셋되어야 함"), StageSubsystem->GetCurrentEncounterIndex(), 1);
	TestFalse(TEXT("새 지역 진입 후에는 지역 미완료 상태여야 함"), StageSubsystem->GetCurrentEncounterIndex() > 5);
	TestEqual(TEXT("새 지역의 5회 만남 시퀀스도 5개로 재생성되어야 함"), StageSubsystem->GetPlannedEncounters().Num(), 5);

	return true;
}

// 6. 다형성 인카운터 런타임 데이터 및 스테이지 아이템/NPC 추첨 검증
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FBBMEncounterRuntimeDataTest,
	"DIS.BBM.Stage.EncounterRuntimeData",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter
)

bool FBBMEncounterRuntimeDataTest::RunTest(const FString& Parameters)
{
	// 1. UBBMGlobalLogic 리프 태그 필터링 및 기본 희귀도 가중치 검증
	UBBMGlobalLogic* GlobalLogic = NewObject<UBBMGlobalLogic>();
	FDISItemTypeProfile WeaponParentProfile;
	FDISItemTypeProfile SwordLeafProfile;
	FDISItemTypeProfile ShieldLeafProfile;

	GlobalLogic->RegisterItemTypeProfile(BBMItemTypeTags::Item_Weapon, WeaponParentProfile);
	GlobalLogic->RegisterItemTypeProfile(BBMItemTypeTags::Item_Weapon_OneHandSword, SwordLeafProfile);
	GlobalLogic->RegisterItemTypeProfile(BBMItemTypeTags::Item_Weapon_Shield, ShieldLeafProfile);

	TArray<FGameplayTag> LeafTags = GlobalLogic->GetLeafItemTypeTags();
	TestEqual(TEXT("부모 태그가 제외되고 리프 태그 2개만 추출되어야 함"), LeafTags.Num(), 2);
	TestTrue(TEXT("Sword 태그 포함 검증"), LeafTags.Contains(BBMItemTypeTags::Item_Weapon_OneHandSword));
	TestTrue(TEXT("Shield 태그 포함 검증"), LeafTags.Contains(BBMItemTypeTags::Item_Weapon_Shield));
	TestFalse(TEXT("부모인 Item_Weapon 태그는 제외되어야 함"), LeafTags.Contains(BBMItemTypeTags::Item_Weapon));

	// 2. 아이템 정의 에셋 3종 구성 (Common, Rare, Epic)
	UBBMItemDefinition* CommonItem = NewObject<UBBMItemDefinition>();
	CommonItem->RarityTag = BBMItemRarityTags::Item_Rarity_Common;

	UBBMItemDefinition* RareItem = NewObject<UBBMItemDefinition>();
	RareItem->RarityTag = BBMItemRarityTags::Item_Rarity_Rare;

	UBBMItemDefinition* EpicItem = NewObject<UBBMItemDefinition>();
	EpicItem->RarityTag = BBMItemRarityTags::Item_Rarity_Epic;

	// 3. 지역 정의 에셋 및 UBBMEncounterSubsystem 런타임 희귀도 0% 배제 추첨 검증
	UGameInstance* GI = NewObject<UGameInstance>();
	UBBMStageSubsystem* StageSubsystem = NewObject<UBBMStageSubsystem>(GI);
	FSubsystemCollection<UGameInstanceSubsystem> SubsystemCollection;
	StageSubsystem->Initialize(SubsystemCollection);

	FBBMStageScopedTestWorld EncounterTestWorld;
	TestNotNull(TEXT("추첨 테스트 월드 유효 검증"), EncounterTestWorld.World);
	if (EncounterTestWorld.World == nullptr)
	{
		return false;
	}
	UBBMEncounterSubsystem* EncounterSubsystem = EncounterTestWorld.World->GetSubsystem<UBBMEncounterSubsystem>();
	TestNotNull(TEXT("UBBMEncounterSubsystem 유효 검증"), EncounterSubsystem);
	if (EncounterSubsystem == nullptr)
	{
		return false;
	}

	UBBMRegionDefinition* TestRegion = NewObject<UBBMRegionDefinition>();
	TestRegion->RegionName = FText::FromString(TEXT("테스트 숲"));

	// 미설정 시 기본 희귀도 4대 태그가 반환되는지 검증
	TMap<FGameplayTag, float> DefaultRarityWeights = TestRegion->GetEffectiveRarityWeights();
	TestTrue(TEXT("기본 희귀도 Common 태그 포함 검증"), DefaultRarityWeights.Contains(BBMItemRarityTags::Item_Rarity_Common));
	TestTrue(TEXT("기본 희귀도 Rare 태그 포함 검증"), DefaultRarityWeights.Contains(BBMItemRarityTags::Item_Rarity_Rare));
	TestTrue(TEXT("기본 희귀도 Epic 태그 포함 검증"), DefaultRarityWeights.Contains(BBMItemRarityTags::Item_Rarity_Epic));
	TestTrue(TEXT("기본 희귀도 Legendary 태그 포함 검증"), DefaultRarityWeights.Contains(BBMItemRarityTags::Item_Rarity_Legendary));

	// 유효 NPC 요구 아이템 타입 풀 조회 검증 (지역 미설정 시 GlobalLogic 리프 태그 반환)
	const TArray<FGameplayTag> EffectiveNpcTypes = TestRegion->GetEffectiveNpcItemTypePool(GlobalLogic);
	TestEqual(TEXT("NPC 요구 타입 풀은 GlobalLogic 리프 태그 2개여야 함"), EffectiveNpcTypes.Num(), 2);

	TestRegion->ItemPools[0].Items.Add(CommonItem);
	TestRegion->ItemPools[0].Items.Add(RareItem);
	TestRegion->ItemPools[0].Items.Add(EpicItem);

	// Rare만 0%로 고의 설정
	TestRegion->RarityWeights.Add(BBMItemRarityTags::Item_Rarity_Common, 100.0f);
	TestRegion->RarityWeights.Add(BBMItemRarityTags::Item_Rarity_Rare, 0.0f);
	TestRegion->RarityWeights.Add(BBMItemRarityTags::Item_Rarity_Epic, 50.0f);

	FRandomStream FixedStream(777);
	const TArray<TSoftObjectPtr<UBBMItemDefinition>>& HiddenPool = TestRegion->GetItemPool(EBBMItemPoolType::Hidden);
	for (int32 i = 0; i < 20; ++i)
	{
		const TSoftObjectPtr<UBBMItemDefinition> Picked = EncounterSubsystem->PickRandomItem(HiddenPool, TestRegion->RarityWeights, FixedStream);
		TestFalse(TEXT("추첨된 아이템 소프트 포인터는 유효해야 함"), Picked.IsNull());
		TestTrue(TEXT("가중치 0%인 Rare 아이템은 절대 뽑히지 않아야 함"), Picked.Get() != RareItem);
	}

	// 중복 없는 2개 추첨 검증
	const TArray<TSoftObjectPtr<UBBMItemDefinition>> MultiPicked = EncounterSubsystem->PickRandomItemsWithoutDuplicates(HiddenPool, TestRegion->RarityWeights, 2, FixedStream);
	TestEqual(TEXT("요청한 2개의 아이템이 반환되어야 함"), MultiPicked.Num(), 2);
	TestTrue(TEXT("중복 없는 2개의 아이템이어야 함"), MultiPicked[0] != MultiPicked[1]);

	// 4. 인카운터 정적 정의 에셋 3종 및 ItemPoolOverride 구성 (Treasure, Combat, Event)
	UBBMTreasureEncounterDefinition* EncTreasure = NewObject<UBBMTreasureEncounterDefinition>();
	EncTreasure->EncounterType = EBBMEncounterType::Treasure;

	UBBMCombatEncounterDefinition* EncCombat = NewObject<UBBMCombatEncounterDefinition>();
	EncCombat->EncounterType = EBBMEncounterType::Combat;

	UBBMAICombatantDefinition* MonsterDef = NewObject<UBBMAICombatantDefinition>();
	MonsterDef->ItemPoolOverride.bOverrideItemPool = true;
	MonsterDef->ItemPoolOverride.ItemPool.Add(CommonItem);
	MonsterDef->ItemPoolOverride.ItemPool.Add(EpicItem);
	EncCombat->RailActorDefinitions.Add(MonsterDef);

	const TArray<TSoftObjectPtr<UBBMItemDefinition>>& EffectiveMonsterDropPool =
		MonsterDef->GetItemPoolOverride().ResolveItemPool(TestRegion->GetItemPool(EBBMItemPoolType::Drop));
	const TSoftObjectPtr<UBBMItemDefinition> MonsterDropped = EncounterSubsystem->PickRandomItem(EffectiveMonsterDropPool, TestRegion->RarityWeights, FixedStream);
	TestFalse(TEXT("몬스터 드롭 아이템 추첨은 유효해야 함"), MonsterDropped.IsNull());
	TestTrue(TEXT("몬스터 드롭 풀에 존재하는 아이템이어야 함"), MonsterDropped.Get() == CommonItem || MonsterDropped.Get() == EpicItem);

	UBBMEventNpcDefinition* EventNpcDef = NewObject<UBBMEventNpcDefinition>();
	UBBMEventEncounterDefinition* EncEvent = NewObject<UBBMEventEncounterDefinition>();
	EncEvent->EncounterType = EBBMEncounterType::Event;
	EncEvent->RailActorDefinitions.Add(EventNpcDef);
	EncEvent->RailActorDefinitions.Add(EventNpcDef);
	EncEvent->RailActorDefinitions.Add(EventNpcDef);

	TestRegion->EncounterPools[0].EncountersPool.Empty();
	TestRegion->EncounterPools[0].EncountersPool.Add(EncCombat);
	TestRegion->EncounterPools[1].EncountersPool.Empty();
	TestRegion->EncounterPools[1].EncountersPool.Add(EncEvent);
	TestRegion->EncounterPools[2].EncountersPool.Empty();
	TestRegion->EncounterPools[2].EncountersPool.Add(EncTreasure);
	TestRegion->BossEncountersPool.Empty();
	TestRegion->BossEncountersPool.Add(EncCombat);

	// 5. UBBMStageSubsystem에서 신규 런 시작 및 계획된 만남 시퀀스 + UBBMEncounterSubsystem 다형성 런타임 인스턴스 생성 검증
	UBBMPlayerCharacterDefinition* PlayerDef = NewObject<UBBMPlayerCharacterDefinition>();
	PlayerDef->StartRegionDefinition = TestRegion;

	const bool bStarted = StageSubsystem->StartNewRun(PlayerDef);
	TestTrue(TEXT("신규 런 시작 전환 개시 성공"), bStarted);
	TestTrue(TEXT("신규 런 전환 커밋 성공"), StageSubsystem->CommitTransition());

	const TArray<FBBMPlannedEncounter>& PlannedEncounters = StageSubsystem->GetPlannedEncounters();
	TestEqual(TEXT("계획된 만남 큐 수량은 5개여야 함"), PlannedEncounters.Num(), 5);

	// 각 계획 만남의 보상 시드 배정, CollectPrimaryAssetIds 및 SetupEncounter 시 UBBMEncounterSubsystem 다형성 런타임 소유 검증
	for (int32 EncIdx = 0; EncIdx < PlannedEncounters.Num(); ++EncIdx)
	{
		const FBBMPlannedEncounter& PlannedEntry = PlannedEncounters[EncIdx];
		TestTrue(TEXT("계획된 만남 엔트리 유효 검증"), PlannedEntry.IsValid());
		TestTrue(TEXT("각 계획 만남에 양의 RewardSeed가 배정되어야 함"), PlannedEntry.RewardSeed > 0);

		TestTrue(TEXT("SetupEncounter 실행 성공"), EncounterSubsystem->SetupEncounter(TestRegion, PlannedEntry, nullptr));
		const FBBMRuntimeEncounterData* ActiveRuntimeData = EncounterSubsystem->GetCurrentRuntimeEncounterData();
		TestNotNull(TEXT("UBBMEncounterSubsystem이 CurrentRuntimeEncounter를 소유해야 함"), ActiveRuntimeData);
		if (ActiveRuntimeData != nullptr)
		{
			TestEqual(TEXT("런타임 보상 난수 스트림 시드는 계획된 RewardSeed와 일치해야 함"), ActiveRuntimeData->RewardRandomStream.GetInitialSeed(), PlannedEntry.RewardSeed);

			const EBBMEncounterType Type = ActiveRuntimeData->GetEncounterType();
			if (Type == EBBMEncounterType::Treasure)
			{
				TestNotNull(TEXT("보물 방 파생 데이터 캐스팅 성공 검증"), EncounterSubsystem->GetCurrentRuntimeEncounterDataAs<FBBMRuntimeTreasureEncounterData>());
			}
			else if (Type == EBBMEncounterType::Combat || Type == EBBMEncounterType::BossCombat)
			{
				TestNotNull(TEXT("전투 방 파생 데이터 캐스팅 성공 검증"), EncounterSubsystem->GetCurrentRuntimeEncounterDataAs<FBBMRuntimeCombatEncounterData>());
			}
			else if (Type == EBBMEncounterType::Event)
			{
				TestNotNull(TEXT("이벤트 방 파생 데이터 캐스팅 성공 검증"), EncounterSubsystem->GetCurrentRuntimeEncounterDataAs<FBBMRuntimeEventEncounterData>());
			}

			TestEqual(TEXT("런타임 만남 정의 포인터 일치 검증"), ActiveRuntimeData->EncounterDefinition.Get(), PlannedEntry.EncounterDefinition.Get());
		}

		// 6. 각 계획 만남별 소프트 오브젝트 경로 유효성 검증 (동기 로드 없이 Preload 단계에서 GetPrimaryAssetIdForPath로 해석)
		TestTrue(TEXT("각 계획 만남 엔트리의 소프트 오브젝트 경로가 유효해야 함"), PlannedEntry.EncounterDefinition.ToSoftObjectPath().IsValid());
	}

	EncounterSubsystem->ClearCurrentEncounter();
	return true;
}

// 6. EBBMEncounterType별 확률에 따른 2단계 인카운터 추첨 검증
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FBBMEncounterTypeWeightSelectionTest,
	"DIS.BBM.Stage.EncounterTypeWeightSelection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter
)

bool FBBMEncounterTypeWeightSelectionTest::RunTest(const FString& Parameters)
{
	UBBMRegionDefinition* Region = NewObject<UBBMRegionDefinition>();
	Region->RegionName = FText::FromString(TEXT("가중치 테스트 지역"));

	UBBMCombatEncounterDefinition* CombatEnc = NewObject<UBBMCombatEncounterDefinition>();
	CombatEnc->EncounterType = EBBMEncounterType::Combat;
	Region->EncounterPools[0].EncountersPool.Add(CombatEnc);

	UBBMEventEncounterDefinition* EventEnc = NewObject<UBBMEventEncounterDefinition>();
	EventEnc->EncounterType = EBBMEncounterType::Event;
	Region->EncounterPools[1].EncountersPool.Add(EventEnc);

	UBBMTreasureEncounterDefinition* TreasureEnc = NewObject<UBBMTreasureEncounterDefinition>();
	TreasureEnc->EncounterType = EBBMEncounterType::Treasure;
	Region->EncounterPools[2].EncountersPool.Add(TreasureEnc);

	UBBMCombatEncounterDefinition* BossEnc = NewObject<UBBMCombatEncounterDefinition>();
	BossEnc->EncounterType = EBBMEncounterType::BossCombat;
	Region->BossEncountersPool.Add(BossEnc);

	// 100% 보물 방만 등장하도록 설정
	Region->EncounterPools[0].TypeWeight = 0.0f;
	Region->EncounterPools[1].TypeWeight = 0.0f;
	Region->EncounterPools[2].TypeWeight = 100.0f;

	UGameInstance* WeightTestGI = NewObject<UGameInstance>();
	UBBMStageSubsystem* WeightStageSubsystem = NewObject<UBBMStageSubsystem>(WeightTestGI);
	FSubsystemCollection<UGameInstanceSubsystem> WeightSubsystems;
	WeightStageSubsystem->Initialize(WeightSubsystems);

	FRandomStream Stream(12345);
	TArray<FBBMPlannedEncounter> Encounters;
	WeightStageSubsystem->GeneratePlannedEncountersInto(Region, Stream, Encounters);

	TestEqual(TEXT("생성된 인카운터 총 5개 검증"), Encounters.Num(), 5);
	for (int32 i = 0; i < 4; ++i)
	{
		const FBBMPlannedEncounter& EncEntry = Encounters[i];
		TestNotNull(TEXT("1~4회차 테스트 인카운터 포인터 유효"), EncEntry.EncounterDefinition.Get());
		if (EncEntry.EncounterDefinition.Get() != nullptr)
		{
			TestEqual(TEXT("1~4회차는 100% 가중치에 따라 보물 방이어야 함"), EncEntry.EncounterDefinition.Get()->GetEncounterType(), EBBMEncounterType::Treasure);
		}
		TestTrue(TEXT("선택된 에셋은 TreasureEnc여야 함"), EncEntry.EncounterDefinition.Get() == TreasureEnc);
	}
	const FBBMPlannedEncounter& BossEncEntry = Encounters[4];
	TestNotNull(TEXT("5회차 보스 포인터 유효"), BossEncEntry.EncounterDefinition.Get());
	if (BossEncEntry.EncounterDefinition.Get() != nullptr)
	{
		TestEqual(TEXT("5회차는 보스 만남이어야 함"), BossEncEntry.EncounterDefinition.Get()->GetEncounterType(), EBBMEncounterType::BossCombat);
	}

	// 100% 전투 방만 등장하도록 설정 변경
	Region->EncounterPools[2].TypeWeight = 0.0f;
	Region->EncounterPools[0].TypeWeight = 100.0f;

	TArray<FBBMPlannedEncounter> CombatOnlyEncounters;
	WeightStageSubsystem->GeneratePlannedEncountersInto(Region, Stream, CombatOnlyEncounters);
	for (int32 i = 0; i < 4; ++i)
	{
		const FBBMPlannedEncounter& EncEntry = CombatOnlyEncounters[i];
		TestNotNull(TEXT("1~4회차 전투 인카운터 포인터 유효"), EncEntry.EncounterDefinition.Get());
		if (EncEntry.EncounterDefinition.Get() != nullptr)
		{
			TestEqual(TEXT("1~4회차는 100% 가중치에 따라 전투 방이어야 함"), EncEntry.EncounterDefinition.Get()->GetEncounterType(), EBBMEncounterType::Combat);
		}
	}

	return true;
}

// 7. 2단계 계층적 희귀도 기반 아이템 추첨(Two-Step Tier Selection) 검증
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FBBMTwoStepRarityItemSelectionTest,
	"DIS.BBM.Stage.TwoStepRarityItemSelection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter
)

bool FBBMTwoStepRarityItemSelectionTest::RunTest(const FString& Parameters)
{
	FBBMStageScopedTestWorld TestWorld;
	TestNotNull(TEXT("테스트 월드 유효 검증"), TestWorld.World);
	if (TestWorld.World == nullptr)
	{
		return false;
	}

	UBBMEncounterSubsystem* EncounterSubsystem = TestWorld.World->GetSubsystem<UBBMEncounterSubsystem>();
	TestNotNull(TEXT("UBBMEncounterSubsystem 유효 검증"), EncounterSubsystem);
	if (EncounterSubsystem == nullptr)
	{
		return false;
	}

	// Common 아이템 10개 생성
	TArray<TSoftObjectPtr<UBBMItemDefinition>> ItemPool;
	for (int32 i = 0; i < 10; ++i)
	{
		UBBMItemDefinition* CommonItem = NewObject<UBBMItemDefinition>();
		CommonItem->RarityTag = BBMItemRarityTags::Item_Rarity_Common.GetTag();
		ItemPool.Add(CommonItem);
	}

	// Rare 아이템 1개 생성
	UBBMItemDefinition* RareItem = NewObject<UBBMItemDefinition>();
	RareItem->RarityTag = BBMItemRarityTags::Item_Rarity_Rare.GetTag();
	ItemPool.Add(RareItem);

	FRandomStream Stream(9999);

	// Case 1: Rare 100%, Common 0% 가중치 설정 시 Common 10개가 있어도 Rare만 당첨되어야 함
	TMap<FGameplayTag, float> RareOnlyWeights;
	RareOnlyWeights.Add(BBMItemRarityTags::Item_Rarity_Rare.GetTag(), 100.0f);
	RareOnlyWeights.Add(BBMItemRarityTags::Item_Rarity_Common.GetTag(), 0.0f);

	const TSoftObjectPtr<UBBMItemDefinition> PickedRare = EncounterSubsystem->PickRandomItem(ItemPool, RareOnlyWeights, Stream);
	TestEqual(TEXT("Rare 100% 가중치 시 Rare 아이템이 반드시 뽑혀야 함"), PickedRare.Get(), RareItem);

	// Case 2: Common 100%, Rare 0% 가중치 설정 시 Common 아이템 중 하나가 뽑혀야 함
	TMap<FGameplayTag, float> CommonOnlyWeights;
	CommonOnlyWeights.Add(BBMItemRarityTags::Item_Rarity_Rare.GetTag(), 0.0f);
	CommonOnlyWeights.Add(BBMItemRarityTags::Item_Rarity_Common.GetTag(), 100.0f);

	const TSoftObjectPtr<UBBMItemDefinition> PickedCommon = EncounterSubsystem->PickRandomItem(ItemPool, CommonOnlyWeights, Stream);
	TestFalse(TEXT("Common 아이템 소프트 포인터가 유효하게 뽑혀야 함"), PickedCommon.IsNull());
	TestNotNull(TEXT("Common 아이템 포인터 유효"), PickedCommon.Get());
	if (PickedCommon.Get() != nullptr)
	{
		TestTrue(TEXT("뽑힌 아이템의 희귀도는 Common이어야 함"), PickedCommon.Get()->RarityTag.MatchesTagExact(BBMItemRarityTags::Item_Rarity_Common.GetTag()));
	}

	// Case 3: 중복 배제 추첨(PickRandomItemsWithoutDuplicates) 검증
	const TArray<TSoftObjectPtr<UBBMItemDefinition>> UniquePicked = EncounterSubsystem->PickRandomItemsWithoutDuplicates(ItemPool, CommonOnlyWeights, 3, Stream);
	TestEqual(TEXT("중복 없이 3개 추출 검증"), UniquePicked.Num(), 3);
	TestTrue(TEXT("추출된 3개는 서로 다른 객체여야 함"),
		UniquePicked[0] != UniquePicked[1] &&
		UniquePicked[1] != UniquePicked[2] &&
		UniquePicked[0] != UniquePicked[2]);

	return true;
}

// 런 세이브 데이터(UBBMRunSaveGame) -> 상인 폰(ABBMPlayerMerchantBase) 복원(Restore) 및 역방향 추출(Extract) 검증
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FBBMRunSaveMerchantRestoreTest,
	"DIS.BBM.Save.RestoreMerchantFromRunSave",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter
)

bool FBBMRunSaveMerchantRestoreTest::RunTest(const FString& Parameters)
{
	FBBMStageScopedTestWorld ScopedWorld;
	UWorld* World = ScopedWorld.World;
	TestNotNull(TEXT("테스트 월드 유효성 검증"), World);
	if (World == nullptr)
	{
		return false;
	}

	// 1. 테스트용 플레이어 상인 스폰
	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ABBMPlayerMerchantBase* Merchant = World->SpawnActor<ABBMPlayerMerchantBase>(
		ABBMPlayerMerchantBase::StaticClass(),
		FTransform::Identity,
		SpawnParams
	);
	TestNotNull(TEXT("플레이어 상인 스폰 검증"), Merchant);
	if (Merchant == nullptr)
	{
		return false;
	}

	// 2. 3x3 배낭 인벤토리 초기화
	UBBMInventoryDefinition* InvenDef = NewObject<UBBMInventoryDefinition>();
	InvenDef->DefaultCapacity = 9;
	InvenDef->LineBreakTileCount = 3;
	Merchant->GetInventoryComponent()->InitializeInventory(InvenDef);
	TestNotNull(TEXT("상인 인벤토리 인스턴스 유효성 검증"), Merchant->GetInventory());

	// 3. 테스트용 아이템 정의 에셋 생성 (1x1 단검)
	UBBMItemDefinition* DaggerDef = NewObject<UBBMItemDefinition>();
	DaggerDef->Shape.Points = { FIntPoint(0, 0) };

	// 4. 런 세이브 데이터 준비 (체력 42.0, 골드 350, 슬롯 4(중앙 칸) 단검 배치)
	UBBMRunSaveGame* RunSave = NewObject<UBBMRunSaveGame>();
	RunSave->bHasActiveRun = true;
	RunSave->CurrentHealth = 42.0f;
	RunSave->MaxHealth = 100.0f;
	RunSave->CurrentGold = 350;

	FBBMInventorySlotSaveRecord SlotRecord;
	SlotRecord.SlotIndex = 4;
	SlotRecord.ItemDefinitionPath = FSoftObjectPath(DaggerDef);
	SlotRecord.StackCount = 1;
	SlotRecord.Rotation = EDISItemRotation::Rotate0;
	RunSave->SavedInventorySlots.Add(SlotRecord);

	// 5. 세이브 -> 상인 데이터 복원 (ApplyRunSaveData)
	const bool bRestoreSuccess = Merchant->ApplyRunSaveData(RunSave);
	TestTrue(TEXT("세이브 데이터 상인 복원 성공 검증"), bRestoreSuccess);

	// 6. 복원된 스탯/골드/인벤토리 단언
	TestEqual(TEXT("체력 스탯 복원 값 검증 (42.0f)"), Merchant->GetAttributeSet()->GetHealth(), 42.0f);
	TestEqual(TEXT("골드 복원 값 검증 (350)"), Merchant->GetGold(), 350);
	TestFalse(TEXT("슬롯 4가 비어있지 않아야 함"), Merchant->GetInventory()->IsSlotEmpty(4));

	const UDISItemStack* RestoredStack = Merchant->GetInventory()->GetSlotItemStack(4);
	TestNotNull(TEXT("슬롯 4의 아이템 스택 유효성 검증"), RestoredStack);
	if (RestoredStack != nullptr)
	{
		TestEqual(TEXT("슬롯 4 아이템 정의 일치 검증"), RestoredStack->GetTopEntry()->GetItemDefinition(), static_cast<const UDISItemDefinition*>(DaggerDef));
		TestEqual(TEXT("슬롯 4 수량 검증 (1)"), RestoredStack->GetStackCount(), 1);
	}

	// 7. 상인 -> 세이브 역방향 추출(ExtractLevelData) 검증
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UBBMGameDataSubsystem* GameData = NewObject<UBBMGameDataSubsystem>(GameInstance);
	FSubsystemCollection<UGameInstanceSubsystem> SubsystemCollection;
	GameData->Initialize(SubsystemCollection);

	const FPrimaryAssetId DummyRegionId(TEXT("BBMRegionDefinition"), TEXT("DA_Region_Forest"));
	TArray<FBBMPlannedEncounter> DummyPlanned;

	GameData->ExtractLevelData(
		Merchant,
		DummyRegionId,
		2,
		DummyPlanned,
		12345
	);

	const UBBMRunSaveGame* ExtractedRun = GameData->GetCurrentRunData();
	TestNotNull(TEXT("추출된 런 세이브 데이터 유효성 검증"), ExtractedRun);
	if (ExtractedRun != nullptr)
	{
		TestEqual(TEXT("추출된 체력 검증 (42.0f)"), ExtractedRun->CurrentHealth, 42.0f);
		TestEqual(TEXT("추출된 골드 검증 (350)"), ExtractedRun->CurrentGold, 350);
		TestEqual(TEXT("추출된 다음 인카운터 인덱스 검증 (2)"), ExtractedRun->CurrentEncounterIndex, 2);
		TestEqual(TEXT("추출된 슬롯 레코드 수 검증 (1개)"), ExtractedRun->SavedInventorySlots.Num(), 1);
		if (ExtractedRun->SavedInventorySlots.Num() > 0)
		{
			TestEqual(TEXT("추출된 슬롯 번호 검증 (4)"), ExtractedRun->SavedInventorySlots[0].SlotIndex, 4);
		}
	}

	Merchant->Destroy();
	return true;
}

// 8. 2단계 전환 분리, 외부 지연 카운팅 재평가, 중복 전환 방어 및 CancelPendingTransition 검증
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FBBMTwoStageTransitionAndDelayCountTest,
	"DIS.BBM.Stage.TwoStageTransitionAndDelayCount",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter
)

bool FBBMTwoStageTransitionAndDelayCountTest::RunTest(const FString& Parameters)
{
	UBBMEncounterDefinition* CombatDef = NewObject<UBBMCombatEncounterDefinition>();
	UBBMEncounterDefinition* BossDef = NewObject<UBBMCombatEncounterDefinition>();
	CombatDef->EncounterType = EBBMEncounterType::Combat;
	BossDef->EncounterType = EBBMEncounterType::BossCombat;

	UBBMRegionDefinition* RegionA = NewObject<UBBMRegionDefinition>();
	RegionA->EncounterPools[0].EncountersPool.Add(Cast<UBBMCombatEncounterDefinition>(CombatDef));
	RegionA->BossEncountersPool.Add(Cast<UBBMCombatEncounterDefinition>(BossDef));

	UBBMRegionDefinition* RegionB = NewObject<UBBMRegionDefinition>();
	RegionB->EncounterPools[0].EncountersPool.Add(Cast<UBBMCombatEncounterDefinition>(CombatDef));
	RegionB->BossEncountersPool.Add(Cast<UBBMCombatEncounterDefinition>(BossDef));

	UBBMPlayerCharacterDefinition* PlayerDef = NewObject<UBBMPlayerCharacterDefinition>();
	PlayerDef->StartRegionDefinition = RegionA;

	UGameInstance* GI = NewObject<UGameInstance>();
	UBBMStageSubsystem* StageSubsystem = NewObject<UBBMStageSubsystem>(GI);
	FSubsystemCollection<UGameInstanceSubsystem> SubsystemCollection;
	StageSubsystem->Initialize(SubsystemCollection);

	int32 TransitionStartedCount = 0;
	int32 TransitionPreparedCount = 0;
	const FDelegateHandle StartedHandle = StageSubsystem->OnTransitionStartedNative.AddLambda([&TransitionStartedCount]()
	{
		++TransitionStartedCount;
	});
	const FDelegateHandle PreparedHandle = StageSubsystem->OnTransitionPreparedNative.AddLambda([&TransitionPreparedCount]()
	{
		++TransitionPreparedCount;
	});
	ON_SCOPE_EXIT
	{
		StageSubsystem->OnTransitionStartedNative.Remove(StartedHandle);
		StageSubsystem->OnTransitionPreparedNative.Remove(PreparedHandle);
	};

	// 지연 카운트 0 미만 언더플로우 방어 검증
	TestEqual(TEXT("초기 지연 카운트는 0이어야 함"), StageSubsystem->GetTransitionPreparationDelayCount(), 0);
	TestEqual(TEXT("0 상태에서 Decrement 호출 시 0으로 클램핑되어야 함"), StageSubsystem->DecrementTransitionPreparationDelay(), 0);

	// 1. 초기 진입 (1번 만남) 커밋
	TestTrue(TEXT("StartNewRun 개시 성공"), StageSubsystem->StartNewRun(PlayerDef));
	TestEqual(TEXT("OnTransitionStartedNative 1회 호출"), TransitionStartedCount, 1);
	TestEqual(TEXT("지연 카운트 0이므로 OnTransitionPreparedNative 즉시 1회 호출"), TransitionPreparedCount, 1);
	TestTrue(TEXT("초기 StartNewRun 커밋 성공"), StageSubsystem->CommitTransition());
	TestEqual(TEXT("초기 만남 인덱스는 1이어야 함"), StageSubsystem->GetCurrentEncounterIndex(), 1);

	// 2. 외부 지연 카운트 > 0 상태에서 전환 개시 -> 준비 완료 보류 및 0 도달 시 재평가 검증
	TestEqual(TEXT("지연 카운트 1 증가"), StageSubsystem->IncrementTransitionPreparationDelay(), 1);
	TestTrue(TEXT("AdvanceToNextEncounter(1 -> 2) 개시 성공"), StageSubsystem->AdvanceToNextEncounter());
	TestEqual(TEXT("OnTransitionStartedNative 2회 누적"), TransitionStartedCount, 2);
	TestTrue(TEXT("Pending 전환 활성 상태여야 함"), StageSubsystem->HasPendingTransition());
	TestFalse(TEXT("지연 카운트 > 0이면 IsTransitionPrepared는 false여야 함"), StageSubsystem->IsTransitionPrepared());
	TestEqual(TEXT("지연 카운트 > 0이면 OnTransitionPreparedNative가 보류되어야 함"), TransitionPreparedCount, 1);
	TestFalse(TEXT("준비 미완료 상태에서 CommitTransition은 false여야 함"), StageSubsystem->CommitTransition());

	// 중복 전환 요청 차단 검증
	TestFalse(TEXT("Pending 중 AdvanceToNextEncounter 중복 요청은 거부되어야 함"), StageSubsystem->AdvanceToNextEncounter());
	TestFalse(TEXT("Pending 중 SelectNextRegion 중복 요청은 거부되어야 함"), StageSubsystem->SelectNextRegion(RegionB));

	// 추가 지연 카운트 적재 후 단계별 감소
	TestEqual(TEXT("지연 카운트 2 증가"), StageSubsystem->IncrementTransitionPreparationDelay(), 2);
	TestEqual(TEXT("지연 카운트 1 감소 -> 잔여 1"), StageSubsystem->DecrementTransitionPreparationDelay(), 1);
	TestFalse(TEXT("잔여 지연 카운트 1이면 여전히 준비 보류 상태여야 함"), StageSubsystem->IsTransitionPrepared());
	TestEqual(TEXT("잔여 지연 카운트 1이면 Prepared 알림 미발송"), TransitionPreparedCount, 1);

	TestEqual(TEXT("지연 카운트 1 감소 -> 0 도달 및 재평가"), StageSubsystem->DecrementTransitionPreparationDelay(), 0);
	TestTrue(TEXT("지연 카운트 0 도달 즉시 IsTransitionPrepared는 true여야 함"), StageSubsystem->IsTransitionPrepared());
	TestEqual(TEXT("지연 카운트 0 도달 시 OnTransitionPreparedNative가 발송되어야 함"), TransitionPreparedCount, 2);

	TestTrue(TEXT("준비 완료 후 CommitTransition 성공"), StageSubsystem->CommitTransition());
	TestEqual(TEXT("AdvanceToNextEncounter 대상 인덱스 2로 커밋되어야 함"), StageSubsystem->GetCurrentEncounterIndex(), 2);

	// 3. CancelPendingTransition 검증 (외부 지연 카운트와 독립적으로 Pending 상태만 해제)
	TestTrue(TEXT("RegionB 전환 개시 성공"), StageSubsystem->SelectNextRegion(RegionB));
	TestTrue(TEXT("Cancel 전 Pending 활성"), StageSubsystem->HasPendingTransition());
	StageSubsystem->CancelPendingTransition();
	TestFalse(TEXT("CancelPendingTransition 이후 Pending 해제되어야 함"), StageSubsystem->HasPendingTransition());
	TestFalse(TEXT("Cancel 후 CommitTransition은 false여야 함"), StageSubsystem->CommitTransition());
	TestTrue(TEXT("취소 후 기존 RegionA가 유지되어야 함"), StageSubsystem->GetCurrentRegion() == RegionA);
	TestEqual(TEXT("취소 후 기존 인덱스 2가 유지되어야 함"), StageSubsystem->GetCurrentEncounterIndex(), 2);

	return true;
}

// 9. ContinueSavedRun(InRunSaveData) 복원 진입 및 DISAssetBundles::Optional 메타데이터 분리 검증
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FBBMContinueSavedRunAndOptionalBundleTest,
	"DIS.BBM.Stage.ContinueSavedRunAndOptionalBundle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter
)

bool FBBMContinueSavedRunAndOptionalBundleTest::RunTest(const FString& Parameters)
{
	// 1. DISAssetBundles::Optional 식별자 및 StartRegionDefinition / Region *Pool 번들 분리 메타데이터 검증
	TestEqual(TEXT("DISAssetBundles::Optional 상수는 Optional이어야 함"), FString(DISAssetBundles::Optional), FString(TEXT("Optional")));

#if WITH_EDITORONLY_DATA
	auto VerifyOptionalBundleMeta = [this](const UStruct* InStruct, const TCHAR* InPropName)
	{
		const FProperty* Prop = InStruct->FindPropertyByName(InPropName);
		TestNotNull(*FString::Printf(TEXT("%s::%s 프로퍼티 존재 검증"), *InStruct->GetName(), InPropName), Prop);
		if (Prop != nullptr)
		{
			TestEqual(
				*FString::Printf(TEXT("%s::%s의 AssetBundles 메타데이터는 Optional이어야 함"), *InStruct->GetName(), InPropName),
				Prop->GetMetaData(TEXT("AssetBundles")),
				FString(DISAssetBundles::Optional)
			);
		}
	};

	VerifyOptionalBundleMeta(UBBMPlayerCharacterDefinition::StaticClass(), TEXT("StartRegionDefinition"));
	VerifyOptionalBundleMeta(UBBMRegionDefinition::StaticClass(), TEXT("EncounterPools"));
	VerifyOptionalBundleMeta(UBBMRegionDefinition::StaticClass(), TEXT("BossEncountersPool"));
	VerifyOptionalBundleMeta(UBBMRegionDefinition::StaticClass(), TEXT("NextPossibleRegions"));
	VerifyOptionalBundleMeta(UBBMRegionDefinition::StaticClass(), TEXT("ItemPools"));
	VerifyOptionalBundleMeta(FBBMEncounterPoolConfig::StaticStruct(), TEXT("EncountersPool"));
	VerifyOptionalBundleMeta(FBBMItemPool::StaticStruct(), TEXT("Items"));
	VerifyOptionalBundleMeta(UBBMChestDefinition::StaticClass(), TEXT("ItemPoolOverride"));
	VerifyOptionalBundleMeta(UBBMEventNpcDefinition::StaticClass(), TEXT("ItemPoolOverride"));
	VerifyOptionalBundleMeta(UBBMAICombatantDefinition::StaticClass(), TEXT("ItemPoolOverride"));
	VerifyOptionalBundleMeta(FBBMItemPoolOverride::StaticStruct(), TEXT("ItemPool"));

	// EditFixedSize 및 열거형 키 Visible(CPF_EditConst) · EditCondition 메타데이터 검증
	if (const FProperty* EncPoolsProp = UBBMRegionDefinition::StaticClass()->FindPropertyByName(TEXT("EncounterPools")); EncPoolsProp != nullptr)
	{
		TestTrue(TEXT("EncounterPools는 EditFixedSize여야 함"), EncPoolsProp->HasAnyPropertyFlags(CPF_EditFixedSize));
	}
	if (const FProperty* ItemPoolsProp = UBBMRegionDefinition::StaticClass()->FindPropertyByName(TEXT("ItemPools")); ItemPoolsProp != nullptr)
	{
		TestTrue(TEXT("ItemPools는 EditFixedSize여야 함"), ItemPoolsProp->HasAnyPropertyFlags(CPF_EditFixedSize));
	}
	if (const FProperty* EncTypeKeyProp = FBBMEncounterPoolConfig::StaticStruct()->FindPropertyByName(TEXT("EncounterType")); EncTypeKeyProp != nullptr)
	{
		TestTrue(TEXT("EncounterType은 에디터 읽기 전용(VisibleAnywhere)이어야 함"), EncTypeKeyProp->HasAnyPropertyFlags(CPF_EditConst));
	}
	if (const FProperty* ItemTypeKeyProp = FBBMItemPool::StaticStruct()->FindPropertyByName(TEXT("ItemPoolType")); ItemTypeKeyProp != nullptr)
	{
		TestTrue(TEXT("ItemPoolType은 에디터 읽기 전용(VisibleAnywhere)이어야 함"), ItemTypeKeyProp->HasAnyPropertyFlags(CPF_EditConst));
	}
	if (const FProperty* OverridePoolProp = FBBMItemPoolOverride::StaticStruct()->FindPropertyByName(TEXT("ItemPool")); OverridePoolProp != nullptr)
	{
		TestEqual(TEXT("ItemPool의 EditCondition은 bOverrideItemPool이어야 함"), OverridePoolProp->GetMetaData(TEXT("EditCondition")), FString(TEXT("bOverrideItemPool")));
	}

	// TArray + EditFixedSize 내부 구조체 소프트 에셋이 Optional 번들로만 수집되는지 검증
	if (UAssetManager* AM = UAssetManager::GetIfInitialized(); AM != nullptr)
	{
		UBBMRegionDefinition* BundleCheckRegion = NewObject<UBBMRegionDefinition>();
		BundleCheckRegion->EncounterPools[0].EncountersPool.Add(TSoftObjectPtr<UBBMEncounterDefinition>(FSoftObjectPath(TEXT("/Game/Test/DA_TestEnc.DA_TestEnc"))));
		BundleCheckRegion->ItemPools[0].Items.Add(TSoftObjectPtr<UBBMItemDefinition>(FSoftObjectPath(TEXT("/Game/Test/DA_TestItem.DA_TestItem"))));

		FAssetBundleData CollectedBundleData;
		AM->InitializeAssetBundlesFromMetadata(BundleCheckRegion, CollectedBundleData);
		const FAssetBundleEntry* OptionalBundleEntry = CollectedBundleData.FindEntry(DISAssetBundles::Optional);
		TestNotNull(TEXT("EditFixedSize TArray 내부 구조체 에셋이 Optional 번들에 수집되어야 함"), OptionalBundleEntry);
		if (OptionalBundleEntry != nullptr)
		{
			TestEqual(TEXT("Optional 번들에 인카운터·아이템 2개 경로가 등록되어야 함"), OptionalBundleEntry->AssetPaths.Num(), 2);
		}
		TestNull(TEXT("Optional 전용 프로퍼티는 Data 번들에 포함되지 않아야 함"), CollectedBundleData.FindEntry(DISAssetBundles::Data));
		TestNull(TEXT("Optional 전용 프로퍼티는 World 번들에 포함되지 않아야 함"), CollectedBundleData.FindEntry(DISAssetBundles::World));
		TestNull(TEXT("Optional 전용 프로퍼티는 UI 번들에 포함되지 않아야 함"), CollectedBundleData.FindEntry(DISAssetBundles::UI));
	}
#endif

	UGameInstance* GI = NewObject<UGameInstance>();
	UBBMStageSubsystem* StageSubsystem = NewObject<UBBMStageSubsystem>(GI);
	FSubsystemCollection<UGameInstanceSubsystem> SubsystemCollection;
	StageSubsystem->Initialize(SubsystemCollection);

	// 2. ContinueSavedRun 방어 코드 검증 (UBBMGameDataSubsystem 직접 참조 없이 인자로만 동작)
	TestFalse(TEXT("nullptr 세이브 데이터 전달 시 false여야 함"), StageSubsystem->ContinueSavedRun(nullptr));

	UBBMRunSaveGame* InvalidSave = NewObject<UBBMRunSaveGame>(GetTransientPackage());
	InvalidSave->bHasActiveRun = false;
	TestFalse(TEXT("bHasActiveRun == false면 false여야 함"), StageSubsystem->ContinueSavedRun(InvalidSave));

	InvalidSave->bHasActiveRun = true;
	InvalidSave->CurrentRegionId = FPrimaryAssetId();
	TestFalse(TEXT("무효 CurrentRegionId면 false여야 함"), StageSubsystem->ContinueSavedRun(InvalidSave));

	InvalidSave->CurrentRegionId = FPrimaryAssetId(BBMPrimaryAssetTypes::Region, TEXT("DA_Region_Forest"));
	InvalidSave->CurrentEncounterIndex = 0;
	TestFalse(TEXT("범위 밖 CurrentEncounterIndex(0)는 false여야 함"), StageSubsystem->ContinueSavedRun(InvalidSave));

	// 존재하지 않는(미로드) 지역 PrimaryAssetId 전달 시 에러 로그 및 전환 취소 검증
	InvalidSave->CurrentRegionId = FPrimaryAssetId(BBMPrimaryAssetTypes::Region, TEXT("DA_Region_NonExistent_Test"));
	InvalidSave->CurrentEncounterIndex = 1;
	AddExpectedError(TEXT("TargetRegion"), EAutomationExpectedErrorFlags::Contains, 1);
	StageSubsystem->ContinueSavedRun(InvalidSave);
	FlushAsyncLoading();
	TestFalse(TEXT("미로드 지역 에셋 에러 처리 후 Pending 전환이 취소되어야 함"), StageSubsystem->HasPendingTransition());
	TestFalse(TEXT("미로드 지역 에셋 에러 처리 시 Prepared 상태가 되지 않아야 함"), StageSubsystem->IsTransitionPrepared());

	// 3. 실제 스캔된 BBMRegion / BBMPlayerCharacter 에셋 기반 ContinueSavedRun 복원 검증
	const FPrimaryAssetId ForestRegionId(BBMPrimaryAssetTypes::Region, FName(TEXT("DA_Region_Forest")));
	const FPrimaryAssetId DefaultPlayerId(BBMPrimaryAssetTypes::PlayerCharacter, FName(TEXT("DA_Player_DefaultMerchant")));
	UAssetManager* AssetManager = UAssetManager::GetIfInitialized();
	if (AssetManager != nullptr
		&& AssetManager->GetPrimaryAssetPath(ForestRegionId).IsValid() == true
		&& AssetManager->GetPrimaryAssetPath(DefaultPlayerId).IsValid() == true)
	{
		// Optional 번들(StartRegionDefinition)을 제외하고 Data 번들만으로 플레이어 정의를 로드해 비동기 ID 해석 검증
		if (TSharedPtr<FStreamableHandle> PlayerDataHandle = AssetManager->LoadPrimaryAssets({ DefaultPlayerId }, { DISAssetBundles::Data }); PlayerDataHandle.IsValid() == true)
		{
			PlayerDataHandle->WaitUntilComplete();
			if (const UBBMPlayerCharacterDefinition* DiskPlayerDef = Cast<UBBMPlayerCharacterDefinition>(AssetManager->GetPrimaryAssetObject(DefaultPlayerId)); DiskPlayerDef != nullptr)
			{
				const TSoftObjectPtr<UBBMRegionDefinition>& StartRegionRef = DiskPlayerDef->GetStartRegionDefinition();
				if (StartRegionRef.IsNull() == false)
				{
					const FPrimaryAssetId ResolvedRegionId = AssetManager->GetPrimaryAssetIdForPath(StartRegionRef.ToSoftObjectPath());
					TestTrue(TEXT("GetStartRegionDefinition 호출 후에도 Optional 시작 지역 에셋은 동기 로드되지 않아야 함"), StartRegionRef.Get() == nullptr);
					TestTrue(TEXT("미로드 상태에서 AssetManager->GetPrimaryAssetIdForPath로 시작 지역 PAD가 해석되어야 함"), ResolvedRegionId.IsValid());

					UGameInstance* InitGI = NewObject<UGameInstance>();
					UBBMGameDataSubsystem* InitGameDataSS = NewObject<UBBMGameDataSubsystem>(InitGI);
					FSubsystemCollection<UGameInstanceSubsystem> InitSubsystems;
					InitGameDataSS->Initialize(InitSubsystems);
					InitGameDataSS->ResetAndInitializeNewRun(DiskPlayerDef);

					if (const UBBMRunSaveGame* InitializedRun = InitGameDataSS->GetCurrentRunData(); InitializedRun != nullptr)
					{
						TestEqual(TEXT("ResetAndInitializeNewRun은 동기 로드 없이 CurrentRegionId를 설정해야 함"), InitializedRun->CurrentRegionId, ResolvedRegionId);
					}
					TestNull(TEXT("ResetAndInitializeNewRun 이후에도 StartRegionDefinition은 미로드 상태를 유지해야 함"), StartRegionRef.Get());
				}
			}
			PlayerDataHandle->CancelHandle();
		}

		UBBMRunSaveGame* ValidSave = NewObject<UBBMRunSaveGame>(GetTransientPackage());
		ValidSave->bHasActiveRun = true;
		ValidSave->PlayerCharacterId = DefaultPlayerId;
		ValidSave->CurrentRegionId = ForestRegionId;
		ValidSave->CurrentEncounterIndex = 4;
		ValidSave->RngSeed = 777;

		int32 PreparedCount = 0;
		const FDelegateHandle PreparedHandle = StageSubsystem->OnTransitionPreparedNative.AddLambda([&PreparedCount]()
		{
			++PreparedCount;
		});
		ON_SCOPE_EXIT
		{
			StageSubsystem->OnTransitionPreparedNative.Remove(PreparedHandle);
		};

		TestTrue(TEXT("유효한 저장 런 기반 ContinueSavedRun 전환 개시 성공"), StageSubsystem->ContinueSavedRun(ValidSave));
		FlushAsyncLoading();

		TestTrue(TEXT("프리로드 완료 후 Prepared 상태여야 함"), StageSubsystem->IsTransitionPrepared());
		TestEqual(TEXT("OnTransitionPreparedNative 1회 발송"), PreparedCount, 1);
		TestTrue(TEXT("ContinueSavedRun 전환 커밋 성공"), StageSubsystem->CommitTransition());
		TestNotNull(TEXT("커밋 후 CurrentRegion이 복원되어야 함"), StageSubsystem->GetCurrentRegion());
		if (StageSubsystem->GetCurrentRegion() != nullptr)
		{
			TestEqual(TEXT("복원된 지역 PrimaryAssetId 일치 검증"), StageSubsystem->GetCurrentRegion()->GetPrimaryAssetId(), ForestRegionId);

			// 다음 분기 지역들이 이전 프리로드에서 UI 번들로만 사전 로드되었는지 및 GetNextRegionOptions 전체 반환 검증
			const TArray<TSoftObjectPtr<UBBMRegionDefinition>> NextOptions = StageSubsystem->GetNextRegionOptions();
			TestEqual(TEXT("GetNextRegionOptions는 모든 NextPossibleRegions를 반환해야 함"),
				NextOptions.Num(), StageSubsystem->GetCurrentRegion()->GetNextPossibleRegions().Num());

			if (NextOptions.IsEmpty() == false)
			{
				TestTrue(TEXT("다음 분기 지역 UI 번들 프리로드 핸들이 유지되어야 함"), StageSubsystem->NextRegionsUIStreamableHandle.IsValid());
				for (const TSoftObjectPtr<UBBMRegionDefinition>& NextOption : NextOptions)
				{
					TestNotNull(TEXT("UI 번들 프리로드에 의해 다음 지역 DA가 LoadSynchronous 없이 .Get() 가능해야 함"), NextOption.Get());
				}
			}

			// 실제 미로드 디스크 아이템에 대한 AssetRegistry RarityTag 기반 비로드 추첨 검증 (UBBMEncounterSubsystem)
			TArray<TSoftObjectPtr<UBBMItemDefinition>> DiskItemPool;
			const TArray<EBBMItemPoolType> PoolTypesToScan = { EBBMItemPoolType::Hidden, EBBMItemPoolType::Drop, EBBMItemPoolType::External };
			for (const EBBMItemPoolType PoolType : PoolTypesToScan)
			{
				for (const TSoftObjectPtr<UBBMItemDefinition>& PoolItem : StageSubsystem->GetCurrentRegion()->GetItemPool(PoolType))
				{
					if (PoolItem.IsNull() == false && PoolItem.Get() == nullptr)
					{
						DiskItemPool.Add(PoolItem);
					}
				}
			}
			if (DiskItemPool.IsEmpty() == false)
			{
				FBBMStageScopedTestWorld DiskItemWorld;
				if (DiskItemWorld.World != nullptr)
				{
					if (UBBMEncounterSubsystem* DiskEncSS = DiskItemWorld.World->GetSubsystem<UBBMEncounterSubsystem>(); DiskEncSS != nullptr)
					{
						FRandomStream RarityTestStream(555);
						const TSoftObjectPtr<UBBMItemDefinition> PickedDiskItem = DiskEncSS->PickRandomItem(
							DiskItemPool,
							StageSubsystem->GetCurrentRegion()->GetEffectiveRarityWeights(),
							RarityTestStream
						);
						TestFalse(TEXT("AssetRegistry 기반 미로드 아이템 추첨 결과는 유효해야 함"), PickedDiskItem.IsNull());
						TestNull(TEXT("PickRandomItem 호출 후에도 디스크 아이템은 동기 로드되지 않아야 함"), PickedDiskItem.Get());
					}
				}
			}
		}
		TestNotNull(TEXT("커밋 후 ActivePlayerDefinition이 복원되어야 함"), StageSubsystem->GetActivePlayerDefinition());
		TestEqual(TEXT("복원된 만남 인덱스는 4여야 함"), StageSubsystem->GetCurrentEncounterIndex(), 4);
		TestEqual(TEXT("복원된 난수 시드는 777이어야 함"), StageSubsystem->GetStageRngSeed(), 777);
		TestEqual(TEXT("계획된 만남 5개 복구 검증"), StageSubsystem->GetPlannedEncounters().Num(), 5);
	}

	return true;
}

// 10. ABBMGameModeBase(Loading UI Open/Close+Commit 훅) 및 ABBMStageGameMode(OnTransitionFinishedNative 런 저장) 통합 검증
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FBBMGameModeStageHookAndSaveTest,
	"DIS.BBM.Stage.GameModeLoadingHookAndSaveDelegate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter
)

bool FBBMGameModeStageHookAndSaveTest::RunTest(const FString& Parameters)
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
	ABBMStageGameMode* StageGameMode = TestWorld->SpawnActor<ABBMStageGameMode>();
	TestNotNull(TEXT("테스트용 ABBMStageGameMode 스폰 성공"), StageGameMode);
	if (TestPC == nullptr || StageGameMode == nullptr)
	{
		return false;
	}

	StageGameMode->DispatchBeginPlay(true);

	UWorldUISubsystem* UISS = TestWorld->GetSubsystem<UWorldUISubsystem>();
	UBBMStageSubsystem* StageSS = TestGameInstance->GetSubsystem<UBBMStageSubsystem>();
	UBBMGameDataSubsystem* GameDataSS = TestGameInstance->GetSubsystem<UBBMGameDataSubsystem>();
	TestNotNull(TEXT("UWorldUISubsystem 획득 성공"), UISS);
	TestNotNull(TEXT("UBBMStageSubsystem 획득 성공"), StageSS);
	TestNotNull(TEXT("UBBMGameDataSubsystem 획득 성공"), GameDataSS);
	if (UISS == nullptr || StageSS == nullptr || GameDataSS == nullptr)
	{
		return false;
	}

	UBBMLoadingViewModel* LoadingVM = UISS->GetViewModelAs<UBBMLoadingViewModel>(TEXT("Loading"));
	TestNotNull(TEXT("Loading 뷰모델 자동 등록 검증"), LoadingVM);
	if (LoadingVM == nullptr)
	{
		return false;
	}

	TestFalse(TEXT("초기 LoadingVM IsOpen은 false여야 함"), LoadingVM->IsOpen());

	UBBMEncounterDefinition* CombatDef = NewObject<UBBMCombatEncounterDefinition>();
	UBBMEncounterDefinition* BossDef = NewObject<UBBMCombatEncounterDefinition>();
	CombatDef->EncounterType = EBBMEncounterType::Combat;
	BossDef->EncounterType = EBBMEncounterType::BossCombat;

	UBBMRegionDefinition* RegionA = NewObject<UBBMRegionDefinition>();
	RegionA->EncounterPools[0].EncountersPool.Add(Cast<UBBMCombatEncounterDefinition>(CombatDef));
	RegionA->BossEncountersPool.Add(Cast<UBBMCombatEncounterDefinition>(BossDef));

	UBBMPlayerCharacterDefinition* PlayerDef = NewObject<UBBMPlayerCharacterDefinition>();
	PlayerDef->StartRegionDefinition = RegionA;

	// 1. 외부에서 ResetAndInitializeNewRun 선행 후 StartNewRun 시 LoadingVM 자동 오픈/클로즈+커밋 연동 검증
	GameDataSS->ResetAndInitializeNewRun(PlayerDef);
	StageSS->IncrementTransitionPreparationDelay();
	TestTrue(TEXT("StartNewRun 개시 성공"), StageSS->StartNewRun(PlayerDef));
	TestTrue(TEXT("OnTransitionStarted에 의해 LoadingVM이 오픈되어야 함"), LoadingVM->IsOpen());
	TestTrue(TEXT("지연 카운트 유지 중에는 Pending 상태가 유지되어야 함"), StageSS->HasPendingTransition());

	// 지연 카운트 0 해제 -> OnTransitionPrepared -> LoadingVM->RequestToCloseWithAnim -> 콜백 CommitTransition
	StageSS->DecrementTransitionPreparationDelay();
	TestFalse(TEXT("커밋 후 Pending 전환이 완료되어야 함"), StageSS->HasPendingTransition());
	TestFalse(TEXT("준비 완료 후 LoadingVM 닫기 요청이 실행되어 IsOpen은 false여야 함"), LoadingVM->IsOpen());
	TestTrue(TEXT("CommitTransition에 의해 CurrentRegion이 RegionA로 확정되어야 함"), StageSS->GetCurrentRegion() == RegionA);
	TestEqual(TEXT("CommitTransition에 의해 CurrentEncounterIndex가 1로 확정되어야 함"), StageSS->GetCurrentEncounterIndex(), 1);

	// 2. 방 이동(1 -> 2) 후 OnTransitionFinishedNative 수신 시 ABBMStageGameMode가 런 데이터를 추출·저장하는지 검증
	TestTrue(TEXT("RegionA 2번 만남 전환 시작"), StageSS->AdvanceToNextEncounter());
	TestEqual(TEXT("LoadingVM 클로즈 콜백으로 2번 만남 커밋 완료"), StageSS->GetCurrentEncounterIndex(), 2);

	StageSS->OnTransitionFinishedNative.Broadcast();
	const UBBMRunSaveGame* SavedRun = GameDataSS->GetCurrentRunData();
	TestNotNull(TEXT("런 세이브 데이터 유효성 검증"), SavedRun);
	if (SavedRun != nullptr)
	{
		TestEqual(TEXT("OnTransitionFinishedNative 수신 후 세이브된 EncounterIndex는 2여야 함"), SavedRun->CurrentEncounterIndex, 2);
		TestEqual(TEXT("OnTransitionFinishedNative 수신 후 세이브된 RegionId가 일치해야 함"), SavedRun->CurrentRegionId, RegionA->GetPrimaryAssetId());
		TestEqual(TEXT("OnTransitionFinishedNative 수신 후 세이브된 PlannedEncounters 수량이 일치해야 함"), SavedRun->SavedPlannedEncounters.Num(), 5);
		TestEqual(TEXT("OnTransitionFinishedNative 수신 후 세이브된 RngSeed가 일치해야 함"), SavedRun->RngSeed, StageSS->GetStageRngSeed());
	}

	return true;
}

// 10. UBBMStageSubsystem::ApplyCurrentEncounterToLevel -> UBBMEncounterSubsystem 카메라 이동 및 보물/이벤트/전투 스폰 검증
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FBBMEncounterSubsystemAndCameraSetupTest,
	"DIS.BBM.Stage.EncounterSubsystemAndCameraSetup",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter
)

bool FBBMEncounterSubsystemAndCameraSetupTest::RunTest(const FString& Parameters)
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

	APlayerController* PlayerController = TestWorld->SpawnActor<APlayerController>();
	APawn* CameraPawn = TestWorld->SpawnActor<APawn>();
	TestNotNull(TEXT("PlayerController 스폰 성공"), PlayerController);
	TestNotNull(TEXT("카메라 폰 스폰 성공"), CameraPawn);
	if (PlayerController == nullptr || CameraPawn == nullptr)
	{
		return false;
	}
	CameraPawn->SetRootComponent(NewObject<USceneComponent>(CameraPawn));
	PlayerController->Possess(CameraPawn);

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	const FVector ExpectedCamLoc(1100.0f, -500.0f, 300.0f);
	const FVector ExpectedStartLoc(2200.0f, 300.0f, 50.0f);
	AActor* MainCamActor = TestWorld->SpawnActor<AActor>(AActor::StaticClass(), FTransform(FRotator::ZeroRotator, ExpectedCamLoc), SpawnParams);
	AActor* RoomStartActor = TestWorld->SpawnActor<AActor>(AActor::StaticClass(), FTransform(FRotator::ZeroRotator, ExpectedStartLoc), SpawnParams);
	if (MainCamActor != nullptr)
	{
		MainCamActor->SetRootComponent(NewObject<USceneComponent>(MainCamActor));
		MainCamActor->SetActorLocation(ExpectedCamLoc);
	}
	if (RoomStartActor != nullptr)
	{
		RoomStartActor->SetRootComponent(NewObject<USceneComponent>(RoomStartActor));
		RoomStartActor->SetActorLocation(ExpectedStartLoc);
	}

	const FName SharedSpawnKey(TEXT("StageRoomKey"));
	ABBMWorldSettings* BBMWorldSettings = TestWorld->SpawnActor<ABBMWorldSettings>(ABBMWorldSettings::StaticClass(), FTransform::Identity, SpawnParams);
	TestNotNull(TEXT("ABBMWorldSettings 스폰 성공"), BBMWorldSettings);
	if (BBMWorldSettings != nullptr && TestWorld->PersistentLevel != nullptr)
	{
		TestWorld->PersistentLevel->SetWorldSettings(BBMWorldSettings);
		BBMWorldSettings->SetSpawnSetting(SharedSpawnKey, FBBMRoomSpawnSetting(MainCamActor, RoomStartActor));
	}

	UBBMChestDefinition* ChestDef = NewObject<UBBMChestDefinition>();
	UBBMTreasureEncounterDefinition* TreasureDef = NewObject<UBBMTreasureEncounterDefinition>();
	TreasureDef->EncounterType = EBBMEncounterType::Treasure;
	TreasureDef->SpawnSettingKey = SharedSpawnKey;
	TreasureDef->RailActorDefinitions.Add(ChestDef);

	UBBMCombatEncounterDefinition* BossDef = NewObject<UBBMCombatEncounterDefinition>();
	BossDef->EncounterType = EBBMEncounterType::BossCombat;
	BossDef->SpawnSettingKey = SharedSpawnKey;

	UBBMRegionDefinition* Region = NewObject<UBBMRegionDefinition>();
	Region->EncounterPools[0].TypeWeight = 0.0f;
	Region->EncounterPools[1].TypeWeight = 0.0f;
	Region->EncounterPools[2].TypeWeight = 1.0f;
	Region->EncounterPools[2].EncountersPool.Add(TreasureDef);
	Region->BossEncountersPool.Add(BossDef);

	UBBMPlayerCharacterDefinition* PlayerDef = NewObject<UBBMPlayerCharacterDefinition>();
	PlayerDef->StartRegionDefinition = Region;

	UBBMStageSubsystem* StageSS = TestGameInstance->GetSubsystem<UBBMStageSubsystem>();
	UBBMEncounterSubsystem* EncounterSS = TestWorld->GetSubsystem<UBBMEncounterSubsystem>();
	TestNotNull(TEXT("UBBMStageSubsystem 획득 성공"), StageSS);
	TestNotNull(TEXT("UBBMEncounterSubsystem 획득 성공"), EncounterSS);
	if (StageSS == nullptr || EncounterSS == nullptr)
	{
		return false;
	}

	TestTrue(TEXT("StartNewRun 개시 성공"), StageSS->StartNewRun(PlayerDef));
	TestTrue(TEXT("CommitTransition 실행 성공"), StageSS->CommitTransition());

	// ApplyCurrentEncounterToLevel(void) -> SetupEncounter 내부 카메라 이동 및 기준점 스폰 검증
	TestEqual(TEXT("CameraPawn이 MainCameraPoint 위치로 이동되어야 함"), CameraPawn->GetActorLocation(), ExpectedCamLoc);
	TestNotNull(TEXT("EncounterSubsystem ActiveTileMapActor 스폰 검증"), EncounterSS->GetActiveTileMapActor());
	if (EncounterSS->GetActiveTileMapActor() != nullptr)
	{
		TestEqual(TEXT("TileMapActor가 RoomStartPoint 위치에 배치되어야 함"), EncounterSS->GetActiveTileMapActor()->GetActorLocation(), ExpectedStartLoc);
		AActor* SpawnedChest = EncounterSS->GetActiveTileMapActor()->GetFrontlineActor(EBBMCombatLane::EnemyLane);
		TestNotNull(TEXT("보물 만남 시 보물 상자가 EnemyLane 최전방에 배치되어야 함"), SpawnedChest);
		if (SpawnedChest != nullptr)
		{
			TestEqual(TEXT("보물 상자의 LaneIndex == 0"), IBBMRailActorInterface::Execute_GetLaneIndex(SpawnedChest), 0);
		}
	}

	// Event 인카운터(NPC 스폰) 및 CurrentRuntimeEncounter 소유/초기화 검증
	UBBMEventNpcDefinition* EventNpcDef = NewObject<UBBMEventNpcDefinition>();
	UBBMEventEncounterDefinition* EventDef = NewObject<UBBMEventEncounterDefinition>();
	EventDef->EncounterType = EBBMEncounterType::Event;
	EventDef->SpawnSettingKey = SharedSpawnKey;
	EventDef->RailActorDefinitions.Add(EventNpcDef);

	const FBBMPlannedEncounter EventPlannedEncounter(EventDef, 2026);
	TestTrue(TEXT("Event 인카운터 SetupEncounter 성공 검증"), EncounterSS->SetupEncounter(Region, EventPlannedEncounter, nullptr));
	const FBBMRuntimeEventEncounterData* EventRuntimeData = EncounterSS->GetCurrentRuntimeEncounterDataAs<FBBMRuntimeEventEncounterData>();
	TestNotNull(TEXT("SetupEncounter 후 Event 파생 CurrentRuntimeEncounter가 생성되어야 함"), EventRuntimeData);
	if (EventRuntimeData != nullptr)
	{
		TestEqual(TEXT("CurrentRuntimeEncounter 보상 시드 초기화 검증"), EventRuntimeData->RewardRandomStream.GetInitialSeed(), 2026);
	}
	if (EncounterSS->GetActiveTileMapActor() != nullptr)
	{
		AActor* SpawnedNpc = EncounterSS->GetActiveTileMapActor()->GetFrontlineActor(EBBMCombatLane::EnemyLane);
		TestNotNull(TEXT("이벤트 만남 시 NPC가 EnemyLane 최전방에 배치되어야 함"), SpawnedNpc);
	}

	// CurrentRegionDefinition 선행 보관 및 RequestRandomItemsAsync 검증
	TestTrue(TEXT("SetupEncounter 후 CurrentRegionDefinition이 설정되어야 함"), EncounterSS->GetCurrentRegionDefinition() == Region);
	UBBMItemDefinition* HiddenItem = NewObject<UBBMItemDefinition>();
	HiddenItem->RarityTag = BBMItemRarityTags::Item_Rarity_Common;
	UBBMItemDefinition* OverrideItem = NewObject<UBBMItemDefinition>();
	OverrideItem->RarityTag = BBMItemRarityTags::Item_Rarity_Common;
	Region->ItemPools[0].Items.Add(HiddenItem);

	UBBMItemDefinition* CallbackDefaultItem = nullptr;
	FBBMItemPoolOverride EmptyOverride;
	EncounterSS->RequestRandomItemAsync(EncounterSS, EBBMItemPoolType::Hidden, EmptyOverride, [&CallbackDefaultItem](UBBMItemDefinition* InItem)
	{
		CallbackDefaultItem = InItem;
	});
	TestEqual(TEXT("오버라이드 비활성 시 지역 ItemPools(Hidden)에서 추첨·로드되어야 함"), CallbackDefaultItem, HiddenItem);

	UBBMItemDefinition* CallbackOverrideItem = nullptr;
	FBBMItemPoolOverride ActiveOverride;
	ActiveOverride.bOverrideItemPool = true;
	ActiveOverride.ItemPool.Add(OverrideItem);
	EncounterSS->RequestRandomItemAsync(EncounterSS, EBBMItemPoolType::Hidden, ActiveOverride, [&CallbackOverrideItem](UBBMItemDefinition* InItem)
	{
		CallbackOverrideItem = InItem;
	});
	TestEqual(TEXT("오버라이드 활성 시 커스텀 ItemPool에서 추첨·로드되어야 함"), CallbackOverrideItem, OverrideItem);

	EncounterSS->ClearCurrentEncounter();
	TestNull(TEXT("ClearCurrentEncounter 후 CurrentRegionDefinition이 초기화되어야 함"), EncounterSS->GetCurrentRegionDefinition());
	TestNull(TEXT("ClearCurrentEncounter 후 CurrentRuntimeEncounter가 초기화되어야 함"), EncounterSS->GetCurrentRuntimeEncounterData());
	TestEqual(TEXT("ClearCurrentEncounter 후 ActiveItemStreamableHandles가 비워져야 함"), EncounterSS->ActiveItemStreamableHandles.Num(), 0);
	TestFalse(TEXT("EncounterDefinition 미지정 계획 엔트리 전달 시 SetupEncounter는 false를 반환해야 함"), EncounterSS->SetupEncounter(Region, FBBMPlannedEncounter(), nullptr));

	return true;
}

// 11. UBBMEncounterDefinition 슬롯 상한 및 파생별 필수 레일 액터 타입 IsDataValid 검증
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FBBMEncounterDataValidationTest,
	"DIS.BBM.Stage.EncounterDataValidation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter
)

bool FBBMEncounterDataValidationTest::RunTest(const FString& Parameters)
{
#if WITH_EDITOR
	UBBMAICombatantDefinition* AIDef = NewObject<UBBMAICombatantDefinition>();
	UBBMChestDefinition* ChestDef = NewObject<UBBMChestDefinition>();
	UBBMEventNpcDefinition* EventNpcDef = NewObject<UBBMEventNpcDefinition>();

	// 1. 전투 만남 검증 (필수 AI 전투원 0개 시 Invalid, 정상 추가 시 Valid, 타 타입 혼입 시 Warning)
	UBBMCombatEncounterDefinition* CombatDef = NewObject<UBBMCombatEncounterDefinition>();
	{
		FDataValidationContext EmptyCtx;
		TestEqual(TEXT("AI 전투원이 없는 CombatEncounter는 Invalid여야 함"), CombatDef->IsDataValid(EmptyCtx), EDataValidationResult::Invalid);

		CombatDef->RailActorDefinitions.Add(AIDef);
		FDataValidationContext ValidCtx;
		TestEqual(TEXT("AI 전투원 1명 포함 CombatEncounter는 Valid여야 함"), CombatDef->IsDataValid(ValidCtx), EDataValidationResult::Valid);
		TestEqual(TEXT("정상 CombatEncounter 에러 0건"), ValidCtx.GetNumErrors(), 0);

		CombatDef->RailActorDefinitions.Add(ChestDef);
		FDataValidationContext MixedCtx;
		TestEqual(TEXT("AI 전투원 + 상자 혼합 시 Valid이되 경고 발생"), CombatDef->IsDataValid(MixedCtx), EDataValidationResult::Valid);
		TestTrue(TEXT("혼입 경고 1건 이상"), MixedCtx.GetNumWarnings() > 0);
	}

	// 2. 상대 레인 최대 슬롯 초과 및 Null 항목 검증 (기본 EnemySlots = 3 -> 4개 배치 시 Invalid)
	{
		UBBMCombatEncounterDefinition* ExceedDef = NewObject<UBBMCombatEncounterDefinition>();
		ExceedDef->RailActorDefinitions.Add(AIDef);
		ExceedDef->RailActorDefinitions.Add(AIDef);
		ExceedDef->RailActorDefinitions.Add(AIDef);
		ExceedDef->RailActorDefinitions.Add(AIDef);
		FDataValidationContext ExceedCtx;
		TestEqual(TEXT("상대 레인 최대 슬롯(3) 초과 시 Invalid여야 함"), ExceedDef->IsDataValid(ExceedCtx), EDataValidationResult::Invalid);

		UBBMCombatEncounterDefinition* NullSlotDef = NewObject<UBBMCombatEncounterDefinition>();
		NullSlotDef->RailActorDefinitions.Add(AIDef);
		NullSlotDef->RailActorDefinitions.Add(nullptr);
		FDataValidationContext NullCtx;
		TestEqual(TEXT("빈 RailActorDefinitions 슬롯 포함 시 Invalid여야 함"), NullSlotDef->IsDataValid(NullCtx), EDataValidationResult::Invalid);
	}

	// 3. 보물 만남 검증
	UBBMTreasureEncounterDefinition* TreasureDef = NewObject<UBBMTreasureEncounterDefinition>();
	{
		FDataValidationContext InvalidCtx;
		TestEqual(TEXT("ChestDefinition 부재 시 TreasureEncounter는 Invalid여야 함"), TreasureDef->IsDataValid(InvalidCtx), EDataValidationResult::Invalid);

		TreasureDef->RailActorDefinitions.Add(ChestDef);
		FDataValidationContext ValidCtx;
		TestEqual(TEXT("ChestDefinition 포함 시 TreasureEncounter는 Valid여야 함"), TreasureDef->IsDataValid(ValidCtx), EDataValidationResult::Valid);
	}

	// 4. 이벤트 만남 검증
	UBBMEventEncounterDefinition* EventDef = NewObject<UBBMEventEncounterDefinition>();
	{
		FDataValidationContext InvalidCtx;
		TestEqual(TEXT("EventNpcDefinition 부재 시 EventEncounter는 Invalid여야 함"), EventDef->IsDataValid(InvalidCtx), EDataValidationResult::Invalid);

		EventDef->RailActorDefinitions.Add(EventNpcDef);
		FDataValidationContext ValidCtx;
		TestEqual(TEXT("EventNpcDefinition 포함 시 EventEncounter는 Valid여야 함"), EventDef->IsDataValid(ValidCtx), EDataValidationResult::Valid);
	}

	// 5. UBBMRegionDefinition IsDataValid (BossCombat 키 혼입 / 중복 키 / Null 항목 / 타입 불일치) 및 ItemPoolOverride 검증
	{
		UBBMRegionDefinition* ValidRegion = NewObject<UBBMRegionDefinition>();
		TestEqual(TEXT("기본 생성된 Region의 3대 인카운터 풀 및 3대 아이템 풀 구성은 Valid여야 함"), ValidRegion->EncounterPools.Num(), 3);
		TestEqual(TEXT("기본 생성된 Region의 ItemPools 수량은 3개여야 함"), ValidRegion->ItemPools.Num(), 3);

		FDataValidationContext RegionValidCtx;
		TestEqual(TEXT("기본 빈 풀 Region IsDataValid == Valid"), ValidRegion->IsDataValid(RegionValidCtx), EDataValidationResult::Valid);

		UBBMRegionDefinition* BossInArrayRegion = NewObject<UBBMRegionDefinition>();
		BossInArrayRegion->EncounterPools[0].EncounterType = EBBMEncounterType::BossCombat;
		FDataValidationContext BossCtx;
		TestEqual(TEXT("EncounterPools에 BossCombat 포함 시 Invalid여야 함"), BossInArrayRegion->IsDataValid(BossCtx), EDataValidationResult::Invalid);

		UBBMRegionDefinition* DuplicateKeyRegion = NewObject<UBBMRegionDefinition>();
		DuplicateKeyRegion->EncounterPools[1].EncounterType = EBBMEncounterType::Combat;
		DuplicateKeyRegion->ItemPools[1].ItemPoolType = EBBMItemPoolType::Hidden;
		FDataValidationContext DupCtx;
		TestEqual(TEXT("중복 EncounterType / ItemPoolType 포함 시 Invalid여야 함"), DuplicateKeyRegion->IsDataValid(DupCtx), EDataValidationResult::Invalid);

		UBBMRegionDefinition* NullEntryRegion = NewObject<UBBMRegionDefinition>();
		NullEntryRegion->ItemPools[0].Items.Add(nullptr);
		FDataValidationContext NullItemCtx;
		TestEqual(TEXT("ItemPools에 nullptr 항목 포함 시 Invalid여야 함"), NullEntryRegion->IsDataValid(NullItemCtx), EDataValidationResult::Invalid);

		UBBMRegionDefinition* MismatchRegion = NewObject<UBBMRegionDefinition>();
		MismatchRegion->EncounterPools[0].EncountersPool.Add(TreasureDef);
		FDataValidationContext MismatchCtx;
		TestEqual(TEXT("다른 타입 인카운터 혼입은 Warning과 함께 Valid를 유지해야 함"), MismatchRegion->IsDataValid(MismatchCtx), EDataValidationResult::Valid);
		TestTrue(TEXT("혼입 경고 1건 이상"), MismatchCtx.GetNumWarnings() > 0);
	}
#endif

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
