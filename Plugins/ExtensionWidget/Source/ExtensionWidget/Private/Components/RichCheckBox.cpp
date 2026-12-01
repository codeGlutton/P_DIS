#include "Components/RichCheckBox.h"

#include "Binding/States/WidgetStateBitfield.h"
#include "Styling/DefaultStyleCache.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/SNullWidget.h"

#define LOCTEXT_NAMESPACE "ExtensionWidget"

URichCheckBox::URichCheckBox(const FObjectInitializer& ObjectInitializer) :
	Super(ObjectInitializer)
{
	WidgetStyle = UE::Slate::Private::FDefaultStyleCache::GetRuntime().GetCheckboxStyle();

#if WITH_EDITOR 
	if (IsEditorWidget())
	{
		WidgetStyle = UE::Slate::Private::FDefaultStyleCache::GetEditor().GetCheckboxStyle();
	}
#endif // WITH_EDITOR

	CheckedState = ECheckBoxState::Unchecked;
	HorizontalAlignment = HAlign_Fill;
	ClickMethod = EButtonClickMethod::DownAndUp;
	TouchMethod = EButtonTouchMethod::DownAndUp;
	PressMethod = EButtonPressMethod::DownAndUp;
	IsFocusable = true;

#if WITH_EDITORONLY_DATA
	AccessibleBehavior = ESlateAccessibleBehavior::Summary;
	bCanChildrenBeAccessible = false;
#endif
}

void URichCheckBox::ReleaseSlateResources(bool bInReleaseChildren)
{
	Super::ReleaseSlateResources(bInReleaseChildren);

	MyCheckbox.Reset();
}

TSharedRef<SWidget> URichCheckBox::RebuildWidget()
{
	MyCheckbox = SNew(SCheckBox)
		.OnCheckStateChanged(BIND_UOBJECT_DELEGATE(FOnCheckStateChanged, SlateOnCheckStateChangedCallback))
		.Style(&WidgetStyle)
		.HAlign(HorizontalAlignment)
		.ClickMethod(ClickMethod)
		.TouchMethod(TouchMethod)
		.PressMethod(PressMethod)
		.IsFocusable(IsFocusable);

	if (GetChildrenCount() > 0)
	{
		MyCheckbox->SetContent(GetContentSlot()->Content ? GetContentSlot()->Content->TakeWidget() : SNullWidget::NullWidget);
	}

	return MyCheckbox.ToSharedRef();
}

void URichCheckBox::SynchronizeProperties()
{
	Super::SynchronizeProperties();

	if (MyCheckbox.IsValid() == false)
	{
		return;
	}

	MyCheckbox->SetStyle(&WidgetStyle);
	MyCheckbox->SetIsChecked(PROPERTY_BINDING(ECheckBoxState, CheckedState));
	MyCheckbox->SetClickMethod(ClickMethod);
	MyCheckbox->SetTouchMethod(TouchMethod);
	MyCheckbox->SetPressMethod(PressMethod);
}

void URichCheckBox::OnSlotAdded(UPanelSlot* InSlot)
{
	if (MyCheckbox.IsValid() == true)
	{
		MyCheckbox->SetContent(InSlot->Content != nullptr ? InSlot->Content->TakeWidget() : SNullWidget::NullWidget);
	}
}

void URichCheckBox::OnSlotRemoved(UPanelSlot* /*InSlot*/)
{
	if (MyCheckbox.IsValid() == true)
	{
		MyCheckbox->SetContent(SNullWidget::NullWidget);
	}
}

bool URichCheckBox::IsPressed() const
{
	if (MyCheckbox.IsValid() == true)
	{
		return MyCheckbox->IsPressed();
	}

	return false;
}

EButtonClickMethod::Type URichCheckBox::GetClickMethod() const
{
	return ClickMethod;
}

void URichCheckBox::SetClickMethod(EButtonClickMethod::Type InClickMethod)
{
	ClickMethod = InClickMethod;
	if (MyCheckbox.IsValid() == true)
	{
		MyCheckbox->SetClickMethod(ClickMethod);
	}
}

EButtonTouchMethod::Type URichCheckBox::GetTouchMethod() const
{
	return TouchMethod;
}

void URichCheckBox::SetTouchMethod(EButtonTouchMethod::Type InTouchMethod)
{
	TouchMethod = InTouchMethod;
	if (MyCheckbox.IsValid() == true)
	{
		MyCheckbox->SetTouchMethod(TouchMethod);
	}
}

void URichCheckBox::SetPressMethod(EButtonPressMethod::Type InPressMethod)
{
	PressMethod = InPressMethod;
	if (MyCheckbox.IsValid() == true)
	{
		MyCheckbox->SetPressMethod(PressMethod);
	}
}

EButtonPressMethod::Type URichCheckBox::GetPressMethod() const
{
	return PressMethod;
}

bool URichCheckBox::IsChecked() const
{
	if (MyCheckbox.IsValid() == true)
	{
		return MyCheckbox->IsChecked();
	}

	return (CheckedState == ECheckBoxState::Checked);
}

ECheckBoxState URichCheckBox::GetCheckedState() const
{
	if (MyCheckbox.IsValid() == true)
	{
		return MyCheckbox->GetCheckedState();
	}

	return CheckedState;
}

void URichCheckBox::SetIsChecked(bool bInIsChecked)
{
	ApplyCheckedState(bInIsChecked == true ? ECheckBoxState::Checked : ECheckBoxState::Unchecked);
}

void URichCheckBox::SetCheckedState(ECheckBoxState InCheckedState)
{
	ApplyCheckedState(InCheckedState);
}

const FCheckBoxStyle& URichCheckBox::GetWidgetStyle() const
{
	return WidgetStyle;
}

void URichCheckBox::SetWidgetStyle(const FCheckBoxStyle& InStyle)
{
	WidgetStyle = InStyle;

	if (MyCheckbox.IsValid() == true)
	{
		MyCheckbox->SetStyle(&WidgetStyle);
	}
}

bool URichCheckBox::GetIsFocusable() const
{
	return IsFocusable;
}

void URichCheckBox::InitIsFocusable(bool bInIsFocusable)
{
	ensureMsgf(MyCheckbox.IsValid() == false, TEXT("The widget is already created."));
	IsFocusable = bInIsFocusable;
}

void URichCheckBox::InitCheckedStateDelegate(FGetCheckBoxState InCheckedStateDelegate)
{
	ensureMsgf(MyCheckbox.IsValid() == false, TEXT("The widget is already created."));
	CheckedStateDelegate = InCheckedStateDelegate;
}

void URichCheckBox::ApplyCheckedState(ECheckBoxState InNewState)
{
	// 1. 멤버 및 현재 Slate 기준 변경 여부를 선 계산한 뒤 CheckedState를 먼저 갱신함
	const ECheckBoxState PreviousEffectiveState = GetCheckedState();
	const bool bValueChanged = (CheckedState != InNewState) || (PreviousEffectiveState != InNewState);
	CheckedState = InNewState;

	// 2. UCheckBox와 달리 BroadcastFieldValueChanged 이전에 Slate(MyCheckbox)를 먼저 갱신해 콜백 내 GetCheckedState() 구값 역읽기를 차단함
	if (MyCheckbox.IsValid() == true)
	{
		MyCheckbox->SetIsChecked(PROPERTY_BINDING(ECheckBoxState, CheckedState));
	}

	if (bValueChanged == true)
	{
		BroadcastFieldValueChanged(ThisClass::FFieldNotificationClassDescriptor::CheckedState);
PRAGMA_DISABLE_DEPRECATION_WARNINGS
		BroadcastEnumPostStateChange(UWidgetCheckedStateRegistration::GetBitfieldFromValue(static_cast<uint8>(CheckedState)));
PRAGMA_ENABLE_DEPRECATION_WARNINGS
	}
}

void URichCheckBox::SlateOnCheckStateChangedCallback(ECheckBoxState InNewState)
{
	if (CheckedState != InNewState)
	{
		CheckedState = InNewState;
		BroadcastFieldValueChanged(ThisClass::FFieldNotificationClassDescriptor::CheckedState);
	}

	const bool bWantsToBeChecked = (InNewState != ECheckBoxState::Unchecked);
	OnCheckStateChanged.Broadcast(bWantsToBeChecked);
}

#if WITH_ACCESSIBILITY
TSharedPtr<SWidget> URichCheckBox::GetAccessibleWidget() const
{
	return MyCheckbox;
}
#endif

#if WITH_EDITOR
const FText URichCheckBox::GetPaletteCategory()
{
	return LOCTEXT("ExtensionWidgetPaletteCategory", "Extension Widget");
}
#endif

#undef LOCTEXT_NAMESPACE
