#include "Global/BBMGlobalLogic.h"
#include "Global/BBMGlobalDefinition.h"

UBBMGlobalLogic::UBBMGlobalLogic()
{
}

void UBBMGlobalLogic::Deinitialize()
{
	RegisteredItemGroupProfiles.Empty();
	RegisteredLoadingTipGroups.Empty();
	RegisteredLoadingTips.Empty();

	Super::Deinitialize();
}

EBBMItemUsageRule UBBMGlobalLogic::GetItemUsageRule(const FGameplayTag& ItemTypeTag) const
{
	const FDISItemTypeProfile& Profile = GetItemTypeProfile(ItemTypeTag);
	const FBBMItemTypeCustomData* CustomDataPtr = Profile.CustomData.GetPtr<FBBMItemTypeCustomData>();
	if (CustomDataPtr != nullptr)
	{
		return CustomDataPtr->UsageRule;
	}

	return EBBMItemUsageRule::Unlimited;
}

TArray<FGameplayTag> UBBMGlobalLogic::GetLeafItemTypeTags() const
{
	TArray<FGameplayTag> AllRegisteredTags;
	RegisteredItemTypeProfiles.GetKeys(AllRegisteredTags);

	TArray<FGameplayTag> LeafTags;
	for (const FGameplayTag& CandidateTag : AllRegisteredTags)
	{
		bool bHasChild = false;
		for (const FGameplayTag& OtherTag : AllRegisteredTags)
		{
			// 다른 태그가 CandidateTag를 포함하면서 다른 태그인 경우, CandidateTag는 부모 태그임
			if (OtherTag != CandidateTag && OtherTag.MatchesTag(CandidateTag) == true)
			{
				bHasChild = true;
				break;
			}
		}

		if (bHasChild == false)
		{
			LeafTags.Add(CandidateTag);
		}
	}

	return LeafTags;
}

bool UBBMGlobalLogic::RegisterItemGroupProfile(const FGameplayTag& GroupTag, const FBBMItemGroupProfile& Profile)
{
	if (GroupTag.IsValid() == false)
	{
		return false;
	}

	// 이미 등록된 그룹 프로파일이 존재하는 경우 중복 등록 방지
	if (RegisteredItemGroupProfiles.Contains(GroupTag) == true)
	{
		return false;
	}

	RegisteredItemGroupProfiles.Add(GroupTag, Profile);
	return true;
}

bool UBBMGlobalLogic::UnregisterItemGroupProfile(const FGameplayTag& GroupTag)
{
	if (GroupTag.IsValid() == false)
	{
		return false;
	}

	const int32 RemovedCount = RegisteredItemGroupProfiles.Remove(GroupTag);
	return RemovedCount > 0;
}

const FBBMItemGroupProfile& UBBMGlobalLogic::GetItemGroupProfile(const FGameplayTag& GroupTag) const
{
	const FBBMItemGroupProfile* FoundProfile = RegisteredItemGroupProfiles.Find(GroupTag);
	if (FoundProfile != nullptr)
	{
		return *FoundProfile;
	}

	return FallbackGroupProfile;
}

bool UBBMGlobalLogic::HasItemGroupProfile(const FGameplayTag& GroupTag) const
{
	if (GroupTag.IsValid() == false)
	{
		return false;
	}

	return RegisteredItemGroupProfiles.Contains(GroupTag) == true;
}

bool UBBMGlobalLogic::RegisterBBMGlobalDefinition(const UBBMGlobalDefinition* BBMDefinition)
{
	if (BBMDefinition == nullptr)
	{
		return false;
	}

	for (const TPair<FGameplayTag, FBBMItemGroupProfile>& Pair : BBMDefinition->ItemGroupProfiles)
	{
		RegisterItemGroupProfile(Pair.Key, Pair.Value);
	}

	// 동일 Definition 중복 등록 시 팁이 중복 적재되지 않도록 키 존재 여부를 확인함
	const TObjectKey<const UBBMGlobalDefinition> DefinitionKey(BBMDefinition);
	if (RegisteredLoadingTipGroups.Contains(DefinitionKey) == false)
	{
		TArray<FText> ValidTips;
		ValidTips.Reserve(BBMDefinition->LoadingTips.Num());
		for (const FText& Tip : BBMDefinition->LoadingTips)
		{
			if (Tip.IsEmpty() == false)
			{
				ValidTips.Add(Tip);
			}
		}

		if (ValidTips.IsEmpty() == false)
		{
			RegisteredLoadingTipGroups.Add(DefinitionKey, MoveTemp(ValidTips));
			RebuildRegisteredLoadingTips();
		}
	}

	return true;
}

bool UBBMGlobalLogic::UnregisterBBMGlobalDefinition(const UBBMGlobalDefinition* BBMDefinition)
{
	if (BBMDefinition == nullptr)
	{
		return false;
	}

	for (const TPair<FGameplayTag, FBBMItemGroupProfile>& Pair : BBMDefinition->ItemGroupProfiles)
	{
		UnregisterItemGroupProfile(Pair.Key);
	}

	// 해제된 DLC 에셋 키에 해당하는 팁 그룹만 제거하고 캐시를 재구성함
	const TObjectKey<const UBBMGlobalDefinition> DefinitionKey(BBMDefinition);
	if (RegisteredLoadingTipGroups.Remove(DefinitionKey) > 0)
	{
		RebuildRegisteredLoadingTips();
	}

	return true;
}

FText UBBMGlobalLogic::GetRandomLoadingTip() const
{
	if (RegisteredLoadingTips.IsEmpty() == true)
	{
		return FText::GetEmpty();
	}

	const int32 RandomIndex = FMath::RandRange(0, RegisteredLoadingTips.Num() - 1);
	return RegisteredLoadingTips[RandomIndex];
}

void UBBMGlobalLogic::RebuildRegisteredLoadingTips()
{
	RegisteredLoadingTips.Reset();

	for (const TPair<TObjectKey<const UBBMGlobalDefinition>, TArray<FText>>& GroupPair : RegisteredLoadingTipGroups)
	{
		RegisteredLoadingTips.Append(GroupPair.Value);
	}
}
