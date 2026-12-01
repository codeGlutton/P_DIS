/*****************************************************************//**
 * @file   RichCheckBox.h
 * @brief  UCheckBox 완전 복제 및 FieldNotify 대입-알림 순서 수정 위젯 정의
 * @details UContentWidget을 직접 상속해 SCheckBox를 래핑하며, SetCheckedState/SetIsChecked 시
 *          CheckedState 선 대입 및 Slate(MyCheckbox) 선 갱신 후 FieldNotify를 발송해
 *          TwoWay 바인딩 중 GetCheckedState()가 구값을 역읽기하는 엔진 결함을 방지함.
 * @date   2026-11-30
 *********************************************************************/

#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateTypes.h"
#include "Widgets/SWidget.h"
#include "Components/CheckBox.h"
#include "RichCheckBox.generated.h"

/* 독립 전방 선언 */
class SCheckBox;

/**
 * FieldNotify 선 대입·Slate 선 동기화·후 알림 규약을 준수해 안전한 TwoWay 바인딩을 지원하는 체크박스 위젯
 */
UCLASS(meta = (DisplayName = "Rich CheckBox"))
class EXTENSIONWIDGET_API URichCheckBox : public UContentWidget
{
	GENERATED_BODY()

	/* 생성자 */
public:
	URichCheckBox(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	/* 체크 상태 및 동작 설정 API */
public:
	/** 현재 체크박스가 눌려 있는 상태인지 반환함 */
	UFUNCTION(Category = "Widget", BlueprintCallable)
	bool IsPressed() const;

	/** 현재 체크박스가 Checked 상태인지 반환함 */
	UFUNCTION(Category = "Widget", BlueprintCallable)
	bool IsChecked() const;

	/** 현재 전체 체크 상태(Unchecked/Checked/Undetermined)를 반환함 */
	UFUNCTION(Category = "Widget", BlueprintCallable)
	ECheckBoxState GetCheckedState() const;

	/** 불리언 값으로 체크 상태를 설정함 (Slate 선 반영 후 FieldNotify 발송) */
	UFUNCTION(Category = "Widget", BlueprintCallable)
	void SetIsChecked(bool bInIsChecked);

	/** 체크 상태를 설정함 (Slate 선 반영 후 FieldNotify 발송) */
	UFUNCTION(Category = "Widget", BlueprintCallable)
	void SetCheckedState(ECheckBoxState InCheckedState);

	/** 체크박스 스타일을 반환함 */
	const FCheckBoxStyle& GetWidgetStyle() const;

	/** 체크박스 스타일을 설정함 */
	void SetWidgetStyle(const FCheckBoxStyle& InStyle);

	/** 마우스 클릭 판정 방식을 반환함 */
	EButtonClickMethod::Type GetClickMethod() const;

	/** 마우스 클릭 판정 방식을 설정함 */
	UFUNCTION(Category = "Button", BlueprintCallable)
	void SetClickMethod(EButtonClickMethod::Type InClickMethod);

	/** 터치 입력 판정 방식을 반환함 */
	EButtonTouchMethod::Type GetTouchMethod() const;

	/** 터치 입력 판정 방식을 설정함 */
	UFUNCTION(Category = "Button", BlueprintCallable)
	void SetTouchMethod(EButtonTouchMethod::Type InTouchMethod);

	/** 키보드/게임패드 누름 판정 방식을 반환함 */
	EButtonPressMethod::Type GetPressMethod() const;

	/** 키보드/게임패드 누름 판정 방식을 설정함 */
	UFUNCTION(Category = "Button", BlueprintCallable)
	void SetPressMethod(EButtonPressMethod::Type InPressMethod);

	/** 포커스 가능 여부를 반환함 */
	bool GetIsFocusable() const;

	/* UWidget / UVisual / UPanelWidget 인터페이스 */
public:
	virtual void SynchronizeProperties() override;
	virtual void ReleaseSlateResources(bool bInReleaseChildren) override;

#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
#endif

protected:
	virtual void OnSlotAdded(UPanelSlot* InSlot) override;
	virtual void OnSlotRemoved(UPanelSlot* InSlot) override;

	/** Slate 생성 전 포커스 가능 여부를 초기화함 */
	void InitIsFocusable(bool bInIsFocusable);

	/** Slate 생성 전 CheckedState 바인딩 대리자를 초기화함 */
	void InitCheckedStateDelegate(FGetCheckBoxState InCheckedStateDelegate);

	virtual TSharedRef<SWidget> RebuildWidget() override;
#if WITH_EDITOR
	virtual TSharedRef<SWidget> RebuildDesignWidget(TSharedRef<SWidget> InContent) override
	{
		return InContent;
	}
#endif

#if WITH_ACCESSIBILITY
	virtual TSharedPtr<SWidget> GetAccessibleWidget() const override;
#endif

	/* 내부 Slate 동기화 및 콜백 헬퍼 */
private:
	/** 체크 상태를 멤버·Slate에 선 반영한 뒤 FieldNotify와 상태 비트필드 변경 알림을 발송함 */
	void ApplyCheckedState(ECheckBoxState InNewState);

	/** Slate 체크 상태 변경 콜백 */
	void SlateOnCheckStateChangedCallback(ECheckBoxState InNewState);

	/* 이벤트 델리게이트 */
public:
	/** 사용자가 체크 상태를 변경했을 때 호출됨 */
	UPROPERTY(Category = "CheckBox|Event", BlueprintAssignable)
	FOnCheckBoxComponentStateChanged OnCheckStateChanged;

	/* 위젯 프로퍼티 */
public:
	/** 토글 버튼 내부 콘텐츠의 수평 정렬 방식 */
	UPROPERTY(Category = "Appearance", EditAnywhere, BlueprintReadOnly)
	TEnumAsByte<EHorizontalAlignment> HorizontalAlignment;

protected:
	/** 체크박스의 현재 체크 상태 (FieldNotify TwoWay 바인딩 대상) */
	UPROPERTY(Category = "Appearance", EditAnywhere, BlueprintReadWrite, Getter, Setter, BlueprintGetter = "GetCheckedState", BlueprintSetter = "SetCheckedState", FieldNotify)
	ECheckBoxState CheckedState;

	/** CheckedState 레거시 바인딩 대리자 */
	UPROPERTY()
	FGetCheckBoxState CheckedStateDelegate;

	/** 체크박스 비주얼 스타일 */
	UPROPERTY(Category = "Style", EditAnywhere, BlueprintReadWrite, Getter, Setter, meta = (DisplayName = "Style"))
	FCheckBoxStyle WidgetStyle;

	/** 마우스 클릭 판정 방식 */
	UPROPERTY(Category = "Interaction", EditAnywhere, BlueprintReadWrite, Getter, Setter, BlueprintSetter = "SetClickMethod", AdvancedDisplay)
	TEnumAsByte<EButtonClickMethod::Type> ClickMethod;

	/** 터치 입력 판정 방식 */
	UPROPERTY(Category = "Interaction", EditAnywhere, BlueprintReadWrite, Getter, Setter, BlueprintSetter = "SetTouchMethod", AdvancedDisplay)
	TEnumAsByte<EButtonTouchMethod::Type> TouchMethod;

	/** 키보드/게임패드 누름 판정 방식 */
	UPROPERTY(Category = "Interaction", EditAnywhere, BlueprintReadWrite, Getter, Setter, BlueprintSetter = "SetPressMethod", AdvancedDisplay)
	TEnumAsByte<EButtonPressMethod::Type> PressMethod;

	/** 체크박스 포커스 가능 여부 */
	UPROPERTY(Category = "Interaction", EditAnywhere, BlueprintReadOnly, Getter)
	bool IsFocusable;

	/* 내부 Slate 위젯 및 바인딩 매크로 */
protected:
	TSharedPtr<SCheckBox> MyCheckbox;

	PROPERTY_BINDING_IMPLEMENTATION(ECheckBoxState, CheckedState)
};
