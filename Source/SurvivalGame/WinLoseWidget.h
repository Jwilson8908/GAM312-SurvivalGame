#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "WinLoseWidget.generated.h"

class UTextBlock;

/** Pause-screen result panel with restart and exit controls. */
UCLASS(BlueprintType, Blueprintable)
class SURVIVALGAME_API UWinLoseWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Configure the result message before showing this panel. */
	void ShowResult(bool bPlayerWon, const FText& Reason);

protected:
	virtual void NativeOnInitialized() override;

private:
	void RefreshResult();

	UFUNCTION()
	void RestartLevel();

	UFUNCTION()
	void ExitGame();

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ReasonText;

	bool bWon = false;
	FText ResultReason;
};
