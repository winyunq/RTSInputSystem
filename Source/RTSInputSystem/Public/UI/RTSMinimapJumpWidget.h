// Copyright Winyunq, 2025. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "RTSMinimapJumpWidget.generated.h"

class UActorComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMinimapWorldLocation, const FVector&, WorldLocation);

/**
 * URTSMinimapJumpWidget
 *
 * 覆盖在小地图之上的自包含透明交互控件。
 * 负责提供可命中的透明 surface、渲染相机视锥体，并把左键转换为相机跳转、右键转换为移动命令。
 * @brief 将小地图坐标输入交给镜头或命令目标流程。
 * @details 维护世界与小地图坐标的转换，并显示镜头视域和临时位置标记。
 * 
 * ```
 * 小地图坐标 ↔ 世界坐标
 * 点击世界位置 ├→ 当前瞄准命令
 *              ├→ 位置命令
 *              └→ 镜头跳转
 * ```
 */
UCLASS(BlueprintType, Blueprintable, meta=(DisplayName="RTS Minimap Jump Widget"))
class RTSINPUTSYSTEM_API URTSMinimapJumpWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	URTSMinimapJumpWidget(const FObjectInitializer& ObjectInitializer);

	UFUNCTION(BlueprintCallable, Category = "Minimap|Jump")
	void InitializeJumpWidget();

	/** The next map click selects a location instead of moving the camera. */
	void SetLocationPicking(bool bEnabled) { bLocationPicking = bEnabled; }
	void ShowLocationMarker(const FVector& Location, const FLinearColor& Color);

	/**
	 * @brief 在小地图上推送收缩锁定式战术脉冲（直径从 StartDiameterPixels 收缩至 LockDiameterPixels 后小幅波动）。
	 * @details 默认 96px 收缩锁定到 64px（512px 小地图占比 18.75% → 12.5%，半径 48px → 32px），无活跃脉冲时零 Timer/Tick 开销，最多并发 8 个。
	 */
	UFUNCTION(BlueprintCallable, Category = "Minimap|Alert")
	void PushAlertPing(const FVector& WorldLocation, const FLinearColor& Color, float Duration = 1.25f, float LockDiameterPixels = 64.0f, float StartDiameterPixels = 96.0f);

	UPROPERTY(BlueprintAssignable, Category = "Minimap")
	FOnMinimapWorldLocation OnLocationPicked;

	/**
	 * Confirms the selector's active targeted command when ScreenPosition is
	 * inside this minimap. Returns true when the pointer belongs to this widget,
	 * even if that target type cannot be resolved from a minimap coordinate.
	 */
	bool HandlePendingTargetConfirmationAtScreenPosition(const FVector2D& ScreenPosition);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
#endif

	// --- Input Handling ---
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

private:
	/** 将世界坐标转换为 Widget 局部坐标 (用于绘制) */
	FVector2D ConvertWorldToWidgetLocal(const FVector2D& WorldPos, const FVector2D& WidgetSize) const;

	/** 将 Widget 局部坐标转换为世界坐标 (用于点击) */
	FVector2D ConvertWidgetLocalToWorld(const FVector2D& LocalPos, const FVector2D& WidgetSize) const;

	void BindRTSCameraFrustumUpdates();
	void HandleMinimapFrustumUpdated();
	UActorComponent* FindRTSCameraJumpComponent() const;
	bool TryJumpToWorldLocation(const FVector& WorldLocation);
	void RequestWorldLocation(const FVector2D& WorldPos);
	FVector ResolveCommandWorldLocation(const FVector2D& WorldPos) const;
	bool TryCommitPendingCommand(const FVector& WorldLocation) const;
	/**
	 * @brief 从小地图位置发起移动命令。
	 * @details 取得本地选区子系统和移动标签，读取 Shift 排队状态后交给位置命令入口。
	 * @param WorldLocation 由小地图换算得到的目标世界坐标。
	 * @return 已调用选区位置命令入口时为 true。
	 */
	bool TryIssueMoveCommand(const FVector& WorldLocation) const;
	void RequestMoveCommand(const FVector2D& WorldPos);
	void LoadMapRegionBounds();

protected:
	/** 是否绘制当前相机视锥线。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minimap|Jump")
	bool bDrawCameraFrustum = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minimap|Jump", meta = (EditCondition = "bDrawCameraFrustum"))
	FLinearColor FrustumLineColor = FLinearColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minimap|Jump", meta = (ClampMin = "0.0", UIMin = "0.0", EditCondition = "bDrawCameraFrustum"))
	float FrustumLineThickness = 2.0f;

	/** 点击/拖动时自动寻找 RTS 相机组件并调用 jumpTo。关闭后只广播 OnWorldLocationRequested。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minimap|Jump")
	bool bAutoJumpToRTSCamera = true;

private:
	TWeakObjectPtr<UActorComponent> CachedJumpComponent;
	bool bLocationPicking = false;
	struct FMinimapAlertPing
	{
		FVector WorldLocation = FVector::ZeroVector;
		FLinearColor Color = FLinearColor(0.95f, 0.22f, 0.16f, 1.0f);
		double StartTime = 0.0;
		float Duration = 1.2f;
		float LockDiameterPixels = 64.0f;
		float StartDiameterPixels = 96.0f;
	};
	static constexpr int32 MaxAlertPings = 8;
	TArray<FMinimapAlertPing> AlertPings;
	FTimerHandle AlertPingTimerHandle;
	void TickAlertPings();

	FVector MarkerLocation = FVector::ZeroVector;
	FLinearColor MarkerColor = FLinearColor::Yellow;
	double MarkerExpiresAt = 0.0;

	/** 缓存从 MapRegion.ini 读取的地图边界 */
	FVector MapOrigin = FVector::ZeroVector;
	FVector MapExtents = FVector(32768.0f, 32768.0f, 1.0f); // 缺省大小 65536，半长宽为 32768

public:
	/** 点击或拖动小地图时广播世界坐标；默认也会尝试自动调用 RTS 相机 jumpTo。 */
	UPROPERTY(BlueprintAssignable, Category = "Minimap|Jump")
	FOnMinimapWorldLocation OnWorldLocationRequested;

	/** 是否正在拖动小地图 */
	bool bIsDragging = false;
};
