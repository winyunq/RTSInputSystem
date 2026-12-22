// Copyright Winyunq, 2025. All Rights Reserved.

#include "UI/RTSMinimapJumpWidget.h"
#include "RTSCamera.h"
#include "RTSSelectionSubsystem.h"
#include "RTSSelector.h"
#include "Blueprint/WidgetTree.h"
#include "Components/ActorComponent.h"
#include "Components/Border.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Rendering/DrawElements.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"
#include "Engine/World.h"
#include "TimerManager.h"

/**
 * @brief 构造小地图交互控件，由 RTSCamera::onMinimapFrustumUpdated 驱动按需重绘。
 * @warning 严禁在此调用 ForceVolatile(true)，也严禁另起定时器轮询重绘。
 */
URTSMinimapJumpWidget::URTSMinimapJumpWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetVisibility(ESlateVisibility::Visible);
}

TSharedRef<SWidget> URTSMinimapJumpWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UBorder* InputSurface = WidgetTree->ConstructWidget<UBorder>(
			UBorder::StaticClass(), TEXT("MinimapInputSurface"));
		InputSurface->SetBrushColor(FLinearColor::Transparent);
		InputSurface->SetVisibility(ESlateVisibility::HitTestInvisible);
		WidgetTree->RootWidget = InputSurface;
	}

	return Super::RebuildWidget();
}

void URTSMinimapJumpWidget::NativeConstruct()
{
	Super::NativeConstruct();
	InitializeJumpWidget();
}

void URTSMinimapJumpWidget::InitializeJumpWidget()
{
	SetVisibility(ESlateVisibility::Visible);
	SetIsFocusable(true);

	if (APlayerController* PlayerController = GetOwningPlayer())
	{
		PlayerController->bEnableClickEvents = true;
		PlayerController->bEnableMouseOverEvents = true;
	}

	CachedJumpComponent = FindRTSCameraJumpComponent();
	LoadMapRegionBounds();
	BindRTSCameraFrustumUpdates();
}

void URTSMinimapJumpWidget::NativeDestruct()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(AlertPingTimerHandle);
	}
	AlertPings.Reset();
	if (URTSCamera* RTSCamera = Cast<URTSCamera>(CachedJumpComponent.Get()))
	{
		RTSCamera->onMinimapFrustumUpdated.RemoveAll(this);
	}

	Super::NativeDestruct();
}

/**
 * @brief 从已绑定的 RTSCamera 复用权威地图边界，避免重复解析 MapRegion.ini。
 * @warning 严禁在此处复制 RTSCamera::LoadMapRegionIni 的文件读取逻辑。
 */
void URTSMinimapJumpWidget::LoadMapRegionBounds()
{
	if (URTSCamera* RTSCamera = Cast<URTSCamera>(CachedJumpComponent.Get()))
	{
		if (RTSCamera->getResolvedMovementBounds(MapOrigin, MapExtents))
		{
			return;
		}
	}
}

void URTSMinimapJumpWidget::BindRTSCameraFrustumUpdates()
{
	URTSCamera* RTSCamera = Cast<URTSCamera>(CachedJumpComponent.Get());
	if (!RTSCamera)
	{
		return;
	}

	RTSCamera->onMinimapFrustumUpdated.RemoveAll(this);
	RTSCamera->onMinimapFrustumUpdated.AddUObject(this, &URTSMinimapJumpWidget::HandleMinimapFrustumUpdated);
	RTSCamera->updateMinimapFrustum();
}

void URTSMinimapJumpWidget::HandleMinimapFrustumUpdated()
{
	Invalidate(EInvalidateWidgetReason::Paint);
}

#if WITH_EDITOR
const FText URTSMinimapJumpWidget::GetPaletteCategory()
{
	return NSLOCTEXT("RTSInputSystem", "RTSMinimapJumpWidgetPaletteCategory", "RTS Input System");
}
#endif

int32 URTSMinimapJumpWidget::NativePaint(
	const FPaintArgs& Args,
	const FGeometry& AllottedGeometry,
	const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements,
	int32 LayerId,
	const FWidgetStyle& InWidgetStyle,
	bool bParentEnabled) const
{
	int32 MaxLayerId = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	if (GetWorld() && GetWorld()->GetTimeSeconds() < MarkerExpiresAt)
	{
		const FVector2D Center = ConvertWorldToWidgetLocal(FVector2D(MarkerLocation), AllottedGeometry.GetLocalSize());
		const float DrawScale = FMath::Max(AllottedGeometry.GetAccumulatedLayoutTransform().GetScale(), 0.01f);
		const float Radius = 12.0f / DrawScale;
		TArray<FVector2D> Diamond = { Center + FVector2D(0, -Radius), Center + FVector2D(Radius, 0),
			Center + FVector2D(0, Radius), Center + FVector2D(-Radius, 0), Center + FVector2D(0, -Radius) };
		FSlateDrawElement::MakeLines(OutDrawElements, ++MaxLayerId, AllottedGeometry.ToPaintGeometry(),
			Diamond, ESlateDrawEffect::None, MarkerColor, true, 2.0f / DrawScale);
	}
	if (!bDrawCameraFrustum || FrustumLineThickness <= 0.0f)
	{
		return MaxLayerId;
	}

	const FVector2D LocalSize = AllottedGeometry.GetLocalSize();
	if (LocalSize.X <= 0.0f || LocalSize.Y <= 0.0f)
	{
		return MaxLayerId;
	}

	if (!CachedJumpComponent.IsValid())
	{
		URTSMinimapJumpWidget* MutableThis = const_cast<URTSMinimapJumpWidget*>(this);
		MutableThis->CachedJumpComponent = MutableThis->FindRTSCameraJumpComponent();
		MutableThis->BindRTSCameraFrustumUpdates();
	}

	const URTSCamera* RTSCamera = Cast<URTSCamera>(CachedJumpComponent.Get());
	if (!RTSCamera)
	{
		return MaxLayerId;
	}

	TArray<FVector2D> Points;
	Points.Reserve(5);
	for (int32 Index = 0; Index < 4; ++Index)
	{
		const FVector& WorldPoint = RTSCamera->minimapFrustumPoints[Index];
		Points.Add(ConvertWorldToWidgetLocal(FVector2D(WorldPoint.X, WorldPoint.Y), LocalSize));
	}
	const FVector2D FirstPoint = Points[0];
	Points.Add(FirstPoint);

	const int32 FrustumLayerId = MaxLayerId + 1;
	FSlateDrawElement::MakeLines(
		OutDrawElements,
		FrustumLayerId,
		AllottedGeometry.ToPaintGeometry(),
		Points,
		ESlateDrawEffect::None,
		FrustumLineColor,
		true,
		FrustumLineThickness);

	int32 TopLayerId = FrustumLayerId;
	if (UWorld* World = GetWorld(); World && !AlertPings.IsEmpty())
	{
		const double Now = World->GetTimeSeconds();
		const float DrawScale = FMath::Max(AllottedGeometry.GetAccumulatedLayoutTransform().GetScale(), 0.01f);
		constexpr int32 RingSegments = 28;
		constexpr float LockPhaseEnd = 0.34f;
		for (const FMinimapAlertPing& Ping : AlertPings)
		{
			const float Elapsed = static_cast<float>(Now - Ping.StartTime);
			if (Elapsed < 0.0f || Elapsed >= Ping.Duration)
			{
				continue;
			}
			const float T = FMath::Clamp(Elapsed / Ping.Duration, 0.0f, 1.0f);
			const float LockRadius = (Ping.LockDiameterPixels * 0.5f) / DrawScale;
			const float StartRadius = (Ping.StartDiameterPixels * 0.5f) / DrawScale;
			const FVector2D Center = ConvertWorldToWidgetLocal(FVector2D(Ping.WorldLocation), LocalSize);

			float Radius = LockRadius;
			float Alpha = Ping.Color.A;
			if (T < LockPhaseEnd)
			{
				// Phase 1: Contract crisply from StartDiameter (default 96px) down to 64px lock ring.
				const float P = T / LockPhaseEnd;
				const float EaseOut = 1.0f - FMath::Pow(1.0f - P, 3.0f);
				Radius = FMath::Lerp(StartRadius, LockRadius, EaseOut);
				Alpha = Ping.Color.A * FMath::Lerp(0.30f, 1.0f, P);
			}
			else
			{
				// Phase 2: Subtle pulse around 64px diameter while fading out.
				const float P = (T - LockPhaseEnd) / (1.0f - LockPhaseEnd);
				const float Pulse = 1.0f + 0.12f * FMath::Sin(P * PI * 3.0f) * (1.0f - P);
				Radius = LockRadius * Pulse;
				Alpha = Ping.Color.A * (1.0f - P * P);
			}

			const FLinearColor RingColor(Ping.Color.R, Ping.Color.G, Ping.Color.B, Alpha);
			TArray<FVector2D> RingPts;
			RingPts.Reserve(RingSegments + 1);
			for (int32 Seg = 0; Seg <= RingSegments; ++Seg)
			{
				const float Angle = (2.0f * PI * static_cast<float>(Seg)) / static_cast<float>(RingSegments);
				RingPts.Add(Center + FVector2D(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius));
			}
			FSlateDrawElement::MakeLines(
				OutDrawElements, ++TopLayerId, AllottedGeometry.ToPaintGeometry(),
				RingPts, ESlateDrawEffect::None, RingColor, true, 2.0f / DrawScale);

			// Secondary crisp inner echo ring during lock pulse
			if (T >= LockPhaseEnd)
			{
				const float EchoP = (T - LockPhaseEnd) / (1.0f - LockPhaseEnd);
				const float EchoRadius = LockRadius * FMath::Lerp(0.45f, 1.0f, 1.0f - FMath::Pow(1.0f - EchoP, 2.0f));
				const FLinearColor EchoColor(Ping.Color.R, Ping.Color.G, Ping.Color.B, Ping.Color.A * 0.48f * (1.0f - EchoP));
				TArray<FVector2D> EchoPts;
				EchoPts.Reserve(RingSegments + 1);
				for (int32 Seg = 0; Seg <= RingSegments; ++Seg)
				{
					const float Angle = (2.0f * PI * static_cast<float>(Seg)) / static_cast<float>(RingSegments);
					EchoPts.Add(Center + FVector2D(FMath::Cos(Angle) * EchoRadius, FMath::Sin(Angle) * EchoRadius));
				}
				FSlateDrawElement::MakeLines(
					OutDrawElements, ++TopLayerId, AllottedGeometry.ToPaintGeometry(),
					EchoPts, ESlateDrawEffect::None, EchoColor, true, 1.3f / DrawScale);
			}

			// Sharp center diamond at exact world coordinate
			if (T < 0.85f)
			{
				const float DotAlpha = Ping.Color.A * (1.0f - T / 0.85f);
				const float DotR = 4.0f / DrawScale;
				const TArray<FVector2D> Diamond = {
					Center + FVector2D(0.0f, -DotR),
					Center + FVector2D(DotR, 0.0f),
					Center + FVector2D(0.0f, DotR),
					Center + FVector2D(-DotR, 0.0f),
					Center + FVector2D(0.0f, -DotR)
				};
				FSlateDrawElement::MakeLines(
					OutDrawElements, ++TopLayerId, AllottedGeometry.ToPaintGeometry(),
					Diamond, ESlateDrawEffect::None, FLinearColor(Ping.Color.R, Ping.Color.G, Ping.Color.B, DotAlpha), true, 2.0f / DrawScale);
			}
		}
	}

	return TopLayerId;
}

FVector2D URTSMinimapJumpWidget::ConvertWorldToWidgetLocal(const FVector2D& WorldPos, const FVector2D& WidgetSize) const
{
	if (MapExtents.X >= KINDA_SMALL_NUMBER && MapExtents.Y >= KINDA_SMALL_NUMBER)
	{
		float NormalizedX = (WorldPos.X - (MapOrigin.X - MapExtents.X)) / (2.0f * MapExtents.X);
		float NormalizedY = (WorldPos.Y - (MapOrigin.Y - MapExtents.Y)) / (2.0f * MapExtents.Y);
		NormalizedX = FMath::Clamp(NormalizedX, 0.0f, 1.0f);
		NormalizedY = FMath::Clamp(NormalizedY, 0.0f, 1.0f);

		return FVector2D(NormalizedY * WidgetSize.X, (1.0f - NormalizedX) * WidgetSize.Y);
	}

	return FVector2D::ZeroVector;
}

FVector2D URTSMinimapJumpWidget::ConvertWidgetLocalToWorld(const FVector2D& LocalPos, const FVector2D& WidgetSize) const
{
	if (WidgetSize.X <= 0.0f || WidgetSize.Y <= 0.0f)
	{
		return FVector2D::ZeroVector;
	}

	if (MapExtents.X >= KINDA_SMALL_NUMBER && MapExtents.Y >= KINDA_SMALL_NUMBER)
	{
		const float UParam = FMath::Clamp(LocalPos.X / WidgetSize.X, 0.0f, 1.0f);
		const float VParam = FMath::Clamp(LocalPos.Y / WidgetSize.Y, 0.0f, 1.0f);
		const float NormalizedX = 1.0f - VParam;
		const float NormalizedY = UParam;

		return FVector2D(
			(MapOrigin.X - MapExtents.X) + NormalizedX * (2.0f * MapExtents.X),
			(MapOrigin.Y - MapExtents.Y) + NormalizedY * (2.0f * MapExtents.Y));
	}

	return FVector2D::ZeroVector;
}

UActorComponent* URTSMinimapJumpWidget::FindRTSCameraJumpComponent() const
{
	APlayerController* PlayerController = GetOwningPlayer();
	if (!PlayerController)
	{
		return nullptr;
	}

	auto FindOnActor = [this](AActor* Actor) -> UActorComponent*
	{
		return Actor ? Actor->FindComponentByClass<URTSCamera>() : nullptr;
	};

	if (UActorComponent* Component = FindOnActor(PlayerController->GetViewTarget()))
	{
		return Component;
	}

	return FindOnActor(PlayerController->GetPawn());
}

bool URTSMinimapJumpWidget::TryJumpToWorldLocation(const FVector& WorldLocation)
{
	if (!bAutoJumpToRTSCamera)
	{
		return false;
	}

	UActorComponent* JumpComponent = CachedJumpComponent.Get();
	URTSCamera* RTSCamera = Cast<URTSCamera>(JumpComponent);
	if (!RTSCamera)
	{
		JumpComponent = FindRTSCameraJumpComponent();
		CachedJumpComponent = JumpComponent;
		RTSCamera = Cast<URTSCamera>(JumpComponent);
		if (RTSCamera)
		{
			BindRTSCameraFrustumUpdates();
		}
	}

	if (!RTSCamera)
	{
		return false;
	}

	RTSCamera->jumpTo(WorldLocation);
	return true;
}

void URTSMinimapJumpWidget::RequestWorldLocation(const FVector2D& WorldPos)
{
	const FVector WorldLocation(WorldPos, 0.0f);
	OnWorldLocationRequested.Broadcast(WorldLocation);
	TryJumpToWorldLocation(WorldLocation);
}

FVector URTSMinimapJumpWidget::ResolveCommandWorldLocation(const FVector2D& WorldPos) const
{
	FVector WorldLocation(WorldPos, MapOrigin.Z);
	UWorld* World = GetWorld();
	if (!World)
	{
		return WorldLocation;
	}

	// Minimap input has no viewport ray. Project its XY coordinate vertically so
	// movement receives the same kind of ground location as a scene right-click.
	const float TraceHalfHeight = FMath::Max(
		100000.0f,
		FMath::Max(MapExtents.X, MapExtents.Y) * 4.0f);
	const FVector TraceStart(WorldPos, MapOrigin.Z + TraceHalfHeight);
	const FVector TraceEnd(WorldPos, MapOrigin.Z - TraceHalfHeight);

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(RTSMinimapCommandGroundTrace), false);
	if (const APlayerController* PlayerController = GetOwningPlayer())
	{
		QueryParams.AddIgnoredActor(PlayerController);
		QueryParams.AddIgnoredActor(PlayerController->GetPawn());
	}

	FHitResult GroundHit;
	if (World->LineTraceSingleByChannel(
		GroundHit,
		TraceStart,
		TraceEnd,
		ECC_Visibility,
		QueryParams))
	{
		WorldLocation = GroundHit.Location;
	}

	return WorldLocation;
}

bool URTSMinimapJumpWidget::TryCommitPendingCommand(const FVector& WorldLocation) const
{
	APlayerController* PlayerController = GetOwningPlayer();
	URTSSelector* Selector = PlayerController
		? PlayerController->FindComponentByClass<URTSSelector>()
		: nullptr;
	return Selector && Selector->CommitPendingTargetingAtWorldLocation(WorldLocation);
}

bool URTSMinimapJumpWidget::HandlePendingTargetConfirmationAtScreenPosition(const FVector2D& ScreenPosition)
{
	if (!IsVisible())
	{
		return false;
	}

	const FGeometry Geometry = GetCachedGeometry();
	const FVector2D LocalSize = Geometry.GetLocalSize();
	if (LocalSize.X <= 0.0f || LocalSize.Y <= 0.0f)
	{
		return false;
	}

	const FVector2D LocalPosition = Geometry.AbsoluteToLocal(ScreenPosition);
	if (LocalPosition.X < 0.0f
		|| LocalPosition.Y < 0.0f
		|| LocalPosition.X > LocalSize.X
		|| LocalPosition.Y > LocalSize.Y)
	{
		return false;
	}

	const FVector2D WorldPosition = ConvertWidgetLocalToWorld(LocalPosition, LocalSize);
	TryCommitPendingCommand(ResolveCommandWorldLocation(WorldPosition));

	// The pointer belongs to the minimap. Do not let an unsupported minimap
	// target fall through and hit the scene hidden behind the widget.
	return true;
}

bool URTSMinimapJumpWidget::TryIssueMoveCommand(const FVector& WorldLocation) const
{
	APlayerController* PlayerController = GetOwningPlayer();
	ULocalPlayer* LocalPlayer = PlayerController ? PlayerController->GetLocalPlayer() : nullptr;
	URTSSelectionSubsystem* SelectionSubsystem = LocalPlayer
		? LocalPlayer->GetSubsystem<URTSSelectionSubsystem>()
		: nullptr;
	if (!SelectionSubsystem)
	{
		return false;
	}

	const FGameplayTag MoveTag = FGameplayTag::RequestGameplayTag(
		FName(TEXT("RTS.Command.Move")),
		false);
	if (!MoveTag.IsValid())
	{
		return false;
	}

	const bool bQueueCommand = PlayerController->IsInputKeyDown(EKeys::LeftShift)
		|| PlayerController->IsInputKeyDown(EKeys::RightShift);
	SelectionSubsystem->IssueCommandWithLocation(
		MoveTag,
		WorldLocation,
		bQueueCommand,
		/*bForceStrategicNavigation*/ false);
	return true;
}

void URTSMinimapJumpWidget::RequestMoveCommand(const FVector2D& WorldPos)
{
	const FVector WorldLocation = ResolveCommandWorldLocation(WorldPos);
	TryIssueMoveCommand(WorldLocation);
}

FReply URTSMinimapJumpWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (bLocationPicking)
	{
		if (InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
		{
			bLocationPicking = false;
			const FVector2D LocalPos = InGeometry.AbsoluteToLocal(InMouseEvent.GetScreenSpacePosition());
			OnLocationPicked.Broadcast(ResolveCommandWorldLocation(ConvertWidgetLocalToWorld(LocalPos, InGeometry.GetLocalSize())));
			return FReply::Handled();
		}
		if (InMouseEvent.GetEffectingButton() == EKeys::RightMouseButton)
		{
			bLocationPicking = false;
			return FReply::Handled();
		}
	}
	if (InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		const FVector2D LocalPos = InGeometry.AbsoluteToLocal(InMouseEvent.GetScreenSpacePosition());
		const FVector2D WorldPos = ConvertWidgetLocalToWorld(LocalPos, InGeometry.GetLocalSize());
		bIsDragging = true;
		RequestWorldLocation(WorldPos);
		return FReply::Handled().CaptureMouse(TakeWidget());
	}
	if (InMouseEvent.GetEffectingButton() == EKeys::RightMouseButton)
	{
		const FVector2D LocalPos = InGeometry.AbsoluteToLocal(InMouseEvent.GetScreenSpacePosition());
		const FVector2D WorldPos = ConvertWidgetLocalToWorld(LocalPos, InGeometry.GetLocalSize());
		const FVector WorldLocation = ResolveCommandWorldLocation(WorldPos);
		if (!TryCommitPendingCommand(WorldLocation))
		{
			TryIssueMoveCommand(WorldLocation);
		}
		PushAlertPing(WorldLocation, FLinearColor(0.32f, 0.88f, 0.52f, 0.90f), 0.85f, 48.0f, 68.0f);
		// Consume RMB here so the global viewport command cannot issue a second
		// command at the scene location hidden behind the minimap.
		return FReply::Handled();
	}
	return FReply::Unhandled();
}

void URTSMinimapJumpWidget::ShowLocationMarker(const FVector& Location, const FLinearColor& Color)
{
	MarkerLocation = Location;
	MarkerColor = Color;
	MarkerExpiresAt = GetWorld() ? GetWorld()->GetTimeSeconds() + 12.0 : 0.0;
	PushAlertPing(Location, Color, 1.25f, 64.0f, 96.0f);
	Invalidate(EInvalidateWidgetReason::Paint);
}

void URTSMinimapJumpWidget::PushAlertPing(
	const FVector& WorldLocation,
	const FLinearColor& Color,
	const float Duration,
	const float LockDiameterPixels,
	const float StartDiameterPixels)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const double Now = World->GetTimeSeconds();
	const float SafeDuration = FMath::Clamp(Duration, 0.4f, 2.5f);
	// Clamp diameters cleanly: default contracts from 96px down to 64px and pulses subtly.
	const float SafeLockDiameter = FMath::Clamp(LockDiameterPixels, 16.0f, 128.0f);
	const float SafeStartDiameter = FMath::Clamp(StartDiameterPixels, SafeLockDiameter, 160.0f);
	const double DedupDistSq = FMath::Square(FMath::Max(MapExtents.X, MapExtents.Y) * 0.05);

	for (FMinimapAlertPing& Existing : AlertPings)
	{
		if (Now - Existing.StartTime < 0.25
			&& FVector::DistSquared2D(Existing.WorldLocation, WorldLocation) < DedupDistSq
			&& FMath::Abs(Existing.Color.R - Color.R) < 0.25f
			&& FMath::Abs(Existing.Color.G - Color.G) < 0.25f)
		{
			Existing.WorldLocation = WorldLocation;
			Existing.Color = Color;
			Existing.StartTime = Now;
			Existing.Duration = SafeDuration;
			Existing.LockDiameterPixels = SafeLockDiameter;
			Existing.StartDiameterPixels = SafeStartDiameter;
			Invalidate(EInvalidateWidgetReason::Paint);
			return;
		}
	}

	if (AlertPings.Num() >= MaxAlertPings)
	{
		AlertPings.RemoveAt(0);
	}
	FMinimapAlertPing Ping;
	Ping.WorldLocation = WorldLocation;
	Ping.Color = Color;
	Ping.StartTime = Now;
	Ping.Duration = SafeDuration;
	Ping.LockDiameterPixels = SafeLockDiameter;
	Ping.StartDiameterPixels = SafeStartDiameter;
	AlertPings.Add(Ping);

	if (!World->GetTimerManager().IsTimerActive(AlertPingTimerHandle))
	{
		World->GetTimerManager().SetTimer(
			AlertPingTimerHandle,
			this,
			&URTSMinimapJumpWidget::TickAlertPings,
			1.0f / 30.0f,
			true);
	}
	Invalidate(EInvalidateWidgetReason::Paint);
}

void URTSMinimapJumpWidget::TickAlertPings()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		AlertPings.Reset();
		return;
	}
	const double Now = World->GetTimeSeconds();
	AlertPings.RemoveAll([Now](const FMinimapAlertPing& Ping)
	{
		return (Now - Ping.StartTime) >= Ping.Duration;
	});
	if (AlertPings.IsEmpty())
	{
		World->GetTimerManager().ClearTimer(AlertPingTimerHandle);
	}
	Invalidate(EInvalidateWidgetReason::Paint);
}

FReply URTSMinimapJumpWidget::NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton && bIsDragging)
	{
		bIsDragging = false;
		return FReply::Handled().ReleaseMouseCapture();
	}
	if (InMouseEvent.GetEffectingButton() == EKeys::RightMouseButton)
	{
		return FReply::Handled();
	}
	return FReply::Unhandled();
}

FReply URTSMinimapJumpWidget::NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (bIsDragging && HasMouseCapture())
	{
		const FVector2D LocalPos = InGeometry.AbsoluteToLocal(InMouseEvent.GetScreenSpacePosition());
		const FVector2D WorldPos = ConvertWidgetLocalToWorld(LocalPos, InGeometry.GetLocalSize());
		RequestWorldLocation(WorldPos);
		return FReply::Handled();
	}
	return FReply::Unhandled();
}
