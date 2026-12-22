// Copyright 2024 Winy unq All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Data/RTSCommandButton.h"
#include "RTSTooltipWidget.generated.h"

class UTextBlock;
class UImage;
class UTexture2D;
class UDataTable;
class UHorizontalBox;
class UVerticalBox;
class USizeBox;
class URTSCommandButtonWidget;

/**
 * A Rich Tooltip for RTS Commands.
 * Displays Name, Description, Cost, Cooldown.
 * @brief 显示单位或命令的工具提示内容。
 * @details 按配置应用风格，使用费用和效果行显示相应信息。
 * 
 * ```
 * 标题 / 描述 / 费用行 / 效果行 → 更新提示 → 样式化控件
 * ```
 */
UCLASS()
class RTSINPUTSYSTEM_API URTSTooltipWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	// Update Tooltip UI from Data
	UFUNCTION(BlueprintCallable, Category = "RTS Tooltip")
	void UpdateTooltip(URTSCommandButton* Data, AActor* Executor = nullptr, URTSCommandButtonWidget* SourceButton = nullptr);

	UFUNCTION(BlueprintCallable, Category = "RTS Tooltip")
	void SetTooltipContent(const FText& InTitle, const FRTSCommandState& InState, UTexture2D* InIcon);

	/** Uses the actual host width, including this tooltip's authored padding. */
	void SetContentWidth(float Width);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<class URichTextBlock> DescriptionText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UHorizontalBox> CostsBox;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UHorizontalBox> DurationRow;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UVerticalBox> EffectRowsBox;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<USizeBox> ContentBox;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> HotkeyText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> DurationText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<class URichTextBlock> RequirementsText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> StatusText;

	// Optional icon
    UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> IconImage;

	/** Authored references are loaded with the widget; hover never imports or searches for art. */
	UPROPERTY(EditDefaultsOnly, Category = "Style")
	TMap<FName, TObjectPtr<UTexture2D>> ValueIcons;

    // --- Style Config (Start) ---
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Style", meta = (ClampMin = "8", ClampMax = "64"))
    int32 DefaultFontSize = 32;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Style", meta = (ClampMin = "8", ClampMax = "64"))
    int32 DescriptionFontSize = 28;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Style", meta = (ClampMin = "8", ClampMax = "64"))
    int32 CostFontSize = 28;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Style", meta = (ClampMin = "120.0", ClampMax = "800.0"))
    float TooltipWrapTextAt = 512.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Style")
    TObjectPtr<UDataTable> UnifiedRichTextStyleSet;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Style")
    FLinearColor TitleColor = FLinearColor(0.78f, 0.68f, 0.43f, 1.0f);

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Style")
    FLinearColor DescriptionColor = FLinearColor(0.78f, 0.76f, 0.68f, 1.0f);

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Style")
    FLinearColor CostColor = FLinearColor(0.46f, 0.78f, 0.42f, 1.0f);
    
    virtual void NativeConstruct() override;

private:
	void ApplyConfiguredStyle();
	void SetCostRows(const TArray<FRTSCommandCost>& Costs);
	void SetEffectRows(const TArray<FRTSCommandTooltipRow>& Rows);

    public:
	static URTSTooltipWidget* CreateTextTooltip(UUserWidget* Owner, const FText& Title,
		const FText& Description, UTexture2D* Icon = nullptr)
	{
		if (Title.IsEmpty() && Description.IsEmpty())
		{
			return nullptr;
		}

		static TWeakObjectPtr<UClass> TooltipClass;
		if (!TooltipClass.IsValid())
		{
			TooltipClass = LoadClass<URTSTooltipWidget>(nullptr,
				TEXT("/Game/UI/HeadUpDisplay/ControlGird/ButtonMessage.ButtonMessage_C"));
		}
		if (TooltipClass.IsValid())
		{
			if (URTSTooltipWidget* Widget = CreateWidget<URTSTooltipWidget>(Owner, TooltipClass.Get()))
			{
				FRTSCommandState Detail;
				Detail.Description = Description;
				Widget->SetTooltipContent(Title, Detail, Icon);
				return Widget;
			}
		}
		return nullptr;
	};
};
