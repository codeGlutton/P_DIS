#include "UI/ViewModel/Common/BBMLoadingViewModel.h"
#include "Global/BBMGlobalLogic.h"
#include "Global/DISGlobalSubsystem.h"

UBBMLoadingViewModel::UBBMLoadingViewModel()
{
	bApplyWorldPauseAndTimeDilation = false;
}

void UBBMLoadingViewModel::RefreshRandomTip()
{
	const UBBMGlobalLogic* GlobalLogic = (GetWorld() != nullptr) ? UDISGlobalSubsystem::GetLogic<UBBMGlobalLogic>(this) : nullptr;
	const FText NewTip = (GlobalLogic != nullptr) ? GlobalLogic->GetRandomLoadingTip() : FText::GetEmpty();

	// FText에는 operator==가 없으므로 IdenticalTo 비교로 동일 텍스트 재전파를 방지함
	if (CurrentTip.IdenticalTo(NewTip) == false)
	{
		CurrentTip = NewTip;
		UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(CurrentTip);
	}
}

void UBBMLoadingViewModel::OnStartOpening()
{
	RefreshRandomTip();

	Super::OnStartOpening();
}
