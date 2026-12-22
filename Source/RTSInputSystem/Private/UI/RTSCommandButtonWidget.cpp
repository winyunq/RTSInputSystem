// Copyright 2024 Winy unq All Rights Reserved.

#include "UI/RTSCommandButtonWidget.h"
#include "UI/RTSTooltipWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/ScaleBox.h"
#include "Components/TextBlock.h"
#include "Components/Image.h"
#include "Interfaces/RTSCommandInterface.h"
#include "Interfaces/RTSCommandProgressController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UI/RTSCommanderGridWidget.h"
#include "RTSSelectionSubsystem.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "RTSInputPanelSettings.h"
#include "RTSSelector.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SLeafWidget.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Types/SlateAttributeMetaData.h"
#endif

namespace
{
	// Exact WW2 style colors read from Content/UI/HeadUpDisplay/RTSStyle/Materials/MI_WW2_*.uasset
	const FLinearColor GWW2NormalFace(0.018f, 0.026f, 0.022f, 1.0f);
	const FLinearColor GWW2NormalEdge(0.250f, 0.210f, 0.135f, 1.0f);
	const FLinearColor GWW2HoverFace(0.029f, 0.042f, 0.034f, 1.0f);
	const FLinearColor GWW2HoverEdge(0.550f, 0.460f, 0.280f, 1.0f);
	const FLinearColor GWW2PressedFace(0.009f, 0.014f, 0.012f, 1.0f);
	const FLinearColor GWW2PressedEdge(0.350f, 0.290f, 0.170f, 1.0f);
	const FLinearColor GWW2DisabledFace(0.016f, 0.019f, 0.018f, 1.0f);
	const FLinearColor GWW2DisabledEdge(0.065f, 0.072f, 0.066f, 1.0f);
	const FLinearColor GWW2QueueTextColor(0.96f, 0.90f, 0.72f, 1.0f);

	/**
	 * @brief 契合项目二战暗橄榄+做旧黄铜材质风格（MI_WW2_*）的指令按钮高亮边框。
	 * @details 零贴图、零 Tick，在命令激活或热键/鼠标按下时绘制细黄铜双线边框、内缘微光与四角折线标尺。
	 */
	class SRTSCommandBrassFrame final : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SRTSCommandBrassFrame) {}
			SLATE_ATTRIBUTE(FLinearColor, TintColor)
		SLATE_END_ARGS()

		void Construct(const FArguments& InArgs)
		{
			TintColor = InArgs._TintColor;
		}

		virtual FVector2D ComputeDesiredSize(float) const override
		{
			return FVector2D::ZeroVector;
		}

		virtual int32 OnPaint(
			const FPaintArgs& Args,
			const FGeometry& AllottedGeometry,
			const FSlateRect& MyCullingRect,
			FSlateWindowElementList& OutDrawElements,
			int32 LayerId,
			const FWidgetStyle& InWidgetStyle,
			bool bParentEnabled) const override
		{
			(void)Args;
			(void)MyCullingRect;
			(void)bParentEnabled;

			const FVector2D Size = AllottedGeometry.GetLocalSize();
			if (Size.X < 6.0f || Size.Y < 6.0f)
			{
				return LayerId;
			}

			const FLinearColor Tint = TintColor.Get(FLinearColor(0.84f, 0.70f, 0.38f, 1.0f)) * InWidgetStyle.GetColorAndOpacityTint();
			const FSlateBrush* WhiteBrush = FCoreStyle::Get().GetBrush("WhiteBrush");
			const FLinearColor InnerGlow(Tint.R, Tint.G, Tint.B, Tint.A * 0.12f);
			const FLinearColor EdgeColor(Tint.R, Tint.G, Tint.B, Tint.A * 0.90f);
			const FLinearColor BracketColor(
				FMath::Min(1.0f, Tint.R * 1.15f),
				FMath::Min(1.0f, Tint.G * 1.12f),
				FMath::Min(1.0f, Tint.B * 1.05f),
				Tint.A * 0.98f);

			// Subtle warm inner brass sheen along the whole rim
			FSlateDrawElement::MakeBox(
				OutDrawElements, LayerId,
				AllottedGeometry.ToPaintGeometry(),
				WhiteBrush, ESlateDrawEffect::None, InnerGlow);

			// Crisp 1.5px outer tactical brass border
			const float Inset = 1.0f;
			TArray<FVector2D> BorderLoop = {
				FVector2D(Inset, Inset),
				FVector2D(Size.X - Inset, Inset),
				FVector2D(Size.X - Inset, Size.Y - Inset),
				FVector2D(Inset, Size.Y - Inset),
				FVector2D(Inset, Inset)
			};
			FSlateDrawElement::MakeLines(
				OutDrawElements, LayerId + 1,
				AllottedGeometry.ToPaintGeometry(),
				BorderLoop, ESlateDrawEffect::None, EdgeColor, true, 1.5f);

			// Four WW2 instrument-style corner L-brackets
			const float Arm = FMath::Clamp(FMath::Min(Size.X, Size.Y) * 0.17f, 6.0f, 14.0f);
			const float C = 2.0f;
			const TArray<FVector2D> Corners[4] = {
				{ FVector2D(C, C + Arm), FVector2D(C, C), FVector2D(C + Arm, C) },
				{ FVector2D(Size.X - C - Arm, C), FVector2D(Size.X - C, C), FVector2D(Size.X - C, C + Arm) },
				{ FVector2D(Size.X - C, Size.Y - C - Arm), FVector2D(Size.X - C, Size.Y - C), FVector2D(Size.X - C - Arm, Size.Y - C) },
				{ FVector2D(C + Arm, Size.Y - C), FVector2D(C, Size.Y - C), FVector2D(C, Size.Y - C - Arm) },
			};
			for (const TArray<FVector2D>& Pts : Corners)
			{
				FSlateDrawElement::MakeLines(
					OutDrawElements, LayerId + 2,
					AllottedGeometry.ToPaintGeometry(),
					Pts, ESlateDrawEffect::None, BracketColor, true, 2.2f);
			}

			return LayerId + 2;
		}

	private:
		TAttribute<FLinearColor> TintColor;
	};

	URTSCommanderGridWidget* FindTooltipGrid(URTSCommandButtonWidget* Button)
	{
		UPanelWidget* Parent = Button->GetParent();
		return Parent ? Parent->GetTypedOuter<URTSCommanderGridWidget>() : nullptr;
	}
}

TSharedRef<SWidget> URTSCommandButtonWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		USizeBox* RootSize = WidgetTree->ConstructWidget<USizeBox>(
			USizeBox::StaticClass(), TEXT("DefaultCommandButtonSize"));
		RootSize->SetWidthOverride(144.0f);
		RootSize->SetHeightOverride(144.0f);

		MainButton = WidgetTree->ConstructWidget<UButton>(
			UButton::StaticClass(), TEXT("MainButton"));
		MainButton->SetBackgroundColor(FLinearColor::White);
		FButtonStyle WW2FallbackStyle = MainButton->GetStyle();
		WW2FallbackStyle.SetNormal(FSlateRoundedBoxBrush(GWW2NormalFace, 2.0f, GWW2NormalEdge, 1.5f));
		WW2FallbackStyle.SetHovered(FSlateRoundedBoxBrush(GWW2HoverFace, 2.0f, GWW2HoverEdge, 2.0f));
		WW2FallbackStyle.SetPressed(FSlateRoundedBoxBrush(GWW2PressedFace, 2.0f, GWW2PressedEdge, 2.0f));
		WW2FallbackStyle.SetDisabled(FSlateRoundedBoxBrush(GWW2DisabledFace, 2.0f, GWW2DisabledEdge, 1.5f));
		MainButton->SetStyle(WW2FallbackStyle);
		RootSize->AddChild(MainButton);

		UOverlay* Face = WidgetTree->ConstructWidget<UOverlay>(
			UOverlay::StaticClass(), TEXT("CommandButtonFace"));
		MainButton->AddChild(Face);

		IconImage = WidgetTree->ConstructWidget<UImage>(
			UImage::StaticClass(), TEXT("IconImage"));
		if (UOverlaySlot* IconSlot = Face->AddChildToOverlay(IconImage))
		{
			IconSlot->SetPadding(FMargin(10.0f, 10.0f, 10.0f, 32.0f));
			IconSlot->SetHorizontalAlignment(HAlign_Fill);
			IconSlot->SetVerticalAlignment(VAlign_Fill);
		}

		CooldownImage = WidgetTree->ConstructWidget<UImage>(
			UImage::StaticClass(), TEXT("CooldownImage"));
		CooldownImage->SetColorAndOpacity(FLinearColor(0.025f, 0.032f, 0.028f, 0.68f));
		CooldownImage->SetVisibility(ESlateVisibility::Collapsed);
		Face->AddChildToOverlay(CooldownImage);

		DisplayNameText = WidgetTree->ConstructWidget<UTextBlock>(
			UTextBlock::StaticClass(), TEXT("DisplayNameText"));
		DisplayNameText->SetJustification(ETextJustify::Center);
		DisplayNameText->SetAutoWrapText(true);
		DisplayNameText->SetColorAndOpacity(FSlateColor(FLinearColor::White));
		if (UOverlaySlot* LabelSlot = Face->AddChildToOverlay(DisplayNameText))
		{
			LabelSlot->SetPadding(FMargin(6.0f, 78.0f, 6.0f, 20.0f));
			LabelSlot->SetHorizontalAlignment(HAlign_Fill);
			LabelSlot->SetVerticalAlignment(VAlign_Fill);
		}

		QueueCountText = WidgetTree->ConstructWidget<UTextBlock>(
			UTextBlock::StaticClass(), TEXT("QueueCountText"));
		QueueCountText->SetColorAndOpacity(FSlateColor(GWW2QueueTextColor));
		QueueCountText->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.92f));
		QueueCountText->SetShadowOffset(FVector2D(1.0f, 1.0f));
		QueueCountText->SetVisibility(ESlateVisibility::Collapsed);
		if (UOverlaySlot* CountSlot = Face->AddChildToOverlay(QueueCountText))
		{
			CountSlot->SetPadding(FMargin(0.0f, 0.0f, 8.0f, 6.0f));
			CountSlot->SetHorizontalAlignment(HAlign_Right);
			CountSlot->SetVerticalAlignment(VAlign_Bottom);
		}

		WidgetTree->RootWidget = RootSize;
	}

	return SNew(SOverlay)
		+ SOverlay::Slot()[Super::RebuildWidget()]
		+ SOverlay::Slot()
		[
			SNew(SRTSCommandBrassFrame)
			.TintColor_Lambda([this]() { return (bKeyboardPressed || bPointerPressed) ? KeyboardPressedTint : ActiveCommandTint; })
			.Visibility_Lambda([this]() { return bCommandActive || bKeyboardPressed || bPointerPressed
				? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
		];
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTSCommandStateFrameTest, "Winyunq.Input.UnitPresentation.CommandStateFrame",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRTSCommandStateFrameTest::RunTest(const FString& Parameters)
{
	URTSCommandButtonWidget* Button = NewObject<URTSCommandButtonWidget>();
	Button->Initialize();
	const TSharedRef<SWidget> Face = Button->RebuildWidget();
	const TSharedRef<SWidget> Frame = Face->GetChildren()->GetChildAt(1);
	const auto ReadVisibility = [&Frame]()
	{
		FSlateAttributeMetaData::UpdateOnlyVisibilityAttributes(Frame.Get(),
			FSlateAttributeMetaData::EInvalidationPermission::AllowInvalidationIfConstructed);
		return Frame->GetVisibility();
	};
	TestTrue(TEXT("Idle command has no state frame"), ReadVisibility() == EVisibility::Collapsed);
	Button->SetCommandActive(true);
	TestTrue(TEXT("Current command exposes its frame"), ReadVisibility() == EVisibility::HitTestInvisible);
	Button->SetCommandActive(false);
	Button->SetKeyboardPressed(true);
	TestTrue(TEXT("Keyboard press exposes its frame"), ReadVisibility() == EVisibility::HitTestInvisible);
	Button->SetKeyboardPressed(false);
	TestTrue(TEXT("Old command frame clears when state changes"), ReadVisibility() == EVisibility::Collapsed);
	return true;
}
#endif

void URTSCommandButtonWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SubscribeCommandState();

	if (MainButton)
	{
		MainButton->OnClicked.RemoveDynamic(this, &URTSCommandButtonWidget::HandleClicked);
		MainButton->OnClicked.RemoveDynamic(this, &URTSCommandButtonWidget::HandleProgressClicked);
		if (bProgressItemMode) MainButton->OnClicked.AddUniqueDynamic(this, &URTSCommandButtonWidget::HandleProgressClicked);
		else MainButton->OnClicked.AddUniqueDynamic(this, &URTSCommandButtonWidget::HandleClicked);
		if (!AuthoredClickMethod.IsSet()) AuthoredClickMethod = MainButton->GetClickMethod();
		MainButton->SetClickMethod(ButtonData && ButtonData->bRepeatWhileHeld && !bProgressItemMode
			? EButtonClickMethod::MouseDown : AuthoredClickMethod.GetValue());
		NextPointerRepeatTime = 0.0;
		DefaultBackgroundColor = MainButton->GetBackgroundColor();
		bHasDefaultBackgroundColor = true;
		MainButton->OnPressed.RemoveDynamic(this, &URTSCommandButtonWidget::HandleButtonPressed);
		MainButton->OnReleased.RemoveDynamic(this, &URTSCommandButtonWidget::HandleButtonReleased);
		MainButton->OnPressed.AddUniqueDynamic(this, &URTSCommandButtonWidget::HandleButtonPressed);
		MainButton->OnReleased.AddUniqueDynamic(this, &URTSCommandButtonWidget::HandleButtonReleased);
		DefaultButtonStyle = MainButton->GetStyle();
		bHasDefaultButtonStyle = true;
		SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
		if (QueueCountText)
		{
			QueueCountText->SetColorAndOpacity(FSlateColor(GWW2QueueTextColor));
			QueueCountText->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.92f));
			QueueCountText->SetShadowOffset(FVector2D(1.0f, 1.0f));
		}
		ApplyInteractionVisualState();
	}
}

void URTSCommandButtonWidget::NativeDestruct()
{
	// Moving a live task out of the visible panel does not end its object binding.
	// AddUObject is weak; a retained task button still receives its actual resolution.
	if (!bProgressItemMode || bProgressResolved)
		if (ULocalPlayer* Player = GetOwningLocalPlayer())
			if (auto* Selection = Player->GetSubsystem<URTSSelectionSubsystem>())
				Selection->OnCommandProgressChanged.RemoveAll(this);
	Super::NativeDestruct();
}

void URTSCommandButtonWidget::BindCommandState(const TArray<FRTSUnitData>& Owners  )
{
	CommandOwnerEntity = Owners.IsEmpty() ? FEntityHandle() : Owners[0].EntityHandle;
		BoundProgressSources.Reset();
	for (const FRTSUnitData& Owner : Owners)
	{
		if (UObject* Provider = Owner.GetProgressProvider())
		{
			BoundProgressSources.Emplace(Provider, Owner.ProgressSourceId);
		}
	}
	CommandStateDependencies.Reset();
	if (ButtonData)
	{
		TArray<UObject*> Dependencies;
		AActor* Executor = ContextActor.IsValid() ? ContextActor.Get() : GetOwningPlayer();
		ButtonData->GetCommandStateDependencies(this, Executor, Dependencies);
		UObject* CommandContext = ButtonData->CommandContext.Get();
		if (!CommandContext) CommandContext = Executor;
		if (CommandContext && CommandContext->Implements<URTSCommandInterface>())
		{
			if (Owners.IsEmpty())
			{
				TArray<UObject*> OwnerDependencies;
				IRTSCommandInterface::Execute_GetCommandStateDependencies(
					CommandContext, ButtonData->CommandTag, NAME_None, OwnerDependencies);
				Dependencies.Append(OwnerDependencies);
			}
			for (const FRTSUnitData& Owner : Owners)
			{
				TArray<UObject*> OwnerDependencies;
				IRTSCommandInterface::Execute_GetCommandStateDependencies(
					CommandContext, ButtonData->CommandTag, Owner.ProgressSourceId, OwnerDependencies);
				Dependencies.Append(OwnerDependencies);
			}
		}
		for (UObject* Dependency : Dependencies)
			if (Dependency) CommandStateDependencies.AddUnique(Dependency);
	}
	SubscribeCommandState();
	RefreshCommandState();
}

void URTSCommandButtonWidget::SubscribeCommandState()
{
	if (ULocalPlayer* Player = GetOwningLocalPlayer())
		if (auto* Selection = Player->GetSubsystem<URTSSelectionSubsystem>())
		{
			Selection->OnCommandProgressChanged.RemoveAll(this);
			if (ButtonData && (ButtonData->bIsResearch || !CommandStateDependencies.IsEmpty()))
				Selection->OnCommandProgressChanged.AddUObject(this, &URTSCommandButtonWidget::OnCommandProgressChanged);
		}
}

void URTSCommandButtonWidget::OnCommandProgressChanged(UObject* Provider, FName SourceId,
	FGuid ResolvedId, bool bCancelled)
{
	if (!ButtonData || !Provider) return;
	const bool bOwnSource = BoundProgressSources.ContainsByPredicate([Provider, SourceId](const auto& Source)
		{ return Source.Key.Get() == Provider && Source.Value == SourceId; });
	if (bProgressItemMode)
	{
		if (bOwnSource && ResolvedId.IsValid()
			&& ProgressItemId == FName(*ResolvedId.ToString(EGuidFormats::Digits)))
		{
			bProgressResolved = true;
			bReturnOnCancel = bCancelled;
		}
		return;
	}
	if (!bOwnSource && !CommandStateDependencies.Contains(Provider)) return;
	RefreshCommandState();
	if (IsHovered()) HandleHovered();
}

void URTSCommandButtonWidget::Init(URTSCommandButton* InData, AActor* InContext, FKey InOverrideHotkey)
{
	if (USizeBox* RootSize = WidgetTree ? Cast<USizeBox>(WidgetTree->RootWidget) : nullptr)
	{
		RootSize->SetClipping(EWidgetClipping::ClipToBounds);
		if (UScaleBox* FaceScale = Cast<UScaleBox>(RootSize->GetContent()); FaceScale && MainButton)
		{
			// The panel already supplies the footprint. Scale the authored face to that
			// size, never to the label's desired size or its previous-frame wrap width.
			const FVector2D FaceSize = MainButton->GetStyle().Normal.GetImageSize();
			FaceScale->SetStretch(EStretch::UserSpecified);
			FaceScale->SetUserSpecifiedScale(FMath::Min(
				RootSize->GetWidthOverride() / FMath::Max(1.0, FaceSize.X),
				RootSize->GetHeightOverride() / FMath::Max(1.0, FaceSize.Y)));
		}
	}
	CommandState = FRTSCommandState();
	bProgressItemMode = false;
	bReturnOnCancel = false;
	bProgressResolved = false;
	CommandHotkey = InOverrideHotkey.IsValid() ? InOverrideHotkey : InData ? InData->Hotkey : FKey();
	if (MainButton)
	{
		MainButton->OnClicked.RemoveDynamic(this, &URTSCommandButtonWidget::HandleProgressClicked);
		MainButton->OnClicked.AddUniqueDynamic(this, &URTSCommandButtonWidget::HandleClicked);
	}
	bCanCancelProgressItem = false;
	ProgressItemId = NAME_None;
	ProgressActionTarget = nullptr;
	SetRenderOpacity(1.0f);
    ButtonData = InData;
    ContextActor = InContext;
	NextPointerRepeatTime = 0.0;
	if (MainButton)
	{
		if (!AuthoredClickMethod.IsSet()) AuthoredClickMethod = MainButton->GetClickMethod();
		MainButton->SetClickMethod(ButtonData && ButtonData->bRepeatWhileHeld && !bProgressItemMode
			? EButtonClickMethod::MouseDown : AuthoredClickMethod.GetValue());
	}

    if (ButtonData)
    {
        UE_LOG(LogTemp, Log, TEXT("Button Init: %s (Tag: %s)"), *ButtonData->DisplayName.ToString(), *ButtonData->CommandTag.ToString());

        // Icons own the button face when present. Text is only a temporary fallback for
        // commands that do not have artwork yet; it must not cover finished icon buttons.
        const bool bHasIcon = IsValid(ButtonData->Icon);
        if (IconImage)
        {
            IconImage->SetBrushFromTexture(ButtonData->Icon);
            IconImage->SetVisibility(bHasIcon
                ? ESlateVisibility::HitTestInvisible
                : ESlateVisibility::Collapsed);
        }

        if (DisplayNameText)
        {
            const FText Name = ButtonData->GetDisplayNameForContext(this, GetOwningPlayer());
            DisplayNameText->SetText(Name);
            DisplayNameText->SetVisibility(!bHasIcon && !Name.IsEmpty()
                ? ESlateVisibility::HitTestInvisible
                : ESlateVisibility::Collapsed);
        }

        // Reset State
        bIsCooldownActive = false;
		bCommandActive = false;
		bKeyboardPressed = false;
		bPointerPressed = false;
		bPointerHovered = false;
        if (CooldownImage)
        {
            CooldownImage->SetVisibility(ESlateVisibility::Hidden);
            if (!CooldownMaterial)
            {
                CooldownMaterial = CooldownImage->GetDynamicMaterial();
            }
        }

        if (AutoCastBorder)
        {
            AutoCastBorder->SetVisibility(ESlateVisibility::Hidden);
            if (!AutoCastMaterial)
            {
                AutoCastMaterial = AutoCastBorder->GetDynamicMaterial();
            }
            ApplyAutoCastMaterialState(false);
        }
		if (QueueCountText)
		{
			QueueCountText->SetVisibility(ESlateVisibility::Collapsed);
		}

        SetIsDisabled(false);
        SetVisibility(ESlateVisibility::Visible);
		ApplyInteractionVisualState();
        
        // Remove Standard Tooltip to allow shared logic
        if (MainButton)
        {
            MainButton->SetToolTip(nullptr);
            MainButton->OnHovered.RemoveDynamic(this, &URTSCommandButtonWidget::HandleHovered);
            MainButton->OnUnhovered.RemoveDynamic(this, &URTSCommandButtonWidget::HandleUnhovered);
        }
    }
    else
    {
        // Null data means empty slot
        if (MainButton) MainButton->SetToolTip(nullptr);
        if (IconImage) { IconImage->SetBrushFromTexture(nullptr); IconImage->SetVisibility(ESlateVisibility::Collapsed); }
        if (DisplayNameText) DisplayNameText->SetVisibility(ESlateVisibility::Collapsed);
        if (QueueCountText) QueueCountText->SetVisibility(ESlateVisibility::Collapsed);
        if (CooldownImage) CooldownImage->SetVisibility(ESlateVisibility::Hidden);
        if (AutoCastBorder) AutoCastBorder->SetVisibility(ESlateVisibility::Hidden);
		bCommandActive = false;
		bKeyboardPressed = false;
		ApplyInteractionVisualState();
        SetVisibility(ESlateVisibility::Hidden);
    }
}

void URTSCommandButtonWidget::InitProgressItem(
	const FRTSTimedCommandInstance& ProgressItem,
	AActor* InContext, float IconSize)
{

	if (WidgetTree)
		if (USizeBox* IconBox = Cast<USizeBox>(WidgetTree->RootWidget))
		{
			IconBox->SetWidthOverride(IconSize);
			IconBox->SetHeightOverride(IconSize);
		}
	if (ButtonData != ProgressItem.CommandButton)
		Init(ProgressItem.CommandButton, InContext, CommandHotkey);

	// The widget is the exact command-card button moved into the activity area.
	// None of the command-card-only interaction state may travel with it: otherwise
	// Hovered/Pressed materials become its persistent Normal face and queued items
	// look like several simultaneous active researches.
	bCommandActive = false;
	bKeyboardPressed = false;
	bPointerPressed = false;
	bPointerHovered = false;
	bIsCooldownActive = false;
	SetRenderOpacity(1.0f);
	if (CooldownImage)
	{
		CooldownImage->SetVisibility(ESlateVisibility::Hidden);
	}
	if (AutoCastBorder)
	{
		AutoCastBorder->SetVisibility(ESlateVisibility::Hidden);
	}
	ApplyInteractionVisualState();

	bProgressItemMode = true;
	bProgressResolved = false;
	if (MainButton)
	{
		MainButton->OnClicked.RemoveDynamic(this, &URTSCommandButtonWidget::HandleClicked);
		MainButton->OnClicked.AddUniqueDynamic(this, &URTSCommandButtonWidget::HandleProgressClicked);
		if (AuthoredClickMethod.IsSet()) MainButton->SetClickMethod(AuthoredClickMethod.GetValue());
		NextPointerRepeatTime = 0.0;
	}
	bCanCancelProgressItem = ProgressItem.CommandButton && ProgressItem.bCanCancel;
	CommandState.bHandled = true;
	CommandState.bAvailable = bCanCancelProgressItem;
	if (ProgressItem.InstanceId.IsValid())
	{
		// Keep the same button's prepared description and effects when it enters the queue.
		CommandState.Costs.Reset();
		CommandState.DurationSeconds = ProgressItem.DurationSeconds;
		CommandState.StatusDescription = ProgressItem.State == ERTSTimedCommandState::Queued ? FText::FromString(TEXT("排队中"))
			: ProgressItem.State == ERTSTimedCommandState::Paused ? FText::FromString(TEXT("已暂停")) : FText::GetEmpty();
	}
	ProgressItemId = ProgressItem.InstanceId.IsValid()
		? FName(*ProgressItem.InstanceId.ToString(EGuidFormats::Digits))
		: NAME_None;
	ProgressActionTarget = ProgressItem.Controller
		? ProgressItem.Controller
		: InContext;

	if (QueueCountText)
	{
		QueueCountText->SetVisibility(ESlateVisibility::Collapsed);
	}
	SetIsDisabled(ProgressItem.CommandButton == nullptr);
	SetVisibility(ESlateVisibility::Visible);
	if (URTSTooltipWidget* Tooltip = Cast<URTSTooltipWidget>(GetToolTip()))
		Tooltip->UpdateTooltip(ButtonData, ContextActor.Get(), this);
}

void URTSCommandButtonWidget::InitBehaviorBadge(const FRTSUnitData::FBehaviorDisplayData& Behavior, float IconSize)
{
	TakeWidget();
	Init(nullptr);
	bBehaviorBadgeMode = true;
	BehaviorBadgeTitle = Behavior.DisplayName;
	BehaviorBadgeTooltip = Behavior.Tooltip;

	if (MainButton)
	{
		MainButton->SetIsEnabled(true);
		MainButton->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	if (IconImage)
	{
		IconImage->SetBrushFromTexture(Behavior.Icon);
		IconImage->SetDesiredSizeOverride(FVector2D(IconSize));
		if (UOverlaySlot* IconSlot = Cast<UOverlaySlot>(IconImage->Slot))
		{
			IconSlot->SetPadding(FMargin(2.0f));
		}
	}
	if (DisplayNameText)
	{
		DisplayNameText->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (CooldownImage)
	{
		CooldownImage->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (QueueCountText)
	{
		QueueCountText->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (USizeBox* RootSize = WidgetTree ? Cast<USizeBox>(WidgetTree->RootWidget) : nullptr)
	{
		RootSize->SetWidthOverride(IconSize);
		RootSize->SetHeightOverride(IconSize);
	}
	SetVisibility(ESlateVisibility::Visible);
	if (URTSTooltipWidget* ExistingTip = Cast<URTSTooltipWidget>(GetToolTip()))
	{
		FRTSCommandState State;
		State.Description = BehaviorBadgeTooltip;
		ExistingTip->SetTooltipContent(BehaviorBadgeTitle, State, nullptr);
	}
}

void URTSCommandButtonWidget::InitEmptyProgressSlot(int32 SlotNumber, float IconSize)
{
	TakeWidget();
	Init(nullptr);
	FRTSTimedCommandInstance Empty;
	Empty.bCanCancel = false;
	InitProgressItem(Empty, nullptr, IconSize);
	if (QueueCountText)
	{
		QueueCountText->SetText(FText::AsNumber(SlotNumber));
		QueueCountText->SetJustification(ETextJustify::Center);
		if (UOverlaySlot* NumberSlot = Cast<UOverlaySlot>(QueueCountText->Slot))
		{
			NumberSlot->SetPadding(FMargin(0.0f));
			NumberSlot->SetHorizontalAlignment(HAlign_Center);
			NumberSlot->SetVerticalAlignment(VAlign_Center);
		}
		QueueCountText->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
}

void URTSCommandButtonWidget::NativeOnMouseEnter(
    const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    Super::NativeOnMouseEnter(InGeometry, InMouseEvent);
    // Slate removes disabled children from the hit path, but keeps this enabled
    // wrapper. Show the existing shared tooltip without enabling the command.
    HandleHovered();
}

void URTSCommandButtonWidget::NativeOnMouseLeave(const FPointerEvent& InMouseEvent)
{
    Super::NativeOnMouseLeave(InMouseEvent);
    HandleUnhovered();
}

void URTSCommandButtonWidget::HandleHovered()
{
	bPointerHovered = true;
	ApplyInteractionVisualState();
	if (bBehaviorBadgeMode)
	{
		URTSTooltipWidget* Tooltip = Cast<URTSTooltipWidget>(GetToolTip());
		if (!Tooltip)
		{
			const URTSInputPanelSettings* PanelSettings = GetDefault<URTSInputPanelSettings>();
			UClass* TipClass = PanelSettings ? PanelSettings->TooltipWidgetClass.Get() : nullptr;
			Tooltip = TipClass ? CreateWidget<URTSTooltipWidget>(this, TipClass) : CreateWidget<URTSTooltipWidget>(this);
			SetToolTip(Tooltip);
		}
		if (Tooltip)
		{
			FRTSCommandState State;
			State.Description = BehaviorBadgeTooltip;
			Tooltip->SetTooltipContent(BehaviorBadgeTitle, State, nullptr);
		}
		return;
	}
	if (!ButtonData) return;
	if (URTSCommanderGridWidget* Grid = FindTooltipGrid(this))
	{
		SetToolTip(nullptr);
		Grid->NotifyButtonHovered(this, ButtonData);
	}
	else
	{
		URTSTooltipWidget* Tooltip = Cast<URTSTooltipWidget>(GetToolTip());
		if (!Tooltip)
		{
			const URTSInputPanelSettings* PanelSettings = GetDefault<URTSInputPanelSettings>();
			const TSubclassOf<URTSTooltipWidget> TooltipClass = PanelSettings ? PanelSettings->TooltipWidgetClass.Get() : nullptr;
			Tooltip = CreateWidget<URTSTooltipWidget>(this, TooltipClass);
			SetToolTip(Tooltip);
		}
		if (Tooltip) Tooltip->UpdateTooltip(ButtonData, ContextActor.Get(), this);
	}
}

void URTSCommandButtonWidget::HandleUnhovered()
{
	bPointerHovered = false;
	bPointerPressed = false;
	ApplyInteractionVisualState();
	if (URTSCommanderGridWidget* Grid = FindTooltipGrid(this))
		Grid->NotifyButtonUnhovered(this);
}

void URTSCommandButtonWidget::HandleButtonPressed()
{
	if (bBehaviorBadgeMode || bIsDisabledVisual)
	{
		return;
	}
	bPointerPressed = true;
	ApplyInteractionVisualState();
}

void URTSCommandButtonWidget::HandleButtonReleased()
{
	bPointerPressed = false;
	ApplyInteractionVisualState();
}

FRTSCommandState URTSCommandButtonWidget::ResolveCommandState() const
{
	if (!ButtonData) return FRTSCommandState();
	const AActor* Executor = ContextActor.IsValid() ? ContextActor.Get() : GetOwningPlayer();
	if (BoundProgressSources.IsEmpty())
		return ButtonData->GetCommandStateForContext(this, Executor, NAME_None);
	FRTSCommandState SelectedState;
	bool bFoundVisibleSource = false;
	for (int32 Index = 0; Index < BoundProgressSources.Num(); ++Index)
	{
		const FRTSCommandState State = ButtonData->GetCommandStateForContext(
			this, Executor, BoundProgressSources[Index].Value);
		if (Index == 0) SelectedState = State;
		if (!State.bVisible) continue;
		if (State.bAvailable) return State;
		if (!bFoundVisibleSource)
		{
			SelectedState = State;
			bFoundVisibleSource = true;
		}
	}
	return SelectedState;
}

FText URTSCommandButtonWidget::GetTooltipDescription() const
{
	return CommandState.Description;
}

void URTSCommandButtonWidget::RefreshCommandState()
{
	if (bProgressItemMode || !ButtonData) return;
	if (DisplayNameText)
	{
		const FText Name = ButtonData->GetDisplayNameForContext(this, GetOwningPlayer());
		DisplayNameText->SetText(Name);
		DisplayNameText->SetVisibility(!IsValid(ButtonData->Icon) && !Name.IsEmpty()
			? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	CommandState = ResolveCommandState();
	const FRTSCommandState& State = CommandState;
	SetVisibility(!State.bVisible || (!State.bAvailable && ButtonData->bHideIfUnavailable)
		? ESlateVisibility::Hidden : ESlateVisibility::Visible);
	SetIsDisabled(!State.bAvailable);
	UObject* CommandContext = ButtonData->CommandContext.Get();
	const bool bHasCommandContext = CommandContext && CommandContext->Implements<URTSCommandInterface>();
	if (!bHasCommandContext && ContextActor.IsValid() && ContextActor->Implements<URTSCommandInterface>())
	{
		const float Remaining = IRTSCommandInterface::Execute_GetCooldownRemaining(ContextActor.Get(), ButtonData->CommandTag);
		const bool bCurrentlyCooling = Remaining > 0.0f;
		if (bCurrentlyCooling && !bIsCooldownActive)
		{
			if (CooldownMaterial && ButtonData->DefaultCooldown > 0.1f)
				CooldownMaterial->SetScalarParameterValue(FName("CD_TotalDuration"), ButtonData->DefaultCooldown);
			if (CooldownImage) CooldownImage->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else if (!bCurrentlyCooling && bIsCooldownActive)
		{
			if (CooldownImage) CooldownImage->SetVisibility(ESlateVisibility::Hidden);
		}
		if (bCurrentlyCooling && CooldownMaterial)
		{
			const float Total = FMath::Max(ButtonData->DefaultCooldown, 0.001f);
			const float Phase = FMath::Clamp(Remaining / Total, 0.0f, 1.0f);
			CooldownMaterial->SetScalarParameterValue(FName("CD_Phase"), Phase);
			CooldownMaterial->SetScalarParameterValue(FName("CD_EndTime"), Phase);
		}
		bIsCooldownActive = bCurrentlyCooling;
		if (ButtonData->bAllowAutoCast && AutoCastBorder)
		{
			const bool bEnabled = IRTSCommandInterface::Execute_IsAutoCastEnabled(ContextActor.Get(), ButtonData->CommandTag);
			AutoCastBorder->SetVisibility(bEnabled ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
			ApplyAutoCastMaterialState(bEnabled);
		}
	}
	else if (ButtonData->bAllowAutoCast && AutoCastBorder)
	{
		const bool bEnabled = ButtonData->IsAutoCastEnabledForContext(this, GetOwningPlayer());
		AutoCastBorder->SetVisibility(bEnabled ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
		ApplyAutoCastMaterialState(bEnabled);
	}
	if (QueueCountText)
	{
		const int32 QueueCount = ButtonData->GetQueueCountForContext(this, ContextActor.Get());
		QueueCountText->SetText(FText::AsNumber(QueueCount));
		QueueCountText->SetVisibility(QueueCount > 0
			? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
}

FReply URTSCommandButtonWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    // Handle Right Click for Auto-Cast
    if (InMouseEvent.GetEffectingButton() == EKeys::RightMouseButton)
    {
        if (!bProgressItemMode && ButtonData && ButtonData->bAllowAutoCast)
        {
            if (ContextActor.IsValid() && ContextActor->Implements<URTSCommandInterface>())
            {
                IRTSCommandInterface::Execute_ToggleAutoCast(ContextActor.Get(), ButtonData->CommandTag);
                return FReply::Handled();
            }

            if (ButtonData->HandleAlternateClick(this, nullptr))
            {
                return FReply::Handled();
            }
        }
    }

    return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

void URTSCommandButtonWidget::SetIsDisabled(bool bDisabled)
{
	bIsDisabledVisual = bDisabled;
	if (bDisabled)
	{
		bPointerPressed = false;
	}
	if (MainButton)
	{
		MainButton->SetIsEnabled(!bDisabled);
	}
	if (IconImage)
	{
		IconImage->SetIsEnabled(!bDisabled);
	}
	ApplyInteractionVisualState();
}

void URTSCommandButtonWidget::SetCommandActive(bool bActive)
{
	if (bCommandActive == bActive)
	{
		return;
	}

	bCommandActive = bActive;
	ApplyInteractionVisualState();
}

void URTSCommandButtonWidget::SetKeyboardPressed(const bool bPressed)
{
	if (bKeyboardPressed == bPressed)
	{
		return;
	}

	bKeyboardPressed = bPressed;
	ApplyInteractionVisualState();
}

void URTSCommandButtonWidget::ApplyInteractionVisualState()
{
	if (!MainButton)
	{
		return;
	}

	if (!bHasDefaultBackgroundColor)
	{
		DefaultBackgroundColor = MainButton->GetBackgroundColor();
		bHasDefaultBackgroundColor = true;
	}
	if (!bHasDefaultButtonStyle)
	{
		DefaultButtonStyle = MainButton->GetStyle();
		bHasDefaultButtonStyle = true;
	}

	const bool bAnyPressed = bKeyboardPressed || bPointerPressed;
	FButtonStyle VisualStyle = DefaultButtonStyle;
	if (bAnyPressed)
	{
		VisualStyle.SetNormal(DefaultButtonStyle.Pressed);
		VisualStyle.SetHovered(DefaultButtonStyle.Pressed);
	}
	else if (bCommandActive)
	{
		VisualStyle.SetNormal(DefaultButtonStyle.Hovered);
	}
	MainButton->SetStyle(VisualStyle);

	// Keep the icon crisp without washing it orange; let the brass frame & subtle scale carry the feedback.
	const FLinearColor BgTint = bAnyPressed
		? FLinearColor(0.88f, 0.84f, 0.74f, 1.0f)
		: FLinearColor::White;
	MainButton->SetBackgroundColor(DefaultBackgroundColor * BgTint);

	if (IconImage)
	{
		const FLinearColor IconColor = bIsDisabledVisual
			? DisabledIconTint
			: (bPointerHovered && !bBehaviorBadgeMode ? HoverIconTint : FLinearColor::White);
		IconImage->SetColorAndOpacity(IconColor);
	}

	SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
	const float TargetScale = (bAnyPressed && !bBehaviorBadgeMode && !bIsDisabledVisual) ? 0.94f : 1.0f;
	SetRenderScale(FVector2D(TargetScale, TargetScale));
}

void URTSCommandButtonWidget::ApplyAutoCastMaterialState(const bool bEnabled)
{
	if (!AutoCastBorder)
	{
		return;
	}
	if (!AutoCastMaterial && bEnabled)
	{
		AutoCastMaterial = AutoCastBorder->GetDynamicMaterial();
	}
	if (AutoCastMaterial)
	{
		// Harmonize M_RTS_AutoCast with the WW2 burnished brass material family.
		AutoCastMaterial->SetVectorParameterValue(FName(TEXT("GlowColor")), AutoCastBrassColor);
		AutoCastMaterial->SetVectorParameterValue(FName(TEXT("color")), AutoCastBrassColor);
		AutoCastMaterial->SetScalarParameterValue(FName(TEXT("Intensity")), bEnabled ? 1.15f : 0.0f);
		AutoCastMaterial->SetScalarParameterValue(FName(TEXT("FlowSpeed")), 0.65f);
	}
}

void URTSCommandButtonWidget::HandleClicked()
{
	if (bBehaviorBadgeMode)
	{
		return;
	}
	if (ButtonData)
	
				OnCommandClicked.Broadcast(this);
	
}

void URTSCommandButtonWidget::HandleProgressClicked()
{
	if (bCanCancelProgressItem && ProgressActionTarget
		&& ProgressActionTarget->Implements<URTSCommandProgressController>())
	{
		IRTSCommandProgressController::Execute_RequestCancelCommandProgressItem(ProgressActionTarget, ProgressItemId);
	}
}

 
