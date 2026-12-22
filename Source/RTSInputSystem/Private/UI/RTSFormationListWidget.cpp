#include "UI/RTSFormationListWidget.h"

#include "RTSInputPanelSettings.h"
#include "RTSSelectionSubsystem.h"
#include "UI/RTSControlGroupButton.h"
#include "UI/RTSCommanderGridWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/ButtonSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/PanelWidget.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/Spacer.h"
#include "Brushes/SlateColorBrush.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#endif

namespace
{
	const int32 FormationControlGroupDisplayOrder[] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 0 };
}

TSharedRef<SWidget> URTSFormationListWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UHorizontalBox* Root = WidgetTree->ConstructWidget<UHorizontalBox>(
			UHorizontalBox::StaticClass(), TEXT("FormationSlotContainer"));
		FormationSlotContainer = Root;
		WidgetTree->RootWidget = Root;
	}

	return Super::RebuildWidget();
}

void URTSFormationListWidget::NativePreConstruct()
{
	Super::NativePreConstruct();
	ApplyFormationSettings();
}

void URTSFormationListWidget::NativeConstruct()
{
	Super::NativeConstruct();
	BuildSlotPool(ApplyFormationSettings());

	if (APlayerController* PC = GetOwningPlayer())
	{
		if (ULocalPlayer* LP = PC->GetLocalPlayer())
		{
			if (URTSSelectionSubsystem* Selection = LP->GetSubsystem<URTSSelectionSubsystem>())
			{
				Selection->OnControlGroupsChanged.AddUniqueDynamic(this, &URTSFormationListWidget::OnControlGroupsUpdated);
				OnControlGroupsUpdated(Selection->GetControlGroupsView());
			}
		}
	}
}

void URTSFormationListWidget::NativeDestruct()
{
	if (APlayerController* PC = GetOwningPlayer())
	{
		if (ULocalPlayer* LP = PC->GetLocalPlayer())
		{
			if (URTSSelectionSubsystem* Selection = LP->GetSubsystem<URTSSelectionSubsystem>())
			{
				Selection->OnControlGroupsChanged.RemoveDynamic(this, &URTSFormationListWidget::OnControlGroupsUpdated);
			}
		}
	}
	Super::NativeDestruct();
}

float URTSFormationListWidget::ApplyFormationSettings()
{
	const int32 SlotCount = UE_ARRAY_COUNT(FormationControlGroupDisplayOrder);
	if (const URTSInputPanelSettings* Settings = GetDefault<URTSInputPanelSettings>())
	{
		const UClass* GridClass = Settings->ControlGridWidgetClass.Get();
		const URTSCommanderGridWidget* GridDefaults = GridClass
			? GridClass->GetDefaultObject<URTSCommanderGridWidget>()
			: GetDefault<URTSCommanderGridWidget>();
		const FMargin ButtonPadding = GridDefaults->GetSlotPadding();
		const float CellWidth = GridDefaults->GetButtonSize().X + ButtonPadding.Left + ButtonPadding.Right;
		const float StripWidth = FMath::Max(8, Settings->SelectionGridColumns) * CellWidth;
		const FVector2D ButtonSize = GridDefaults->GetButtonSize();
		FormationSlotGap = FMath::Max(0.0f, Settings->FormationListSlotGap);
		const float AvailableHeight = FMath::Max(1.0f, FMath::Min(
			static_cast<float>(Settings->FormationListSlotHeight),
			Settings->SelectionPanelHeaderHeight - FormationSlotGap));
		FormationSlotWidth = FMath::Max(1.0, FMath::Min<double>(
			static_cast<float>(Settings->FormationListSlotWidth),
			(StripWidth - (SlotCount - 1) * FormationSlotGap) / SlotCount));
		FormationSlotHeight = FMath::Max(1, FMath::RoundToInt(FMath::Min<double>(AvailableHeight,
			FormationSlotWidth * ButtonSize.Y / FMath::Max(1.0, ButtonSize.X))));
		return StripWidth;
	}
	return SlotCount * FormationSlotWidth + (SlotCount - 1) * FormationSlotGap;
}

void URTSFormationListWidget::BuildSlotPool(float StripWidth)
{
	if (!FormationSlotContainer || !WidgetTree)
	{
		UE_LOG(LogTemp, Warning, TEXT("RTSFormationListWidget: FormationSlotContainer is not bound."));
		return;
	}
	const URTSInputPanelSettings* Settings = GetDefault<URTSInputPanelSettings>();
	UClass* SharedButtonClass = Settings ? Settings->CommandButtonWidgetClass.Get() : nullptr;
	const UWidgetTree* SharedButtonTree = SharedButtonClass
		? FindObject<UWidgetTree>(SharedButtonClass, TEXT("WidgetTree")) : nullptr;
	const UButton* SharedButton = SharedButtonTree
		? Cast<UButton>(SharedButtonTree->FindWidget(TEXT("MainButton"))) : nullptr;

	FormationSlotContainer->ClearChildren();
	ControlGroupButtons.SetNumZeroed(10);
	ControlGroupGrid = WidgetTree->ConstructWidget<UHorizontalBox>(
		UHorizontalBox::StaticClass(), TEXT("ControlGroupGrid"));
	USizeBox* RowBounds = WidgetTree->ConstructWidget<USizeBox>(
		USizeBox::StaticClass(), TEXT("FormationRowBounds"));
	RowBounds->SetWidthOverride(StripWidth);
	RowBounds->SetContent(ControlGroupGrid);
	if (UHorizontalBoxSlot* HostSlot = Cast<UHorizontalBoxSlot>(FormationSlotContainer->AddChild(RowBounds)))
	{
		HostSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		HostSlot->SetHorizontalAlignment(HAlign_Fill);
		HostSlot->SetVerticalAlignment(VAlign_Center);
	}
	if (!ControlGroupButtonClass) ControlGroupButtonClass = URTSControlGroupButton::StaticClass();

	for (int32 SlotIndex = 0; SlotIndex < UE_ARRAY_COUNT(FormationControlGroupDisplayOrder); ++SlotIndex)
	{
		if (SlotIndex > 0)
		{
			USpacer* Gap = WidgetTree->ConstructWidget<USpacer>();
			Gap->SetSize(FVector2D(FormationSlotGap, 0.0f));
			ControlGroupGrid->AddChildToHorizontalBox(Gap);
		}
		const int32 GroupIndex = FormationControlGroupDisplayOrder[SlotIndex];
		URTSControlGroupButton* Button = WidgetTree->ConstructWidget<URTSControlGroupButton>(
			ControlGroupButtonClass, FName(*FString::Printf(TEXT("ControlGroup_%d"), GroupIndex)));
		Button->ControlGroupIndex = GroupIndex;
		if (SharedButton)
		{
			Button->SetStyle(SharedButton->GetStyle());
			Button->AssignedGroupColor = SharedButton->GetBackgroundColor();
		}

		UOverlay* Face = WidgetTree->ConstructWidget<UOverlay>();
		UButtonSlot* FaceSlot = CastChecked<UButtonSlot>(Button->AddChild(Face));
		FaceSlot->SetPadding(FMargin(0.0f));
		FaceSlot->SetHorizontalAlignment(HAlign_Fill);
		FaceSlot->SetVerticalAlignment(VAlign_Fill);
		UImage* ActiveBackground = WidgetTree->ConstructWidget<UImage>();
		ActiveBackground->SetBrush(FSlateColorBrush(FLinearColor::White));
		Button->ActiveGroupColor = FLinearColor(0.64f, 0.53f, 0.32f, 0.25f);
		UOverlaySlot* BackgroundSlot = Face->AddChildToOverlay(ActiveBackground);
		BackgroundSlot->SetHorizontalAlignment(HAlign_Fill);
		BackgroundSlot->SetVerticalAlignment(VAlign_Fill);

		UHorizontalBox* Content = WidgetTree->ConstructWidget<UHorizontalBox>();
		UOverlaySlot* ContentSlot = Face->AddChildToOverlay(Content);
		ContentSlot->SetHorizontalAlignment(HAlign_Fill);
		ContentSlot->SetVerticalAlignment(VAlign_Fill);

		UImage* Icon = WidgetTree->ConstructWidget<UImage>();
		const float PortraitSize = FMath::Max(1, FormationSlotHeight - 8);
		Icon->SetDesiredSizeOverride(FVector2D(PortraitSize, PortraitSize));
		UHorizontalBoxSlot* IconSlot = Content->AddChildToHorizontalBox(Icon);
		IconSlot->SetPadding(FMargin(4.0f, 0.0f));
		IconSlot->SetHorizontalAlignment(HAlign_Left);
		IconSlot->SetVerticalAlignment(VAlign_Center);

		UTextBlock* CountText = WidgetTree->ConstructWidget<UTextBlock>();
		FSlateFontInfo Font = CountText->GetFont();
		Font.Size = FMath::Max(10, FormationSlotHeight / 5);
		CountText->SetFont(Font);
		CountText->SetColorAndOpacity(FSlateColor(FLinearColor::White));
		CountText->SetShadowColorAndOpacity(FLinearColor::Black);
		CountText->SetShadowOffset(FVector2D(1.0f, 1.0f));
		UHorizontalBoxSlot* CountSlot = Content->AddChildToHorizontalBox(CountText);
		CountSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		CountSlot->SetPadding(FMargin(0.0f, 0.0f, 5.0f, 0.0f));
		CountSlot->SetHorizontalAlignment(HAlign_Right);
		CountSlot->SetVerticalAlignment(VAlign_Center);
		Button->SetPresentationWidgets(Icon, nullptr, CountText, ActiveBackground);

		USizeBox* SlotBox = WidgetTree->ConstructWidget<USizeBox>(
			USizeBox::StaticClass(), FName(*FString::Printf(TEXT("ControlGroupSlot_%d"), GroupIndex)));
		SlotBox->SetWidthOverride(FormationSlotWidth);
		SlotBox->SetHeightOverride(FormationSlotHeight);
		SlotBox->SetClipping(EWidgetClipping::ClipToBounds);
		SlotBox->SetContent(Button);
		UHorizontalBoxSlot* GridSlot = ControlGroupGrid->AddChildToHorizontalBox(SlotBox);
		GridSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		GridSlot->SetHorizontalAlignment(HAlign_Fill);
		GridSlot->SetVerticalAlignment(VAlign_Fill);
		ControlGroupButtons[GroupIndex] = Button;
	}
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);
}
void URTSFormationListWidget::OnControlGroupsUpdated(const FRTSControlGroupsView& View)
{
	RefreshControlGroups(View);
	OnControlGroupListChanged(View);
}

void URTSFormationListWidget::RefreshControlGroups(const FRTSControlGroupsView& View)
{
	for (URTSControlGroupButton* Button : ControlGroupButtons)
	{
		if (!Button) continue;
		const FRTSControlGroupView* GroupView = View.Groups.FindByPredicate(
			[Button](const FRTSControlGroupView& Group) { return Group.GroupIndex == Button->ControlGroupIndex; });
		if (GroupView)
		{
			Button->ApplyControlGroupView(*GroupView);
		}
		else
		{
			FRTSControlGroupView EmptyGroup;
			EmptyGroup.GroupIndex = Button->ControlGroupIndex;
			Button->ApplyControlGroupView(EmptyGroup);
		}
	}
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Layout/ArrangedChildren.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRTSFormationSizingTest, "Winyunq.Input.UnitPresentation.FormationSizing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRTSFormationSizingTest::RunTest(const FString& Parameters)
{
	URTSFormationListWidget* Formation = NewObject<URTSFormationListWidget>();
	Formation->Initialize();
	const TSharedRef<SWidget> SlateWidget = Formation->TakeWidget();
	USizeBox* First = Cast<USizeBox>(Formation->GetWidgetFromName(TEXT("ControlGroupSlot_1")));
	if (!TestNotNull(TEXT("Formation creates its numbered slots"), First)) return false;
	const URTSInputPanelSettings* Settings = GetDefault<URTSInputPanelSettings>();
	TestTrue(TEXT("Formation fits its header height"), First->GetHeightOverride() + Settings->FormationListSlotGap
		<= Settings->SelectionPanelHeaderHeight + 1.0f);
	const USizeBox* Row = Cast<USizeBox>(Formation->GetWidgetFromName(TEXT("FormationRowBounds")));
	if (!TestNotNull(TEXT("Formation declares its own row width"), Row)) return false;
	const TSharedRef<SWidget> Grid = Row->GetContent()->TakeWidget();
	Grid->SlatePrepass(1.0f);
	const float RowWidth = Row->GetWidthOverride();
	FArrangedChildren Arranged(EVisibility::All);
	Grid->ArrangeChildren(FGeometry::MakeRoot(FVector2f(RowWidth, First->GetHeightOverride()),
		FSlateLayoutTransform()), Arranged);
	const int32 SlotCount = UE_ARRAY_COUNT(FormationControlGroupDisplayOrder);
	if (!TestEqual(TEXT("Formation arranges all buttons and gaps"), Arranged.Num(), SlotCount * 2 - 1)) return false;
	const float Gap = FMath::Max(0.0f, Settings->FormationListSlotGap);
	const float ButtonWidth = (RowWidth - (SlotCount - 1) * Gap) / SlotCount;
	const float Pitch = ButtonWidth + Gap;
	for (int32 SlotIndex = 0; SlotIndex < SlotCount; ++SlotIndex)
	{
		const int32 GroupIndex = FormationControlGroupDisplayOrder[SlotIndex];
		const USizeBox* SlotBox = Cast<USizeBox>(Formation->GetWidgetFromName(
			FName(*FString::Printf(TEXT("ControlGroupSlot_%d"), GroupIndex))));
		if (!TestNotNull(TEXT("Each numbered formation slot exists"), SlotBox)) return false;
		TestEqual(TEXT("Formation widths agree"), SlotBox->GetWidthOverride(), First->GetWidthOverride());
		TestEqual(TEXT("Formation heights agree"), SlotBox->GetHeightOverride(), First->GetHeightOverride());
		const FGeometry& Geometry = Arranged[SlotIndex * 2].Geometry;
		const FVector2f Position = Geometry.LocalToAbsolute(FVector2f::ZeroVector);
		TestTrue(FString::Printf(TEXT("Formation slot %d aligns across the row"), GroupIndex),
			FMath::IsNearlyEqual(Position.X, SlotIndex * Pitch, 0.01f));
		TestTrue(FString::Printf(TEXT("Formation slot %d fills its column"), GroupIndex),
			FMath::IsNearlyEqual(Geometry.GetLocalSize().X, ButtonWidth, 0.01f));
	}
	return true;
}
#endif
