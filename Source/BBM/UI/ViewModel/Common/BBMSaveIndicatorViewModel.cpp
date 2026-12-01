#include "UI/ViewModel/Common/BBMSaveIndicatorViewModel.h"

UBBMSaveIndicatorViewModel::UBBMSaveIndicatorViewModel()
{
	MinHoldDuration = 1.0f; // 최소 유지 시간 설정 (예: 0.5초)
	bApplyWorldPauseAndTimeDilation = false; // 월드 일시정지 및 시간 지연 적용 여부 설정
}
