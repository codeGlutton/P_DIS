/*****************************************************************//**
 * @file   BBMGlobalSettings.h
 * @brief  BBM 전역 개발자 환경설정(오디오·전투 팀·크레딧 등) 정의
 * @details Project Settings의 Game -> BBM Global Settings에서 오디오 믹스/클래스, 팀 태도 매핑, 크레딧 목록 등을 통합 관리함
 * @date   2026-11-15
 *********************************************************************/

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Global/BBMGlobalTypes.h"
#include "Combat/Team/BBMTeamTypes.h"
#include "UI/BBMUITypes.h"
#include "BBMGlobalSettings.generated.h"

/* 독립 전방 선언 */
class USoundMix;
class USoundClass;
class UInputMappingContext;
class UInputAction;

/**
 * BBM 프로젝트의 전역 개발자 환경설정 통합 클래스
 */
UCLASS(Config = Game, defaultconfig, meta = (DisplayName = "BBM Global Settings"))
class BBM_API UBBMGlobalSettings : public UDeveloperSettings
{
	GENERATED_BODY()

	/* 생성자 및 UDeveloperSettings 인터페이스 */
public:
	UBBMGlobalSettings(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual FName GetCategoryName() const override;
	virtual FName GetSectionName() const override;

	/* FGenericTeamId 태도 해결 솔버 (Static Attitude Solver) */
public:
	/* 두 팀 식별자 간의 상호 태도(Friendly, Hostile, Neutral) 판정 */
	static ETeamAttitude::Type GetAttitude(FGenericTeamId OwnId, FGenericTeamId OtherId);

	/* 전투 비트 및 전장 타일 설정 접근자 */
public:
	/* 프로젝트 설정 기준 1턴 최대 비트 수 반환 (안전 최솟값 1 보정) */
	UFUNCTION(Category = "Combat|Beat", BlueprintCallable, BlueprintPure)
	static int32 GetMaxBeatsPerTurn();

	/* 프로젝트 설정 기준 1비트 당 연출 시간(초) 반환 (안전 최솟값 0.1초 보정) */
	UFUNCTION(Category = "Combat|Beat", BlueprintCallable, BlueprintPure)
	static float GetBeatDurationSeconds();

	/* 1비트 내 4대 비주얼 연출 윈도우 1개당 시간(초) 반환 (BeatDurationSeconds / 4.0f) */
	UFUNCTION(Category = "Combat|Beat", BlueprintCallable, BlueprintPure)
	static float GetVisualWindowDurationSeconds();

	/* 최대 비트 수 대비 물리 전장 타일 배수 반환 (안전 최솟값 1 보정) */
	UFUNCTION(Category = "Combat|Arena", BlueprintCallable, BlueprintPure)
	static int32 GetArenaTilesPerBeatMultiplier();

	/* 총 물리 1D 전장 타일 수 반환 (MaxBeatsPerTurn * ArenaTilesPerBeatMultiplier) */
	UFUNCTION(Category = "Combat|Arena", BlueprintCallable, BlueprintPure)
	static int32 GetTotalArenaTileCount();

	/**
	 * 총 물리 타일 수 한도 내에서 보정된 전장 레이아웃 칸 수(총 타일, 아군 슬롯, 중앙 제한 칸, 적군 슬롯) 산출
	 * @param OutTotalTiles 전체 물리 타일 수
	 * @param OutAllySlots 좌측 아군 진영 슬롯 수
	 * @param OutCenterReservedTiles 중앙 제한(완충) 영역 타일 수
	 * @param OutEnemySlots 우측 적군 진영 슬롯 수
	 */
	UFUNCTION(Category = "Combat|Arena", BlueprintCallable, BlueprintPure)
	static void GetArenaLayoutCounts(int32& OutTotalTiles, int32& OutAllySlots, int32& OutCenterReservedTiles, int32& OutEnemySlots);

	/**
	 * 특정 비트 인덱스 진행 시 우→좌 누적 점등되어야 할 물리 타일 인덱스 범위 [OutStartTileIndex, OutEndTileIndex] 계산
	 * @param InBeatIndex 현재 진행 비트 인덱스 (0-based)
	 * @param OutStartTileIndex 누적 점등 시작 타일 인덱스 (좌측 경계)
	 * @param OutEndTileIndex 누적 점등 끝 타일 인덱스 (우측 끝)
	 * @return 유효한 비트 인덱스여부 (범위 외 시 false)
	 */
	UFUNCTION(Category = "Combat|Arena", BlueprintCallable, BlueprintPure)
	static bool GetCumulativeLitTileRangeForBeat(int32 InBeatIndex, int32& OutStartTileIndex, int32& OutEndTileIndex);

	/* 오디오 설정 */
public:
	/* 옵션 볼륨 오버라이드 적용 대상 전역 사운드 믹스 */
	UPROPERTY(Category = "Audio", EditAnywhere, BlueprintReadOnly, Config)
	TSoftObjectPtr<USoundMix> UserSettingsSoundMix;

	/* 전체 마스터 볼륨 제어용 루트 사운드 클래스 */
	UPROPERTY(Category = "Audio", EditAnywhere, BlueprintReadOnly, Config)
	TSoftObjectPtr<USoundClass> MasterSoundClass;

	/* 배경음악(BGM) 볼륨 제어용 사운드 클래스 */
	UPROPERTY(Category = "Audio", EditAnywhere, BlueprintReadOnly, Config)
	TSoftObjectPtr<USoundClass> BGMSoundClass;

	/* 효과음(SFX) 볼륨 제어용 사운드 클래스 */
	UPROPERTY(Category = "Audio", EditAnywhere, BlueprintReadOnly, Config)
	TSoftObjectPtr<USoundClass> SFXSoundClass;

	/* 다이얼로그/음성 볼륨 제어용 사운드 클래스 */
	UPROPERTY(Category = "Audio", EditAnywhere, BlueprintReadOnly, Config)
	TSoftObjectPtr<USoundClass> DialogueSoundClass;

	/* 전투 및 팀 설정 */
public:
	/* 1턴을 구성하는 최대 비트 수 (기본값: 4비트) */
	UPROPERTY(Category = "Combat|Beat", EditAnywhere, BlueprintReadOnly, Config, meta = (ClampMin = "1"))
	int32 MaxBeatsPerTurn;

	/* 시뮬레이션 연출 시 1비트 재생에 소요되는 시간 (초 단위, 기본값: 2.0초 -> 4개 윈도우 각 0.5초) */
	UPROPERTY(Category = "Combat|Beat", EditAnywhere, BlueprintReadOnly, Config, meta = (ClampMin = "0.1"))
	float BeatDurationSeconds;

	/* 최대 비트 수 대비 물리 1D 전장 타일 배수 (최소 1배, 최대 제한 없음 / 기본값: 2배 -> 4비트 기준 8타일) */
	UPROPERTY(Category = "Combat|Arena", EditAnywhere, BlueprintReadOnly, Config, meta = (ClampMin = "1"))
	int32 ArenaTilesPerBeatMultiplier;

	/* 아군과 적군 사이에 비워둘 중앙 제한 영역 타일 칸 수 (타일 최대 칸수 한도 내 Min 보정 적용 / 기본값: 2칸) */
	UPROPERTY(Category = "Combat|Arena", EditAnywhere, BlueprintReadOnly, Config, meta = (ClampMin = "0"))
	int32 CenterReservedTileCount;

	/* 팀별 상호 태도 매핑 관계 */
	UPROPERTY(Category = "Combat|Team", EditAnywhere, BlueprintReadOnly, Config)
	TMap<EBBMTeamType, FBBMTeamRelation> TeamRelations;

	/* 입력 설정 */
public:
	/* 런타임 복제 및 키 리매핑 대상 기본 Input Mapping Context */
	UPROPERTY(Category = "Input", EditAnywhere, BlueprintReadOnly, Config)
	TSoftObjectPtr<UInputMappingContext> DefaultInputMappingContext;

	/* Shift·Alt·Ctrl 모디파이어 판정용 전용 Input Mapping Context (비복제 등록) */
	UPROPERTY(Category = "Input", EditAnywhere, BlueprintReadOnly, Config)
	TSoftObjectPtr<UInputMappingContext> ModifierInputMappingContext;

	/* Chord Trigger Shift 조합 판정용 Input Action */
	UPROPERTY(Category = "Input", EditAnywhere, BlueprintReadOnly, Config)
	TSoftObjectPtr<UInputAction> ShiftChordAction;

	/* Chord Trigger Ctrl 조합 판정용 Input Action */
	UPROPERTY(Category = "Input", EditAnywhere, BlueprintReadOnly, Config)
	TSoftObjectPtr<UInputAction> CtrlChordAction;

	/* Chord Trigger Alt 조합 판정용 Input Action */
	UPROPERTY(Category = "Input", EditAnywhere, BlueprintReadOnly, Config)
	TSoftObjectPtr<UInputAction> AltChordAction;

	/* 환경설정 선택 옵션 목록 (배열 순서가 UI 표시 순서를 결정함) */
public:
	/* 크레딧 화면에 순서대로 표시할 카테고리별 크레딧 항목 목록 */
	UPROPERTY(Category = "Settings|Credits", EditAnywhere, BlueprintReadOnly, Config)
	TArray<FBBMCreditCategory> CreditCategories;

	/* 선택 가능한 언어 옵션 목록 */
	UPROPERTY(Category = "Settings|Options", EditAnywhere, BlueprintReadOnly, Config)
	TArray<FBBMStringSelectionData> LanguageOptions;

	/* 선택 가능한 창 모드 옵션 목록 */
	UPROPERTY(Category = "Settings|Options", EditAnywhere, BlueprintReadOnly, Config)
	TArray<FBBMWindowModeSelectionData> WindowModeOptions;

	/* 선택 가능한 화면 해상도 옵션 목록 */
	UPROPERTY(Category = "Settings|Options", EditAnywhere, BlueprintReadOnly, Config)
	TArray<FBBMIntPointSelectionData> ScreenResolutionOptions;
};
