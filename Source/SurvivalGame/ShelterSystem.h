#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "ShelterSystem.generated.h"

class UStaticMeshComponent;
class USceneComponent;
class UBoxComponent;
class UTextBlock;
class UButton;
class UObjectiveWidget;
class UWinLoseWidget;
class AShelterSystem;

/** Simple, repeat-harvest resource node with a dedicated visibility target. */
UCLASS()
class SURVIVALGAME_API AShelterResourceNode : public AActor
{
    GENERATED_BODY()
public:
    AShelterResourceNode();
    void Configure(bool bInWood);
    bool TryHarvest();
    FName GetResourceName() const { return bWood ? FName(TEXT("Wood")) : FName(TEXT("Stone")); }
private:
    UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> HarvestTarget;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Mesh;
    bool bWood = true;
    double NextHarvestTime = 0.0;
    int32 RemainingAmount = 250;
};

// Independent placement actor: an explicit box collider stays separate from the visual mesh.
UCLASS()
class SURVIVALGAME_API AShelterPiece : public AActor
{
    GENERATED_BODY()
public:
    AShelterPiece();
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) UStaticMeshComponent* Mesh;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) UBoxComponent* Collision;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) int32 Kind = 0;
    void Configure(int32 InKind, bool bPreview);
    void SetPreviewValid(bool bValid);
};

// The existing Blueprint character remains responsible for movement and harvesting.
// This actor reads/writes that character's Wood and Stone properties, avoiding a second inventory.
UCLASS()
class SURVIVALGAME_API AShelterSystem : public AActor
{
    GENERATED_BODY()
public:
    AShelterSystem();
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    /** Match duration is editable on the placed level actor; defaults to ten minutes. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Game Rules", meta=(ClampMin="30.0"))
    float TimeLimitSeconds = 600.0f;
    UFUNCTION(BlueprintCallable) void Craft(int32 Kind);
    /** Craft one of the three survival consumables using the shared Wood/Stone inventory. */
    UFUNCTION(BlueprintCallable) void CraftConsumable(int32 Kind);
    /** Use one crafted consumable to restore its matching player stat. */
    UFUNCTION(BlueprintCallable) void UseConsumable(int32 Kind);
    UFUNCTION(BlueprintCallable) void SelectPiece(int32 Kind);
    UFUNCTION(BlueprintCallable) void CancelPlacement();
    UFUNCTION(BlueprintCallable) void ToggleMenu();
    // Runs isolated inventory and collision checks in the editor without changing the level.
    UFUNCTION(BlueprintCallable, Category="Verification") FString RunVerification();
    int32 Resource(FName Name) const;
    bool ChangeResource(FName Name, int32 Delta);
    float PlayerStat(FName Name) const;
    bool ChangePlayerStat(FName Name, float Delta);
    bool CanCraft(int32 Kind) const;
    bool CanCraftConsumable(int32 Kind) const;
    bool CanUseConsumable(int32 Kind) const;
    static int32 WoodCost(int32 Kind);
    static int32 StoneCost(int32 Kind);
    static FString PieceName(int32 Kind);
    static int32 ConsumableWoodCost(int32 Kind);
    static int32 ConsumableStoneCost(int32 Kind);
    static float ConsumableRestoreAmount(int32 Kind);
    static FName ConsumableStat(int32 Kind);
    static FString ConsumableName(int32 Kind);
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Inventory") TArray<int32> Supplies;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Inventory") TArray<int32> ConsumableSupplies;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Building") bool bMenuOpen = false;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Building") bool bPlacementValid = false;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Building") FString Status;
    UPROPERTY() AShelterPiece* Preview;
    UPROPERTY() class UShelterWidget* Menu;
    UPROPERTY() TObjectPtr<UObjectiveWidget> ObjectiveWidget;
    UPROPERTY() TObjectPtr<UWinLoseWidget> EndGameWidget;
    UPROPERTY() APlayerController* PC;
private:
    UPROPERTY(VisibleAnywhere, Category="Outdoor Blockout")
    TObjectPtr<USceneComponent> BlockoutRoot;

    UPROPERTY(VisibleAnywhere, Category="Outdoor Blockout")
    TArray<TObjectPtr<UStaticMeshComponent>> BlockoutMeshes;

    UPROPERTY(Transient)
    TArray<FLinearColor> BlockoutColors;

    void UpdatePreview();
    void Place();
    void CheckObjectivesComplete();
    void ObserveCollectedMaterials();
    void CheckPlayerHealth();
    void EndGame(bool bPlayerWon, const FText& Reason);
    void SpawnHarvestNodes();
    void TryHarvestTarget();
    void DisableBlueprintHarvestInput();
    int32 SelectedKind = -1;
    int32 LastObservedWood = 0;
    int32 LastObservedStone = 0;
    int32 MaterialsCollected = 0;
    int32 PartsBuilt = 0;
    // Track each placed Blueprint resource independently so every node gives five full harvests.
    TMap<AActor*, int32> BlueprintResourceRemaining;
    bool bObjectivesComplete = false;
    bool bGameEnded = false;
    bool bHarvestNodesSpawned = false;
    bool bBlueprintHarvestInputDisabled = false;
    float TimeRemainingSeconds = 600.0f;
    float Yaw = 0;
    float HeightOffset = 0;
};

UCLASS()
class SURVIVALGAME_API UShelterButton : public UButton
{
    GENERATED_BODY()
public:
    UShelterButton() { InitIsFocusable(false); }
};

// A real UMG widget assembled in C++, with separate craft and place buttons like the tutorials.
UCLASS()
class SURVIVALGAME_API UShelterWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    UPROPERTY() AShelterSystem* System;
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void NativeTick(const FGeometry& Geometry, float DeltaSeconds) override;
    UFUNCTION() void CraftWall();
    UFUNCTION() void CraftFloor();
    UFUNCTION() void CraftCeiling();
    UFUNCTION() void PlaceWall();
    UFUNCTION() void PlaceFloor();
    UFUNCTION() void PlaceCeiling();
    UFUNCTION() void CraftBandage();
    UFUNCTION() void CraftTrailRation();
    UFUNCTION() void CraftEnergyTonic();
    UFUNCTION() void UseBandage();
    UFUNCTION() void UseTrailRation();
    UFUNCTION() void UseEnergyTonic();
private:
    UPROPERTY() UTextBlock* Inventory;
    UPROPERTY() UTextBlock* Message;
    UPROPERTY() TArray<UButton*> CraftButtons;
    UPROPERTY() TArray<UButton*> PlaceButtons;
    UPROPERTY() TArray<UButton*> ConsumableCraftButtons;
    UPROPERTY() TArray<UButton*> ConsumableUseButtons;
    UPROPERTY() TArray<UTextBlock*> ConsumableLabels;
};
