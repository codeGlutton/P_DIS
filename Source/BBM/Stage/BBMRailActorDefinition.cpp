#include "Stage/BBMRailActorDefinition.h"
#include "Stage/BBMRailActorInterface.h"
#include "GameFramework/Actor.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "UBBMRailActorDefinition"

UBBMRailActorDefinition::UBBMRailActorDefinition() :
	DisplayName(LOCTEXT("DefaultDisplayName", "레일 액터")),
	ActorClass(nullptr)
{
}

#if WITH_EDITOR
EDataValidationResult UBBMRailActorDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);

	if (ActorClass.IsNull() == true)
	{
		Context.AddError(FText::Format(
			LOCTEXT("MissingActorClassError", "레일 액터 정의 '{0}'에 ActorClass가 지정되어 있지 않습니다."),
			FText::FromName(GetFName())
		));
		Result = EDataValidationResult::Invalid;
	}
	else
	{
		UClass* LoadedActorClass = ActorClass.LoadSynchronous();
		if (LoadedActorClass == nullptr)
		{
			Context.AddError(FText::Format(
				LOCTEXT("FailedToLoadActorClassError", "레일 액터 정의 '{0}'의 ActorClass '{1}'을 로드할 수 없습니다."),
				FText::FromName(GetFName()),
				FText::FromString(ActorClass.ToSoftObjectPath().ToString())
			));
			Result = EDataValidationResult::Invalid;
		}
		else if (LoadedActorClass->ImplementsInterface(UBBMRailActorInterface::StaticClass()) == false)
		{
			Context.AddError(FText::Format(
				LOCTEXT("MissingRailInterfaceError", "레일 액터 정의 '{0}'의 ActorClass '{1}'이 IBBMRailActorInterface를 구현하지 않았습니다."),
				FText::FromName(GetFName()),
				FText::FromString(LoadedActorClass->GetName())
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

const FText& UBBMRailActorDefinition::GetDisplayName() const
{
	return DisplayName;
}

TSoftClassPtr<AActor> UBBMRailActorDefinition::GetActorClass() const
{
	return ActorClass;
}

#undef LOCTEXT_NAMESPACE
