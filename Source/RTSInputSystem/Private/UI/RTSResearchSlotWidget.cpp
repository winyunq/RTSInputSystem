// Copyright 2024 Winy unq All Rights Reserved.

#include "UI/RTSResearchSlotWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "UI/RTSCommandButtonWidget.h"

TSharedRef<SWidget> URTSResearchSlotWidget::RebuildWidget()
{
	if (!WidgetTree->RootWidget)
	{
		Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		WidgetTree->RootWidget = Row;
		Info = WidgetTree->ConstructWidget<UVerticalBox>();
		Status = WidgetTree->ConstructWidget<UTextBlock>();
		Status->SetAutoWrapText(true);
		Status->SetVisibility(ESlateVisibility::Collapsed);
		Info->AddChildToVerticalBox(Status);
		Progress = WidgetTree->ConstructWidget<UProgressBar>();
		Progress->SetFillColorAndOpacity(FLinearColor(0.22f, 1.0f, 0.42f));
		Info->AddChildToVerticalBox(Progress);
		Row->AddChildToHorizontalBox(Info)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		Progress->TakeWidget()->SetToolTipText(TAttribute<FText>::Create(
			TAttribute<FText>::FGetter::CreateWeakLambda(this, [this]()
			{
				return FText::FromString(FString::Printf(TEXT("%.1f / %.1f 秒"),
					Task.GetProgress01() * Task.DurationSeconds, Task.DurationSeconds));
			})));
	}
	return Super::RebuildWidget();
}

void URTSResearchSlotWidget::ShowTask(URTSCommandButtonWidget& Button, const FRTSTimedCommandInstance& Item)
{
	TakeWidget();
	if (Button.GetParent() != Row)
	{
		Row->ClearChildren();
		Row->AddChildToHorizontalBox(&Button)->SetVerticalAlignment(VAlign_Center);
		Row->AddChildToHorizontalBox(Info)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}

	Task = Item;
	const bool bPaused = Item.State == ERTSTimedCommandState::Paused;
	Status->SetText(bPaused ? NSLOCTEXT("RTS.UnitDetails", "ResearchPaused", "已暂停") : FText::GetEmpty());
	Status->SetVisibility(bPaused ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	Progress->SetPercent(static_cast<float>(Task.GetProgress01()));
}

void URTSResearchSlotWidget::ClearTask()
{
	if (Row && Row->GetChildrenCount() > 1)
	{
		Row->RemoveChildAt(0);
	}
	Task = FRTSTimedCommandInstance();
}

void URTSResearchSlotWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (Progress && Task.State == ERTSTimedCommandState::Active)
	{
		Progress->SetPercent(static_cast<float>(Task.GetProgress01()));
	}
}
