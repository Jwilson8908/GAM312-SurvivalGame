#include "ObjectiveWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

namespace
{
	constexpr int32 MaterialGoal = 500;
	constexpr int32 BuildGoal = 5;

	FSlateFontInfo ObjectiveFont(UTextBlock* Text, int32 Size, bool bBold = false)
	{
		FSlateFontInfo Font = Text->GetFont();
		Font.Size = Size;
		Font.TypefaceFontName = bBold ? FName(TEXT("Bold")) : FName(TEXT("Regular"));
		return Font;
	}
}

void UObjectiveWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (!WidgetTree)
	{
		return;
	}

	// Construct the panel in C++ so the project does not depend on a hand-wired asset.
	UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("ObjectiveCanvas"));
	WidgetTree->RootWidget = Canvas;

	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ObjectivePanel"));
	Panel->SetPadding(FMargin(18.0f, 14.0f));
	Panel->SetBrushColor(FLinearColor(0.015f, 0.025f, 0.035f, 0.86f));
	UCanvasPanelSlot* PanelSlot = Canvas->AddChildToCanvas(Panel);
	PanelSlot->SetAnchors(FAnchors(1.0f, 0.0f));
	PanelSlot->SetAlignment(FVector2D(1.0f, 0.0f));
	PanelSlot->SetPosition(FVector2D(-28.0f, 28.0f));
	PanelSlot->SetAutoSize(true);

	UVerticalBox* Rows = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ObjectiveRows"));
	Panel->SetContent(Rows);

	UTextBlock* Heading = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ObjectivesHeading"));
	Heading->SetText(FText::FromString(TEXT("OBJECTIVES")));
	Heading->SetFont(ObjectiveFont(Heading, 20, true));
	Heading->SetColorAndOpacity(FSlateColor(FLinearColor(0.35f, 0.9f, 0.72f)));
	Rows->AddChildToVerticalBox(Heading)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 9.0f));

	// Keep the essential gather/build controls visible so the player knows how to start.
	UTextBlock* Controls = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ControlsText"));
	Controls->SetText(FText::FromString(TEXT("E  AIM + GATHER     |     F  CRAFT / BUILD")));
	Controls->SetFont(ObjectiveFont(Controls, 13));
	Controls->SetColorAndOpacity(FSlateColor(FLinearColor(0.72f, 0.82f, 0.86f)));
	Rows->AddChildToVerticalBox(Controls)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 9.0f));

	MaterialObjectiveText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("MaterialObjectiveText"));
	MaterialObjectiveText->SetFont(ObjectiveFont(MaterialObjectiveText, 16));
	Rows->AddChildToVerticalBox(MaterialObjectiveText)->SetPadding(FMargin(0.0f, 2.0f));

	BuildObjectiveText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("BuildObjectiveText"));
	BuildObjectiveText->SetFont(ObjectiveFont(BuildObjectiveText, 16));
	Rows->AddChildToVerticalBox(BuildObjectiveText)->SetPadding(FMargin(0.0f, 2.0f));

	CompletionText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("CompletionText"));
	CompletionText->SetText(FText::FromString(TEXT("ALL OBJECTIVES COMPLETE!")));
	CompletionText->SetFont(ObjectiveFont(CompletionText, 18, true));
	CompletionText->SetColorAndOpacity(FSlateColor(FLinearColor(0.35f, 0.95f, 0.52f)));
	Rows->AddChildToVerticalBox(CompletionText)->SetPadding(FMargin(0.0f, 8.0f, 0.0f, 0.0f));
	CompletionText->SetVisibility(ESlateVisibility::Collapsed);

	TimerText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ObjectiveTimerText"));
	TimerText->SetFont(ObjectiveFont(TimerText, 16, true));
	TimerText->SetColorAndOpacity(FSlateColor(FLinearColor(0.9f, 0.78f, 0.42f)));
	Rows->AddChildToVerticalBox(TimerText)->SetPadding(FMargin(0.0f, 8.0f, 0.0f, 0.0f));

	RefreshText();
}

void UObjectiveWidget::UpdateMatObjective(int32 MaterialsCollected)
{
	MaterialCount = FMath::Max(0, MaterialsCollected);
	RefreshText();
}

void UObjectiveWidget::UpdateBuildObjective(int32 PartsBuilt)
{
	PartCount = FMath::Max(0, PartsBuilt);
	RefreshText();
}

void UObjectiveWidget::UpdateTimer(float SecondsRemaining)
{
	if (!TimerText)
	{
		return;
	}

	const int32 TotalSeconds = FMath::Max(0, FMath::CeilToInt(SecondsRemaining));
	const int32 Minutes = TotalSeconds / 60;
	const int32 Seconds = TotalSeconds % 60;
	TimerText->SetText(FText::FromString(FString::Printf(TEXT("TIME  %02d:%02d"), Minutes, Seconds)));
	if (TotalSeconds <= 60)
	{
		TimerText->SetColorAndOpacity(FSlateColor(FLinearColor(1.0f, 0.3f, 0.25f)));
	}
}

void UObjectiveWidget::RefreshText()
{
	if (MaterialObjectiveText)
	{
		const bool bComplete = MaterialCount >= MaterialGoal;
		MaterialObjectiveText->SetText(FText::FromString(FString::Printf(
			TEXT("%s Collect 500 materials  %d / %d"), bComplete ? TEXT("✓") : TEXT("○"),
			FMath::Min(MaterialCount, MaterialGoal), MaterialGoal)));
		MaterialObjectiveText->SetColorAndOpacity(FSlateColor(bComplete ? FLinearColor(0.35f, 0.92f, 0.53f) : FLinearColor::White));
	}

	if (BuildObjectiveText)
	{
		const bool bComplete = PartCount >= BuildGoal;
		BuildObjectiveText->SetText(FText::FromString(FString::Printf(
			TEXT("%s Build 5 parts  %d / %d"), bComplete ? TEXT("✓") : TEXT("○"),
			FMath::Min(PartCount, BuildGoal), BuildGoal)));
		BuildObjectiveText->SetColorAndOpacity(FSlateColor(bComplete ? FLinearColor(0.35f, 0.92f, 0.53f) : FLinearColor::White));
	}

	if (CompletionText)
	{
		CompletionText->SetVisibility(MaterialCount >= MaterialGoal && PartCount >= BuildGoal
			? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
}
