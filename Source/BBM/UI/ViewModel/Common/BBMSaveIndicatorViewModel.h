/*****************************************************************//**
 * @file   BBMSaveIndicatorViewModel.h
 * @brief  BBM(비트 배낭 상인) 세이브 인디케이터 MVVM 뷰모델 정의
 * @details 게임 데이터 저장 시작 및 완료 이벤트에 연동되어 세이브 인디케이터 위젯의 Open/Close 애니메이션 전환 상태를 제어함
 * @date   2026-12-01
 *********************************************************************/

#pragma once

#include "CoreMinimal.h"
#include "ViewModel/WorldHoldViewModelBase.h"
#include "BBMSaveIndicatorViewModel.generated.h"

/**
 * BBM 세이브 인디케이터 MVVM 뷰모델
 * UWorldViewModelBase의 OpenWithAnim/CloseWithAnim 전환 상태 및 FieldNotify(IsOpen, IsShowing)를 그대로 제공함
 */
UCLASS(BlueprintType, Blueprintable, meta = (DisplayName = "BBM Save Indicator ViewModel"))
class BBM_API UBBMSaveIndicatorViewModel : public UWorldHoldViewModelBase
{
	GENERATED_BODY()

	/* 생성자 */
public:
	UBBMSaveIndicatorViewModel();
};
