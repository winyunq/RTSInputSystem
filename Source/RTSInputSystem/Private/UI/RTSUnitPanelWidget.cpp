#include "UI/RTSUnitPanelWidget.h"
#include "UI/RTSCommandButtonWidget.h"
#include "UI/RTSCommanderGridWidget.h"
#include "UI/RTSFormationListWidget.h"
#include "UI/RTSUnitIconWidget.h"
#include "UI/RTSTooltipWidget.h"
#include "RTSInputPanelSettings.h"
#include "RTSSelectionSubsystem.h"
#include "Subsystems/MassBattleSubsystem.h"
#include "Engine/World.h"
#include "Components/PanelWidget.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Components/ProgressBar.h"
#include "Components/Border.h"
#include "UObject/UnrealType.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/OverlaySlot.h"
#include "Components/Overlay.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/SizeBoxSlot.h"
#include "Components/Spacer.h"
#include "Components/Slider.h"
#include "UI/RTSResearchSlotWidget.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/GridPanel.h"
#include "Components/GridSlot.h"
#include "Blueprint/WidgetTree.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Widgets/Layout/SBox.h"
#include "RTSSelector.h"

namespace
{
	FString GetSelectionWidgetUnitGroupKey(const FRTSUnitData& Data)
	{
		return Data.GroupKey.IsEmpty() ? Data.Name : Data.GroupKey;
	}

}



void URTSUnitPanelWidget::NativePreConstruct()
{
	Super::NativePreConstruct();

	ApplySelectionPanelLayoutSettings();
}

void URTSUnitPanelWidget::ApplySelectionPanelLayoutSettings()
{
	FMargin PanelContentPadding(16.0f, 4.0f, 16.0f, 4.0f);
	if (const URTSInputPanelSettings* Settings = GetDefault<URTSInputPanelSettings>())
	{
		MaxRows = FMath::Max(3, Settings->SelectionGridRows);
		MaxColumns = FMath::Max(8, Settings->SelectionGridColumns);
		IconSlotSize = FMath::Max(1, Settings->SelectionIconSize);
		PanelHeaderHeight = FMath::Max(Settings->SelectionPanelHeaderHeight,
			Settings->FormationListSlotHeight + Settings->FormationListSlotGap);
		PanelContentPadding = Settings->SelectionPanelContentPadding;
	}

	const URTSInputPanelSettings* PanelSettings = GetDefault<URTSInputPanelSettings>();
	const UClass* GridClass = PanelSettings ? PanelSettings->ControlGridWidgetClass.Get() : nullptr;
	const URTSCommanderGridWidget* GridDefaults = GridClass
		? GridClass->GetDefaultObject<URTSCommanderGridWidget>()
		: GetDefault<URTSCommanderGridWidget>();
	SelectionButtonSize = GridDefaults->GetButtonSize();
	SelectionSlotPadding = GridDefaults->GetSlotPadding();
	const FVector2D CellSize = GetSelectionCellSize();

	if (UnitPanelFrame)
	{
		UnitPanelFrame->SetPadding(PanelContentPadding);
	}

	if (UnitPanelRouteBounds)
	{
		UnitPanelRouteBounds->SetWidthOverride(MaxColumns * CellSize.X);
		UnitPanelRouteBounds->SetHeightOverride(MaxRows * CellSize.Y);
		UnitPanelRouteBounds->SetClipping(EWidgetClipping::ClipToBounds);
	}
	if (UnitPanelHeaderBounds)
	{
		UnitPanelHeaderBounds->SetHeightOverride(PanelHeaderHeight);
	}

	ApplyFixedPanelSlotLayout();
	ApplyFixedPanelBounds();
}

void URTSUnitPanelWidget::ApplyFixedPanelSlotLayout()
{
	const FVector2D Cell = GetSelectionCellSize();
	constexpr float EquipmentIconSize = 96.0f;
	const FMargin EquipmentIconPadding(EquipmentIconSize * 0.25f, 0.0f);
	const float CaptionWeight = 0.5f * FMath::Max(0, MaxRows - 2);

	const auto SetVerticalWeight = [this](const TCHAR* Name, float Weight, EVerticalAlignment Alignment)
	{
		if (UWidget* Widget = FindDescendantWidgetByName(this, Name))
		{
			if (UVerticalBoxSlot* LayoutSlot = Cast<UVerticalBoxSlot>(Widget->Slot))
			{
				FSlateChildSize Size(ESlateSizeRule::Fill);
				Size.Value = Weight;
				LayoutSlot->SetSize(Size);
				LayoutSlot->SetPadding(FMargin(0));
				LayoutSlot->SetHorizontalAlignment(HAlign_Fill);
				LayoutSlot->SetVerticalAlignment(Alignment);
			}
		}
	};
	SetVerticalWeight(TEXT("UnitNameText"), CaptionWeight, VAlign_Center);
	SetVerticalWeight(TEXT("UnitPanelBody"), 2.0f, VAlign_Fill);
	SetVerticalWeight(TEXT("UnitClassificationText"), CaptionWeight, VAlign_Center);
	SetVerticalWeight(TEXT("UnitPortraitScale"), 1.0f, VAlign_Fill);

	const TPair<const TCHAR*, float> Columns[] = {
		{TEXT("UnitIdentityRow"), 2.0f},
		{TEXT("UnitEquipmentRoutes"), static_cast<float>(FMath::Max(0, MaxColumns - 2))}
	};
	for (const auto& Column : Columns)
	{
		if (UWidget* Widget = FindDescendantWidgetByName(this, Column.Key))
		{
			if (UHorizontalBoxSlot* LayoutSlot = Cast<UHorizontalBoxSlot>(Widget->Slot))
			{
				FSlateChildSize Size(ESlateSizeRule::Fill);
				Size.Value = Column.Value;
				LayoutSlot->SetSize(Size);
				LayoutSlot->SetPadding(FMargin(0));
				LayoutSlot->SetHorizontalAlignment(HAlign_Fill);
				LayoutSlot->SetVerticalAlignment(VAlign_Fill);
			}
		}
	}

	if (UUniformGridPanel* ActiveRow = Cast<UUniformGridPanel>(FindDescendantWidgetByName(this, TEXT("ActiveProductionRow"))))
	{
		ActiveRow->SetMinDesiredSlotWidth(3.0f * Cell.X);
		ActiveRow->SetMinDesiredSlotHeight(Cell.Y);
		if (UVerticalBoxSlot* LayoutSlot = Cast<UVerticalBoxSlot>(ActiveRow->Slot))
		{
			LayoutSlot->SetSize(FSlateChildSize(ESlateSizeRule::Automatic));
			LayoutSlot->SetHorizontalAlignment(HAlign_Center);
		}
	}

	const float PortraitWidth = FMath::Min(2.0f * IconSlotSize, 2 * Cell.X - SelectionSlotPadding.GetTotalSpaceAlong<Orient_Horizontal>());
	if (UScaleBox* PortraitScale = Cast<UScaleBox>(FindDescendantWidgetByName(this, TEXT("UnitPortraitScale"))))
	{
		PortraitScale->SetStretch(EStretch::ScaleToFit);
	}
	if (UPanelWidget* Vitals = Cast<UPanelWidget>(FindDescendantWidgetByName(this, TEXT("InfoVerticalBox"))))
	{
		if (UVerticalBoxSlot* VitalsSlot = Cast<UVerticalBoxSlot>(Vitals->Slot))
		{ VitalsSlot->SetSize(FSlateChildSize(ESlateSizeRule::Automatic)); VitalsSlot->SetPadding(FMargin(0, 4, 0, 0)); }
		for (UWidget* Vital : Vitals->GetAllChildren())
		{
			if (UVerticalBoxSlot* VitalSlot = Cast<UVerticalBoxSlot>(Vital->Slot))
			{ VitalSlot->SetSize(FSlateChildSize(ESlateSizeRule::Automatic)); VitalSlot->SetPadding(FMargin(0)); VitalSlot->SetHorizontalAlignment(HAlign_Fill); }
			if (UTextBlock* Text = Cast<UTextBlock>(Vital))
			{
				Text->SetJustification(ETextJustify::Center);
				Text->SetAutoWrapText(false);
				FSlateFontInfo Font = Text->GetFont(); Font.Size = Vital->GetFName() == TEXT("HealthValueText") ? 18 : 14; Text->SetFont(Font);
			}
			if (UProgressBar* Bar = Cast<UProgressBar>(Vital))
			{
				FProgressBarStyle Style = Bar->GetWidgetStyle();
				const FVector2D BarSize(PortraitWidth, Vital->GetFName() == TEXT("HealthBar") ? 12 : 6);
				Style.BackgroundImage.ImageSize = Style.FillImage.ImageSize = Style.MarqueeImage.ImageSize = BarSize;
				Style.BackgroundImage.TintColor = FSlateColor(FLinearColor(0.07f, 0.09f, 0.08f));
				Bar->SetWidgetStyle(Style);
			}
		}
	}
	for (const TCHAR* Name : {TEXT("WeaponCard"), TEXT("ArmorCard")})
	{
		if (UWidget* Card = FindDescendantWidgetByName(this, Name))
		{
			if (UHorizontalBoxSlot* LayoutSlot = Cast<UHorizontalBoxSlot>(Card->Slot))
			{
				LayoutSlot->SetSize(FSlateChildSize(ESlateSizeRule::Automatic));
				LayoutSlot->SetPadding(EquipmentIconPadding);
				LayoutSlot->SetHorizontalAlignment(HAlign_Fill);
				LayoutSlot->SetVerticalAlignment(VAlign_Fill);
			}
		}
	}
	for (const TCHAR* Name : {TEXT("WeaponStats"), TEXT("ArmorStats")})
		if (UWidget* Content = FindDescendantWidgetByName(this, Name))
			if (UVerticalBoxSlot* ContentSlot = Cast<UVerticalBoxSlot>(Content->Slot))
				ContentSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	for (const TCHAR* Name : {TEXT("UnitRosterPane"), TEXT("WeaponArmorPanel")})
		if (UWidget* Content = FindDescendantWidgetByName(this, Name))
			if (UOverlaySlot* LayoutSlot = Cast<UOverlaySlot>(Content->Slot))
			{ LayoutSlot->SetHorizontalAlignment(HAlign_Center); LayoutSlot->SetVerticalAlignment(VAlign_Center); }
	if (UTextBlock* Text = Cast<UTextBlock>(FindDescendantWidgetByName(this, TEXT("UnitNameText"))))
		Text->SetJustification(ETextJustify::Center);
	for (const TCHAR* Name : {TEXT("WeaponImage"), TEXT("ArmorImage")})
	{
		if (UImage* Image = Cast<UImage>(FindDescendantWidgetByName(this, Name)))
		{
			Image->SetDesiredSizeOverride(FVector2D(EquipmentIconSize));
			if (UVerticalBoxSlot* IconSlot = Cast<UVerticalBoxSlot>(Image->Slot))
			{
				IconSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
				IconSlot->SetHorizontalAlignment(HAlign_Center);
				IconSlot->SetVerticalAlignment(VAlign_Center);
			}
		}
	}
}

TSharedRef<SWidget> URTSUnitPanelWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UnitPanelFrame = WidgetTree->ConstructWidget<UBorder>(
			UBorder::StaticClass(), TEXT("UnitPanelFrame"));
		UnitPanelFrame->SetBrushColor(FLinearColor(0.012f, 0.035f, 0.052f, 0.97f));
		UnitPanelFrame->SetPadding(FMargin(8.0f));

		UVerticalBox* ContentRoot = WidgetTree->ConstructWidget<UVerticalBox>(
			UVerticalBox::StaticClass(), TEXT("UnitPanelContentRoot"));
		UnitPanelFrame->SetContent(ContentRoot);

		URTSFormationListWidget* FormationList = WidgetTree->ConstructWidget<URTSFormationListWidget>(
			URTSFormationListWidget::StaticClass(), TEXT("UnitFormationList"));
		UnitPanelHeaderBounds = WidgetTree->ConstructWidget<USizeBox>(
			USizeBox::StaticClass(), TEXT("UnitPanelHeaderBounds"));
		UnitPanelHeaderBounds->AddChild(FormationList);
		ContentRoot->AddChildToVerticalBox(UnitPanelHeaderBounds);
		UnitPanelRouteBounds = WidgetTree->ConstructWidget<USizeBox>(
			USizeBox::StaticClass(), TEXT("UnitPanelRouteBounds"));
		ContentRoot->AddChildToVerticalBox(UnitPanelRouteBounds);
		UOverlay* Routes = WidgetTree->ConstructWidget<UOverlay>(
			UOverlay::StaticClass(), TEXT("UnitPanelRoutes"));
		UnitPanelRouteBounds->AddChild(Routes);

		// Native fallback uses the same named tree and data route as the authored widget.
		auto Add = [this](UClass* Class, const FName Name, UPanelWidget* Parent)
		{
			UWidget* Widget = WidgetTree->ConstructWidget<UWidget>(Class, Name);
			if (Parent) Parent->AddChild(Widget);
			return Widget;
		};
		auto Column = [&Add](const FName Name, UPanelWidget* Parent)
		{ return CastChecked<UVerticalBox>(Add(UVerticalBox::StaticClass(), Name, Parent)); };
		auto Row = [&Add](const FName Name, UPanelWidget* Parent)
		{ return CastChecked<UHorizontalBox>(Add(UHorizontalBox::StaticClass(), Name, Parent)); };
		auto Text = [&Add](const FName Name, const TCHAR* Value, UPanelWidget* Parent)
		{
			UTextBlock* Widget = CastChecked<UTextBlock>(Add(UTextBlock::StaticClass(), Name, Parent));
			Widget->SetText(FText::FromString(Value));
			Widget->SetJustification(ETextJustify::Center);
			FSlateFontInfo Font = Widget->GetFont(); Font.Size = 24; Widget->SetFont(Font);
			return Widget;
		};
		auto Bar = [&Add](const FName Name, UPanelWidget* Parent)
		{
			UProgressBar* Widget = CastChecked<UProgressBar>(Add(UProgressBar::StaticClass(), Name, Parent));
			Widget->SetFillColorAndOpacity(FLinearColor(0.22f, 1.0f, 0.42f));
			return Widget;
		};
		UVerticalBox* Single = Column(TEXT("SingleUnitPanel"), Routes);
		SingleUnitPanel = Single;
		Text(TEXT("UnitNameText"), TEXT(""), Single);
		UHorizontalBox* Middle = Row(TEXT("UnitPanelBody"), Single);
		UHorizontalBox* IdentityRow = Row(TEXT("UnitIdentityRow"), Middle);
		UVerticalBox* Identity = Column(TEXT("UnitIdentityContent"), IdentityRow);
		UScaleBox* Portrait = CastChecked<UScaleBox>(Add(UScaleBox::StaticClass(), TEXT("UnitPortraitScale"), Identity));
		Add(UImage::StaticClass(), TEXT("UnitIconImage"), Portrait);
		UVerticalBox* Stats = Column(TEXT("InfoVerticalBox"), Identity);
		Bar(TEXT("HealthBar"), Stats); Text(TEXT("HealthValueText"), TEXT(""), Stats);
		Bar(TEXT("EnergyBar"), Stats); Bar(TEXT("ShieldBar"), Stats);
		Text(TEXT("ActivityText"), TEXT(""), Stats); Bar(TEXT("ActivityBar"), Stats);
		UOverlay* Equipment = CastChecked<UOverlay>(Add(UOverlay::StaticClass(), TEXT("UnitEquipmentRoutes"), Middle));
		UHorizontalBox* Combat = Row(TEXT("WeaponArmorPanel"), Equipment);
		WeaponArmorPanel = Combat;
        for (const FString& Prefix : {FString(TEXT("Weapon")), FString(TEXT("Armor"))})
		{
			UVerticalBox* Card = Column(*(Prefix + TEXT("Card")), Combat);
			Add(UImage::StaticClass(), *(Prefix + TEXT("Image")), Card);
		}
		UVerticalBox* Research = Column(TEXT("UnitRosterPane"), Equipment);
		UnitRosterPane = Research;
		UUniformGridPanel* ActiveRow = CastChecked<UUniformGridPanel>(Add(
			UUniformGridPanel::StaticClass(), TEXT("ActiveProductionRow"), Research));
		for (int32 Index = 0; Index < 2; ++Index)
		{
			const FName Name(*FString::Printf(TEXT("ResearchSlot%d"), Index));
			URTSResearchSlotWidget* ResearchSlot = WidgetTree->ConstructWidget<URTSResearchSlotWidget>(
				URTSResearchSlotWidget::StaticClass(), Name);
			ActiveRow->AddChildToUniformGrid(ResearchSlot, 0, Index);
		}
		ActivityQueueContainer = CastChecked<UGridPanel>(Add(UGridPanel::StaticClass(), TEXT("ActivityQueueContainer"), Research));
		Text(TEXT("UnitClassificationText"), TEXT(""), Single);
		IconContainer = CastChecked<UUniformGridPanel>(Add(UUniformGridPanel::StaticClass(), TEXT("IconContainer"), Routes));
		SummaryIconContainer = CastChecked<UUniformGridPanel>(Add(UUniformGridPanel::StaticClass(), TEXT("SummaryIconContainer"), Routes));

		UnitIconClass = URTSUnitIconWidget::StaticClass();
		IconWidgetClass = URTSUnitIconWidget::StaticClass();
		CommandButtonWidgetClass = URTSCommandButtonWidget::StaticClass();
		WidgetTree->RootWidget = UnitPanelFrame;
	}

	if (URTSCommandButtonWidget* Portrait = Cast<URTSCommandButtonWidget>(
		FindDescendantWidgetByName(this, TEXT("UnitPortraitButton"))))
	{
		Portrait->SetVisibility(ESlateVisibility::HitTestInvisible);
		if (UButton* Button = Cast<UButton>(Portrait->GetWidgetFromName(TEXT("MainButton"))))
		{
			if (const FBoolProperty* Focusable = FindFProperty<FBoolProperty>(UButton::StaticClass(), TEXT("IsFocusable")))
			{
				Focusable->SetPropertyValue_InContainer(Button, false);
			}
			FSlateBrush EmptyFace;
			EmptyFace.DrawAs = ESlateBrushDrawType::NoDrawType;
			FButtonStyle Style = Button->GetStyle();
			Style.SetNormal(EmptyFace).SetHovered(EmptyFace).SetPressed(EmptyFace).SetDisabled(EmptyFace);
			Style.SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0));
			Button->SetStyle(Style);
		}
		for (const TCHAR* Name : {TEXT("CommandButtonFrame"), TEXT("AutoCastBorder"), TEXT("CooldownImage"),
			TEXT("QueueCountText"), TEXT("DisplayNameText")})
		{
			if (UWidget* Detail = Portrait->GetWidgetFromName(Name))
			{
				Detail->SetVisibility(ESlateVisibility::Collapsed);
			}
		}
		if (UWidget* Icon = Portrait->GetWidgetFromName(TEXT("IconImage")))
		{
			if (UOverlaySlot* IconSlot = Cast<UOverlaySlot>(Icon->Slot))
			{
				IconSlot->SetPadding(FMargin(0));
				IconSlot->SetHorizontalAlignment(HAlign_Fill);
				IconSlot->SetVerticalAlignment(VAlign_Fill);
			}
		}
	}

	const TSharedRef<SWidget> BuiltWidget = Super::RebuildWidget();
	const FVector2D FixedSize = CalculateFixedPanelSize();

	FixedPanelBoundsBox = SNew(SBox)
		.WidthOverride(FixedSize.X)
		.HeightOverride(FixedSize.Y)
		[
			BuiltWidget
		];

	return FixedPanelBoundsBox.ToSharedRef();
}

void URTSUnitPanelWidget::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	FixedPanelBoundsBox.Reset();
}

FVector2D URTSUnitPanelWidget::GetSelectionCellSize() const
{
	return SelectionButtonSize + FVector2D(
		SelectionSlotPadding.Left + SelectionSlotPadding.Right,
		SelectionSlotPadding.Top + SelectionSlotPadding.Bottom);
}

FVector2D URTSUnitPanelWidget::CalculateFixedPanelSize() const
{
	const int32 Rows = FMath::Max(3, MaxRows);
	const int32 Columns = FMath::Max(8, MaxColumns);
	const FVector2D CellSize = GetSelectionCellSize();
	const float HeaderHeight = FMath::Max(0.0f, PanelHeaderHeight);
	FMargin PanelContentPadding(16.0f, 4.0f, 16.0f, 4.0f);

	if (const URTSInputPanelSettings* Settings = GetDefault<URTSInputPanelSettings>())
	{
		PanelContentPadding = Settings->SelectionPanelContentPadding;
	}

	const float Width = static_cast<float>(Columns * CellSize.X) + PanelContentPadding.Left + PanelContentPadding.Right;
	const float Height = HeaderHeight + static_cast<float>(Rows * CellSize.Y) + PanelContentPadding.Top + PanelContentPadding.Bottom;
	return FVector2D(Width, Height);
}

void URTSUnitPanelWidget::ApplyFixedPanelBounds()
{
	if (!FixedPanelBoundsBox.IsValid())
	{
		return;
	}

	const FVector2D FixedSize = CalculateFixedPanelSize();
	FixedPanelBoundsBox->SetWidthOverride(FixedSize.X);
	FixedPanelBoundsBox->SetHeightOverride(FixedSize.Y);
}

void URTSUnitPanelWidget::BuildSelectionGrid(
	UPanelWidget* Container, TArray<URTSUnitIconWidget*>& Slots, bool bSummary)
{
	Slots.Reset();
	if (!Container || !WidgetTree || !IconWidgetClass
		|| !IconWidgetClass->IsChildOf(URTSUnitIconWidget::StaticClass())) return;
	Container->ClearChildren();
	UGridPanel* Grid = Cast<UGridPanel>(Container);
	UUniformGridPanel* Uniform = Cast<UUniformGridPanel>(Container);
	if (!Grid && !Uniform)
	{
		UE_LOG(LogTemp, Error, TEXT("RTS selection requires a GridPanel or UniformGridPanel: %s"), *Container->GetName());
		return;
	}
	if (Grid)
	{
		Grid->RowFill.Init(1.0f, MaxRows);
		Grid->ColumnFill.Init(1.0f, MaxColumns);
	}
	if (Uniform)
	{
		Uniform->SetSlotPadding(SelectionSlotPadding);
		Uniform->SetMinDesiredSlotWidth(SelectionButtonSize.X);
		Uniform->SetMinDesiredSlotHeight(SelectionButtonSize.Y);
	}
	for (int32 CellIndex = 0; CellIndex < ItemsPerPage; ++CellIndex)
	{
		const int32 Row = CellIndex / MaxColumns;
		const int32 Column = CellIndex % MaxColumns;
		USizeBox* Cell = WidgetTree->ConstructWidget<USizeBox>();
		Cell->SetWidthOverride(SelectionButtonSize.X);
		Cell->SetHeightOverride(SelectionButtonSize.Y);
		Cell->SetClipping(EWidgetClipping::ClipToBounds);
		if (Grid)
		{
			UGridSlot* CellSlot = Grid->AddChildToGrid(Cell, Row, Column);
			CellSlot->SetPadding(SelectionSlotPadding);
			CellSlot->SetHorizontalAlignment(HAlign_Fill);
			CellSlot->SetVerticalAlignment(VAlign_Fill);
		}
		else
		{
			UUniformGridSlot* CellSlot = Uniform->AddChildToUniformGrid(Cell, Row, Column);
			CellSlot->SetHorizontalAlignment(HAlign_Fill);
			CellSlot->SetVerticalAlignment(VAlign_Fill);
		}
		// Odd column counts leave the last cell empty so icon/count pairs never wrap.
		if (bSummary && Column == MaxColumns - 1 && MaxColumns % 2 != 0) continue;
		if (bSummary && Column % 2 != 0)
		{
			UScaleBox* Scale = WidgetTree->ConstructWidget<UScaleBox>();
			Scale->SetStretch(EStretch::ScaleToFit);
			Scale->SetStretchDirection(EStretchDirection::DownOnly);
			Cell->AddChild(Scale);
			UTextBlock* Count = WidgetTree->ConstructWidget<UTextBlock>();
			Count->SetJustification(ETextJustify::Center);
			Count->SetColorAndOpacity(FSlateColor(FLinearColor(0.82f, 1.0f, 0.72f, 1.0f)));
			Count->SetShadowColorAndOpacity(FLinearColor::Black);
			Count->SetShadowOffset(FVector2D(1.0f, 1.0f));
			FSlateFontInfo Font = Count->GetFont();
			Font.Size = FMath::Max(22, IconSlotSize / 2);
			Count->SetFont(Font);
			Count->SetVisibility(ESlateVisibility::Hidden);
			Scale->AddChild(Count);
			CountSlots.Add(Count);
		}
		else
		{
			URTSUnitIconWidget* Icon = CreateWidget<URTSUnitIconWidget>(this, IconWidgetClass);
			Cell->AddChild(Icon);
			Icon->SetVisibility(ESlateVisibility::Hidden);
			Slots.Add(Icon);
		}
	}
}

void URTSUnitPanelWidget::NativeConstruct()
{
	Super::NativeConstruct();
	HealthValueTextWidget = Cast<UTextBlock>(FindDescendantWidgetByName(this, TEXT("HealthValueText")));
	HealthBarWidget = Cast<UProgressBar>(FindDescendantWidgetByName(this, TEXT("HealthBar")));

	ApplySelectionPanelLayoutSettings();

	// Designer children provide presentation templates, never grid dimensions.
	if (IconContainer && !IconWidgetClass)
	{
		for (UWidget* Child : IconContainer->GetAllChildren())
		{
			if (URTSUnitIconWidget* Template = Cast<URTSUnitIconWidget>(Child))
			{
				IconWidgetClass = Template->GetClass();
				break;
			}
		}
	}
	if (!IconWidgetClass) IconWidgetClass = UnitIconClass;
	if (!IconWidgetClass)
	{
		const URTSInputPanelSettings* Settings = GetDefault<URTSInputPanelSettings>();
		IconWidgetClass = Settings ? Settings->UnitIconWidgetClass.Get() : nullptr;
	}

	ItemsPerPage = MaxRows * MaxColumns;
	HideGridSlots();
	CountSlots.Reset();
	BuildSelectionGrid(IconContainer, IconSlots, false);
	BuildSelectionGrid(SummaryIconContainer, SummaryIconSlots, true);

	if (!SelectionScroll)
	{
		if (UOverlay* Routes = Cast<UOverlay>(GetWidgetFromName(TEXT("UnitPanelRoutes"))))
		{
			USizeBox* Bounds = WidgetTree->ConstructWidget<USizeBox>();
			Bounds->SetHeightOverride(12.0f);
			UOverlaySlot* ScrollSlot = Routes->AddChildToOverlay(Bounds);
			ScrollSlot->SetHorizontalAlignment(HAlign_Fill);
			ScrollSlot->SetVerticalAlignment(VAlign_Bottom);
			ScrollSlot->SetPadding(FMargin(SelectionSlotPadding.Left, 0.0f, SelectionSlotPadding.Right, 0.0f));
			SelectionScroll = WidgetTree->ConstructWidget<USlider>(USlider::StaticClass(), TEXT("SelectionScroll"));
			SelectionScroll->SetStepSize(1.0f);
			SelectionScroll->OnValueChanged.AddUniqueDynamic(this, &URTSUnitPanelWidget::OnSelectionScrolled);
			Bounds->SetContent(SelectionScroll);
		}
	}

	// The panel shell itself must not remain as an empty white rectangle.
	ShowEmptyContent();

	if (APlayerController* PC = GetOwningPlayer())
	{
		if (ULocalPlayer* LP = PC->GetLocalPlayer())
		{
			if (URTSSelectionSubsystem* Subsystem = LP->GetSubsystem<URTSSelectionSubsystem>())
			{
				Subsystem->OnSelectionChanged.AddUniqueDynamic(this, &URTSUnitPanelWidget::OnSelectionUpdated);
				Subsystem->OnControlGroupsChanged.AddUniqueDynamic(this, &URTSUnitPanelWidget::OnControlGroupsUpdated);
				CommandProgressChangedHandle =
					Subsystem->OnCommandProgressChanged.AddUObject(
						this,
						&URTSUnitPanelWidget::OnCommandProgressChanged);
				UnitHealthChangedHandle = Subsystem->OnUnitHealthChanged.AddUObject(
					this, &URTSUnitPanelWidget::OnUnitHealthChanged);
				OnControlGroupsUpdated(Subsystem->GetControlGroupsView());
				if (Subsystem->HasSelectedActors() || Subsystem->HasSelectedMass())
				{
					Subsystem->RequestSelectionRefresh();
				}
			}
		}
	}
}

void URTSUnitPanelWidget::NativeDestruct()
{
	HideGridSlots();
	SetContentRoute(ERTSSelectionMode::Empty);

	if (APlayerController* PC = GetOwningPlayer())
	{
		 if (ULocalPlayer* LP = PC->GetLocalPlayer())
		{
			if (URTSSelectionSubsystem* Subsystem = LP->GetSubsystem<URTSSelectionSubsystem>())
			{
				Subsystem->OnUnitHealthChanged.Remove(UnitHealthChangedHandle);
				UnitHealthChangedHandle.Reset();
				Subsystem->OnSelectionChanged.RemoveDynamic(this, &URTSUnitPanelWidget::OnSelectionUpdated);
				Subsystem->OnControlGroupsChanged.RemoveDynamic(this, &URTSUnitPanelWidget::OnControlGroupsUpdated);
				if (CommandProgressChangedHandle.IsValid())
				{
					Subsystem->OnCommandProgressChanged.Remove(
						CommandProgressChangedHandle);
					CommandProgressChangedHandle.Reset();
				}
			}
		}
	}

	Super::NativeDestruct();
}

void URTSUnitPanelWidget::OnSelectionUpdated(const FRTSSelectionView& View)
{
	FirstVisibleSelectionIndex = 0;
	RefreshGrid(View);
}

void URTSUnitPanelWidget::OnCommandProgressChanged(UObject* ProgressProvider, FName SourceId, FGuid ResolvedId, bool bCancelled)
{
	if (!DisplayedSingleUnitData.MatchesProgressSource(ProgressProvider, SourceId)) return;
	DisplayedSingleUnitData.RefreshCommandProgress();
	RefreshSingleUnitActivity(DisplayedSingleUnitData);
	ShowCommandProgressItems(DisplayedSingleUnitData, ResolvedId, bCancelled);
}

void URTSUnitPanelWidget::OnUnitHealthChanged(
	const FEntityHandle& Entity, float CurrentHealth, float MaximumHealth)
{
	if (!DisplayedSingleUnitData.bIsMassEntity || DisplayedSingleUnitData.EntityHandle != Entity) return;
	if (DisplayedSingleUnitData.Health == CurrentHealth && DisplayedSingleUnitData.MaxHealth == MaximumHealth) return;
	DisplayedSingleUnitData.Health = CurrentHealth;
	DisplayedSingleUnitData.MaxHealth = MaximumHealth;
	RefreshSingleUnitHealth(DisplayedSingleUnitData);
}

void URTSUnitPanelWidget::OnControlGroupsUpdated(const FRTSControlGroupsView& View)
{
	// Control-group visibility does not change the reserved header or route size.
	ApplySelectionPanelLayoutSettings();
	bHasAssignedControlGroups = View.Groups.ContainsByPredicate(
		[](const FRTSControlGroupView& Group) { return Group.bAssigned && Group.UnitCount > 0; });
	const bool bHasContent = (SingleUnitPanel && SingleUnitPanel->GetVisibility() != ESlateVisibility::Collapsed)
		|| (IconContainer && IconContainer->GetVisibility() != ESlateVisibility::Collapsed)
		|| (SummaryIconContainer && SummaryIconContainer->GetVisibility() != ESlateVisibility::Collapsed);
	SetVisibility(bHasAssignedControlGroups || bHasContent
		? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Hidden);
}

void URTSUnitPanelWidget::RefreshGrid(const FRTSSelectionView& View)
{
	const TArray<FRTSUnitData>& AllItems = View.Items;
	
	UE_LOG(LogTemp, Log, TEXT("RTSUnitPanelWidget::RefreshGrid - Mode: %d, Items: %d, ActiveKey: %s"), (int32)View.Mode, AllItems.Num(), *View.ActiveGroupKey);

	SetVisibility(ESlateVisibility::SelfHitTestInvisible);

	if (View.Mode == ERTSSelectionMode::Empty)
	{
		ShowEmptyContent();
		return;
	}

	if (View.Mode == ERTSSelectionMode::Single)
	{
		ShowSingleContent(View.SingleUnit);
		return;
	}

	if (AllItems.Num() == 0)
	{
		ShowEmptyContent();
		return;
	}

	ShowGridContent(View);
}

void URTSUnitPanelWidget::ShowEmptyContent()
{
	HideGridSlots();
	DisplayedSingleUnitData = FRTSUnitData();
	SetContentRoute(ERTSSelectionMode::Empty);
	// Hide all visuals while retaining the same allocation in the HUD.
	SetVisibility(bHasAssignedControlGroups
		? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Hidden);
}

void URTSUnitPanelWidget::SetContentRoute(ERTSSelectionMode Mode)
{
	auto SetRoute = [Mode](UWidget* Widget, ERTSSelectionMode Route)
	{
		if (Widget) Widget->SetVisibility(Mode == Route
			? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	};
	SetRoute(SingleUnitPanel, ERTSSelectionMode::Single);
	SetRoute(IconContainer, ERTSSelectionMode::List);
	SetRoute(SummaryIconContainer, ERTSSelectionMode::Summary);
	if (SelectionScroll && (Mode == ERTSSelectionMode::Empty || Mode == ERTSSelectionMode::Single))
	{
		SelectionScroll->GetParent()->SetVisibility(ESlateVisibility::Collapsed);
	}
	const FEntityHandle Entity = Mode == ERTSSelectionMode::Single && DisplayedSingleUnitData.bIsMassEntity
		? DisplayedSingleUnitData.EntityHandle
		: FEntityHandle();
	if (BehaviorDisplayEntity == Entity)
	{
		return;
	}

	BehaviorDisplayEntity = Entity;
	for (FSimpleDelegate& Unbind : BehaviorDisplayUnbinds)
	{
		Unbind.ExecuteIfBound();
	}
	BehaviorDisplayUnbinds.Reset();
	for (const TPair<FName, UWidget*>& Entry : BehaviorDisplayIcons)
	{
		Entry.Value->RemoveFromParent();
	}
	BehaviorDisplayIcons.Reset();

	UVerticalBox* Icons = Cast<UVerticalBox>(GetWidgetFromName(TEXT("UnitStatusIcons")));
	if (!Icons)
	{
		return;
	}

	Icons->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	const float IconSize = FMath::Max(48.0f, FMath::Min(SelectionButtonSize.X, SelectionButtonSize.Y) * 0.25f);
	if (USpacer* Placeholder = Cast<USpacer>(GetWidgetFromName(TEXT("UnitStatusSpacer"))))
	{
		Placeholder->SetSize(FVector2D(IconSize, 0.0f));
	}
	// 统一使用 Entity.IsSet() 判定 Mass 实体句柄有效性，避免各处混用 Index <= 0。
	if (!Entity.IsSet() || !GetWorld())
	{
		return;
	}

	const URTSInputPanelSettings* PanelSettings = GetDefault<URTSInputPanelSettings>();
	const int32 VisibleSlotCount = PanelSettings ? PanelSettings->MaxBehaviorBadgeSlots : 6;
	const float BadgeSize = PanelSettings ? PanelSettings->BehaviorBadgeSize : IconSize;
	const auto Update = FRTSUnitData::FBehaviorDisplayUpdate::CreateWeakLambda(this,
		[this, Icons, Entity, BadgeSize, VisibleSlotCount](const FRTSUnitData::FBehaviorDisplayData& Behavior, bool bVisible)
		{
			if (BehaviorDisplayEntity != Entity || Behavior.Id.IsNone())
			{
				return;
			}

			if (bVisible && Behavior.Icon)
			{
				if (UWidget** ExistingBadge = BehaviorDisplayIcons.Find(Behavior.Id))
				{
					if (URTSCommandButtonWidget* BadgeButton = Cast<URTSCommandButtonWidget>(*ExistingBadge))
					{
						BadgeButton->InitBehaviorBadge(Behavior, BadgeSize);
					}
					return;
				}

				TSubclassOf<URTSCommandButtonWidget> BadgeClass = CommandButtonWidgetClass
					? CommandButtonWidgetClass : TSubclassOf<URTSCommandButtonWidget>(URTSCommandButtonWidget::StaticClass());
				URTSCommandButtonWidget* Badge = CreateWidget<URTSCommandButtonWidget>(this, BadgeClass);
				if (!Badge)
				{
					return;
				}
				Badge->InitBehaviorBadge(Behavior, BadgeSize);
				Badge->SetVisibility(BehaviorDisplayIcons.Num() < VisibleSlotCount
					? ESlateVisibility::Visible : ESlateVisibility::Collapsed);

				Icons->AddChildToVerticalBox(Badge);
				BehaviorDisplayIcons.Add(Behavior.Id, Badge);
			}
			else if (!bVisible)
			{
				UWidget* Badge = nullptr;
				if (BehaviorDisplayIcons.RemoveAndCopyValue(Behavior.Id, Badge))
				{
					Icons->RemoveChild(Badge);
					const int32 FirstBadgeIndex = Icons->GetChildrenCount() - BehaviorDisplayIcons.Num();
					if (UWidget* Next = Icons->GetChildAt(FirstBadgeIndex + VisibleSlotCount - 1))
					{
						Next->SetVisibility(ESlateVisibility::Visible);
					}
				}
			}
		});
	FRTSUnitData::OnBindUnitBehaviorDisplay().Broadcast(GetWorld(), Entity, Update, BehaviorDisplayUnbinds);
}

void URTSUnitPanelWidget::ShowSingleContent(const FRTSUnitData& Data)
{
	HideGridSlots();
	DisplayedSingleUnitData = Data;
	DisplayedSingleUnitData.RefreshCommandProgress();
	SetContentRoute(ERTSSelectionMode::Single);
	RefreshSingleUnitDetail(DisplayedSingleUnitData);
	ShowCommandProgressItems(DisplayedSingleUnitData);
}

void URTSUnitPanelWidget::ShowCommandProgressItems(const FRTSUnitData& OwnerData, FGuid ResolvedId, bool bCancelled)
{
	TArray<UUserWidget*> Grids;
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(this, Grids, URTSCommanderGridWidget::StaticClass(), false);
	URTSCommanderGridWidget* CommandGrid = nullptr;
	for (UUserWidget* Widget : Grids)
		if (Widget->GetWorld() == GetWorld() && Widget->GetOwningPlayer() == GetOwningPlayer())
		{ CommandGrid = CastChecked<URTSCommanderGridWidget>(Widget); break; }
	if (CommandGrid) CommandGrid->ReleaseFinishedResearchButtons(OwnerData, ResolvedId, bCancelled);
	ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	if (!LocalPlayer && GetWorld()) LocalPlayer = GetWorld()->GetFirstLocalPlayerFromController();
	URTSSelectionSubsystem* Selection = LocalPlayer ? LocalPlayer->GetSubsystem<URTSSelectionSubsystem>() : nullptr;
	TArray<FRTSTimedCommandInstance> Active, Waiting;
	for (const FRTSTimedCommandInstance& Source : OwnerData.CommandProgressItems)
	{
		FRTSTimedCommandInstance Item = Source;
		if (CommandGrid)
			if (URTSCommandButton* Original = CommandGrid->FindDisplayedCommandButton(Item.CommandTag))
				Item.CommandButton = Original;
		if (!Item.CommandButton && Selection) Item.CommandButton = Selection->FindCommandButton(Item.CommandTag);
		if (Item.CommandButton && !Item.CommandButton->bIsResearch) continue;
		(Item.State == ERTSTimedCommandState::Queued ? Waiting : Active).Add(Item);
	}
	constexpr int32 ActiveSlots = 2;
	constexpr int32 QueueSlots = 6;
	for (URTSCommandButtonWidget* Button : ProgressButtonSlots)
	{
		// Cancellation may already have returned this original to its command card.
		if (!Button || !Button->IsProgressItemMode()) continue;
		FGuid ItemId;
		FGuid::ParseExact(Button->GetProgressItemId().ToString(), EGuidFormats::Digits, ItemId);
		const auto MatchesItem = [ItemId](const FRTSTimedCommandInstance& Item) { return Item.InstanceId == ItemId; };
		const int32 ActiveIndex = Active.IndexOfByPredicate(MatchesItem);
		const int32 WaitingIndex = Waiting.IndexOfByPredicate(MatchesItem);
		const bool bStillDisplayed = (ActiveIndex != INDEX_NONE && ActiveIndex < ActiveSlots)
			|| (WaitingIndex != INDEX_NONE && WaitingIndex < QueueSlots);
		if (!bStillDisplayed || !ActivityQueueContainer || !CommandGrid) Button->SetVisibility(ESlateVisibility::Hidden);
	}
	ProgressButtonSlots.Reset();
	const bool bResearch = !Active.IsEmpty() || !Waiting.IsEmpty();
	if (WeaponArmorPanel) WeaponArmorPanel->SetVisibility(bResearch ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	if (UnitRosterPane) UnitRosterPane->SetVisibility(bResearch ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	if (ActivityQueueContainer) ActivityQueueContainer->SetVisibility(bResearch ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	if (!bResearch || !ActivityQueueContainer || !CommandGrid) return;
	if (EmptyQueueFrames.Num() != QueueSlots)
	{
		ActivityQueueContainer->ClearChildren();
		EmptyQueueFrames.Reset();
		for (int32 Index = 0; Index < QueueSlots; ++Index)
		{
			USizeBox* Cell = WidgetTree->ConstructWidget<USizeBox>();
			Cell->SetWidthOverride(SelectionButtonSize.X); Cell->SetHeightOverride(SelectionButtonSize.Y);
			Cell->SetClipping(EWidgetClipping::ClipToBounds);
			if (UGridSlot* CellSlot = Cast<UGridSlot>(ActivityQueueContainer->AddChild(Cell)))
			{
				CellSlot->SetRow(0); CellSlot->SetColumn(Index); CellSlot->SetPadding(SelectionSlotPadding);
				CellSlot->SetHorizontalAlignment(HAlign_Fill); CellSlot->SetVerticalAlignment(VAlign_Fill);
			}
			URTSCommandButtonWidget* Frame = CreateWidget<URTSCommandButtonWidget>(this, CommandGrid->GetCommandButtonWidgetClass());
			if (Frame)
			{
				Frame->InitEmptyProgressSlot(Index + 1, SelectionButtonSize.X);
				Cell->AddChild(Frame);
			}
			EmptyQueueFrames.Add(Frame);
		}
	}
	if (UUniformGridPanel* ActiveRow = Cast<UUniformGridPanel>(FindDescendantWidgetByName(this, TEXT("ActiveProductionRow"))))
	{
		bool bHasActiveSlot = false;
		for (int32 Position = 0; Position < ActiveSlots; ++Position)
		{
			URTSResearchSlotWidget* ResearchSlot = Cast<URTSResearchSlotWidget>(ActiveRow->GetChildAt(Position));
			if (!ResearchSlot) continue;

			const FRTSTimedCommandInstance* Item = Active.IsValidIndex(Position) ? &Active[Position] : nullptr;
			URTSCommandButtonWidget* Button = Item ? CommandGrid->AcquireResearchButton(*Item, OwnerData) : nullptr;
			if (!Button)
			{
				ResearchSlot->ClearTask();
				ResearchSlot->SetVisibility(ESlateVisibility::Hidden);
				continue;
			}

			ResearchSlot->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
			ResearchSlot->ShowTask(*Button, *Item);
			ProgressButtonSlots.Add(Button);
			bHasActiveSlot = true;
		}
		ActiveRow->SetVisibility(bHasActiveSlot ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}

	for (int32 Position = 0; Position < QueueSlots; ++Position)
	{
		UPanelWidget* Host = Cast<UPanelWidget>(ActivityQueueContainer->GetChildAt(Position));
		if (!Host) continue;

		if (!Waiting.IsValidIndex(Position))
		{
			URTSCommandButtonWidget* Empty = EmptyQueueFrames[Position];
			if (!Empty || Empty->GetParent() != Host)
			{
				Host->ClearChildren();
				if (Empty) Host->AddChild(Empty);
			}
			continue;
		}

		URTSCommandButtonWidget* Button = CommandGrid->AcquireResearchButton(Waiting[Position], OwnerData);
		if (!Button) continue;
		if (Button->GetParent() != Host)
		{
			Host->ClearChildren();
			Host->AddChild(Button);
		}
		ProgressButtonSlots.Add(Button);
	}
}

void URTSUnitPanelWidget::ShowGridContent(const FRTSSelectionView& View)
{
	HideGridSlots();
	DisplayedSingleUnitData = FRTSUnitData();
	SetContentRoute(View.Mode);
	const bool bSummary = View.Mode == ERTSSelectionMode::Summary;
	const TArray<URTSUnitIconWidget*>& Slots = bSummary ? SummaryIconSlots : IconSlots;
	// A large single-type selection keeps one representative for command lookup.
	const bool bUseSelectedMembers = !bSummary && View.Items.Num() == 1 && View.Items[0].Count > 1;
	const ULocalPlayer* Player = bUseSelectedMembers ? GetOwningLocalPlayer() : nullptr;
	const URTSSelectionSubsystem* Selection = Player ? Player->GetSubsystem<URTSSelectionSubsystem>() : nullptr;
	if (bUseSelectedMembers && !Selection) return;

	const int32 ItemCount = bUseSelectedMembers ? View.Items[0].Count : View.Items.Num();
	const int32 LastStartIndex = FMath::Max(0, ItemCount - Slots.Num());
	FirstVisibleSelectionIndex = FMath::Min(FirstVisibleSelectionIndex, LastStartIndex);
	if (SelectionScroll)
	{
		SelectionScroll->GetParent()->SetVisibility(LastStartIndex > 0 && !Slots.IsEmpty()
			? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
		SelectionScroll->SetMaxValue(FMath::Max(1, LastStartIndex));
		SelectionScroll->SetValue(FirstVisibleSelectionIndex);
	}

	const auto ShowSlot = [&](int32 Index, const FRTSUnitData& Data)
	{
		URTSUnitIconWidget* Icon = Slots[Index];
		Icon->InitData(Data, true, !bSummary, !bSummary, IconSlotSize);
		Icon->SetIsActive(View.ActiveGroupKey.IsEmpty()
			|| GetSelectionWidgetUnitGroupKey(Data) == View.ActiveGroupKey);
		Icon->SetVisibility(ESlateVisibility::Visible);
		if (bSummary && CountSlots.IsValidIndex(Index))
		{
			CountSlots[Index]->SetText(FText::Format(
				NSLOCTEXT("RTS.UnitDetails", "SelectionCount", "x{0}"), FText::AsNumber(Data.Count)));
			CountSlots[Index]->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
	};

	const int32 VisibleCount = FMath::Min(ItemCount, Slots.Num());
	for (int32 Index = 0; Index < VisibleCount; ++Index)
	{
		const int32 ItemIndex = FirstVisibleSelectionIndex + Index;
		if (Selection) ShowSlot(Index, Selection->GetSelectedUnitDataAt(ItemIndex));
		else ShowSlot(Index, View.Items[ItemIndex]);
	}
}

FReply URTSUnitPanelWidget::NativeOnMouseWheel(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (SelectionScroll && SelectionScroll->GetParent()->IsVisible())
	{
		const int32 PerRow = SummaryIconContainer && SummaryIconContainer->IsVisible() ? MaxColumns / 2 : MaxColumns;
		OnSelectionScrolled(FirstVisibleSelectionIndex - InMouseEvent.GetWheelDelta() * PerRow);
		return FReply::Handled();
	}
	return Super::NativeOnMouseWheel(InGeometry, InMouseEvent);
}

void URTSUnitPanelWidget::OnSelectionScrolled(float Value)
{
	const int32 Index = FMath::RoundToInt(FMath::Clamp(Value, 0.0f, SelectionScroll->GetMaxValue()));
	if (FirstVisibleSelectionIndex == Index) return;
	if (ULocalPlayer* Player = GetOwningLocalPlayer())
	{
		if (URTSSelectionSubsystem* Selection = Player->GetSubsystem<URTSSelectionSubsystem>())
		{
			FirstVisibleSelectionIndex = Index;
			ShowGridContent(Selection->GetSelectionView());
		}
	}
}

void URTSUnitPanelWidget::HideGridSlots()
{
	for (URTSCommandButtonWidget* ProgressButton : ProgressButtonSlots)
		if (ProgressButton) ProgressButton->SetVisibility(ESlateVisibility::Hidden);

	for (URTSUnitIconWidget* SlotWidget : IconSlots)
	{
		if (SlotWidget)
		{
			SlotWidget->SetVisibility(ESlateVisibility::Hidden);
		}
	}

	for (URTSUnitIconWidget* Icon : SummaryIconSlots)
		if (Icon) Icon->SetVisibility(ESlateVisibility::Hidden);

	for (UTextBlock* CountSlot : CountSlots)
	{
		if (CountSlot)
		{
			CountSlot->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
}

void URTSUnitPanelWidget::RefreshSingleUnitDetail(const FRTSUnitData& Data)
{
	UWidget* DetailRoot = this;
	if (!DetailRoot)
	{
		return;
	}

	URTSCommandButtonWidget* PortraitButton = Cast<URTSCommandButtonWidget>(
		FindDescendantWidgetByName(DetailRoot, TEXT("UnitPortraitButton")));
	UImage* PortraitImage = PortraitButton
		? Cast<UImage>(PortraitButton->GetWidgetFromName(TEXT("IconImage")))
		: Cast<UImage>(FindDescendantWidgetByName(DetailRoot, TEXT("UnitIconImage")));
	if (PortraitImage)
	{
		UTexture2D* DetailTexture = Data.Portrait ? Data.Portrait : Data.Icon;
		if (DetailTexture)
		{
			PortraitImage->SetBrushFromTexture(DetailTexture);
			PortraitImage->SetColorAndOpacity(FLinearColor::White);
			PortraitImage->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else
		{
			PortraitImage->SetColorAndOpacity(FLinearColor::Transparent);
			PortraitImage->SetVisibility(ESlateVisibility::Hidden);
		}
		PortraitImage->SetDesiredSizeOverride(FVector2D(IconSlotSize, IconSlotSize));
		if (PortraitButton)
		{
			if (USizeBox* PortraitSize = Cast<USizeBox>(PortraitButton->GetRootWidget()))
			{
				PortraitSize->SetWidthOverride(IconSlotSize);
				PortraitSize->SetHeightOverride(IconSlotSize);
			}
		}
	}

	if (UTextBlock* NameText = Cast<UTextBlock>(FindDescendantWidgetByName(DetailRoot, TEXT("UnitNameText"))))
	{
		NameText->SetText(FText::FromString(Data.Name));
		NameText->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.8f));
		NameText->SetShadowOffset(FVector2D(1.0f, 1.0f));
		NameText->SetVisibility(ESlateVisibility::HitTestInvisible);
	}

	if (UWidget* Portrait = FindDescendantWidgetByName(DetailRoot, TEXT("UnitPortraitScale")))
	{
		Portrait->SetVisibility(ESlateVisibility::Visible);
		TArray<FText> Details;
		if (Data.MaxHealth > 0.0f)
		{
			Details.Add(FText::Format(NSLOCTEXT("RTS.UnitDetails", "PortraitLife", "生命值 {0} / {1}"),
				FText::AsNumber(FMath::RoundToInt(Data.Health)), FText::AsNumber(FMath::RoundToInt(Data.MaxHealth))));
		}
		if (!Data.Role.IsEmpty())
		{
			Details.Add(FText::FromString(Data.Role));
		}
		if (Data.ArmorReduction > 0.0f)
		{
			Details.Add(FText::Format(NSLOCTEXT("RTS.UnitDetails", "PortraitArmor", "护甲 {0}"),
				FText::AsNumber(Data.ArmorReduction)));
		}
		Portrait->SetToolTip(URTSTooltipWidget::CreateTextTooltip(this, FText::FromString(Data.Name),
			FText::Join(FText::FromString(TEXT("<n/>")), Details)));
	}

	for (const TCHAR* Name : {
		TEXT("UnitRoleText"), TEXT("RoleText"), TEXT("RoleValue"),
		TEXT("UnitTypeText"), TEXT("TypeText"), TEXT("TypeValue"), TEXT("AnnouncerText"), TEXT("AnnouncerValue"),
		TEXT("WeaponTitle"), TEXT("WeaponStats"), TEXT("ArmorTitle"), TEXT("ArmorStats")})
	{
		if (UWidget* Widget = FindDescendantWidgetByName(DetailRoot, Name))
		{
			Widget->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	const URTSInputPanelSettings* Settings = RTSUnitTypeProtocol::GetSettings();
	FText ArmorType;
	if (Settings)
	{
		TSoftObjectPtr<UTexture2D> ArmorIcon = Settings->ArmorPresentationIcons.FindRef(FName(*Data.UnitAssetPath));
		if (ArmorIcon.IsNull())
		{
			ArmorIcon = Settings->ArmorPresentationIcons.FindRef(FName(*Data.TypeKey));
		}
		UTexture2D* ArmorTexture = ArmorIcon.LoadSynchronous();
		const UTexture2D* SpecificArmorTexture = ArmorTexture;
		if (!ArmorTexture)
		{
			ArmorTexture = Settings->ArmorPresentationIcons.FindRef(FName(TEXT("Default"))).LoadSynchronous();
		}
		if (ArmorTexture)
		{
			if (UImage* ArmorImage = Cast<UImage>(FindDescendantWidgetByName(DetailRoot, TEXT("ArmorImage"))))
			{
				ArmorImage->SetBrushFromTexture(ArmorTexture);
			}
		}
		if (SpecificArmorTexture)
		{
			if (const FText* Name = Settings->ArmorPresentationNames.Find(SpecificArmorTexture->GetFName()))
			{
				ArmorType = *Name;
			}
		}
	}

	const ESlateVisibility ClassificationVisibility = ArmorType.IsEmpty()
		? ESlateVisibility::Hidden : ESlateVisibility::HitTestInvisible;
	if (UTextBlock* Classification = Cast<UTextBlock>(FindDescendantWidgetByName(DetailRoot, TEXT("UnitClassificationText"))))
	{
		Classification->SetText(ArmorType);
		Classification->SetVisibility(ClassificationVisibility);
	}

	const FText ArmorTitle = ArmorType.IsEmpty() ? NSLOCTEXT("RTS.UnitDetails", "Armor", "护甲") : ArmorType;
	FText WeaponTitle = NSLOCTEXT("RTS.UnitDetails", "Weapon", "武器");
	if (Data.bHasWeapon)
	{
		UTexture2D* WeaponTexture = nullptr;
		if (Settings)
		{
			const FName DefaultId = Settings->WeaponPresentationByType.FindRef(FName(TEXT("Default")));
			const FName AssignedId = Settings->WeaponPresentationByType.FindRef(FName(*Data.TypeKey));
			const FName PresentationId = AssignedId.IsNone() ? DefaultId : AssignedId;

			const FText* Name = Settings->WeaponPresentationNames.Find(PresentationId);
			if ((!Name || Name->IsEmpty()) && PresentationId != DefaultId)
			{
				Name = Settings->WeaponPresentationNames.Find(DefaultId);
			}
			if (Name && !Name->IsEmpty())
			{
				WeaponTitle = *Name;
			}

			WeaponTexture = Settings->WeaponPresentationIcons.FindRef(PresentationId).LoadSynchronous();
			if (!WeaponTexture && PresentationId != DefaultId)
			{
				WeaponTexture = Settings->WeaponPresentationIcons.FindRef(DefaultId).LoadSynchronous();
			}
		}

		if (UImage* WeaponImage = Cast<UImage>(FindDescendantWidgetByName(DetailRoot, TEXT("WeaponImage"))))
		{
			if (!WeaponTexture)
			{
				const URTSInputPanelSettings* PanelSettings = GetDefault<URTSInputPanelSettings>();
				WeaponTexture = PanelSettings ? PanelSettings->DefaultWeaponPresentationIcon.Get() : nullptr;
			}
			WeaponImage->SetBrushFromTexture(WeaponTexture);
		}
	}

	for (const TCHAR* Part : {TEXT("Weapon"), TEXT("Armor")})
	{
		UWidget* Card = FindDescendantWidgetByName(DetailRoot, *FString::Printf(TEXT("%sCard"), Part));
		if (!Card) continue;
		const bool bWeapon = FCString::Strcmp(Part, TEXT("Weapon")) == 0;
		if (bWeapon && !Data.bHasWeapon)
		{
			Card->SetVisibility(ESlateVisibility::Collapsed);
			continue;
		}
		URTSTooltipWidget* Tooltip = Cast<URTSTooltipWidget>(Card->GetToolTip());
		if (!Tooltip)
		{
			const URTSInputPanelSettings* PanelSettings = GetDefault<URTSInputPanelSettings>();
			UClass* LoadedTooltipClass = PanelSettings ? PanelSettings->TooltipWidgetClass.Get() : nullptr;
			Tooltip = LoadedTooltipClass ? CreateWidget<URTSTooltipWidget>(this, LoadedTooltipClass) : nullptr;
			Card->SetToolTip(Tooltip);
		}
		Card->SetVisibility(ESlateVisibility::Visible);
		if (Tooltip)
		{
			FRTSCommandState Detail;
			if (bWeapon)
			{
				Detail.EffectRows = {
					{NSLOCTEXT("RTSInputSystem", "WeaponStatDamage", "伤害"), FText::AsNumber(Data.WeaponDamage), TEXT("Damage")},
					{NSLOCTEXT("RTSInputSystem", "WeaponStatRange", "射程"), FText::AsNumber(Data.WeaponRange), TEXT("Range")},
					{NSLOCTEXT("RTSInputSystem", "WeaponStatPeriod", "攻击间隔"), FText::Format(NSLOCTEXT("RTSInputSystem", "WeaponStatPeriodUnit", "{0} s"), FText::AsNumber(Data.WeaponPeriod)), TEXT("ResearchTime")}
				};
			}
			else
			{
				const URTSInputPanelSettings* PanelSettings = GetDefault<URTSInputPanelSettings>();
				const FName TableId = PanelSettings ? FName(*PanelSettings->UnitDescriptionsStringTable.GetAssetPathString()) : NAME_None;
				Detail.EffectRows.Add({FText::FromStringTable(TableId, TEXT("Stat.Armor")), FText::AsNumber(Data.ArmorReduction), TEXT("Armor")});
			}
			Tooltip->SetTooltipContent(bWeapon ? WeaponTitle : ArmorTitle, Detail, nullptr);
		}
	}
	RefreshSingleUnitHealth(Data);

	RefreshSingleUnitActivity(Data);

	auto UpdateProgressBar = [](UProgressBar* Bar, float Current, float Max)
	{
		if (!Bar)
		{
			return;
		}

		if (Max > 0.0f)
		{
			Bar->SetPercent(FMath::Clamp(Current / Max, 0.0f, 1.0f));
			Bar->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else
		{
			Bar->SetVisibility(ESlateVisibility::Collapsed);
		}
	};

	UpdateProgressBar(Cast<UProgressBar>(FindDescendantWidgetByName(DetailRoot, TEXT("EnergyBar"))), Data.Energy, Data.MaxEnergy);
	UpdateProgressBar(Cast<UProgressBar>(FindDescendantWidgetByName(DetailRoot, TEXT("ShieldBar"))), Data.Shield, Data.MaxShield);
}

void URTSUnitPanelWidget::RefreshSingleUnitHealth(const FRTSUnitData& Data)
{
	const bool bHasHealth = Data.MaxHealth > 0.0f;
	if (UTextBlock* Text = HealthValueTextWidget.Get())
	{
		Text->SetText(bHasHealth ? FText::FromString(FString::Printf(TEXT("%.0f / %.0f"),
			FMath::Clamp(Data.Health, 0.0f, Data.MaxHealth), Data.MaxHealth)) : FText::GetEmpty());
		Text->SetVisibility(bHasHealth ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (UProgressBar* Bar = HealthBarWidget.Get())
	{
		if (bHasHealth) Bar->SetPercent(FMath::Clamp(Data.Health / Data.MaxHealth, 0.0f, 1.0f));
		Bar->SetVisibility(bHasHealth ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
}

void URTSUnitPanelWidget::RefreshSingleUnitActivity(const FRTSUnitData& Data)
{
	const bool bShowActivity = Data.bHasActivity && Data.CommandProgressItems.IsEmpty();
	if (UTextBlock* TextBlock = Cast<UTextBlock>(
			FindDescendantWidgetByName(this, TEXT("ActivityText"))))
	{
		TextBlock->SetText(bShowActivity ? Data.ActivityLabel : FText::GetEmpty());
		TextBlock->SetVisibility(
			bShowActivity && !Data.ActivityLabel.IsEmpty()
				? ESlateVisibility::HitTestInvisible
				: ESlateVisibility::Collapsed);
	}
	if (UProgressBar* ActivityBar = Cast<UProgressBar>(FindDescendantWidgetByName(this, TEXT("ActivityBar"))))
	{
		ActivityBar->SetIsMarquee(false);
		ActivityBar->SetPercent(FMath::Clamp(Data.ActivityProgress, 0.0f, 1.0f));
		ActivityBar->SetVisibility(bShowActivity
			? ESlateVisibility::HitTestInvisible
			: ESlateVisibility::Collapsed);
	}
}

UWidget* URTSUnitPanelWidget::FindDescendantWidgetByName(UWidget* RootWidget, FName WidgetName) const
{
	if (!RootWidget)
	{
		return nullptr;
	}

	if (RootWidget->GetFName() == WidgetName)
	{
		return RootWidget;
	}

	if (UUserWidget* UserWidget = Cast<UUserWidget>(RootWidget))
	{
		if (UserWidget->WidgetTree)
		{
			TArray<UWidget*> Widgets;
			UserWidget->WidgetTree->GetAllWidgets(Widgets);
			for (UWidget* Widget : Widgets)
			{
				if (Widget && Widget->GetFName() == WidgetName)
				{
					return Widget;
				}
			}
		}
	}

	if (UPanelWidget* Panel = Cast<UPanelWidget>(RootWidget))
	{
		const int32 ChildrenCount = Panel->GetChildrenCount();
		for (int32 Index = 0; Index < ChildrenCount; ++Index)
		{
			if (UWidget* FoundWidget = FindDescendantWidgetByName(Panel->GetChildAt(Index), WidgetName))
			{
				return FoundWidget;
			}
		}
	}

	return nullptr;
}

void URTSUnitPanelWidget::OnCommandTargetingChanged(FGameplayTag CommandTag)
{
	(void)CommandTag;
}
