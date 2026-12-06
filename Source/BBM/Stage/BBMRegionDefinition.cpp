/*****************************************************************//**
 * @file   BBMRegionDefinition.cpp
 * @brief  BBM(비트 배낭 상인) 지역(Region) 정적 정의 데이터 에셋 구현
 * @date   2026-11-03
 *********************************************************************/

#include "Stage/BBMRegionDefinition.h"
#include "Stage/BBMEncounterDefinition.h"
#include "Global/BBMGlobalLogic.h"
#include "Item/BBMItemProfileTypes.h"
#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "UBBMRegionDefinition"

UBBMRegionDefinition::UBBMRegionDefinition() :
	RegionName(LOCTEXT("DefaultRegionName", "새 지역"))
{
	EncounterPools.Reserve(3);
	EncounterPools.Add(FBBMEncounterPoolConfig(EBBMEncounterType::Combat, 60.0f));
	EncounterPools.Add(FBBMEncounterPoolConfig(EBBMEncounterType::Event, 20.0f));
	EncounterPools.Add(FBBMEncounterPoolConfig(EBBMEncounterType::Treasure, 20.0f));

	ItemPools.Reserve(3);
	ItemPools.Add(FBBMItemPool(EBBMItemPoolType::Hidden));
	ItemPools.Add(FBBMItemPool(EBBMItemPoolType::Drop));
	ItemPools.Add(FBBMItemPool(EBBMItemPoolType::External));
}

FPrimaryAssetId UBBMRegionDefinition::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(BBMPrimaryAssetTypes::Region, GetFName());
}

#if WITH_EDITOR
EDataValidationResult UBBMRegionDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);

	TSet<EBBMEncounterType> SeenEncounterTypes;
	for (int32 PoolIdx = 0; PoolIdx < EncounterPools.Num(); ++PoolIdx)
	{
		const FBBMEncounterPoolConfig& PoolConfig = EncounterPools[PoolIdx];
		if (PoolConfig.EncounterType == EBBMEncounterType::BossCombat)
		{
			Context.AddError(FText::Format(
				LOCTEXT("BossTypeInEncounterPoolsError", "지역 정의 '{0}'의 EncounterPools[{1}]에 BossCombat 유형을 등록할 수 없습니다. BossEncountersPool을 사용하세요."),
				FText::FromName(GetFName()),
				FText::AsNumber(PoolIdx)
			));
			Result = EDataValidationResult::Invalid;
		}
		else if (SeenEncounterTypes.Contains(PoolConfig.EncounterType) == true)
		{
			Context.AddError(FText::Format(
				LOCTEXT("DuplicateEncounterPoolTypeError", "지역 정의 '{0}'의 EncounterPools[{1}]에 중복된 만남 유형이 있습니다."),
				FText::FromName(GetFName()),
				FText::AsNumber(PoolIdx)
			));
			Result = EDataValidationResult::Invalid;
		}
		SeenEncounterTypes.Add(PoolConfig.EncounterType);

		for (int32 EntryIdx = 0; EntryIdx < PoolConfig.EncountersPool.Num(); ++EntryIdx)
		{
			const TSoftObjectPtr<UBBMEncounterDefinition>& SoftEnc = PoolConfig.EncountersPool[EntryIdx];
			if (SoftEnc.IsNull() == true)
			{
				Context.AddError(FText::Format(
					LOCTEXT("NullEncounterPoolEntryError", "지역 정의 '{0}'의 EncounterPools[{1}].EncountersPool[{2}] 항목이 비어 있습니다."),
					FText::FromName(GetFName()),
					FText::AsNumber(PoolIdx),
					FText::AsNumber(EntryIdx)
				));
				Result = EDataValidationResult::Invalid;
			}
			else if (const UBBMEncounterDefinition* LoadedEnc = SoftEnc.Get(); LoadedEnc != nullptr)
			{
				if (LoadedEnc->GetEncounterType() != PoolConfig.EncounterType)
				{
					Context.AddWarning(FText::Format(
						LOCTEXT("MismatchedEncounterTypeWarning", "지역 정의 '{0}'의 EncounterPools[{1}]에 유형이 다른 만남 에셋 '{2}'이 등록되어 있습니다."),
						FText::FromName(GetFName()),
						FText::AsNumber(PoolIdx),
						FText::FromName(LoadedEnc->GetFName())
					));
				}
			}
		}
	}

	for (int32 BossIdx = 0; BossIdx < BossEncountersPool.Num(); ++BossIdx)
	{
		if (BossEncountersPool[BossIdx].IsNull() == true)
		{
			Context.AddError(FText::Format(
				LOCTEXT("NullBossEncounterEntryError", "지역 정의 '{0}'의 BossEncountersPool[{1}] 항목이 비어 있습니다."),
				FText::FromName(GetFName()),
				FText::AsNumber(BossIdx)
			));
			Result = EDataValidationResult::Invalid;
		}
	}

	TSet<EBBMItemPoolType> SeenItemPoolTypes;
	for (int32 PoolIdx = 0; PoolIdx < ItemPools.Num(); ++PoolIdx)
	{
		const FBBMItemPool& ItemPoolEntry = ItemPools[PoolIdx];
		if (SeenItemPoolTypes.Contains(ItemPoolEntry.ItemPoolType) == true)
		{
			Context.AddError(FText::Format(
				LOCTEXT("DuplicateItemPoolTypeError", "지역 정의 '{0}'의 ItemPools[{1}]에 중복된 아이템 풀 타입이 있습니다."),
				FText::FromName(GetFName()),
				FText::AsNumber(PoolIdx)
			));
			Result = EDataValidationResult::Invalid;
		}
		SeenItemPoolTypes.Add(ItemPoolEntry.ItemPoolType);

		for (int32 ItemIdx = 0; ItemIdx < ItemPoolEntry.Items.Num(); ++ItemIdx)
		{
			if (ItemPoolEntry.Items[ItemIdx].IsNull() == true)
			{
				Context.AddError(FText::Format(
					LOCTEXT("NullItemPoolEntryError", "지역 정의 '{0}'의 ItemPools[{1}].Items[{2}] 항목이 비어 있습니다."),
					FText::FromName(GetFName()),
					FText::AsNumber(PoolIdx),
					FText::AsNumber(ItemIdx)
				));
				Result = EDataValidationResult::Invalid;
			}
		}
	}

	if (Context.GetNumErrors() == 0 && Result == EDataValidationResult::NotValidated)
	{
		Result = EDataValidationResult::Valid;
	}

	return Result;
}
#endif

TArray<TSoftObjectPtr<UBBMRegionDefinition>> UBBMRegionDefinition::GetNextRegionOptions() const
{
	TArray<TSoftObjectPtr<UBBMRegionDefinition>> Options;
	Options.Reserve(NextPossibleRegions.Num());

	for (const TSoftObjectPtr<UBBMRegionDefinition>& RegionPtr : NextPossibleRegions)
	{
		if (RegionPtr.IsNull() == false)
		{
			Options.Add(RegionPtr);
		}
	}

	return Options;
}

TMap<FGameplayTag, float> UBBMRegionDefinition::GetEffectiveRarityWeights() const
{
	if (RarityWeights.IsEmpty() == false)
	{
		return RarityWeights;
	}

	return GetDefaultRarityWeights();
}

TMap<FGameplayTag, float> UBBMRegionDefinition::GetDefaultRarityWeights()
{
	TMap<FGameplayTag, float> DefaultWeights;
	DefaultWeights.Add(BBMItemRarityTags::Item_Rarity_Common, 70.0f);
	DefaultWeights.Add(BBMItemRarityTags::Item_Rarity_Rare, 20.0f);
	DefaultWeights.Add(BBMItemRarityTags::Item_Rarity_Epic, 8.0f);
	DefaultWeights.Add(BBMItemRarityTags::Item_Rarity_Legendary, 2.0f);
	return DefaultWeights;
}

TArray<FGameplayTag> UBBMRegionDefinition::GetEffectiveNpcItemTypePool(const UBBMGlobalLogic* InGlobalLogic) const
{
	if (NpcDesiredItemTypePool.IsEmpty() == false)
	{
		return NpcDesiredItemTypePool;
	}

	if (InGlobalLogic != nullptr)
	{
		return InGlobalLogic->GetLeafItemTypeTags();
	}

	return TArray<FGameplayTag>();
}

float UBBMRegionDefinition::GetRarityWeight(const FGameplayTag& InRarityTag, const TMap<FGameplayTag, float>& InWeights)
{
	if (InRarityTag.IsValid() == false)
	{
		return 0.0f;
	}

	const float* Found = InWeights.Find(InRarityTag);
	return (Found != nullptr) ? FMath::Max(0.0f, *Found) : 0.0f;
}

const FText& UBBMRegionDefinition::GetRegionName() const
{
	return RegionName;
}

const TSoftObjectPtr<UWorld>& UBBMRegionDefinition::GetLevelReference() const
{
	return LevelReference;
}

const FBBMEncounterPoolConfig* UBBMRegionDefinition::FindEncounterPoolConfig(EBBMEncounterType InType) const
{
	for (const FBBMEncounterPoolConfig& PoolConfig : EncounterPools)
	{
		if (PoolConfig.EncounterType == InType)
		{
			return &PoolConfig;
		}
	}
	return nullptr;
}

const TArray<TSoftObjectPtr<UBBMEncounterDefinition>>& UBBMRegionDefinition::GetEncountersPoolByType(EBBMEncounterType InType) const
{
	if (const FBBMEncounterPoolConfig* FoundConfig = FindEncounterPoolConfig(InType); FoundConfig != nullptr)
	{
		return FoundConfig->EncountersPool;
	}

	static const TArray<TSoftObjectPtr<UBBMEncounterDefinition>> EmptyEncounterPool;
	return EmptyEncounterPool;
}

const TArray<TSoftObjectPtr<UBBMCombatEncounterDefinition>>& UBBMRegionDefinition::GetBossEncountersPool() const
{
	return BossEncountersPool;
}

TMap<EBBMEncounterType, float> UBBMRegionDefinition::GetEffectiveEncounterTypeWeights() const
{
	TMap<EBBMEncounterType, float> EffectiveWeights;
	for (const FBBMEncounterPoolConfig& PoolConfig : EncounterPools)
	{
		if (PoolConfig.EncounterType != EBBMEncounterType::BossCombat)
		{
			EffectiveWeights.Add(PoolConfig.EncounterType, FMath::Max(0.0f, PoolConfig.TypeWeight));
		}
	}

	if (EffectiveWeights.IsEmpty() == false)
	{
		return EffectiveWeights;
	}

	// 미설정 시 기본 3대 만남 타입 출현 가중치 (Combat 60%, Event 20%, Treasure 20%)
	TMap<EBBMEncounterType, float> DefaultWeights;
	DefaultWeights.Add(EBBMEncounterType::Combat, 60.0f);
	DefaultWeights.Add(EBBMEncounterType::Event, 20.0f);
	DefaultWeights.Add(EBBMEncounterType::Treasure, 20.0f);
	return DefaultWeights;
}

const TArray<TSoftObjectPtr<UBBMRegionDefinition>>& UBBMRegionDefinition::GetNextPossibleRegions() const
{
	return NextPossibleRegions;
}

const TArray<TSoftObjectPtr<UBBMItemDefinition>>& UBBMRegionDefinition::GetItemPool(EBBMItemPoolType InPoolType) const
{
	for (const FBBMItemPool& PoolEntry : ItemPools)
	{
		if (PoolEntry.ItemPoolType == InPoolType)
		{
			return PoolEntry.Items;
		}
	}

	static const TArray<TSoftObjectPtr<UBBMItemDefinition>> EmptyItemPool;
	return EmptyItemPool;
}

#undef LOCTEXT_NAMESPACE
