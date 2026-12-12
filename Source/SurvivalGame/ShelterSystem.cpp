#include "ShelterSystem.h"
#include "ObjectiveWidget.h"
#include "WinLoseWidget.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/UnrealType.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Border.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/HorizontalBox.h"
#include "EnhancedInputSubsystems.h"
#include "InputMappingContext.h"
#include "InputAction.h"
#include "Engine/LocalPlayer.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/Button.h"
#include "InputCoreTypes.h"
#include "DrawDebugHelpers.h"

namespace
{
    // Dimensions in centimetres; every tile spans 400 cm and each wall is 300 cm high.
    FVector Dimensions(int32 Kind) { return Kind == 0 ? FVector(20,400,300) : FVector(400,400,20); }
    FLinearColor WoodTint() { return FLinearColor(0.40f,0.20f,0.07f); }
}

AShelterResourceNode::AShelterResourceNode()
{
    PrimaryActorTick.bCanEverTick = false;
    HarvestTarget = CreateDefaultSubobject<UBoxComponent>(TEXT("HarvestTarget"));
    SetRootComponent(HarvestTarget);
    HarvestTarget->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    HarvestTarget->SetCollisionResponseToAllChannels(ECR_Ignore);
    HarvestTarget->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    HarvestTarget->SetGenerateOverlapEvents(false);

    Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ResourceMesh"));
    Mesh->SetupAttachment(HarvestTarget);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetCastShadow(true);
}

void AShelterResourceNode::Configure(bool bInWood)
{
    bWood = bInWood;
    static UStaticMesh* TreeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    static UStaticMesh* RockMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    Mesh->SetStaticMesh(bWood ? TreeMesh : RockMesh);
    if (bWood)
    {
        HarvestTarget->SetBoxExtent(FVector(85.f, 85.f, 170.f));
        HarvestTarget->SetRelativeLocation(FVector(0.f, 0.f, 170.f));
        Mesh->SetRelativeLocation(FVector(0.f, 0.f, 115.f));
        Mesh->SetRelativeScale3D(FVector(1.5f, 1.5f, 2.5f));
    }
    else
    {
        HarvestTarget->SetBoxExtent(FVector(100.f, 100.f, 70.f));
        HarvestTarget->SetRelativeLocation(FVector(0.f, 0.f, 70.f));
        Mesh->SetRelativeLocation(FVector(0.f, 0.f, 65.f));
        Mesh->SetRelativeScale3D(FVector(2.0f, 1.7f, 1.25f));
    }

    if (UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ModuleThree/M_Shelter.M_Shelter")))
    {
        Mesh->SetMaterial(0, Material);
        if (UMaterialInstanceDynamic* DynamicMaterial = Mesh->CreateAndSetMaterialInstanceDynamic(0))
        {
            DynamicMaterial->SetVectorParameterValue(TEXT("Tint"), bWood
                ? FLinearColor(0.30f, 0.15f, 0.055f)
                : FLinearColor(0.34f, 0.37f, 0.40f));
        }
    }
}

bool AShelterResourceNode::TryHarvest()
{
    const UWorld* World = GetWorld();
    if (!World || RemainingAmount <= 0 || World->GetTimeSeconds() < NextHarvestTime) return false;
    // Leave the source visible and gatherable, with a short cooldown between taps.
    NextHarvestTime = World->GetTimeSeconds() + 1.0;
    RemainingAmount = FMath::Max(0, RemainingAmount - 50);
    if (RemainingAmount == 0)
    {
        // Destroy depleted built-in nodes so the visual and collision both disappear.
        Destroy();
    }
    return true;
}

AShelterPiece::AShelterPiece()
{
    // Collision remains available even while Unreal compiles the visual mesh asynchronously.
    Collision = CreateDefaultSubobject<UBoxComponent>(TEXT("SimpleCollision"));
    SetRootComponent(Collision);
    Collision->SetMobility(EComponentMobility::Movable);
    Collision->SetCollisionProfileName(TEXT("BlockAll"));
    Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ShelterMesh"));
    Mesh->SetupAttachment(Collision);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    Mesh->SetStaticMesh(Cube.Object);
    Mesh->SetMobility(EComponentMobility::Movable);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AShelterPiece::Configure(int32 InKind, bool bPreview)
{
    Kind = InKind;
    Mesh->SetWorldScale3D(Dimensions(Kind) / 100.f);
    Collision->SetBoxExtent(Dimensions(Kind)*0.5f);
    Collision->SetCollisionEnabled(bPreview ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
    Mesh->SetCastShadow(!bPreview);
    if (UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/ModuleThree/M_Shelter.M_Shelter")))
    {
        Mesh->SetMaterial(0,Material);
        if (UMaterialInstanceDynamic* MID = Mesh->CreateAndSetMaterialInstanceDynamic(0))
            MID->SetVectorParameterValue(TEXT("Tint"), bPreview ? FLinearColor::Green : WoodTint());
    }
}

void AShelterPiece::SetPreviewValid(bool bValid)
{
    if (auto* MID = Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(0)))
        MID->SetVectorParameterValue(TEXT("Tint"), bValid ? FLinearColor(0.06f,0.8f,0.35f) : FLinearColor(1.f,0.07f,0.04f));
}

AShelterSystem::AShelterSystem()
{
    PrimaryActorTick.bCanEverTick = true;
    Supplies.Init(0,3);
    ConsumableSupplies.Init(0,3);
    Status = TEXT("F: crafting menu | E: harvest | Build a shelter from collected resources");

    // These default-subobject meshes make a simple outdoor blockout visible in the editor and at play.
    BlockoutRoot = CreateDefaultSubobject<USceneComponent>(TEXT("OutdoorBlockoutRoot"));
    SetRootComponent(BlockoutRoot);

    static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeMesh(TEXT("/Engine/BasicShapes/Cone.Cone"));
    UMaterialInterface* BlockoutMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ModuleThree/M_Shelter.M_Shelter"));

    auto AddShape = [this, BlockoutMaterial](const TCHAR* Name, UStaticMesh* Mesh,
        const FVector& Location, const FVector& Scale, const FLinearColor& Tint)
    {
        if (!Mesh) return;
        UStaticMeshComponent* Shape = CreateDefaultSubobject<UStaticMeshComponent>(FName(Name));
        Shape->SetupAttachment(BlockoutRoot);
        Shape->SetStaticMesh(Mesh);
        Shape->SetRelativeLocation(Location);
        Shape->SetRelativeScale3D(Scale);
        Shape->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Shape->SetGenerateOverlapEvents(false);
        Shape->SetCastShadow(true);
        if (BlockoutMaterial) Shape->SetMaterial(0, BlockoutMaterial);
        BlockoutMeshes.Add(Shape);
        BlockoutColors.Add(Tint);
    };

    // Low rolling green and earth mounds soften the otherwise flat template floor.
    AddShape(TEXT("GrassMoundWest"), SphereMesh.Object, FVector(-2500, 0, -100), FVector(18, 13, 4), FLinearColor(0.15f, 0.34f, 0.12f));
    AddShape(TEXT("GrassMoundEast"), SphereMesh.Object, FVector(2550, 300, -110), FVector(19, 14, 4), FLinearColor(0.18f, 0.39f, 0.14f));
    AddShape(TEXT("DirtMoundNorth"), SphereMesh.Object, FVector(0, 2600, -120), FVector(15, 10, 3), FLinearColor(0.34f, 0.22f, 0.12f));

    // Low-poly trees use a cylinder trunk and layered cones, all built from editor basic shapes.
    const FVector TreeSpots[] = {
        FVector(-1700, -1100, 0), FVector(-1200, 1650, 0), FVector(1550, 1450, 0),
        FVector(1800, -850, 0), FVector(-2400, 500, 0), FVector(600, 2200, 0)
    };
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(TreeSpots); ++Index)
    {
        const FVector P = TreeSpots[Index];
        const FString Suffix = FString::FromInt(Index + 1);
        AddShape(*FString::Printf(TEXT("TreeTrunk_%s"), *Suffix), CylinderMesh.Object,
            P + FVector(0, 0, 250), FVector(0.72f, 0.72f, 5.0f), FLinearColor(0.25f, 0.12f, 0.055f));
        AddShape(*FString::Printf(TEXT("TreeLeavesLower_%s"), *Suffix), ConeMesh.Object,
            P + FVector(0, 0, 480), FVector(5.0f, 5.0f, 5.2f), FLinearColor(0.09f, 0.31f, 0.10f));
        AddShape(*FString::Printf(TEXT("TreeLeavesUpper_%s"), *Suffix), ConeMesh.Object,
            P + FVector(0, 0, 730), FVector(3.7f, 3.7f, 4.2f), FLinearColor(0.14f, 0.42f, 0.13f));
    }

    // Faceted ellipsoids and clustered spheres read as collectible rocks and bushes.
    const FVector RockSpots[] = {
        FVector(-2100, -350, 0), FVector(-650, -2200, 0), FVector(1100, -1950, 0),
        FVector(2250, 500, 0), FVector(500, 1100, 0), FVector(-1900, 1950, 0)
    };
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(RockSpots); ++Index)
    {
        AddShape(*FString::Printf(TEXT("BlockoutRock_%d"), Index + 1), SphereMesh.Object,
            RockSpots[Index] + FVector(0, 0, 80), FVector(2.8f, 2.1f, 1.7f), FLinearColor(0.32f, 0.34f, 0.35f));
    }

    const FVector BushSpots[] = {
        FVector(-1400, -400, 0), FVector(-900, 950, 0), FVector(300, -1250, 0),
        FVector(850, 1750, 0), FVector(2050, -100, 0), FVector(-2200, 1150, 0)
    };
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(BushSpots); ++Index)
    {
        const FVector P = BushSpots[Index];
        const FString Suffix = FString::FromInt(Index + 1);
        AddShape(*FString::Printf(TEXT("BushCenter_%s"), *Suffix), SphereMesh.Object,
            P + FVector(0, 0, 55), FVector(1.9f, 1.5f, 1.25f), FLinearColor(0.12f, 0.36f, 0.11f));
        AddShape(*FString::Printf(TEXT("BushSide_%s"), *Suffix), SphereMesh.Object,
            P + FVector(75, 20, 45), FVector(1.25f, 1.1f, 0.95f), FLinearColor(0.17f, 0.43f, 0.14f));
    }
}

void AShelterSystem::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);

    // Apply authored color tints in editor previews without adding collision to the scenery.
    const int32 Count = FMath::Min(BlockoutMeshes.Num(), BlockoutColors.Num());
    for (int32 Index = 0; Index < Count; ++Index)
    {
        if (UStaticMeshComponent* Shape = BlockoutMeshes[Index])
        {
            if (UMaterialInstanceDynamic* Material = Shape->CreateAndSetMaterialInstanceDynamic(0))
            {
                const FLinearColor& Color = BlockoutColors[Index];
                Material->SetVectorParameterValue(TEXT("Tint"), FVector(Color.R, Color.G, Color.B));
            }
        }
    }
}
void AShelterSystem::BeginPlay()
{
    Super::BeginPlay();
    PC = UGameplayStatics::GetPlayerController(this,0);
    if (!PC) return;

    // Normalize authored Blueprint tree and rock reserves before the character's
    // Enhanced Input interaction can harvest them. Older placed instances may
    // have a one-hit default, which otherwise destroys the mesh on the first tap.
    static UClass* BlueprintResourceClass = LoadClass<AActor>(
        nullptr, TEXT("/Game/Resources/BP_ResourceBase.BP_ResourceBase_C"));
    if (BlueprintResourceClass)
    {
        for (TActorIterator<AActor> It(GetWorld(), BlueprintResourceClass); It; ++It)
        {
            AActor* ResourceActor = *It;
            if (FIntProperty* Remaining = FindFProperty<FIntProperty>(
                    ResourceActor->GetClass(), TEXT("RemainingAmount")))
            {
                Remaining->SetPropertyValue_InContainer(ResourceActor, 250);
                BlueprintResourceRemaining.Add(ResourceActor, 250);
            }
        }
    }

    // Put functional nodes around the player spawn so gathering is easy to find.
    SpawnHarvestNodes();

    // Give a new run enough shared inventory for a basic five-piece shelter
    // (one floor, three walls, one ceiling) and one of each survival consumable.
    // These starter supplies are a convenience; the 500-material objective below
    // still counts only resources harvested after play begins.
    constexpr int32 StarterWood = 500;
    constexpr int32 StarterStone = 300;
    const int32 CurrentWood = Resource(TEXT("Wood"));
    const int32 CurrentStone = Resource(TEXT("Stone"));
    if (CurrentWood < StarterWood) ChangeResource(TEXT("Wood"), StarterWood - CurrentWood);
    if (CurrentStone < StarterStone) ChangeResource(TEXT("Stone"), StarterStone - CurrentStone);

    TimeRemainingSeconds = FMath::Max(30.0f, TimeLimitSeconds);
    // Use the existing Blueprint inventory as the source of truth for the gather objective.
    LastObservedWood = Resource(TEXT("Wood"));
    LastObservedStone = Resource(TEXT("Stone"));
    ObjectiveWidget = CreateWidget<UObjectiveWidget>(PC, UObjectiveWidget::StaticClass());
    if (ObjectiveWidget)
    {
        ObjectiveWidget->AddToViewport(30);
        ObjectiveWidget->UpdateMatObjective(MaterialsCollected);
        ObjectiveWidget->UpdateBuildObjective(PartsBuilt);
        ObjectiveWidget->UpdateTimer(TimeRemainingSeconds);
    }
    Menu = CreateWidget<UShelterWidget>(PC,UShelterWidget::StaticClass());
    Menu->System = this;
    Menu->AddToViewport(20);
    Menu->SetVisibility(ESlateVisibility::Collapsed);
}

void AShelterSystem::SpawnHarvestNodes()
{
    APawn* Pawn = PC ? PC->GetPawn() : nullptr;
    if (!Pawn || !GetWorld()) return;

    FVector Ground = Pawn->GetActorLocation();
    if (const ACharacter* Character = Cast<ACharacter>(Pawn))
    {
        if (const UCapsuleComponent* Capsule = Character->GetCapsuleComponent())
            Ground.Z -= Capsule->GetScaledCapsuleHalfHeight();
    }

    // Alternate wood and stone nodes around the player for immediate access to both.
    const FVector Offsets[] = {
        FVector(380, 220, 0), FVector(420, -260, 0), FVector(-380, 240, 0),
        FVector(-430, -220, 0), FVector(100, 520, 0), FVector(-120, -540, 0),
        FVector(680, 90, 0), FVector(-700, 60, 0)
    };
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Offsets); ++Index)
    {
        FActorSpawnParameters SpawnParams;
        SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        const FVector Location = Ground + Offsets[Index];
        if (AShelterResourceNode* Node = GetWorld()->SpawnActor<AShelterResourceNode>(
                AShelterResourceNode::StaticClass(), Location, FRotator::ZeroRotator, SpawnParams))
        {
            Node->Configure(Index % 2 == 0);
        }
    }
    bHarvestNodesSpawned = true;
}

void AShelterSystem::DisableBlueprintHarvestInput()
{
    if (bBlueprintHarvestInputDisabled || !PC || !PC->GetLocalPlayer()) return;

    UEnhancedInputLocalPlayerSubsystem* InputSubsystem =
        PC->GetLocalPlayer()->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>();
    UInputMappingContext* PlayerContext = LoadObject<UInputMappingContext>(
        nullptr, TEXT("/Game/Player/IMC_Player.IMC_Player"));
    UInputAction* InteractAction = LoadObject<UInputAction>(
        nullptr, TEXT("/Game/Player/IA_Interact.IA_Interact"));
    if (!InputSubsystem || !PlayerContext || !InteractAction) return;

    // The character Blueprint and this system were both handling E, causing
    // duplicate harvests and the Blueprint's one-hit destroy path. Keep the
    // other character controls mapped, and let this system own resource input.
    InputSubsystem->RemoveMappingContext(PlayerContext);
    PlayerContext->UnmapAllKeysFromAction(InteractAction);
    InputSubsystem->AddMappingContext(PlayerContext, 0);
    bBlueprintHarvestInputDisabled = true;
}

void AShelterSystem::TryHarvestTarget()
{
    if (!PC) return;
    FVector ViewLocation;
    FRotator ViewRotation;
    PC->GetPlayerViewPoint(ViewLocation, ViewRotation);
    FCollisionQueryParams Params(SCENE_QUERY_STAT(ResourceHarvest), false);
    Params.AddIgnoredActor(PC->GetPawn());

    FHitResult Hit;
    constexpr float HarvestRange = 900.0f;
    const bool bHit = GetWorld()->LineTraceSingleByChannel(
        Hit, ViewLocation, ViewLocation + ViewRotation.Vector() * HarvestRange,
        ECC_Visibility, Params);
    // Grant the full harvest yield for placed BP_Tree and BP_Rock resource actors.
    AActor* HitActor = bHit ? Hit.GetActor() : nullptr;
    static UClass* BlueprintResourceClass = LoadClass<AActor>(
        nullptr, TEXT("/Game/Resources/BP_ResourceBase.BP_ResourceBase_C"));
    if (HitActor && BlueprintResourceClass && HitActor->IsA(BlueprintResourceClass))
    {
        FIntProperty* RemainingAmountProperty = FindFProperty<FIntProperty>(
            HitActor->GetClass(), TEXT("RemainingAmount"));
        if (const int32* RemainingPtr = BlueprintResourceRemaining.Find(HitActor);
            RemainingPtr && *RemainingPtr <= 0)
        {
            Status = TEXT("This resource is depleted.");
            return;
        }

        FString TypeText;
        if (FProperty* TypeProperty = FindFProperty<FProperty>(HitActor->GetClass(), TEXT("ResourceType")))
        {
            TypeProperty->ExportTextItem_Direct(TypeText,
                TypeProperty->ContainerPtrToValuePtr<void>(HitActor), nullptr, HitActor, PPF_None);
        }
        const FString ResourceIdentity = TypeText + HitActor->GetClass()->GetName();
        const FName ResourceName = ResourceIdentity.Contains(TEXT("Stone"))
            || ResourceIdentity.Contains(TEXT("Rock"))
            ? FName(TEXT("Stone")) : FName(TEXT("Wood"));
        if (ChangeResource(ResourceName, 50))
        {
            // This bright point is visible even when the optional decal asset fails to load.
            DrawDebugPoint(GetWorld(), Hit.ImpactPoint + Hit.ImpactNormal * 8.0f,
                30.0f, FColor::Red, false, 1.5f, SDPG_Foreground);
            // Show a brief red impact mark only after a real resource was hit.
            static UMaterialInterface* HitDecal = LoadObject<UMaterialInterface>(
                nullptr, TEXT("/Game/Material/M_HitDecal.M_HitDecal"));
            if (HitDecal)
            {
                UGameplayStatics::SpawnDecalAtLocation(
                    GetWorld(), HitDecal, FVector(64.0f, 16.0f, 16.0f),
                    Hit.ImpactPoint, FRotationMatrix::MakeFromX(Hit.ImpactNormal).Rotator(), 1.25f);
            }

            // Blueprint defaults may store a hit count, so keep harvest yield here in 50-unit steps.
            int32* RemainingPtr = BlueprintResourceRemaining.Find(HitActor);
            if (!RemainingPtr)
                RemainingPtr = &BlueprintResourceRemaining.Add(HitActor, 250);
            *RemainingPtr = FMath::Max(0, *RemainingPtr - 50);
            if (RemainingAmountProperty)
                RemainingAmountProperty->SetPropertyValue_InContainer(HitActor, *RemainingPtr);
            if (*RemainingPtr == 0)
            {
                // Destroy exhausted nodes so both their mesh and collision are removed.
                BlueprintResourceRemaining.Remove(HitActor);
                HitActor->Destroy();
            }

            ChangePlayerStat(TEXT("Health"), 50.0f);
            ChangePlayerStat(TEXT("Stamina"), -10.0f);
            Status = FString::Printf(TEXT("+50 %s, -10 Stamina. Press F to build."),
                *ResourceName.ToString());
        }
        return;
    }
    AShelterResourceNode* Node = bHit ? Cast<AShelterResourceNode>(Hit.GetActor()) : nullptr;
    if (!Node)
    {
        // E only gathers when the center of the player's view hits a harvestable node.
        Status = TEXT("Aim at a resource node and press E to gather materials.");
        return;
    }
    const FName ResourceName = Node->GetResourceName();
    if (!Node->TryHarvest())
    {
        Status = TEXT("That resource is regrowing. Try again in a moment.");
        return;
    }

    // A single gather is enough to finish the 500-material objective from near completion.
    constexpr int32 YieldPerHarvest = 50;
    if (ChangeResource(ResourceName, YieldPerHarvest))
    {
        // This bright point is visible even when the optional decal asset fails to load.
        DrawDebugPoint(GetWorld(), Hit.ImpactPoint + Hit.ImpactNormal * 8.0f,
            30.0f, FColor::Red, false, 1.5f, SDPG_Foreground);
        // Give the built-in C++ nodes the same short red hit feedback as BP nodes.
        static UMaterialInterface* HitDecal = LoadObject<UMaterialInterface>(
            nullptr, TEXT("/Game/Material/M_HitDecal.M_HitDecal"));
        if (HitDecal)
        {
            UGameplayStatics::SpawnDecalAtLocation(
                GetWorld(), HitDecal, FVector(64.0f, 16.0f, 16.0f),
                Hit.ImpactPoint, FRotationMatrix::MakeFromX(Hit.ImpactNormal).Rotator(), 1.25f);
        }

        // Gathering also gives the player enough recovery to keep moving and building.
        ChangePlayerStat(TEXT("Health"), 50.0f);
        ChangePlayerStat(TEXT("Stamina"), -10.0f);
        Status = FString::Printf(TEXT("+%d %s, -10 Stamina. Press F to build."),
            YieldPerHarvest, *ResourceName.ToString());
    }
}

int32 AShelterSystem::WoodCost(int32 Kind) { const int32 Costs[] = {30,15,50}; return Kind>=0 && Kind<3 ? Costs[Kind] : MAX_int32; }
int32 AShelterSystem::StoneCost(int32 Kind) { const int32 Costs[] = {15,5,30}; return Kind>=0 && Kind<3 ? Costs[Kind] : MAX_int32; }
FString AShelterSystem::PieceName(int32 Kind) { return Kind==0 ? TEXT("Wall") : Kind==1 ? TEXT("Floor") : TEXT("Ceiling"); }
int32 AShelterSystem::ConsumableWoodCost(int32 Kind) { const int32 Costs[] = {10,8,5}; return Kind>=0 && Kind<3 ? Costs[Kind] : MAX_int32; }
int32 AShelterSystem::ConsumableStoneCost(int32 Kind) { const int32 Costs[] = {2,2,8}; return Kind>=0 && Kind<3 ? Costs[Kind] : MAX_int32; }
float AShelterSystem::ConsumableRestoreAmount(int32 Kind) { const float Amounts[] = {35.f,30.f,35.f}; return Kind>=0 && Kind<3 ? Amounts[Kind] : 0.f; }
FName AShelterSystem::ConsumableStat(int32 Kind) { return Kind==0 ? FName(TEXT("Health")) : Kind==1 ? FName(TEXT("Hunger")) : Kind==2 ? FName(TEXT("Stamina")) : NAME_None; }
FString AShelterSystem::ConsumableName(int32 Kind) { return Kind==0 ? TEXT("Bandage") : Kind==1 ? TEXT("Trail Ration") : Kind==2 ? TEXT("Energy Tonic") : TEXT("Unknown"); }
int32 AShelterSystem::Resource(FName Name) const
{
    // Reflection bridges the existing Blueprint inventory without renaming its variables.
    APawn* Pawn = PC ? PC->GetPawn() : nullptr;
    if (!Pawn) return 0;
    if (FIntProperty* P = FindFProperty<FIntProperty>(Pawn->GetClass(),Name))
        return P->GetPropertyValue_InContainer(Pawn);
    return 0;
}
bool AShelterSystem::ChangeResource(FName Name, int32 Delta)
{
    APawn* Pawn = PC ? PC->GetPawn() : nullptr;
    if (!Pawn) return false;
    if (FIntProperty* P = FindFProperty<FIntProperty>(Pawn->GetClass(),Name))
    {
        const int32 NewValue = P->GetPropertyValue_InContainer(Pawn)+Delta;
        if (NewValue<0) return false;
        P->SetPropertyValue_InContainer(Pawn,NewValue);
        return true;
    }
    return false;
}
bool AShelterSystem::CanCraft(int32 Kind) const
{
    return Kind>=0 && Kind<3 && Resource(TEXT("Wood"))>=WoodCost(Kind) && Resource(TEXT("Stone"))>=StoneCost(Kind);
}
float AShelterSystem::PlayerStat(FName Name) const
{
    const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
    if (!Pawn) return 0.f;
    const FNumericProperty* Property = CastField<FNumericProperty>(Pawn->GetClass()->FindPropertyByName(Name));
    if (!Property) return 0.f;
    const void* Value = Property->ContainerPtrToValuePtr<void>(Pawn);
    return Property->IsFloatingPoint()
        ? static_cast<float>(Property->GetFloatingPointPropertyValue(Value))
        : static_cast<float>(Property->GetSignedIntPropertyValue(Value));
}
bool AShelterSystem::ChangePlayerStat(FName Name, float Delta)
{
    APawn* Pawn = PC ? PC->GetPawn() : nullptr;
    if (!Pawn) return false;
    FNumericProperty* Property = CastField<FNumericProperty>(Pawn->GetClass()->FindPropertyByName(Name));
    if (!Property) return false;
    void* Value = Property->ContainerPtrToValuePtr<void>(Pawn);
    const float Current = Property->IsFloatingPoint()
        ? static_cast<float>(Property->GetFloatingPointPropertyValue(Value))
        : static_cast<float>(Property->GetSignedIntPropertyValue(Value));
    // Keep recovery inside the same 0-100 range used by the existing player HUD.
    const float Updated = FMath::Clamp(Current + Delta, 0.f, 100.f);
    // Harvesting spends stamina, so apply both gains and losses to the Blueprint stat.
    if (FMath::IsNearlyEqual(Updated, Current)) return false;
    if (Property->IsFloatingPoint()) Property->SetFloatingPointPropertyValue(Value, Updated);
    else Property->SetIntPropertyValue(Value, static_cast<int64>(FMath::RoundToInt(Updated)));
    return true;
}
bool AShelterSystem::CanCraftConsumable(int32 Kind) const
{
    return Kind>=0 && Kind<3 && Resource(TEXT("Wood"))>=ConsumableWoodCost(Kind)
        && Resource(TEXT("Stone"))>=ConsumableStoneCost(Kind);
}
bool AShelterSystem::CanUseConsumable(int32 Kind) const
{
    return ConsumableSupplies.IsValidIndex(Kind) && ConsumableSupplies[Kind]>0
        && PlayerStat(ConsumableStat(Kind))<100.f;
}
void AShelterSystem::CraftConsumable(int32 Kind)
{
    if (!CanCraftConsumable(Kind)) { Status=TEXT("Not enough wood and stone for that consumable."); return; }
    // Charge atomically: restore wood if the stone inventory write cannot complete.
    if (!ChangeResource(TEXT("Wood"),-ConsumableWoodCost(Kind))) return;
    if (!ChangeResource(TEXT("Stone"),-ConsumableStoneCost(Kind)))
    { ChangeResource(TEXT("Wood"),ConsumableWoodCost(Kind)); return; }
    ++ConsumableSupplies[Kind];
    Status=FString::Printf(TEXT("Crafted %s. Use it from the consumables list when needed."),*ConsumableName(Kind));
}
void AShelterSystem::UseConsumable(int32 Kind)
{
    if (!CanUseConsumable(Kind)) { Status=TEXT("You don't have one, or that stat is already full."); return; }
    if (!ChangePlayerStat(ConsumableStat(Kind),ConsumableRestoreAmount(Kind)))
    { Status=TEXT("The consumable could not change that player stat."); return; }
    // Only consume the item after the player stat has actually increased.
    --ConsumableSupplies[Kind];
    Status=FString::Printf(TEXT("Used %s. %s restored by up to %.0f points."),*ConsumableName(Kind),*ConsumableStat(Kind).ToString(),ConsumableRestoreAmount(Kind));
}
void AShelterSystem::Craft(int32 Kind)
{
    if (!CanCraft(Kind)) { Status=TEXT("Not enough resources. Collect more wood and stone."); return; }
    // Only charge when both requirements are met. Roll back wood if the second write fails.
    if (!ChangeResource(TEXT("Wood"),-WoodCost(Kind))) return;
    if (!ChangeResource(TEXT("Stone"),-StoneCost(Kind))) { ChangeResource(TEXT("Wood"),WoodCost(Kind)); return; }
    ++Supplies[Kind];
    Status=FString::Printf(TEXT("Crafted %s. Select PLACE to preview it."),*PieceName(Kind));
}
void AShelterSystem::ToggleMenu()
{
    if (!PC || !Menu) return;
    bMenuOpen=!bMenuOpen;
    Menu->SetVisibility(bMenuOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    PC->bShowMouseCursor=bMenuOpen;
    PC->SetIgnoreLookInput(bMenuOpen);
    PC->SetIgnoreMoveInput(bMenuOpen);
    if (bMenuOpen) { FInputModeGameAndUI Mode; Mode.SetHideCursorDuringCapture(false); PC->SetInputMode(Mode); }
    else { PC->SetInputMode(FInputModeGameOnly()); }
}
void AShelterSystem::SelectPiece(int32 Kind)
{
    if (!Supplies.IsValidIndex(Kind) || Supplies[Kind]<1) { Status=TEXT("Craft this item first."); return; }
    CancelPlacement();
    SelectedKind=Kind; HeightOffset=0; Yaw=0;
    Preview=GetWorld()->SpawnActor<AShelterPiece>();
    if (!Preview) { SelectedKind=-1; return; }
    Preview->Configure(Kind,true);
    if (bMenuOpen) ToggleMenu();
    Status=TEXT("Left click: place | R: rotate 90 degrees | Page Up/Down: height | Right click: cancel");
    UpdatePreview();
}
void AShelterSystem::CancelPlacement()
{
    // Previewing does not spend a crafted item, so cancellation never loses inventory.
    if (IsValid(Preview)) Preview->Destroy();
    Preview=nullptr; SelectedKind=-1; bPlacementValid=false;
}
void AShelterSystem::UpdatePreview()
{
    if (!PC || !IsValid(Preview)) return;
    FVector Start; FRotator View; PC->GetPlayerViewPoint(Start,View);
    FCollisionQueryParams Params(SCENE_QUERY_STAT(ShelterPlacement),false);
    Params.AddIgnoredActor(PC->GetPawn()); Params.AddIgnoredActor(Preview);
    FHitResult Hit;
    // A camera visibility trace finds the real surface; previews never collide with this trace.
    const bool bHit=GetWorld()->LineTraceSingleByChannel(Hit,Start,Start+View.Vector()*1200.f,ECC_Visibility,Params);
    FVector Position=bHit ? Hit.ImpactPoint : Start+View.Vector()*600.f;
    const FVector Size=Dimensions(SelectedKind);
    if (bHit)
    {
        const float Grid = SelectedKind==0 ? 200.f : 400.f;
        Position.X=FMath::GridSnap(Position.X,Grid);
        Position.Y=FMath::GridSnap(Position.Y,Grid);
        // Place horizontal tiles above top surfaces or below the underside of a ceiling.
        Position.Z += (Hit.ImpactNormal.Z < -0.5f ? -1.f : 1.f)*Size.Z*0.5f;
        if (SelectedKind==2)
        {
            const auto* Support=Cast<AShelterPiece>(Hit.GetActor());
            if (!Support || Support->Kind==1) Position.Z+=300.f;
            else if (Support->Kind==0) Position.Z=Support->GetActorLocation().Z+160.f;
        }
    }
    Position.Z+=HeightOffset;
    Preview->SetActorLocationAndRotation(Position,FRotator(0,Yaw,0));
    // Allow flush faces and the 10 cm corner joint of perpendicular walls.
    // The committed meshes retain their full simple collision dimensions.
    const FVector Margin=SelectedKind==0 ? FVector(1.f,11.f,1.f) : FVector(1.f);
    const FVector Extent=Size*0.5f-Margin;
    FCollisionObjectQueryParams Objects; Objects.AddObjectTypesToQuery(ECC_WorldStatic); Objects.AddObjectTypesToQuery(ECC_WorldDynamic); Objects.AddObjectTypesToQuery(ECC_Pawn);
    bPlacementValid=bHit && !GetWorld()->OverlapAnyTestByObjectType(Position,FRotator(0,Yaw,0).Quaternion(),Objects,FCollisionShape::MakeBox(Extent),Params);
    // Reject construction on resource nodes, which would float after the node is harvested.
    if (bHit && Hit.GetActor() && Hit.GetActor()->GetClass()->GetName().Contains(TEXT("BP_Resource"))) bPlacementValid=false;
    Preview->SetPreviewValid(bPlacementValid);
}
void AShelterSystem::Place()
{
    UpdatePreview();
    if (!IsValid(Preview) || !bPlacementValid || !Supplies.IsValidIndex(SelectedKind) || Supplies[SelectedKind]<1)
    { Status=TEXT("Invalid placement. Aim at an open surface; red means blocked."); return; }
    // Commit the preview, enable simple collision, and consume exactly one crafted item.
    Preview->Configure(SelectedKind,false);
    --Supplies[SelectedKind];
    ++PartsBuilt;
    if (ObjectiveWidget) ObjectiveWidget->UpdateBuildObjective(PartsBuilt);
    CheckObjectivesComplete();
    Status=FString::Printf(TEXT("Placed %s. Press F to craft or place another."),*PieceName(SelectedKind));
    Preview=nullptr; SelectedKind=-1; bPlacementValid=false;
}
void AShelterSystem::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!PC || bGameEnded) return;

    // Player possession can finish just after level actors begin play; retry until ready.
    if (!bHarvestNodesSpawned) SpawnHarvestNodes();
    DisableBlueprintHarvestInput();

    // Health reaching zero ends the run immediately, even if time remains.
    CheckPlayerHealth();
    if (bGameEnded) return;

    // Read harvested resources before the timer expires so progress gained on the final frame counts.
    ObserveCollectedMaterials();
    if (bGameEnded) return;

    TimeRemainingSeconds = FMath::Max(0.0f, TimeRemainingSeconds - DeltaSeconds);
    if (ObjectiveWidget) ObjectiveWidget->UpdateTimer(TimeRemainingSeconds);
    if (TimeRemainingSeconds <= 0.0f)
    {
        EndGame(false, FText::FromString(TEXT("Time ran out before both objectives were complete.")));
        return;
    }

    if (PC->WasInputKeyJustPressed(EKeys::F)) ToggleMenu();
    if (bMenuOpen) return;
    if (PC->WasInputKeyJustPressed(EKeys::E)) TryHarvestTarget();
    if (IsValid(Preview))
    {
        if (PC->WasInputKeyJustPressed(EKeys::R)) Yaw+=90.f;
        if (PC->WasInputKeyJustPressed(EKeys::PageUp)) HeightOffset+=20.f;
        if (PC->WasInputKeyJustPressed(EKeys::PageDown)) HeightOffset-=20.f;
        UpdatePreview();
        if (PC->WasInputKeyJustPressed(EKeys::RightMouseButton)) CancelPlacement();
        else if (PC->WasInputKeyJustPressed(EKeys::LeftMouseButton)) Place();
    }
}
void AShelterSystem::EndPlay(const EEndPlayReason::Type Reason)
{
    CancelPlacement();
    if (Menu) Menu->RemoveFromParent();
    if (ObjectiveWidget) ObjectiveWidget->RemoveFromParent();
    if (EndGameWidget) EndGameWidget->RemoveFromParent();
    if (PC && bMenuOpen) { PC->bShowMouseCursor=false; PC->SetIgnoreLookInput(false); PC->SetIgnoreMoveInput(false); PC->SetInputMode(FInputModeGameOnly()); }
    Super::EndPlay(Reason);
}

void AShelterSystem::ObserveCollectedMaterials()
{
    // Positive inventory changes represent harvested resources; spending never reduces progress.
    const int32 CurrentWood = Resource(TEXT("Wood"));
    const int32 CurrentStone = Resource(TEXT("Stone"));
    const int32 NewMaterials = FMath::Max(0, CurrentWood - LastObservedWood)
		+ FMath::Max(0, CurrentStone - LastObservedStone);
    LastObservedWood = CurrentWood;
    LastObservedStone = CurrentStone;
    if (NewMaterials <= 0) return;

    MaterialsCollected += NewMaterials;
    if (ObjectiveWidget) ObjectiveWidget->UpdateMatObjective(MaterialsCollected);
    CheckObjectivesComplete();
}

void AShelterSystem::CheckObjectivesComplete()
{
    if (bObjectivesComplete || MaterialsCollected < 500 || PartsBuilt < 5) return;
    bObjectivesComplete = true;
    Status = TEXT("All objectives complete!");
    EndGame(true, FText::FromString(TEXT("You collected 500 materials and built 5 parts.")));
}

void AShelterSystem::CheckPlayerHealth()
{
	const APawn* PlayerPawn = PC ? PC->GetPawn() : nullptr;
	if (!PlayerPawn)
	{
		return;
	}

	// Read the existing Blueprint health value without requiring a second health system.
	const FProperty* Property = PlayerPawn->GetClass()->FindPropertyByName(TEXT("Health"));
	const FNumericProperty* NumericProperty = CastField<FNumericProperty>(Property);
	if (!NumericProperty)
	{
		return;
	}

	const float Health = NumericProperty->IsFloatingPoint()
		? static_cast<float>(NumericProperty->GetFloatingPointPropertyValue(
			NumericProperty->ContainerPtrToValuePtr<void>(PlayerPawn)))
		: static_cast<float>(NumericProperty->GetSignedIntPropertyValue_InContainer(PlayerPawn));
	if (Health <= 0.0f)
	{
		EndGame(false, FText::FromString(TEXT("Your health reached zero.")));
	}
}

void AShelterSystem::EndGame(bool bPlayerWon, const FText& Reason)
{
	if (bGameEnded || !PC)
	{
		return;
	}

	bGameEnded = true;
	Status = bPlayerWon ? TEXT("Victory!") : TEXT("Defeat.");
	EndGameWidget = CreateWidget<UWinLoseWidget>(PC, UWinLoseWidget::StaticClass());
	if (EndGameWidget)
	{
		EndGameWidget->ShowResult(bPlayerWon, Reason);
		EndGameWidget->AddToViewport(100);
	}

	// Pause the world behind the result so restart and quit remain deliberate choices.
	PC->bShowMouseCursor = true;
	PC->SetInputMode(FInputModeGameAndUI());
	UGameplayStatics::SetGamePaused(GetWorld(), true);
}

TSharedRef<SWidget> UShelterWidget::RebuildWidget()
{
    if (!WidgetTree) WidgetTree=NewObject<UWidgetTree>(this,TEXT("WidgetTree"));
    auto* Canvas=WidgetTree->ConstructWidget<UCanvasPanel>(); WidgetTree->RootWidget=Canvas;
    auto* Border=WidgetTree->ConstructWidget<UBorder>();
    Border->SetBrushColor(FLinearColor(0.018f,0.03f,0.045f,0.98f)); Border->SetPadding(FMargin(26));
    auto* Slot=Canvas->AddChildToCanvas(Border); Slot->SetAnchors(FAnchors(0.5f,0.5f)); Slot->SetAlignment(FVector2D(0.5f)); Slot->SetSize(FVector2D(900,790));
    auto* Column=WidgetTree->ConstructWidget<UVerticalBox>(); Border->SetContent(Column);
    auto AddText=[&](const FString& Value,int32 Size,FLinearColor Color)
    {
        auto* Text=WidgetTree->ConstructWidget<UTextBlock>(); Text->SetText(FText::FromString(Value));
        FSlateFontInfo Font=Text->GetFont(); Font.Size=Size; Text->SetFont(Font); Text->SetColorAndOpacity(FSlateColor(Color));
        auto* S=Column->AddChildToVerticalBox(Text); S->SetPadding(FMargin(0,0,0,16)); return Text;
    };
    AddText(TEXT("SHELTER / CRAFTING"),28,FLinearColor(0.2f,0.9f,0.65f));
    Inventory=AddText(TEXT("Inventory"),21,FLinearColor::White);
    AddText(TEXT("RECIPES AND RESOURCE COSTS"),15,FLinearColor(0.55f,0.65f,0.7f));
    for (int32 Kind=0;Kind<3;++Kind)
    {
        auto* Row=WidgetTree->ConstructWidget<UHorizontalBox>();
        Column->AddChildToVerticalBox(Row)->SetPadding(FMargin(0,5));
        auto* Label=WidgetTree->ConstructWidget<UTextBlock>();
        Label->SetText(FText::FromString(FString::Printf(TEXT("%-10s     %d Wood + %d Stone"),*AShelterSystem::PieceName(Kind),AShelterSystem::WoodCost(Kind),AShelterSystem::StoneCost(Kind))));
        auto* L=Row->AddChildToHorizontalBox(Label); L->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); L->SetVerticalAlignment(VAlign_Center);
        for (int32 Action=0;Action<2;++Action)
        {
            auto* Button=WidgetTree->ConstructWidget<UShelterButton>();
            auto* Text=WidgetTree->ConstructWidget<UTextBlock>(); Text->SetText(FText::FromString(Action==0 ? TEXT("CRAFT") : TEXT("PLACE"))); Text->SetColorAndOpacity(FSlateColor(FLinearColor(0.02f,0.03f,0.04f)));
            Button->SetContent(Text); Button->SetBackgroundColor(Action==0 ? FLinearColor(0.2f,0.9f,0.65f) : FLinearColor(0.65f,0.8f,0.95f));
            Row->AddChildToHorizontalBox(Button)->SetPadding(FMargin(8,6));
            if (Action==0) CraftButtons.Add(Button); else PlaceButtons.Add(Button);
        }
    }
    CraftButtons[0]->OnClicked.AddDynamic(this,&UShelterWidget::CraftWall);
    CraftButtons[1]->OnClicked.AddDynamic(this,&UShelterWidget::CraftFloor);
    CraftButtons[2]->OnClicked.AddDynamic(this,&UShelterWidget::CraftCeiling);
    PlaceButtons[0]->OnClicked.AddDynamic(this,&UShelterWidget::PlaceWall);
    PlaceButtons[1]->OnClicked.AddDynamic(this,&UShelterWidget::PlaceFloor);
    PlaceButtons[2]->OnClicked.AddDynamic(this,&UShelterWidget::PlaceCeiling);
    AddText(TEXT("SURVIVAL CONSUMABLES — restore a stat when its bar is low"),17,FLinearColor(0.55f,0.85f,0.75f));
    const TCHAR* ConsumableDescriptions[] = { TEXT("Bandage  (+35 Health)"), TEXT("Trail Ration  (+30 Hunger)"), TEXT("Energy Tonic  (+35 Stamina)") };
    for (int32 Kind=0;Kind<3;++Kind)
    {
        auto* Row=WidgetTree->ConstructWidget<UHorizontalBox>();
        Column->AddChildToVerticalBox(Row)->SetPadding(FMargin(0,4));
        auto* Label=WidgetTree->ConstructWidget<UTextBlock>();
        Label->SetText(FText::FromString(FString::Printf(TEXT("%s   %d Wood + %d Stone"),ConsumableDescriptions[Kind],AShelterSystem::ConsumableWoodCost(Kind),AShelterSystem::ConsumableStoneCost(Kind))));
        auto* L=Row->AddChildToHorizontalBox(Label); L->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); L->SetVerticalAlignment(VAlign_Center);
        this->ConsumableLabels.Add(Label);
        auto* CraftButton=WidgetTree->ConstructWidget<UShelterButton>();
        auto* CraftText=WidgetTree->ConstructWidget<UTextBlock>(); CraftText->SetText(FText::FromString(TEXT("CRAFT"))); CraftText->SetColorAndOpacity(FSlateColor(FLinearColor(0.02f,0.03f,0.04f)));
        CraftButton->SetContent(CraftText); CraftButton->SetBackgroundColor(FLinearColor(0.2f,0.9f,0.65f));
        Row->AddChildToHorizontalBox(CraftButton)->SetPadding(FMargin(6,5)); ConsumableCraftButtons.Add(CraftButton);
        auto* UseButton=WidgetTree->ConstructWidget<UShelterButton>();
        auto* UseText=WidgetTree->ConstructWidget<UTextBlock>(); UseText->SetText(FText::FromString(TEXT("USE"))); UseText->SetColorAndOpacity(FSlateColor(FLinearColor::White));
        UseButton->SetContent(UseText); UseButton->SetBackgroundColor(FLinearColor(0.12f,0.35f,0.48f));
        Row->AddChildToHorizontalBox(UseButton)->SetPadding(FMargin(6,5)); ConsumableUseButtons.Add(UseButton);
    }
    ConsumableCraftButtons[0]->OnClicked.AddDynamic(this,&UShelterWidget::CraftBandage);
    ConsumableCraftButtons[1]->OnClicked.AddDynamic(this,&UShelterWidget::CraftTrailRation);
    ConsumableCraftButtons[2]->OnClicked.AddDynamic(this,&UShelterWidget::CraftEnergyTonic);
    ConsumableUseButtons[0]->OnClicked.AddDynamic(this,&UShelterWidget::UseBandage);
    ConsumableUseButtons[1]->OnClicked.AddDynamic(this,&UShelterWidget::UseTrailRation);
    ConsumableUseButtons[2]->OnClicked.AddDynamic(this,&UShelterWidget::UseEnergyTonic);
    Message=AddText(TEXT(""),16,FLinearColor(1.f,0.8f,0.4f)); Message->SetAutoWrapText(true);
    AddText(TEXT("F  close menu    |    R  rotate    |    Left click  place\nPage Up / Down  adjust height    |    Right click  cancel"),14,FLinearColor(0.6f,0.7f,0.75f));
    return Super::RebuildWidget();
}
void UShelterWidget::NativeTick(const FGeometry& Geometry,float DeltaSeconds)
{
    Super::NativeTick(Geometry,DeltaSeconds);
    if (!System || !Inventory || !Message) return;
    // Read the same values harvesting changes, so collecting and spending appear immediately.
    Inventory->SetText(FText::FromString(FString::Printf(TEXT("WOOD %d    STONE %d\nREADY TO PLACE:  Wall %d   Floor %d   Ceiling %d"),System->Resource(TEXT("Wood")),System->Resource(TEXT("Stone")),System->Supplies[0],System->Supplies[1],System->Supplies[2])));
    Message->SetText(FText::FromString(System->Status));
    for (int32 K=0;K<3;++K) { CraftButtons[K]->SetIsEnabled(System->CanCraft(K)); PlaceButtons[K]->SetIsEnabled(System->Supplies[K]>0); }
    for (int32 K=0;K<3;++K)
    {
        static const TCHAR* ItemLabels[] = { TEXT("Bandage"), TEXT("Trail Ration"), TEXT("Energy Tonic") };
        ConsumableLabels[K]->SetText(FText::FromString(FString::Printf(TEXT("%s   %d Wood + %d Stone   |   Ready: %d"),ItemLabels[K],AShelterSystem::ConsumableWoodCost(K),AShelterSystem::ConsumableStoneCost(K),System->ConsumableSupplies[K])));
        ConsumableCraftButtons[K]->SetIsEnabled(System->CanCraftConsumable(K));
        ConsumableUseButtons[K]->SetIsEnabled(System->CanUseConsumable(K));
    }
}
void UShelterWidget::CraftWall(){ if(System) System->Craft(0); }
void UShelterWidget::CraftFloor(){ if(System) System->Craft(1); }
void UShelterWidget::CraftCeiling(){ if(System) System->Craft(2); }
void UShelterWidget::PlaceWall(){ if(System) System->SelectPiece(0); }
void UShelterWidget::PlaceFloor(){ if(System) System->SelectPiece(1); }
void UShelterWidget::PlaceCeiling(){ if(System) System->SelectPiece(2); }
void UShelterWidget::CraftBandage(){ if(System) System->CraftConsumable(0); }
void UShelterWidget::CraftTrailRation(){ if(System) System->CraftConsumable(1); }
void UShelterWidget::CraftEnergyTonic(){ if(System) System->CraftConsumable(2); }
void UShelterWidget::UseBandage(){ if(System) System->UseConsumable(0); }
void UShelterWidget::UseTrailRation(){ if(System) System->UseConsumable(1); }
void UShelterWidget::UseEnergyTonic(){ if(System) System->UseConsumable(2); }

FString AShelterSystem::RunVerification()
{
    // Commandlets load editor maps without trace collision. Use an isolated world with it enabled.
    const auto Init=UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true).EnableTraceCollision(true).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).RequiresHitProxies(false);
    UWorld* TestWorld=UWorld::CreateWorld(EWorldType::Editor,false,NAME_None,nullptr,true,ERHIFeatureLevel::Num,&Init);
    if(!TestWorld) return TEXT("Failures: 1\nFAIL: Could not create isolated verification world\n");
    FString Report;
    int32 Failures=0;
    auto Check=[&](const TCHAR* Name,bool Passed) { Report+=FString::Printf(TEXT("%s: %s\n"),Passed ? TEXT("PASS") : TEXT("FAIL"),Name); if(!Passed) ++Failures; };
    // All test actors are transient and destroyed before returning; real player state is untouched.
    FActorSpawnParameters Params; Params.ObjectFlags|=RF_Transient;
    auto* TestPC=TestWorld->SpawnActor<APlayerController>(APlayerController::StaticClass(),FTransform::Identity,Params);
    UClass* PawnClass=LoadClass<APawn>(nullptr,TEXT("/Game/Player/BP_SurvivalCharacter.BP_SurvivalCharacter_C"));
    auto* Pawn=PawnClass ? TestWorld->SpawnActor<APawn>(PawnClass,FTransform(FVector(10000,10000,200)),Params) : nullptr;
    auto* Test=TestWorld->SpawnActor<AShelterSystem>(AShelterSystem::StaticClass(),FTransform::Identity,Params);
    Check(TEXT("Test actors and original Blueprint character load"),TestPC && Pawn && Test);
    if(TestPC && Pawn && Test)
    {
        TestPC->Possess(Pawn); Test->PC=TestPC;
        Check(TEXT("Original Wood and Stone integer properties exist"),FindFProperty<FIntProperty>(PawnClass,TEXT("Wood")) && FindFProperty<FIntProperty>(PawnClass,TEXT("Stone")));
        Check(TEXT("Inventory starts empty"),Test->Resource(TEXT("Wood"))==0 && Test->Resource(TEXT("Stone"))==0);
        Test->Craft(0);
        Check(TEXT("Crafting without materials is rejected"),Test->Supplies[0]==0);
        Check(TEXT("Resource additions update the shared inventory"),Test->ChangeResource(TEXT("Wood"),95) && Test->ChangeResource(TEXT("Stone"),50) && Test->Resource(TEXT("Wood"))==95);
        for(int32 K=0;K<3;++K) Test->Craft(K);
        Check(TEXT("All three recipes consume exact total costs (95 wood, 50 stone)"),Test->Resource(TEXT("Wood"))==0 && Test->Resource(TEXT("Stone"))==0);
        Check(TEXT("Each crafted item increments its own supply"),Test->Supplies==TArray<int32>({1,1,1}));
        Test->ChangeResource(TEXT("Wood"),30); Test->Craft(0);
        Check(TEXT("Insufficient stone never spends wood"),Test->Resource(TEXT("Wood"))==30 && Test->Supplies[0]==1);
        Test->SelectPiece(0);
        Check(TEXT("Selecting an item spawns a wall preview"),IsValid(Test->Preview) && Test->Preview->Kind==0);
        Check(TEXT("Preview has no collision"),Test->Preview && Test->Preview->Collision->GetCollisionEnabled()==ECollisionEnabled::NoCollision);
        if(Test->Preview)
        {
            Test->Preview->Configure(0,false);
            Check(TEXT("Placed geometry enables collision"),Test->Preview->Collision->GetCollisionEnabled()==ECollisionEnabled::QueryAndPhysics);
            Check(TEXT("Placed geometry blocks player pawns"),Test->Preview->Collision->GetCollisionResponseToChannel(ECC_Pawn)==ECR_Block);
            Check(TEXT("Wall dimensions are 20 x 400 x 300 cm"),Test->Preview->Mesh->GetComponentScale().Equals(FVector(0.2f,4.f,3.f)));
        }
        Test->CancelPlacement();
        Check(TEXT("Cancel removes preview without spending a supply"),!Test->Preview && Test->Supplies[0]==1);
        Test->SelectPiece(1); Check(TEXT("Floor selection spawns a floor"),Test->Preview && Test->Preview->Kind==1); Test->CancelPlacement();
        Test->SelectPiece(2); Check(TEXT("Ceiling selection spawns a ceiling"),Test->Preview && Test->Preview->Kind==2); Test->CancelPlacement();
        Test->Craft(-1); Test->SelectPiece(99);
        Check(TEXT("Invalid item indexes are safely rejected"),!Test->Preview && Test->Supplies==TArray<int32>({1,1,1}));

        // Exercise the actual trace and commit path on a transient platform, far from the level.
        auto* Ground=TestWorld->SpawnActor<AShelterPiece>(AShelterPiece::StaticClass(),FTransform(FVector(40000,40000,-10)),Params);
        auto* Camera=TestWorld->SpawnActor<AShelterPiece>(AShelterPiece::StaticClass(),FTransform(FRotator(-45,0,0),FVector(40000,40000,500)),Params);
        if(Ground && Camera)
        {
            Ground->Configure(1,false); Ground->Mesh->SetWorldScale3D(FVector(20,20,0.2f)); Ground->Collision->SetBoxExtent(FVector(1000,1000,10));
            Camera->Configure(1,true); Camera->SetActorHiddenInGame(true);
            // An editor-only controller has no camera manager; its own transform is the view.
            TestPC->SetInitialLocationAndRotation(Camera->GetActorLocation(),Camera->GetActorRotation());
            Test->SelectPiece(1); Test->UpdatePreview();
            if(!Test->bPlacementValid)
            {
                FVector ViewLocation; FRotator ViewRotation; TestPC->GetPlayerViewPoint(ViewLocation,ViewRotation);
                FHitResult DebugHit; FCollisionQueryParams DebugParams; DebugParams.AddIgnoredActor(Pawn); DebugParams.AddIgnoredActor(Camera); DebugParams.AddIgnoredActor(Test->Preview);
                const bool Found=TestWorld->LineTraceSingleByChannel(DebugHit,ViewLocation,ViewLocation+ViewRotation.Vector()*1200.f,ECC_Visibility,DebugParams);
                Report+=FString::Printf(TEXT("TRACE DETAIL: View %s, Rotation %s, Hit %d %s, Preview %s\n"),*ViewLocation.ToString(),*ViewRotation.ToString(),Found,*GetNameSafe(DebugHit.GetActor()),Test->Preview ? *Test->Preview->GetActorLocation().ToString() : TEXT("none"));
            }
            Check(TEXT("Visibility trace produces a valid floor placement"),Test->bPlacementValid);
            AShelterPiece* PlacedFloor=Test->Preview;
            Test->Place();
            const bool bCommitted=Test->Preview==nullptr && Test->Supplies[1]==0;
            Check(TEXT("Confirming placement commits the actor and consumes one supply"),bCommitted);
            if(bCommitted && PlacedFloor)
            {
                Check(TEXT("Committed floor blocks pawns"),PlacedFloor->Collision->GetCollisionResponseToChannel(ECC_Pawn)==ECR_Block && PlacedFloor->Collision->GetCollisionEnabled()==ECollisionEnabled::QueryAndPhysics);
                Test->Supplies[1]=1; Test->SelectPiece(1);
                Test->HeightOffset=-20; Test->UpdatePreview();
                Check(TEXT("Overlap validation rejects geometry embedded in its support"),!Test->bPlacementValid);
                Test->Place();
                Check(TEXT("Rejected placement preserves the crafted supply"),Test->Supplies[1]==1 && Test->Preview!=nullptr);
                Test->CancelPlacement();
                Camera->SetActorRotation(FRotator(45,0,0)); TestPC->SetControlRotation(Camera->GetActorRotation()); Test->SelectPiece(0); Test->UpdatePreview();
                Check(TEXT("A trace with no surface rejects placement"),!Test->bPlacementValid);
                Test->CancelPlacement();
                Camera->SetActorRotation(FRotator(-45,0,0)); TestPC->SetControlRotation(Camera->GetActorRotation()); Test->SelectPiece(2); Test->UpdatePreview();
                Check(TEXT("Ceiling preview clears the floor by one wall height"),Test->Preview && Test->Preview->GetActorLocation().Z>300.f && Test->bPlacementValid);
                Test->CancelPlacement();
                PlacedFloor->Destroy();
            }
            else Test->CancelPlacement();
        }
        else Check(TEXT("Transient trace-test geometry spawns"),false);
        if(Ground) Ground->Destroy(); if(Camera) Camera->Destroy();
    }
    if(Test) Test->Destroy(); if(Pawn) Pawn->Destroy(); if(TestPC) TestPC->Destroy();
    TestWorld->DestroyWorld(false);
    return FString::Printf(TEXT("Failures: %d\n"),Failures)+Report;
}
