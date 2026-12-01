/*****************************************************************//**
 * @file   BBMTitleWidget.cpp
 * @brief  BBM(비트 배낭 상인) 타이틀 메뉴 메인 위젯 클래스 구현
 * @date   2026-11-07
 *********************************************************************/

#include "UI/Widget/Title/BBMTitleWidget.h"
#include "UI/ViewModel/Title/BBMTitleViewModel.h"
#include "ViewModel/SingleAnimTransition.h"
#include "ViewModel/DualAnimTransition.h"
#include "Animation/WidgetAnimation.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"
#include "Internationalization/Internationalization.h"
#include "Misc/PackageName.h"
#include "UObject/Package.h"
#include "UObject/SoftObjectPath.h"

UBBMTitleWidget::UBBMTitleWidget(const FObjectInitializer& ObjectInitializer) :
	Super(ObjectInitializer)
{
	// 타이틀 메뉴는 기본적으로 베이스 레이어(10)에 배치
	DefaultZOrderLayer = EWorldWidgetZOrder::Base;

	// 언어 변경 시 로고 이미지를 즉시 갱신하고, 부착 이전 언어 전환 불일치를 막기 위해 Construct 시에도 동기화함
	bListenCultureChanged = true;
	bSyncCultureOnConstruct = true;

	// Shining은 무한 반복, Blocking은 열림/닫힘 기본 방향 설정
	ShiningAnimConfig.PlayMode = EWorldWidgetAnimPlayMode::Forward;
	ShiningAnimConfig.LoopCount = 0;

	BlockingStartAnimConfig.PlayMode = EWorldWidgetAnimPlayMode::RelativeForward;
	BlockingEndAnimConfig.PlayMode = EWorldWidgetAnimPlayMode::RelativeReverse;
}

void UBBMTitleWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (LogoImageName == NAME_None)
	{
		return;
	}

	CachedLogoImage = Cast<UImage>(GetWidgetFromName(LogoImageName));
	if (CachedLogoImage == nullptr)
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[UBBMTitleWidget::NativeOnInitialized] LogoImageName(%s)에 해당하는 UImage를 찾을 수 없음."),
			*LogoImageName.ToString()
		);
	}
}

void UBBMTitleWidget::BeginDestroy()
{
	CachedLogoImage = nullptr;

	Super::BeginDestroy();
}

void UBBMTitleWidget::BindViewModelPresentationHandlers(UWorldViewModelBase* InViewModel)
{
	Super::BindViewModelPresentationHandlers(InViewModel);

	UBBMTitleViewModel* TitleVM = Cast<UBBMTitleViewModel>(InViewModel);
	if (TitleVM == nullptr)
	{
		return;
	}

	if (USingleAnimTransition* ShiningTransition = TitleVM->GetShiningTransition())
	{
		ShiningTransition->BindPresentationHandler(
			this,
			FWorldUIOnPresentationTransitionRequestedSignature::CreateWeakLambda(
				this, 
				[this, ShiningTransition](bool bWithAnim) 
				{
					HandleSingleTransitionRequested(bWithAnim, ShiningTransition, ShiningAnimConfig);
				}
			)
		);
	}

	if (UDualAnimTransition* BlockingTransition = TitleVM->GetBlockingTransition())
	{
		BlockingTransition->BindPresentationHandlers(
			this,
			FWorldUIOnPresentationTransitionRequestedSignature::CreateWeakLambda(
				this,
				[this, BlockingTransition](bool bWithAnim)
				{
					HandleDualTransitionStartRequested(bWithAnim, BlockingTransition, BlockingStartAnimConfig, BlockingEndAnimConfig);
				}
			),
			FWorldUIOnPresentationTransitionRequestedSignature::CreateWeakLambda(
				this,
				[this, BlockingTransition](bool bWithAnim)
				{
					HandleDualTransitionEndRequested(bWithAnim, BlockingTransition, BlockingStartAnimConfig, BlockingEndAnimConfig);
				}
			)
		);
	}
}

void UBBMTitleWidget::ClearViewModelPresentationHandlers(UWorldViewModelBase* InViewModel)
{
	if (UBBMTitleViewModel* TitleVM = Cast<UBBMTitleViewModel>(InViewModel))
	{
		if (USingleAnimTransition* ShiningTransition = TitleVM->GetShiningTransition())
		{
			UnbindAllFromAnimationFinishedByConfig(ShiningAnimConfig);
			StopAnimationByConfig(ShiningAnimConfig);

			ShiningTransition->ClearPresentationHandler(this);
		}

		if (UDualAnimTransition* BlockingTransition = TitleVM->GetBlockingTransition())
		{
			UnbindAllFromAnimationFinishedByConfig(BlockingStartAnimConfig);
			UnbindAllFromAnimationFinishedByConfig(BlockingEndAnimConfig);
			StopAnimationByConfig(BlockingStartAnimConfig);
			StopAnimationByConfig(BlockingEndAnimConfig);

			BlockingTransition->ClearPresentationHandlers(this);
		}
	}

	Super::ClearViewModelPresentationHandlers(InViewModel);
}

void UBBMTitleWidget::OnCultureChanged(const FString& InCultureName)
{
	Super::OnCultureChanged(InCultureName);

	if (CachedLogoImage == nullptr || InCultureName.IsEmpty() == true)
	{
		return;
	}

	UObject* CurrentResourceObject = CachedLogoImage->GetBrush().GetResourceObject();
	if (CurrentResourceObject == nullptr)
	{
		return;
	}

	UPackage* CurrentPackage = CurrentResourceObject->GetPackage();
	if (CurrentPackage == nullptr)
	{
		return;
	}

	const FString SourcePackagePath = FPackageName::GetSourcePackagePath(CurrentPackage->GetName());
	const FString AssetName = CurrentResourceObject->GetName();

	FSoftObjectPath ResolvedPath;
	if (FInternationalization::IsAvailable() == true)
	{
		for (const FString& Culture : FInternationalization::Get().GetPrioritizedCultureNames(InCultureName))
		{
			const FString LocalizedPackage = FPackageName::GetLocalizedPackagePath(SourcePackagePath, Culture);
			if (FPackageName::DoesPackageExist(LocalizedPackage) == true)
			{
				ResolvedPath = FSoftObjectPath(FString::Printf(TEXT("%s.%s"), *LocalizedPackage, *AssetName));
				break;
			}
		}
	}

	if (ResolvedPath.IsValid() == false)
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[UBBMTitleWidget::OnCultureChanged] 로컬라이징된 로고 에셋 경로를 찾지 못함 (SourcePackage=%s, Culture=%s)."),
			*SourcePackagePath,
			*InCultureName
		);
		return;
	}

	// 이미 목표 언어 에셋을 사용 중인 경우 불필요한 비동기 로드 및 브러시 재적용을 생략함
	if (FSoftObjectPath(CurrentResourceObject) == ResolvedPath)
	{
		return;
	}

	// 비동기 로드 후 브러시 적용
	CachedLogoImage->SetBrushFromSoftTexture(TSoftObjectPtr<UTexture2D>(ResolvedPath), false);
}

UBBMTitleViewModel* UBBMTitleWidget::GetTitleViewModel() const
{
	return GetViewModelAs<UBBMTitleViewModel>();
}

