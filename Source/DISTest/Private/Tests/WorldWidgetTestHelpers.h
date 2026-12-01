/*****************************************************************//**
 * @file   WorldWidgetTestHelpers.h
 * @brief  WorldWidgetTests 전용 로컬라이제이션 변경 알림 검증용 프로브 위젯 정의
 * @details UWorldUserWidgetBase::OnCultureChanged 호출 횟수와 전달된 언어 코드를 추적함.
 * @date   2026-11-30
 *********************************************************************/

#pragma once

#include "CoreMinimal.h"
#include "Widget/WorldUserWidgetBase.h"
#include "ViewModel/WorldHoldViewModelBase.h"
#include "UI/Widget/Title/BBMTitleWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"
#include "WorldWidgetTestHelpers.generated.h"

/**
 * UWorldUserWidgetBase 언어 변경 알림 수명 주기(NativeConstruct/NativeDestruct/BeginDestroy) 검증용 테스트 프로브
 */
UCLASS()
class UWorldUserWidgetCultureTestProbe : public UWorldUserWidgetBase
{
	GENERATED_BODY()

	/* 테스트 설정 및 추적 제어 */
public:
	void SetCultureHookOptionsForTest(bool bInListenCultureChanged, bool bInSyncCultureOnConstruct)
	{
		bListenCultureChanged = bInListenCultureChanged;
		bSyncCultureOnConstruct = bInSyncCultureOnConstruct;
	}

	void ResetCultureTracking()
	{
		CultureChangedCallCount = 0;
		ReceivedCultures.Reset();
	}

	int32 GetCultureChangedCallCount() const { return CultureChangedCallCount; }

	const TArray<FString>& GetReceivedCultures() const { return ReceivedCultures; }

	/* UWorldUserWidgetBase 확장 오버라이드 */
protected:
	virtual void OnCultureChanged(const FString& InCultureName) override
	{
		Super::OnCultureChanged(InCultureName);

		++CultureChangedCallCount;
		ReceivedCultures.Add(InCultureName);
	}

	/* 호출 추적 상태 */
private:
	int32 CultureChangedCallCount = 0;

	TArray<FString> ReceivedCultures;
};

/**
 * UBBMTitleWidget의 LogoImageName 조회·캐싱 및 OnCultureChanged 로고 텍스처 교체 검증용 프로브
 */
UCLASS()
class UBBMTitleWidgetTestProbe : public UBBMTitleWidget
{
	GENERATED_BODY()

	/* 생성자 및 수명 주기 */
public:
	UBBMTitleWidgetTestProbe(const FObjectInitializer& ObjectInitializer) :
		Super(ObjectInitializer)
	{
		LogoImageName = TEXT("Img_TitleLogo");
	}

	UImage* GetTestLogoImage() const { return TestLogoImage; }

	int32 GetOnCultureChangedCount() const { return OnCultureChangedCount; }

	void InvokeOnCultureChangedForTest(const FString& InCultureName)
	{
		OnCultureChanged(InCultureName);
	}

protected:
	virtual void NativeOnInitialized() override
	{
		// 순수 C++ UUserWidget 파생 프로브는 BGC가 없어 WidgetTree가 nullptr이므로 테스트용 트리를 먼저 생성함
		if (WidgetTree == nullptr)
		{
			WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"));
		}

		// Super::NativeOnInitialized()가 LogoImageName을 조회하기 전에 테스트용 UImage와 초기 로고 텍스처를 위젯 트리에 배치함
		if (WidgetTree != nullptr)
		{
			TestLogoImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Img_TitleLogo"));
			if (TestLogoImage != nullptr)
			{
				WidgetTree->RootWidget = TestLogoImage;
				if (UTexture2D* SourceLogoTexture = LoadObject<UTexture2D>(nullptr, TEXT("/BBMGameFeatureCore/Asset/UI/Logo/T_Logo_Title_Main.T_Logo_Title_Main")))
				{
					TestLogoImage->SetBrushFromTexture(SourceLogoTexture, false);
				}
			}
		}

		Super::NativeOnInitialized();
	}

	virtual void OnCultureChanged(const FString& InCultureName) override
	{
		++OnCultureChangedCount;
		Super::OnCultureChanged(InCultureName);
	}

	/* 테스트 상태 */
private:
	UPROPERTY(Transient)
	TObjectPtr<UImage> TestLogoImage = nullptr;

	int32 OnCultureChangedCount = 0;
};

/**
 * UBBMTitleWidget에 존재하지 않는 LogoImageName 지정 시 방어 처리 검증용 프로브
 */
UCLASS()
class UBBMTitleWidgetMissingLogoTestProbe : public UBBMTitleWidget
{
	GENERATED_BODY()

public:
	UBBMTitleWidgetMissingLogoTestProbe(const FObjectInitializer& ObjectInitializer) :
		Super(ObjectInitializer)
	{
		LogoImageName = TEXT("NonExistentLogoImage");
	}

	void InvokeOnCultureChangedForTest(const FString& InCultureName)
	{
		OnCultureChanged(InCultureName);
	}
};

/**
 * UWorldHoldViewModelBase 최소 유지 시간 및 단일 예약 덮어쓰기 동작 검증용 프로브
 */
UCLASS()
class UWorldHoldViewModelTestProbe : public UWorldHoldViewModelBase
{
	GENERATED_BODY()

	/* 테스트 설정 및 콜백 추적 */
public:
	void SetHoldOptionsForTest(float InMinHoldDuration, bool bInApplyWorldPauseAndTimeDilation)
	{
		MinHoldDuration = InMinHoldDuration;
		bApplyWorldPauseAndTimeDilation = bInApplyWorldPauseAndTimeDilation;
	}

	UFUNCTION()
	void HandleDynamicAnimFinished(bool bInInterrupted)
	{
		++DynamicCallbackCount;
		bLastDynamicInterrupted = bInInterrupted;
	}

	int32 GetDynamicCallbackCount() const { return DynamicCallbackCount; }

	bool WasLastDynamicInterrupted() const { return bLastDynamicInterrupted; }

	/* 동적 델리게이트 추적 상태 */
private:
	int32 DynamicCallbackCount = 0;

	bool bLastDynamicInterrupted = false;
};
