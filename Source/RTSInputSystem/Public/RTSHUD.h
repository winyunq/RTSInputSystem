// Copyright 2024 Jesus Bracho All Rights Reserved.

#pragma once

#include <CoreMinimal.h>
#include "GameFramework/HUD.h"
#include "RTSHUD.generated.h"

/**
 * @brief 光标悬停目标与本地玩家的语义关系，用于驱动星际2风格指针反馈。
 */
enum class ERTSPointerHoverRelation : uint8
{
	None,
	Friendly,
	Neutral,
	Enemy,
	Unselectable
};

/**
 * @brief 处理 HUD 的框选显示和屏幕选区请求。
 * @details 记录框选开始与更新位置，并可按屏幕位置解析选择目标。
 *
 * ```
 * 屏幕拖选起点 / 终点 → 选框显示
 * 结束选择 → 按屏幕范围解析受选单位
 * ```
 */
UCLASS()
class RTSINPUTSYSTEM_API ARTSHUD : public AHUD
{
	GENERATED_BODY()

public:
	ARTSHUD();

	/** Execute the RTS selection query without requiring an ARTSHUD instance. */
	static void PerformScreenSelection(
		APlayerController* PlayerController,
		class URTSSelector* SelectorComponent,
		const FVector2D& StartPoint,
		const FVector2D& EndPoint,
		float ClickThresholdSq = 1.0f);

	/**
	 * Resolves exactly one controllable selectable under a screen point.
	 * Actor and Mass hits are depth-arbitrated so a click can never return both.
	 */
	static bool ResolveSingleSelectableAtScreenPosition(
		APlayerController* PlayerController,
		const FVector2D& ScreenPosition,
		AActor*& OutActor,
		struct FEntityHandle& OutEntity,
		FVector& OutWorldLocation);

	/**
	 * Resolves the closest Actor or Mass unit under a screen point without filtering out
	 * enemies, neutrals, or unselectable targets, returning its semantic relation to the local player.
	 */
	static ERTSPointerHoverRelation ResolvePointerHoverTarget(
		APlayerController* PlayerController,
		const FVector2D& ScreenPosition,
		AActor*& OutActor,
		struct FEntityHandle& OutEntity,
		FVector& OutWorldLocation);
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Selection Box")
	FLinearColor SelectionBoxColor;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Selection Box")
	float SelectionBoxThickness;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Selection Box")
	FLinearColor SelectionBoxFillColor;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Selection Box")
	float MinSelectionSizeSq;

	UFUNCTION(BlueprintCallable, Category = "Selection Box")
	void BeginSelection(const FVector2D& StartPoint);

	UFUNCTION(BlueprintCallable, Category = "Selection Box")
	void UpdateSelection(const FVector2D& EndPoint);

	UFUNCTION(BlueprintCallable, Category = "Selection Box")
	void EndSelection();

	UFUNCTION(BlueprintNativeEvent, Category = "Selection Box")
	void DrawSelectionBox(const FVector2D& StartPoint, const FVector2D& EndPoint);

	UFUNCTION(BlueprintNativeEvent, Category = "Selection Box")
	void PerformSelection();

protected:
	/** Draw the selection box */
	void DrawSelectionMarquee();

	virtual void DrawHUD() override;

private:
	void PerformMassSelection(TArray<struct FEntityHandle>& OutEntities);

	bool bIsDrawingSelectionBox;
	FVector2D SelectionStart;
	FVector2D SelectionEnd;
};
