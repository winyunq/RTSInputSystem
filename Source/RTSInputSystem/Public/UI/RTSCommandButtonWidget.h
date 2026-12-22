// Copyright 2024 Winy unq All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Data/RTSCommandButton.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "RTSSelectionStructs.h"
#include "RTSCommandButtonWidget.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCommandButtonClicked, const FGameplayTag&, CommandTag);

class URTSCommanderGridWidget;

/**
 * A Single Button in the Command Grid.
 * Displays Icon, handles clicks, shows tooltip.
 * @brief 显示单条命令并向面板报告点击。
 * @details 保存按钮定义和展示上下文，将条件、进度等状态用于界面表现。
 * 
 * ```
 * 命令定义 + 单位上下文 → 可用性 / 图标 / 进度 → 控件
 * 鼠标 / 热键 → HandleClicked → OnCommandClicked(控件)
 * ```
 */
UCLASS()
class RTSINPUTSYSTEM_API URTSCommandButtonWidget : public UUserWidget
{
	GENERATED_BODY()
	friend class URTSCommanderGridWidget;
	friend class FRTSCommandStateFrameTest;

public:
	
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
    virtual void NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
    virtual void NativeOnMouseLeave(const FPointerEvent& InMouseEvent) override;
    virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

	UFUNCTION(BlueprintCallable, Category = "RTS Command")
	void Init(URTSCommandButton* InData, AActor* InContext = nullptr, FKey InOverrideHotkey = FKey());

	/** Shows the same command button inside a production/research activity slot. */
	void InitProgressItem(const FRTSTimedCommandInstance& ProgressItem, AActor* InContext, float IconSize = 144.0f);
	/** Prepares a reusable empty queue frame with its fixed position as the default face. */
	void InitEmptyProgressSlot(int32 SlotNumber, float IconSize);

	/**
	 * @brief 以只读行为徽章模式初始化同一按钮控件（默认 32px、不可点击、仅悬停弹出延迟 Tooltip）。
	 * @details 命令面板、生产/研发队列与行为徽章复用同一套 UMG 按钮样式（CommandButton_C），仅交互回调与尺寸不同。
	 * @ProductDocument
	 */
	void InitBehaviorBadge(const FRTSUnitData::FBehaviorDisplayData& Behavior, float IconSize = 32.0f);
	void BindCommandState(const TArray<FRTSUnitData>& Owners);

	/** Returns the underlying data asset for this button. */
    UFUNCTION(BlueprintCallable, Category = "RTS Command")
    URTSCommandButton* GetData() const { return ButtonData; }

	FName GetProgressItemId() const { return ProgressItemId; }
	bool IsProgressItemMode() const { return bProgressItemMode; }

	UFUNCTION(BlueprintCallable, Category = "RTS Command")
	void SetIsDisabled(bool bDisabled);

	/** Applies the persistent highlight for the command currently owning the selection. */
	void SetCommandActive(bool bActive);

	/** Mirrors the physical pressed/released state of the keyboard shortcut. */
	void SetKeyboardPressed(bool bPressed);

	/** Updates this button from its bound command state. */
	virtual void RefreshCommandState();

	/** Description saved when this button was bound or its command state changed. */
	FText GetTooltipDescription() const;
	const FRTSCommandState& GetTooltipState() const { return CommandState; }
	const FKey& GetCommandHotkey() const { return CommandHotkey; }

	


	public:
		/**
		 * @brief 传递被点击的命令控件。
		 * @details 订阅者通过控件读取命令定义和当前界面上下文。
		 */
		TMulticastDelegate<void(URTSCommandButtonWidget*)> OnCommandClicked;

	

	
	private:
	
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> MainButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> IconImage;

    // Cooldown Overlay (Image with Dynamic Material)
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UImage> CooldownImage;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<class UTextBlock> DisplayNameText;

    // Auto-Cast Border (Image or Border)
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UImage> AutoCastBorder;

	/** Command count, or the centered default number on an empty queue frame. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<class UTextBlock> QueueCountText;

	// The data asset backing this button
	UPROPERTY()
	TObjectPtr<URTSCommandButton> ButtonData;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> CooldownMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> AutoCastMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UObject> ProgressActionTarget;

	FName ProgressItemId = NAME_None;
	bool bProgressItemMode = false;
	bool bBehaviorBadgeMode = false;
	FText BehaviorBadgeTitle;
	FText BehaviorBadgeTooltip;
	bool bCanCancelProgressItem = false;
	bool bResearchCopy = false;
	bool bReturnOnCancel = false;
	bool bProgressResolved = false;
	FKey CommandHotkey;
	FEntityHandle CommandOwnerEntity;
	FEntityHandle ProgressOwnerEntity;
	TWeakObjectPtr<AActor> ProgressOwnerActor;
	TArray<TPair<TWeakObjectPtr<UObject>, FName>> BoundProgressSources;
	TArray<TWeakObjectPtr<UObject>> CommandStateDependencies;
	FRTSCommandState CommandState;
	FRTSCommandState ResolveCommandState() const;
	void SubscribeCommandState();
	void OnCommandProgressChanged(UObject* Provider, FName SourceId, FGuid ResolvedId, bool bCancelled);

    // State tracking for efficient updates
	bool bIsCooldownActive = false;
	bool bCommandActive = false;
	bool bKeyboardPressed = false;
	bool bPointerPressed = false;
	bool bPointerHovered = false;
	bool bIsDisabledVisual = false;
	bool bHasDefaultBackgroundColor = false;
	bool bHasDefaultButtonStyle = false;
	FLinearColor DefaultBackgroundColor = FLinearColor::White;
	FButtonStyle DefaultButtonStyle;

	// Matches project WW2 palette (MI_WW2_Selected / MI_WW2_Hover / MI_WW2_Pressed burnished brass).
	UPROPERTY(EditAnywhere, Category = "RTS Command|Feedback")
	FLinearColor ActiveCommandTint = FLinearColor(0.84f, 0.70f, 0.38f, 1.0f);

	UPROPERTY(EditAnywhere, Category = "RTS Command|Feedback")
	FLinearColor KeyboardPressedTint = FLinearColor(1.00f, 0.86f, 0.48f, 1.0f);

	UPROPERTY(EditAnywhere, Category = "RTS Command|Feedback")
	FLinearColor HoverIconTint = FLinearColor(1.10f, 1.06f, 0.98f, 1.0f);

	UPROPERTY(EditAnywhere, Category = "RTS Command|Feedback")
	FLinearColor DisabledIconTint = FLinearColor(0.42f, 0.44f, 0.40f, 0.62f);

	UPROPERTY(EditAnywhere, Category = "RTS Command|Feedback")
	FLinearColor AutoCastBrassColor = FLinearColor(0.86f, 0.72f, 0.36f, 1.0f);

    // The context actor (to query state)
    UPROPERTY()
    TWeakObjectPtr<AActor> ContextActor;

    // The class to use for tooltips - MOVED TO GRID
    // UPROPERTY(EditAnywhere, Category = "UI")
    // TSubclassOf<class URTSTooltipWidget> TooltipWidgetClass;
	// @brief 对持有命令定义的控件发布点击事件。
	// @details 事件传递当前控件，命令面板用 GetData 读取被点击的原按钮定义。

	UFUNCTION()
	void HandleClicked();

	UFUNCTION()
	void HandleProgressClicked();
    
    UFUNCTION()
    void HandleHovered();

	UFUNCTION()
	void HandleUnhovered();

	UFUNCTION()
	void HandleButtonPressed();

	UFUNCTION()
	void HandleButtonReleased();

	void ApplyInteractionVisualState();
	void ApplyAutoCastMaterialState(bool bEnabled);

    TOptional<EButtonClickMethod::Type> AuthoredClickMethod;

    double NextPointerRepeatTime = 0.0;
};
