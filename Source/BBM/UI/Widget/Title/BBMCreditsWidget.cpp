#include "UI/Widget/Title/BBMCreditsWidget.h"
#include "UI/ViewModel/Title/BBMCreditsViewModel.h"

UBBMCreditsWidget::UBBMCreditsWidget(const FObjectInitializer& ObjectInitializer) :
	Super(ObjectInitializer)
{
	LifecyclePolicy = EWorldWidgetLifecyclePolicy::PersistentViewport;
	DefaultZOrderLayer = EWorldWidgetZOrder::Popup;
}

UBBMCreditsViewModel* UBBMCreditsWidget::GetCreditsViewModel() const
{
	return GetViewModelAs<UBBMCreditsViewModel>();
}

