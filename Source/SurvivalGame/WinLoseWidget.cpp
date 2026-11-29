#include "WinLoseWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "HAL/PlatformMisc.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	FSlateFontInfo ResultFont(UTextBlock* Text, int32 Size, bool bBold = false)
	{
		FSlateFontInfo Font = Text->GetFont();
		Font.Size = Size;
		Font.TypefaceFontName = bBold ? FName(TEXT("Bold")) : FName(TEXT("Regular"));
		return Font;
	}

	void StyleButton(UButton* Button, UTextBlock* Label, const TCHAR* Caption, const FLinearColor& Fill)
	{
		Label->SetText(FText::FromString(Caption));
		Label->SetFont(ResultFont(Label, 18, true));
		Label->SetColorAndOpacity(FSlateColor(FLinearColor(0.02f, 0.035f, 0.04f)));
		Button->SetContent(Label);
		Button->SetBackgroundColor(Fill);
	}
}

void UWinLoseWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (!WidgetTree)
	{
		return;
	}

	// Build the end panel in code so both win and lose paths share identical controls.
	UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("ResultCanvas"));
	WidgetTree->RootWidget = Canvas;

	UBorder* Dimmer = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ResultDimmer"));
	Dimmer->SetBrushColor(FLinearColor(0.005f, 0.012f, 0.018f, 0.76f));
	UCanvasPanelSlot* DimmerSlot = Canvas->AddChildToCanvas(Dimmer);
	DimmerSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
	DimmerSlot->SetOffsets(FMargin(0.0f));

	UBorder* Card = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ResultCard"));
	Card->SetPadding(FMargin(34.0f));
	Card->SetBrushColor(FLinearColor(0.018f, 0.035f, 0.045f, 0.98f));
	UCanvasPanelSlot* CardSlot = Canvas->AddChildToCanvas(Card);
	CardSlot->SetAnchors(FAnchors(0.5f, 0.5f));
	CardSlot->SetAlignment(FVector2D(0.5f, 0.5f));
	CardSlot->SetSize(FVector2D(560.0f, 300.0f));

	UVerticalBox* Content = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ResultContent"));
	Card->SetContent(Content);

	TitleText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ResultTitle"));
	TitleText->SetJustification(ETextJustify::Center);
	TitleText->SetFont(ResultFont(TitleText, 42, true));
	Content->AddChildToVerticalBox(TitleText)->SetPadding(FMargin(0.0f, 12.0f, 0.0f, 12.0f));

	ReasonText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ResultReason"));
	ReasonText->SetJustification(ETextJustify::Center);
	ReasonText->SetAutoWrapText(true);
	ReasonText->SetFont(ResultFont(ReasonText, 19));
	ReasonText->SetColorAndOpacity(FSlateColor(FLinearColor::White));
	Content->AddChildToVerticalBox(ReasonText)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 28.0f));

	UHorizontalBox* Buttons = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("ResultButtons"));
	Content->AddChildToVerticalBox(Buttons);

	UButton* RestartButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("RestartButton"));
	UTextBlock* RestartLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("RestartLabel"));
	StyleButton(RestartButton, RestartLabel, TEXT("RESTART"), FLinearColor(0.27f, 0.82f, 0.58f));
	Buttons->AddChildToHorizontalBox(RestartButton)->SetPadding(FMargin(8.0f));
	RestartButton->OnClicked.AddDynamic(this, &UWinLoseWidget::RestartLevel);

	UButton* ExitButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("ExitButton"));
	UTextBlock* ExitLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ExitLabel"));
	StyleButton(ExitButton, ExitLabel, TEXT("QUIT"), FLinearColor(0.84f, 0.37f, 0.27f));
	Buttons->AddChildToHorizontalBox(ExitButton)->SetPadding(FMargin(8.0f));
	ExitButton->OnClicked.AddDynamic(this, &UWinLoseWidget::ExitGame);

	RefreshResult();
}

void UWinLoseWidget::ShowResult(bool bPlayerWon, const FText& Reason)
{
	bWon = bPlayerWon;
	ResultReason = Reason;
	RefreshResult();
}

void UWinLoseWidget::RefreshResult()
{
	if (TitleText)
	{
		TitleText->SetText(FText::FromString(bWon ? TEXT("YOU WIN") : TEXT("YOU LOSE")));
		TitleText->SetColorAndOpacity(FSlateColor(bWon
			? FLinearColor(0.3f, 0.95f, 0.55f) : FLinearColor(1.0f, 0.35f, 0.25f)));
	}
	if (ReasonText)
	{
		ReasonText->SetText(ResultReason);
	}
}

void UWinLoseWidget::RestartLevel()
{
	if (UWorld* World = GetWorld())
	{
		UGameplayStatics::SetGamePaused(World, false);
		const FString CurrentLevel = UGameplayStatics::GetCurrentLevelName(World, true);
		UGameplayStatics::OpenLevel(World, FName(*CurrentLevel));
	}
}

void UWinLoseWidget::ExitGame()
{
	// Request a normal application exit when the player chooses Quit.
	FPlatformMisc::RequestExit(false);
}
