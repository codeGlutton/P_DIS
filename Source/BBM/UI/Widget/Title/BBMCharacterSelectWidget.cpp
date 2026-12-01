#include "UI/Widget/Title/BBMCharacterSelectWidget.h"
#include "UI/ViewModel/Title/BBMCharacterSelectViewModel.h"

UBBMCharacterSelectWidget::UBBMCharacterSelectWidget(const FObjectInitializer& ObjectInitializer) :
	Super(ObjectInitializer)
{
	LifecyclePolicy = EWorldWidgetLifecyclePolicy::PersistentViewport;
	DefaultZOrderLayer = EWorldWidgetZOrder::Popup;
}

UBBMCharacterSelectViewModel* UBBMCharacterSelectWidget::GetCharacterSelectViewModel() const
{
	return GetViewModelAs<UBBMCharacterSelectViewModel>();
}
