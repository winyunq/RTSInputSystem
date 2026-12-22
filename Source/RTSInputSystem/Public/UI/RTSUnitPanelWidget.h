// Copyright 2024 Winy unq All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "RTSSelectionStructs.h"
#include "RTSUnitPanelWidget.generated.h"

class UPanelWidget;
class UBorder;
class UTextBlock;
class UWidget;
class URTSCommandButtonWidget;
class URTSUnitIconWidget;
class UProgressBar;
class USizeBox;
class USlider;
class SBox;
class SWidget;

/**
 * Main Selection Panel. Handles Empty, Single, List, and Summary routes.
 * @brief 在单位信息面板中显示选中内容。
 * @details 从选区、控制组与命令进度事件取得数据，按当前显示模式刷新单位详情或网格。
 * 
 * ```
 * 选区 / 控制组 / 进度 → 面板路由
 *                     ├→ 单位详情
 *                     └→ 单位网格 / 进度槽位
 * ```
 */
UCLASS()
class RTSINPUTSYSTEM_API URTSUnitPanelWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;



	UFUNCTION()
	void OnCommandTargetingChanged(FGameplayTag CommandTag);
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
	virtual FReply NativeOnMouseWheel(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

	/**
	 * @brief 根据新的选区视图刷新单位面板。
	 * @details 把选区事件交给 RefreshGrid，由当前显示模式选择呈现方式。
	 * @param View 选区事件携带的最新视图。
	 */
	UFUNCTION()
	void OnSelectionUpdated(const FRTSSelectionView& View);

	UFUNCTION()
	void OnControlGroupsUpdated(const FRTSControlGroupsView& View);

	void OnCommandProgressChanged(UObject* ProgressProvider, FName SourceId, FGuid ResolvedId, bool bCancelled);

	/**
	* Class of the item widget to spawn in the list.
	* Must be set in Blueprint (WBP_RTSUnitIcon).
	*/
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RTS Selection")
	TSubclassOf<URTSUnitIconWidget> UnitIconClass;

	// The class to use for each unit icon. 
	// If set in Editor, we use this. If nullptr, we try to detect from the first child in Designer.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RTS Selection")
	TSubclassOf<UUserWidget> IconWidgetClass;

	// Optional: The class for the "Count" widget in Summary mode.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RTS Selection")
	TSubclassOf<UUserWidget> CountWidgetClass;

	/** Same button Blueprint used by the right-side command card. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RTS Selection|Activity")
	TSubclassOf<URTSCommandButtonWidget> CommandButtonWidgetClass;

	// -- Bind Widgets --
	
	/**
	 * Max items to show in the grid. 
	 * Calculated automatically as MaxRows * MaxColumns.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RTS Selection")
	int32 ItemsPerPage = 24;

	/** Icon artwork size only. The full cell uses the shared command button footprint and padding. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RTS Selection")
	int32 IconSlotSize = 128;

	/** Fixed header reserve for formation/control-group information inside UnitPanel. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RTS Selection")
	float PanelHeaderHeight = 44.0f;

	/** Fixed column count, at least 8. Template children never determine capacity. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RTS Selection")
	int32 MaxColumns = 8;

	/** Fixed row count, at least 3. Template children never determine capacity. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RTS Selection")
	int32 MaxRows = 3;

	// Optional UnitPanel visual shell. The C++ widget owns fixed outer bounds.
	UPROPERTY(meta = (BindWidgetOptional))
	UBorder* UnitPanelFrame;

	// Three overlaid routes share one fixed content area.
	UPROPERTY(meta = (BindWidgetOptional))
	UWidget* SingleUnitPanel;
	UPROPERTY(Transient)
	TObjectPtr<UUserWidget> TargetingDetailWidget;

	// Research and weapons/armor share the right half of the single-unit body.
	UPROPERTY(meta = (BindWidgetOptional))
	UWidget* UnitRosterPane;

	UPROPERTY(meta = (BindWidgetOptional))
	UWidget* WeaponArmorPanel;

	UPROPERTY(meta = (BindWidgetOptional))
	USizeBox* UnitPanelRouteBounds;

	UPROPERTY(meta = (BindWidgetOptional))
	USizeBox* UnitPanelHeaderBounds;

	UPROPERTY(meta = (BindWidgetOptional))
	UPanelWidget* SummaryIconContainer;

	UPROPERTY(meta = (BindWidgetOptional))
	UPanelWidget* ActivityQueueContainer;

	// Individual-unit list grid; summary and production use their own containers.
	// Child 0 can be a unit icon template; runtime builds the fixed grid pool from it.
	UPROPERTY(meta = (BindWidget))
	UPanelWidget* IconContainer;





private:


	void ApplySelectionPanelLayoutSettings();
	void ApplyFixedPanelSlotLayout();
	FVector2D CalculateFixedPanelSize() const;
	FVector2D GetSelectionCellSize() const;
	void ApplyFixedPanelBounds();
	void BuildSelectionGrid(UPanelWidget* Container, TArray<URTSUnitIconWidget*>& Slots, bool bSummary);
	void SetContentRoute(ERTSSelectionMode Mode);

	// Pool of re-usable icon widgets
	UPROPERTY()
	TArray<URTSUnitIconWidget*> IconSlots;

	UPROPERTY()
	TArray<URTSUnitIconWidget*> SummaryIconSlots;

	// References to actual moved or copied command buttons currently shown here.
	UPROPERTY()
	TArray<URTSCommandButtonWidget*> ProgressButtonSlots;

	// Empty fixed queue cells are frames, never stand-ins for live research buttons.
	UPROPERTY()
	TArray<URTSCommandButtonWidget*> EmptyQueueFrames;


	// Pool of re-usable count widgets (for Summary mode)
	UPROPERTY()
	TArray<UTextBlock*> CountSlots;

	TSharedPtr<SBox> FixedPanelBoundsBox;
	FVector2D SelectionButtonSize = FVector2D(144.0f, 144.0f);
	FMargin SelectionSlotPadding = FMargin(4.0f);
	bool bHasAssignedControlGroups = false;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HealthValueTextWidget;

	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> HealthBarWidget;

	FRTSUnitData DisplayedSingleUnitData;
	FDelegateHandle CommandProgressChangedHandle;
	FDelegateHandle UnitHealthChangedHandle;

	void RefreshGrid(const FRTSSelectionView& View);
	void ShowEmptyContent();
	void ShowSingleContent(const FRTSUnitData& Data);
	void ShowGridContent(const FRTSSelectionView& View);

	UFUNCTION()
	void OnSelectionScrolled(float Value);

	UPROPERTY(Transient)
	TObjectPtr<USlider> SelectionScroll;

	int32 FirstVisibleSelectionIndex = 0;
	void ShowCommandProgressItems(const FRTSUnitData& OwnerData, FGuid ResolvedId = FGuid(), bool bCancelled = false);
	void RefreshSingleUnitDetail(const FRTSUnitData& Data);
	void RefreshSingleUnitHealth(const FRTSUnitData& Data);
	void OnUnitHealthChanged(const FEntityHandle& Entity, float CurrentHealth, float MaximumHealth);
	void RefreshSingleUnitActivity(const FRTSUnitData& Data);
	void HideGridSlots();
	UWidget* FindDescendantWidgetByName(UWidget* RootWidget, FName WidgetName) const;


    FEntityHandle BehaviorDisplayEntity;
	TArray<FSimpleDelegate> BehaviorDisplayUnbinds;
	TMap<FName, UWidget*> BehaviorDisplayIcons;
};
