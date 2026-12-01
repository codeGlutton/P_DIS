#include "UI/Widget/Settings/BBMSettingsWidget.h"
#include "UI/ViewModel/Settings/BBMSettingsViewModel.h"

UBBMSettingsWidget::UBBMSettingsWidget(const FObjectInitializer& ObjectInitializer) :
	Super(ObjectInitializer)
{
	LifecyclePolicy = EWorldWidgetLifecyclePolicy::PersistentViewport;
	DefaultZOrderLayer = EWorldWidgetZOrder::Popup;
}

UBBMSettingsViewModel* UBBMSettingsWidget::GetSettingsViewModel() const
{
	return GetViewModelAs<UBBMSettingsViewModel>();
}

