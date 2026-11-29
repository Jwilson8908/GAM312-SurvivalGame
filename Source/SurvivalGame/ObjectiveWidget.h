#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "ObjectiveWidget.generated.h"

class UTextBlock;

/** Runtime objective panel that reports cumulative gathering and building progress. */
UCLASS(BlueprintType, Blueprintable)
class SURVIVALGAME_API UObjectiveWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Refresh the material objective after a resource inventory change. */
	UFUNCTION(BlueprintCallable, Category = "Objectives")
	void UpdateMatObjective(int32 MaterialsCollected);

	/** Refresh the placed-parts objective after a successful placement. */
	UFUNCTION(BlueprintCallable, Category = "Objectives")
	void UpdateBuildObjective(int32 PartsBuilt);

	/** Show the remaining time in the level's configured game loop. */
	UFUNCTION(BlueprintCallable, Category = "Objectives")
	void UpdateTimer(float SecondsRemaining);

protected:
	virtual void NativeOnInitialized() override;

private:
	void RefreshText();

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MaterialObjectiveText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> BuildObjectiveText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CompletionText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TimerText;

	int32 MaterialCount = 0;
	int32 PartCount = 0;
};
