/*****************************************************************//**
 * @file   BBMEncounterDefinition.cpp
 * @brief  BBM(비트 배낭 상인) 만남(Encounter) 정적 정의 데이터 에셋 클래스 계층 구현
 * @date   2026-11-03
 *********************************************************************/

#include "Stage/BBMEncounterDefinition.h"
#include "Stage/BBMRailActorDefinition.h"
#include "Stage/BBMChestDefinition.h"
#include "Stage/BBMEventNpcDefinition.h"
#include "Combat/Pawn/BBMAICombatantDefinition.h"
#include "Global/BBMGlobalSettings.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "UBBMEncounterDefinition"

#if WITH_EDITOR
namespace
{
	/* 파생 Encounter 정의 에셋이 요구하는 레일 액터 정의 타입 존재 여부 및 타 타입 혼입을 공통 검증함 */
	EDataValidationResult ValidateRequiredRailActorDefinitions(
		const UBBMEncounterDefinition* InEncounterDef,
		FDataValidationContext& InOutContext,
		const UClass* InRequiredClass,
		const FText& InRequiredTypeName,
		EDataValidationResult InBaseResult
	)
	{
		EDataValidationResult Result = InBaseResult;
		if (InEncounterDef == nullptr || InRequiredClass == nullptr)
		{
			return Result;
		}

		int32 MatchingCount = 0;
		const TArray<TSoftObjectPtr<UBBMRailActorDefinition>>& Definitions = InEncounterDef->GetRailActorDefinitions();
		for (int32 Index = 0; Index < Definitions.Num(); ++Index)
		{
			const TSoftObjectPtr<UBBMRailActorDefinition>& DefPtr = Definitions[Index];
			if (DefPtr.IsNull() == true)
			{
				continue;
			}

			const UBBMRailActorDefinition* LoadedDef = DefPtr.LoadSynchronous();
			if (LoadedDef == nullptr)
			{
				InOutContext.AddError(FText::Format(
					LOCTEXT("EncounterRailActorLoadFailed", "만남 정의 '{0}'의 RailActorDefinitions[{1}] 에셋을 로드할 수 없습니다."),
					FText::FromName(InEncounterDef->GetFName()),
					FText::AsNumber(Index)
				));
				Result = EDataValidationResult::Invalid;
				continue;
			}

			if (LoadedDef->IsA(InRequiredClass) == true)
			{
				++MatchingCount;
			}
			else
			{
				InOutContext.AddWarning(FText::Format(
					LOCTEXT("EncounterRailActorTypeMismatchWarning", "만남 정의 '{0}'의 RailActorDefinitions[{1}]('{2}')는 권장 타입({3})과 다릅니다."),
					FText::FromName(InEncounterDef->GetFName()),
					FText::AsNumber(Index),
					FText::FromName(LoadedDef->GetFName()),
					InRequiredTypeName
				));
			}
		}

		if (MatchingCount <= 0)
		{
			InOutContext.AddError(FText::Format(
				LOCTEXT("EncounterMissingRequiredTypeError", "만남 정의 '{0}'은 최소 1개 이상의 '{1}' 정의를 포함해야 합니다."),
				FText::FromName(InEncounterDef->GetFName()),
				InRequiredTypeName
			));
			Result = EDataValidationResult::Invalid;
		}

		if (InOutContext.GetNumErrors() == 0 && Result == EDataValidationResult::NotValidated)
		{
			Result = EDataValidationResult::Valid;
		}

		return Result;
	}
}
#endif

/* UBBMEncounterDefinition 베이스 클래스 구현 */
UBBMEncounterDefinition::UBBMEncounterDefinition() :
	EncounterType(EBBMEncounterType::Combat),
	SpawnSettingKey(NAME_None),
	DisplayName(LOCTEXT("DefaultDisplayName", "기본 만남"))
{
}

FPrimaryAssetId UBBMEncounterDefinition::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(BBMPrimaryAssetTypes::Encounter, GetFName());
}

#if WITH_EDITOR
EDataValidationResult UBBMEncounterDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);

	int32 TotalTiles = 0;
	int32 AllySlots = 0;
	int32 CenterReserved = 0;
	int32 EnemySlots = 0;
	UBBMGlobalSettings::GetArenaLayoutCounts(TotalTiles, AllySlots, CenterReserved, EnemySlots);

	if (RailActorDefinitions.Num() > EnemySlots)
	{
		Context.AddError(FText::Format(
			LOCTEXT("EncounterRailActorExceedsSlotsError", "만남 정의 '{0}'의 배치 수({1})가 상대 레인 최대 슬롯 수({2})를 초과합니다."),
			FText::FromName(GetFName()),
			FText::AsNumber(RailActorDefinitions.Num()),
			FText::AsNumber(EnemySlots)
		));
		Result = EDataValidationResult::Invalid;
	}

	for (int32 Index = 0; Index < RailActorDefinitions.Num(); ++Index)
	{
		if (RailActorDefinitions[Index].IsNull() == true)
		{
			Context.AddError(FText::Format(
				LOCTEXT("EncounterNullRailActorError", "만남 정의 '{0}'의 RailActorDefinitions[{1}] 항목이 비어 있습니다."),
				FText::FromName(GetFName()),
				FText::AsNumber(Index)
			));
			Result = EDataValidationResult::Invalid;
		}
	}

	if (Context.GetNumErrors() == 0 && Result == EDataValidationResult::NotValidated)
	{
		Result = EDataValidationResult::Valid;
	}

	return Result;
}
#endif

EBBMEncounterType UBBMEncounterDefinition::GetEncounterType() const
{
	return EncounterType;
}

const FName& UBBMEncounterDefinition::GetSpawnSettingKey() const
{
	return SpawnSettingKey;
}

const FText& UBBMEncounterDefinition::GetDisplayName() const
{
	return DisplayName;
}

const TArray<TSoftObjectPtr<UBBMRailActorDefinition>>& UBBMEncounterDefinition::GetRailActorDefinitions() const
{
	return RailActorDefinitions;
}

/* UBBMCombatEncounterDefinition 전투 파생 클래스 구현 */
UBBMCombatEncounterDefinition::UBBMCombatEncounterDefinition()
{
	EncounterType = EBBMEncounterType::Combat;
	DisplayName = LOCTEXT("CombatDisplayName", "전투 만남");
}

#if WITH_EDITOR
EDataValidationResult UBBMCombatEncounterDefinition::IsDataValid(FDataValidationContext& Context) const
{
	const EDataValidationResult BaseResult = Super::IsDataValid(Context);
	return ValidateRequiredRailActorDefinitions(
		this,
		Context,
		UBBMAICombatantDefinition::StaticClass(),
		LOCTEXT("RequiredAICombatantType", "AI 전투원 정의(UBBMAICombatantDefinition)"),
		BaseResult
	);
}
#endif

/* UBBMTreasureEncounterDefinition 보물 파생 클래스 구현 */
UBBMTreasureEncounterDefinition::UBBMTreasureEncounterDefinition()
{
	EncounterType = EBBMEncounterType::Treasure;
	DisplayName = LOCTEXT("TreasureDisplayName", "보물 만남");
}

#if WITH_EDITOR
EDataValidationResult UBBMTreasureEncounterDefinition::IsDataValid(FDataValidationContext& Context) const
{
	const EDataValidationResult BaseResult = Super::IsDataValid(Context);
	return ValidateRequiredRailActorDefinitions(
		this,
		Context,
		UBBMChestDefinition::StaticClass(),
		LOCTEXT("RequiredChestType", "보물 상자 정의(UBBMChestDefinition)"),
		BaseResult
	);
}
#endif

/* UBBMEventEncounterDefinition 사람/모험가 조우 파생 클래스 구현 */
UBBMEventEncounterDefinition::UBBMEventEncounterDefinition()
{
	EncounterType = EBBMEncounterType::Event;
	DisplayName = LOCTEXT("EventDisplayName", "이벤트 만남");
}

#if WITH_EDITOR
EDataValidationResult UBBMEventEncounterDefinition::IsDataValid(FDataValidationContext& Context) const
{
	const EDataValidationResult BaseResult = Super::IsDataValid(Context);
	return ValidateRequiredRailActorDefinitions(
		this,
		Context,
		UBBMEventNpcDefinition::StaticClass(),
		LOCTEXT("RequiredEventNpcType", "이벤트 NPC 정의(UBBMEventNpcDefinition)"),
		BaseResult
	);
}
#endif

#undef LOCTEXT_NAMESPACE
