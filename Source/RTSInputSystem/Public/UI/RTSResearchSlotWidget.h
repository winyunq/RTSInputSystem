// Copyright 2024 Winy unq All Rights Reserved.

#pragma once

#include "Blueprint/UserWidget.h"
#include "RTSSelectionStructs.h"
#include "RTSResearchSlotWidget.generated.h"

class UHorizontalBox;
class UProgressBar;
class UTextBlock;
class UVerticalBox;
class URTSCommandButtonWidget;

/**
 * @brief 统一的生产/研发进度条槽位控件。
 * @details 左侧嵌入可复用的 URTSCommandButtonWidget（点击取消队列），右侧显示统一进度条与暂停状态；
 *          二次开发项目只需在 UMG 中继承或调整样式，无需另写进度条逻辑。
 * @code{.unparsed}
 * FRTSTimedCommandInstance + URTSCommandButtonWidget ──→ ShowTask() ──→ 统一进度条 + 状态文本
 * @endcode
 * @ProductDocument
 */
UCLASS()
class RTSINPUTSYSTEM_API URTSResearchSlotWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void ShowTask(URTSCommandButtonWidget& Button, const FRTSTimedCommandInstance& Item);
	void ClearTask();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> Row;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> Info;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Status;

	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> Progress;

	UPROPERTY(Transient)
	FRTSTimedCommandInstance Task;
};
