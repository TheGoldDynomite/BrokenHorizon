#include "BHFieldTransport.h"

#include "BHCharacter.h"
#include "BHBattlefieldConditions.h"
#include "BHFirstLightLanding.h"
#include "BHFirstLightLayout.h"
#include "BHMissionData.h"
#include "BHSaveSubsystem.h"
#include "BHSectorResupplyStation.h"
#include "BHUserSettingsSubsystem.h"
#include "BHWarSubsystem.h"
#include "BHWarGameState.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/DamageEvents.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputCoreTypes.h"
#include "HAL/IConsoleManager.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

#if !UE_BUILD_SHIPPING
namespace
{
static FAutoConsoleCommandWithWorldAndArgs GBoardFirstLightWatercraftCommand(
    TEXT("BHTestBoardFirstLightWatercraft"),
    TEXT("Boards the authored First Light watercraft with the local player."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda(
        [](const TArray<FString>&, UWorld* World)
        {
            if (!IsValid(World))
            {
                return;
            }
            APlayerController* PC = World->GetFirstPlayerController();
            ABHCharacter* Character = IsValid(PC)
                ? Cast<ABHCharacter>(PC->GetPawn())
                : nullptr;
            for (TActorIterator<ABHFieldTransport> It(World); It; ++It)
            {
                ABHFieldTransport* Transport = *It;
                if (IsValid(Transport) &&
                    Transport->GetPersistenceID() ==
                        FName(TEXT("FirstLightWatercraft01")))
                {
                    if (IsValid(Character))
                    {
                        IBHInteractable::Execute_Interact(Transport, Character);
                        UE_LOG(LogTemp, Display,
                            TEXT("BH_TEST_WATERCRAFT_BOARD result=%s id=%s"),
                            Transport->GetOccupant() == Character
                                ? TEXT("success")
                                : TEXT("failure"),
                            *Transport->GetPersistenceID().ToString());
                    }
                    return;
                }
            }
            UE_LOG(LogTemp, Warning,
                TEXT("BH_TEST_WATERCRAFT_BOARD no_target"));
        }
    )
);

static FAutoConsoleCommandWithWorldAndArgs GDeliverFirstLightWatercraftCommand(
    TEXT("BHTestDeliverFirstLightWatercraft"),
    TEXT("Runs the authored First Light watercraft delivery at EasternDepot."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda(
        [](const TArray<FString>&, UWorld* World)
        {
            if (!IsValid(World))
            {
                return;
            }
            ABHFieldTransport* Transport = nullptr;
            for (TActorIterator<ABHFieldTransport> It(World); It; ++It)
            {
                if (IsValid(*It) && (*It)->GetPersistenceID() ==
                    FName(TEXT("FirstLightWatercraft01")))
                {
                    Transport = *It;
                    break;
                }
            }
            ABHSectorResupplyStation* Station = nullptr;
            for (TActorIterator<ABHSectorResupplyStation> It(World); It; ++It)
            {
                if (IsValid(*It) && (*It)->GetSectorID() ==
                    FName(TEXT("EasternDepot")))
                {
                    Station = *It;
                    break;
                }
            }
            if (!IsValid(Transport) || !IsValid(Station))
            {
                if (!IsValid(Transport))
                {
                    UE_LOG(LogTemp, Warning,
                        TEXT("BH_TEST_WATERCRAFT_DELIVERY no_transport"));
                    return;
                }
                Station = World->SpawnActor<ABHSectorResupplyStation>(
                    ABHSectorResupplyStation::StaticClass(),
                    Transport->GetActorLocation(),
                    FRotator::ZeroRotator
                );
                if (IsValid(Station))
                {
                    Station->ConfigureStation(FName(TEXT("EasternDepot")));
                }
                else
                {
                    UE_LOG(LogTemp, Warning,
                        TEXT("BH_TEST_WATERCRAFT_DELIVERY station_spawn_failed"));
                    return;
                }
            }
            Transport->SetActorLocation(
                Station->GetActorLocation() + FVector(0.0f, 0.0f, 40.0f));
            if (APlayerController* PC = World->GetFirstPlayerController())
            {
                if (ABHCharacter* Character = Cast<ABHCharacter>(PC->GetPawn()))
                {
                    IBHInteractable::Execute_Interact(Transport, Character);
                }
            }
            Transport->ExecuteLogisticsTransferForTesting();
            UE_LOG(LogTemp, Display,
                TEXT("BH_TEST_WATERCRAFT_DELIVERY id=%s remaining=%.1f"),
                *Transport->GetPersistenceID().ToString(),
                Transport->GetCargoSupply());
        }
    )
);
}
#endif

ABHFieldTransport::ABHFieldTransport()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bTickEvenWhenPaused = true;
    SetReplicates(true);
    SetReplicateMovement(true);
    SetCanBeDamaged(true);
    SetNetUpdateFrequency(10.0f);
    SetMinNetUpdateFrequency(2.0f);

    VehicleCollision = CreateDefaultSubobject<UBoxComponent>(
        TEXT("VehicleCollision")
    );
    SetRootComponent(VehicleCollision);
    VehicleCollision->SetBoxExtent(FVector(220.0f, 105.0f, 60.0f));
    VehicleCollision->SetCollisionProfileName(
        UCollisionProfile::BlockAllDynamic_ProfileName
    );

    static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(
        TEXT("/Engine/BasicShapes/Cube.Cube")
    );
    static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(
        TEXT("/Engine/BasicShapes/Cylinder.Cylinder")
    );

    ChassisMesh = CreateDefaultSubobject<UStaticMeshComponent>(
        TEXT("ChassisMesh")
    );
    ChassisMesh->SetupAttachment(VehicleCollision);
    ChassisMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ChassisMesh->SetRelativeScale3D(FVector(4.4f, 2.1f, 0.7f));

    CabMesh = CreateDefaultSubobject<UStaticMeshComponent>(
        TEXT("CabMesh")
    );
    CabMesh->SetupAttachment(VehicleCollision);
    CabMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    CabMesh->SetRelativeLocation(FVector(-55.0f, 0.0f, 72.0f));
    CabMesh->SetRelativeScale3D(FVector(1.8f, 2.0f, 0.9f));

    HoodMesh = CreateDefaultSubobject<UStaticMeshComponent>(
        TEXT("HoodMesh")
    );
    HoodMesh->SetupAttachment(VehicleCollision);
    HoodMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    HoodMesh->SetRelativeLocation(FVector(110.0f, 0.0f, 48.0f));
    HoodMesh->SetRelativeScale3D(FVector(1.8f, 1.9f, 0.35f));

    WatercraftHullMesh = CreateDefaultSubobject<UStaticMeshComponent>(
        TEXT("WatercraftHullMesh")
    );
    WatercraftHullMesh->SetupAttachment(VehicleCollision);
    WatercraftHullMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    WatercraftHullMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 12.0f));
    WatercraftHullMesh->SetRelativeScale3D(FVector(4.0f, 1.35f, 0.24f));
    WatercraftHullMesh->SetVisibility(false, true);

    WatercraftDeckMesh = CreateDefaultSubobject<UStaticMeshComponent>(
        TEXT("WatercraftDeckMesh"));
    WatercraftDeckMesh->SetupAttachment(VehicleCollision);
    WatercraftDeckMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    WatercraftDeckMesh->SetRelativeLocation(FVector(-20.0f, 0.0f, 32.0f));
    WatercraftDeckMesh->SetRelativeScale3D(FVector(2.1f, 1.05f, 0.12f));
    WatercraftDeckMesh->SetVisibility(false, true);

    WatercraftConsoleMesh = CreateDefaultSubobject<UStaticMeshComponent>(
        TEXT("WatercraftConsoleMesh"));
    WatercraftConsoleMesh->SetupAttachment(WatercraftDeckMesh);
    WatercraftConsoleMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    WatercraftConsoleMesh->SetRelativeLocation(FVector(-55.0f, 0.0f, 42.0f));
    WatercraftConsoleMesh->SetRelativeScale3D(FVector(0.55f, 0.7f, 0.5f));
    WatercraftConsoleMesh->SetVisibility(false, true);

    if (CubeFinder.Succeeded())
    {
        ChassisMesh->SetStaticMesh(CubeFinder.Object);
        CabMesh->SetStaticMesh(CubeFinder.Object);
        HoodMesh->SetStaticMesh(CubeFinder.Object);
        WatercraftHullMesh->SetStaticMesh(CubeFinder.Object);
        WatercraftDeckMesh->SetStaticMesh(CubeFinder.Object);
        WatercraftConsoleMesh->SetStaticMesh(CubeFinder.Object);
    }
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> WatercraftMaterialFinder(
        TEXT("/Game/BrokenHorizon/Environment/Materials/M_BH_WatercraftSurface.M_BH_WatercraftSurface"));
    if (WatercraftMaterialFinder.Succeeded())
    {
        WatercraftHullMesh->SetMaterial(0, WatercraftMaterialFinder.Object);
        WatercraftDeckMesh->SetMaterial(0, WatercraftMaterialFinder.Object);
        WatercraftConsoleMesh->SetMaterial(0, WatercraftMaterialFinder.Object);
    }

    const FVector WheelLocations[] = {
        FVector(140.0f, -112.0f, -42.0f),
        FVector(140.0f, 112.0f, -42.0f),
        FVector(-140.0f, -112.0f, -42.0f),
        FVector(-140.0f, 112.0f, -42.0f)
    };

    for (int32 WheelIndex = 0; WheelIndex < 4; ++WheelIndex)
    {
        UStaticMeshComponent* Wheel =
            CreateDefaultSubobject<UStaticMeshComponent>(
                *FString::Printf(
                    TEXT("Wheel%d"),
                    WheelIndex + 1
                )
            );
        Wheel->SetupAttachment(VehicleCollision);
        Wheel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Wheel->SetRelativeLocation(WheelLocations[WheelIndex]);
        Wheel->SetRelativeRotation(FRotator(90.0f, 0.0f, 0.0f));
        Wheel->SetRelativeScale3D(FVector(0.55f, 0.55f, 0.32f));

        if (CylinderFinder.Succeeded())
        {
            Wheel->SetStaticMesh(CylinderFinder.Object);
        }

        WheelMeshes.Add(Wheel);
    }

    CameraBoom = CreateDefaultSubobject<USpringArmComponent>(
        TEXT("CameraBoom")
    );
    CameraBoom->SetupAttachment(VehicleCollision);
    CameraBoom->SetRelativeLocation(FVector(0.0f, 0.0f, 135.0f));
    CameraBoom->TargetArmLength = 620.0f;
    CameraBoom->bUsePawnControlRotation = true;
    CameraBoom->bEnableCameraLag = true;
    CameraBoom->CameraLagSpeed = 8.0f;

    VehicleCamera = CreateDefaultSubobject<UCameraComponent>(
        TEXT("VehicleCamera")
    );
    VehicleCamera->SetupAttachment(
        CameraBoom,
        USpringArmComponent::SocketName
    );
    VehicleCamera->bUsePawnControlRotation = false;

    TransportLabel = CreateDefaultSubobject<UTextRenderComponent>(
        TEXT("TransportLabel")
    );
    TransportLabel->SetupAttachment(VehicleCollision);
    TransportLabel->SetRelativeLocation(
        FVector(0.0f, 0.0f, 190.0f)
    );
    TransportLabel->SetRelativeRotation(
        FRotator(0.0f, 90.0f, 0.0f)
    );
    TransportLabel->SetText(
        FText::FromString(TEXT("FIELD TRANSPORT"))
    );
    TransportLabel->SetTextRenderColor(
        FColor(245, 174, 48, 255)
    );
    TransportLabel->SetWorldSize(34.0f);
    TransportLabel->SetHorizontalAlignment(
        EHorizTextAligment::EHTA_Center
    );
    TransportLabel->SetCullDistance(18000.0f);

    bUseControllerRotationPitch = false;
    bUseControllerRotationYaw = false;
    bUseControllerRotationRoll = false;
}

float ABHFieldTransport::CalculateHullMobilityMultiplier(
    float HullFraction,
    float CriticalHullFraction,
    float MinimumMobilityMultiplier
)
{
    const float ClampedHullFraction = FMath::Clamp(
        HullFraction,
        0.0f,
        1.0f
    );
    const float ClampedCriticalFraction = FMath::Clamp(
        CriticalHullFraction,
        KINDA_SMALL_NUMBER,
        1.0f
    );
    const float ClampedMinimumMultiplier = FMath::Clamp(
        MinimumMobilityMultiplier,
        0.0f,
        1.0f
    );

    if (ClampedHullFraction >= ClampedCriticalFraction)
    {
        return 1.0f;
    }

    const float DamageAlpha = FMath::Clamp(
        1.0f -
            ClampedHullFraction / ClampedCriticalFraction,
        0.0f,
        1.0f
    );
    return FMath::Lerp(
        1.0f,
        ClampedMinimumMultiplier,
        DamageAlpha
    );
}

float ABHFieldTransport::CalculateHullFuelBurnMultiplier(
    float HullFraction,
    float CriticalHullFraction,
    float CriticalFuelBurnMultiplier
)
{
    const float ClampedHullFraction = FMath::Clamp(
        HullFraction,
        0.0f,
        1.0f
    );
    const float ClampedCriticalFraction = FMath::Clamp(
        CriticalHullFraction,
        KINDA_SMALL_NUMBER,
        1.0f
    );
    const float ClampedCriticalMultiplier = FMath::Max(
        1.0f,
        CriticalFuelBurnMultiplier
    );

    if (ClampedHullFraction >= ClampedCriticalFraction)
    {
        return 1.0f;
    }

    const float DamageAlpha = FMath::Clamp(
        1.0f -
            ClampedHullFraction / ClampedCriticalFraction,
        0.0f,
        1.0f
    );
    return FMath::Lerp(
        1.0f,
        ClampedCriticalMultiplier,
        DamageAlpha
    );
}

float ABHFieldTransport::CalculateCargoControlMultiplier(
    float CargoLoadFraction,
    float LoadedControlMultiplierAtCapacity
)
{
    const float SafeLoadFraction = FMath::Clamp(
        CargoLoadFraction,
        0.0f,
        1.0f
    );
    const float SafeAtCapacityMultiplier = FMath::Clamp(
        LoadedControlMultiplierAtCapacity,
        0.25f,
        1.0f
    );
    return FMath::Clamp(
        FMath::Lerp(
            1.0f,
            SafeAtCapacityMultiplier,
            SafeLoadFraction
        ),
        0.25f,
        1.0f
    );
}

float ABHFieldTransport::CalculateWaterSpeedMultiplier(
    bool bWaterborne,
    float ConfiguredMultiplier
)
{
    return bWaterborne
        ? FMath::Clamp(ConfiguredMultiplier, 0.1f, 1.0f)
        : 1.0f;
}

FString ABHFieldTransport::BuildCargoStatusLabel(
    float CargoSupply,
    float CargoCapacity,
    EBHWarConvoyCargoType CargoType,
    const FText& DestinationName
)
{
    const float SafeCargoSupply = FMath::Max(0.0f, CargoSupply);
    const float SafeCargoCapacity = FMath::Max(1.0f, CargoCapacity);

    if (SafeCargoSupply <= KINDA_SMALL_NUMBER)
    {
        return FString::Printf(
            TEXT("CARGO %.0f/%.0f"),
            SafeCargoSupply,
            SafeCargoCapacity
        );
    }

    const TCHAR* CargoLabel =
        CargoType == EBHWarConvoyCargoType::CivilianAid
            ? TEXT("AID")
            : TEXT("SUPPLY");
    const FString SafeDestination = DestinationName.IsEmpty()
        ? TEXT("DESTINATION PENDING")
        : DestinationName.ToString().ToUpper();

    return FString::Printf(
        TEXT("%s %.0f/%.0f > %s"),
        CargoLabel,
        SafeCargoSupply,
        SafeCargoCapacity,
        *SafeDestination
    );
}

FText ABHFieldTransport::BuildBoardingInteractionText(
    bool bWaterborne,
    float CargoSupply,
    EBHWarConvoyCargoType CargoType,
    const FText& DestinationName
)
{
    const FText ActionText = bWaterborne
        ? NSLOCTEXT(
            "BrokenHorizon",
            "BoardWaterborneTransportAction",
            "board waterborne cargo transport"
        )
        : NSLOCTEXT(
            "BrokenHorizon",
            "BoardLandTransportAction",
            "drive field transport"
        );

    if (FMath::Max(0.0f, CargoSupply) <= KINDA_SMALL_NUMBER)
    {
        return FText::Format(
            NSLOCTEXT(
                "BrokenHorizon",
                "EmptyFieldTransportInteraction",
                "Press [F] to {0}"
            ),
            ActionText
        );
    }

    const FText CargoTypeText =
        CargoType == EBHWarConvoyCargoType::CivilianAid
            ? NSLOCTEXT(
                "BrokenHorizon",
                "CivilianAidCargoInteractionLabel",
                "AID"
            )
            : NSLOCTEXT(
                "BrokenHorizon",
                "MilitarySupplyCargoInteractionLabel",
                "SUPPLY"
            );
    const FText SafeDestination = DestinationName.IsEmpty()
        ? NSLOCTEXT(
            "BrokenHorizon",
            "PendingTransportDestination",
            "DESTINATION PENDING"
        )
        : DestinationName;

    return FText::Format(
        NSLOCTEXT(
            "BrokenHorizon",
            "LoadedFieldTransportInteraction",
            "Press [F] to {0}\n{1} {2} // DELIVER TO {3}"
        ),
        ActionText,
        CargoTypeText,
        FText::AsNumber(FMath::RoundToInt(CargoSupply)),
        SafeDestination
    );
}

float ABHFieldTransport::CalculateCollisionDamage(
    float ImpactSpeed,
    float DamageSpeedThreshold,
    float DamagePer100CentimetersPerSecond,
    float MaximumImpactDamage
)
{
    const float ExcessSpeed = FMath::Max(
        0.0f,
        FMath::Abs(ImpactSpeed) - FMath::Max(0.0f, DamageSpeedThreshold)
    );
    const float Damage =
        ExcessSpeed / 100.0f *
        FMath::Max(0.0f, DamagePer100CentimetersPerSecond);
    return FMath::Clamp(
        Damage,
        0.0f,
        FMath::Max(0.0f, MaximumImpactDamage)
    );
}

void ABHFieldTransport::GetLifetimeReplicatedProps(
    TArray<FLifetimeProperty>& OutLifetimeProps
) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    // Reuse the server transform for the owner too. Preserve the native
    // push model, quantization and movement replication enable switch.
    RESET_REPLIFETIME_CONDITION_FAST(AActor, ReplicatedMovement, COND_None);
    DOREPLIFETIME(ABHFieldTransport, Occupant);
    DOREPLIFETIME_CONDITION(
        ABHFieldTransport,
        CurrentSpeed,
        COND_OwnerOnly
    );
    DOREPLIFETIME(ABHFieldTransport, CurrentFuel);
    DOREPLIFETIME(ABHFieldTransport, CurrentHull);
    DOREPLIFETIME(ABHFieldTransport, CurrentCargoSupply);
    DOREPLIFETIME(ABHFieldTransport, CargoSourceSectorID);
    DOREPLIFETIME(
        ABHFieldTransport,
        CargoDestinationSectorID
    );
    DOREPLIFETIME(ABHFieldTransport, CargoType);
}

void ABHFieldTransport::OnRep_ReplicatedMovement()
{
    Super::OnRep_ReplicatedMovement();

    // APawn applies non-physics movement only on simulated proxies. Our
    // driver sends controls to the server and never predicts a transform.
    if (GetLocalRole() == ROLE_AutonomousProxy && IsReplicatingMovement() &&
        !GetReplicatedMovement().bRepPhysics && IsValid(VehicleCollision) &&
        !VehicleCollision->GetAttachParent() && !VehicleCollision->IsSimulatingPhysics())
    {
        AActor::PostNetReceiveLocationAndRotation();
    }
}

bool ABHFieldTransport::IsFirstLightBoat() const
{
    return bWaterborneTransport && PersistenceID == TEXT("FirstLightWatercraft01") &&
        ActorHasTag(TEXT("BH_Auto_FirstLight_Water"));
}

void ABHFieldTransport::PrepareFirstLightBoat()
{
    FTransform Pose = GetActorTransform();
    if (BHFirstLight::Landing::RepairLegacyPose(Pose))
    {
        SetActorTransform(Pose, false, nullptr, ETeleportType::TeleportPhysics);
    }
    // Keep the interaction and movement envelope the same with or without
    // local art. The road vehicle is wider than the launch.
    VehicleCollision->SetBoxExtent({220, 66, 52});
    // Retain the condition and payload multipliers after capping the truck
    // defaults. A full launch cruises at about 3.1 m/s on calm water.
    MaximumForwardSpeed = FMath::Min(MaximumForwardSpeed, 480.0f);
    MaximumReverseSpeed = FMath::Min(MaximumReverseSpeed, 290.0f);
    BoostForwardSpeed = FMath::Min(BoostForwardSpeed, 660.0f);
    MaximumSafeExitSpeed = FMath::Min(MaximumSafeExitSpeed, 60.0f);
    SetNetUpdateFrequency(30.0f);

    CameraBoom->bUsePawnControlRotation = false;
    CameraBoom->bEnableCameraLag = false;
    CameraBoom->TargetArmLength = 0.0f;
    CameraBoom->SetRelativeLocationAndRotation({-85, 0, 116}, FRotator(-9, 0, 0));
    for (auto* Part : {ChassisMesh.Get(), CabMesh.Get(), HoodMesh.Get()})
    {
        if (IsValid(Part)) { Part->SetVisibility(false); }
    }
    for (const auto& Wheel : WheelMeshes)
    {
        if (IsValid(Wheel)) { Wheel->SetVisibility(false); }
    }
    bFittedCargo = BHFirstLight::FitBoat(*WatercraftHullMesh, *WatercraftDeckMesh, *WatercraftConsoleMesh);
    if (IsValid(TransportLabel)) { TransportLabel->SetHiddenInGame(true); }
}

void ABHFieldTransport::BeginPlay()
{
    Super::BeginPlay();

    if (IsValid(WatercraftHullMesh))
    {
        WatercraftHullMesh->SetVisibility(bWaterborneTransport, true);
    }
    if (IsValid(WatercraftDeckMesh))
    {
        WatercraftDeckMesh->SetVisibility(bWaterborneTransport, true);
    }
    if (IsValid(WatercraftConsoleMesh))
    {
        WatercraftConsoleMesh->SetVisibility(bWaterborneTransport, true);
    }
    if (bWaterborneTransport)
    {
        if (IsFirstLightBoat()) { PrepareFirstLightBoat(); }
        UE_LOG(
            LogTemp,
            Display,
            TEXT(
                "BH_WATERCRAFT_PRESENTATION id=%s hull=%d deck=%d console=%d"
            ),
            *PersistenceID.ToString(),
            IsValid(WatercraftHullMesh) ? 1 : 0,
            IsValid(WatercraftDeckMesh) ? 1 : 0,
            IsValid(WatercraftConsoleMesh) ? 1 : 0
        );
        UE_LOG(
            LogTemp,
            Display,
            TEXT(
                "BH_WATERCRAFT_CARGO_STATE id=%s source=%s destination=%s "
                "supply=%.1f"
            ),
            *PersistenceID.ToString(),
            *CargoSourceSectorID.ToString(),
            *CargoDestinationSectorID.ToString(),
            CurrentCargoSupply
        );
    }
    CurrentFuel = FMath::Clamp(
        CurrentFuel,
        0.0f,
        FMath::Max(1.0f, MaximumFuel)
    );
    CurrentHull = FMath::Clamp(
        CurrentHull,
        0.0f,
        FMath::Max(1.0f, MaximumHull)
    );
    CurrentCargoSupply = FMath::Clamp(
        CurrentCargoSupply,
        0.0f,
        FMath::Max(1.0f, MaximumCargoSupply)
    );

    if (CurrentCargoSupply <= KINDA_SMALL_NUMBER)
    {
        CargoSourceSectorID = NAME_None;
        CargoDestinationSectorID = NAME_None;
        CargoType = EBHWarConvoyCargoType::MilitarySupply;
    }

    UpdateTransportLabel();
    if (bWaterborneTransport)
    {
        UpdateWaterPosition(1.0f);
    }
    else
    {
        UpdateGroundPosition(1.0f);
    }
}

void ABHFieldTransport::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    if (IsLocallyControlled())
    {
        UpdateDriverInput(DeltaTime);
    }

    if (!HasAuthority())
    {
        return;
    }

    if (!IsLocallyControlled())
    {
        DriverInputStaleSeconds += DeltaTime;

        if (DriverInputStaleSeconds > 0.35f)
        {
            ThrottleInput = 0.0f;
            SteeringInput = 0.0f;
            bBrakeInput = false;
            bBoostInput = false;
        }
    }

    UpdateMovement(DeltaTime);
    if (bWaterborneTransport)
    {
        UpdateWaterPosition(DeltaTime);
    }
    else
    {
        UpdateGroundPosition(DeltaTime);
    }
}

float ABHFieldTransport::CalculatePassengerDamage(
    float VehicleDamage,
    float CrewFraction,
    float PassengerMultiplier
)
{
    return FMath::Max(0.0f, VehicleDamage) *
        FMath::Clamp(CrewFraction, 0.0f, 1.0f) *
        FMath::Clamp(PassengerMultiplier, 0.0f, 1.0f);
}

bool ABHFieldTransport::ShouldRestoreFieldSquadPassengers(
    bool bRestoreDriver,
    bool bHasExplicitPassengerState,
    bool bSavedFieldSquadEmbarked,
    FName SavedFieldSquadTransportID,
    FName CandidateTransportID
)
{
    if (!bRestoreDriver)
    {
        return false;
    }

    if (!bHasExplicitPassengerState)
    {
        return true;
    }

    return
        bSavedFieldSquadEmbarked &&
        !SavedFieldSquadTransportID.IsNone() &&
        SavedFieldSquadTransportID == CandidateTransportID;
}

float ABHFieldTransport::TakeDamage(
    float DamageAmount,
    FDamageEvent const& DamageEvent,
    AController* EventInstigator,
    AActor* DamageCauser
)
{
    if (!HasAuthority() ||
        DamageAmount <= 0.0f ||
        CurrentHull <= 0.0f)
    {
        return 0.0f;
    }

    CurrentHull = FMath::Max(0.0f, CurrentHull - DamageAmount);
    UpdateTransportLabel();
    ForceNetUpdate();

    if (CurrentHull <= 0.0f)
    {
        CurrentSpeed = 0.0f;
        ThrottleInput = 0.0f;
        bBoostInput = false;

        if (!bHullDisabledWarningIssued)
        {
            bHullDisabledWarningIssued = true;
            NotifyDriver(
                TEXT(
                    "FIELD TRANSPORT DISABLED // "
                    "REPAIR AT A FRIENDLY RESUPPLY POINT"
                )
            );
        }
    }

    const float CrewDamage = DamageAmount * FMath::Clamp(
        CrewDamageFraction,
        0.0f,
        1.0f
    );

    if (IsValid(Occupant) && CrewDamage > 0.0f)
    {
        ABHCharacter* Driver = Occupant;
        // Driver death can synchronously disembark the squad and clear Occupant.
        // Passengers must receive this hit while they are still aboard.
        Driver->ApplyFieldSquadTransportDamage(
            CalculatePassengerDamage(
                DamageAmount,
                CrewDamageFraction,
                PassengerDamageMultiplier
            ),
            DamageEvent,
            EventInstigator,
            DamageCauser
        );
        if (IsValid(Driver))
        {
            Driver->TakeDamage(
                CrewDamage,
                DamageEvent,
                EventInstigator,
                DamageCauser
            );
        }
    }

    return DamageAmount;
}

FName ABHFieldTransport::GetPersistenceID() const
{
    return PersistenceID;
}

#if !UE_BUILD_SHIPPING
void ABHFieldTransport::SetPersistenceIDForTesting(FName InPersistenceID)
{
    PersistenceID = InPersistenceID;
}
#endif

ABHCharacter* ABHFieldTransport::GetOccupant() const
{
    return Occupant;
}

void ABHFieldTransport::ExecuteLogisticsTransferForTesting()
{
    TryTransferFieldLogistics();
}

#if !UE_BUILD_SHIPPING
void ABHFieldTransport::ExecuteCivilianAidTransferForTesting()
{
    TryTransferCivilianAid();
}
#endif

void ABHFieldTransport::ForceExitOccupantForRespawn(
    ABHCharacter* Character
)
{
    if (!HasAuthority() || !IsValid(Character) || Occupant != Character)
    {
        return;
    }

    APlayerController* PlayerController = Cast<APlayerController>(GetController());
    FVector ExitLocation = GetActorLocation() + FVector(0.0f, 0.0f, 150.0f);
    FRotator ExitRotation(0.0f, GetActorRotation().Yaw, 0.0f);
    Character->SetActorEnableCollision(true);
    // A casualty must regain ownership even when ordinary disembarkation is
    // obstructed. Keep the existing travel handoff position as the fallback.
    FindSafeExitLocation(Character, ExitLocation, ExitRotation);
    Character->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
    Character->SetActorLocation(ExitLocation, false, nullptr, ETeleportType::TeleportPhysics);
    Character->SetActorRotation(ExitRotation);
    Character->SetActorHiddenInGame(false);
    Character->DisembarkFieldSquadTransport(this);
    Occupant = nullptr;
    SetOwner(nullptr);
    CurrentSpeed = 0.0f;
    ThrottleInput = 0.0f;
    SteeringInput = 0.0f;
    bBrakeInput = false;
    bBoostInput = false;
    bExitInputArmed = false;
    DriverInputStaleSeconds = 0.0f;
    if (IsValid(PlayerController))
    {
        PlayerController->Possess(Character);
    }
    Character->ForceNetUpdate();
    ForceNetUpdate();
}

void ABHFieldTransport::PrepareOccupantForServerTravel(
    ABHCharacter* Character
)
{
    if (!HasAuthority() ||
        !IsValid(Character) ||
        Occupant != Character)
    {
        return;
    }

    APlayerController* PlayerController =
        Cast<APlayerController>(GetController());

    if (!IsValid(PlayerController))
    {
        return;
    }

    Character->DisembarkFieldSquadTransport(this);
    Character->DetachFromActor(
        FDetachmentTransformRules::KeepWorldTransform
    );
    Character->SetActorLocation(
        GetActorLocation() + FVector(0.0f, 0.0f, 150.0f),
        false,
        nullptr,
        ETeleportType::TeleportPhysics
    );
    Character->SetActorRotation(GetActorRotation());
    Character->SetActorEnableCollision(true);
    Character->SetActorHiddenInGame(false);
    PlayerController->Possess(Character);
    SetOwner(nullptr);
    Occupant = nullptr;
    ForceNetUpdate();

    UE_LOG(
        LogTemp,
        Display,
        TEXT(
            "BH_FIELD_TRANSPORT_TRAVEL_HANDOFF transport=%s "
            "driver=%s"
        ),
        *GetName(),
        *GetNameSafe(Character)
    );
}

float ABHFieldTransport::GetFuelPercentage() const
{
    return FMath::Clamp(
        CurrentFuel / FMath::Max(1.0f, MaximumFuel),
        0.0f,
        1.0f
    );
}

float ABHFieldTransport::GetHullPercentage() const
{
    return FMath::Clamp(
        CurrentHull / FMath::Max(1.0f, MaximumHull),
        0.0f,
        1.0f
    );
}

float ABHFieldTransport::GetMobilityPercentage() const
{
    return CurrentHull <= KINDA_SMALL_NUMBER
        ? 0.0f
        : GetHullMobilityMultiplier();
}

float ABHFieldTransport::GetSpeedKPH() const
{
    return FMath::Abs(CurrentSpeed) * 0.036f;
}

float ABHFieldTransport::GetEstimatedRangeKilometers() const
{
    return CurrentFuel /
        (
            FMath::Max(0.01f, FuelBurnPerKilometer) *
            GetCargoFuelBurnMultiplier()
        );
}

float ABHFieldTransport::GetEstimatedTravelMinutes(
    float DistanceCentimeters
) const
{
    const float DistanceKilometers =
        FMath::Max(0.0f, DistanceCentimeters) / 100000.0f;
    const float ConservativeCruiseSpeedKPH =
        FMath::Max(
            1.0f,
            MaximumForwardSpeed * 0.036f * 0.70f
        ) * GetCargoSpeedMultiplier();

    return (DistanceKilometers / ConservativeCruiseSpeedKPH) *
        60.0f;
}

float ABHFieldTransport::GetCargoLoadFraction() const
{
    return FMath::Clamp(
        CurrentCargoSupply /
            FMath::Max(1.0f, MaximumCargoSupply),
        0.0f,
        1.0f
    );
}

float ABHFieldTransport::GetCargoSpeedMultiplier() const
{
    return FMath::Clamp(
        FMath::Lerp(
            1.0f,
            LoadedSpeedMultiplierAtCapacity,
            GetCargoLoadFraction()
        ),
        0.1f,
        1.0f
    );
}

float ABHFieldTransport::GetCargoControlMultiplier() const
{
    return CalculateCargoControlMultiplier(
        GetCargoLoadFraction(),
        LoadedControlMultiplierAtCapacity
    );
}

float ABHFieldTransport::GetCargoFuelBurnMultiplier() const
{
    return FMath::Max(
        1.0f,
        FMath::Lerp(
            1.0f,
            LoadedFuelBurnMultiplierAtCapacity,
            GetCargoLoadFraction()
        )
    );
}

bool ABHFieldTransport::NeedsService() const
{
    return GetFuelPercentage() < 0.999f ||
        GetHullPercentage() < 0.999f;
}

bool ABHFieldTransport::IsImmobilized() const
{
    return CurrentFuel <= KINDA_SMALL_NUMBER ||
        CurrentHull <= KINDA_SMALL_NUMBER;
}

float ABHFieldTransport::GetCargoSupply() const
{
    return FMath::Max(0.0f, CurrentCargoSupply);
}

float ABHFieldTransport::GetCargoCapacity() const
{
    return FMath::Max(1.0f, MaximumCargoSupply);
}

FName ABHFieldTransport::GetCargoSourceSectorID() const
{
    return CargoSourceSectorID;
}

FName ABHFieldTransport::GetCargoDestinationSectorID() const
{
    return CargoDestinationSectorID;
}

EBHWarConvoyCargoType ABHFieldTransport::GetCargoType() const
{
    return CargoType;
}

FName ABHFieldTransport::RefreshMilitaryCargoDestination()
{
    if (!HasAuthority())
    {
        return CargoDestinationSectorID;
    }

    if (CurrentCargoSupply <= KINDA_SMALL_NUMBER ||
        CargoType != EBHWarConvoyCargoType::MilitarySupply)
    {
        return CargoDestinationSectorID;
    }

    UGameInstance* GameInstance = GetGameInstance();
    UBHWarSubsystem* WarSubsystem = IsValid(GameInstance)
        ? GameInstance->GetSubsystem<UBHWarSubsystem>()
        : nullptr;

    if (!IsValid(WarSubsystem))
    {
        return CargoDestinationSectorID;
    }

    // First Light's launch cannot use the land-route fallback. Reading the
    // HUD while the depot is hostile or full must not rewrite its manifest.
    if (IsFirstLightBoat() && CargoSourceSectorID == TEXT("WesternFOB") &&
        CargoDestinationSectorID == TEXT("EasternDepot"))
    {
        return CargoDestinationSectorID;
    }

    const bool bPinnedDestinationCanReceive =
        !CargoDestinationSectorID.IsNone() &&
        CargoDestinationSectorID != CargoSourceSectorID &&
        WarSubsystem->GetFieldLogisticsDeliveryCapacity(
            CargoDestinationSectorID
        ) > KINDA_SMALL_NUMBER;

    if (!bPinnedDestinationCanReceive)
    {
        const FName PreviousDestination =
            CargoDestinationSectorID;
        CargoDestinationSectorID =
            WarSubsystem->GetRecommendedFieldLogisticsDestination(
                CargoSourceSectorID
            );

        if (CargoDestinationSectorID != PreviousDestination)
        {
            ForceNetUpdate();
        }
    }

    return CargoDestinationSectorID;
}

FName ABHFieldTransport::RefreshCivilianAidDestination()
{
    if (!HasAuthority())
    {
        return CargoDestinationSectorID;
    }

    if (CurrentCargoSupply <= KINDA_SMALL_NUMBER ||
        CargoType != EBHWarConvoyCargoType::CivilianAid)
    {
        return CargoDestinationSectorID;
    }

    UGameInstance* GameInstance = GetGameInstance();
    UBHWarSubsystem* WarSubsystem = IsValid(GameInstance)
        ? GameInstance->GetSubsystem<UBHWarSubsystem>()
        : nullptr;

    if (!IsValid(WarSubsystem))
    {
        return CargoDestinationSectorID;
    }

    const FName PreviousDestination = CargoDestinationSectorID;
    CargoDestinationSectorID =
        WarSubsystem->
            GetRecommendedInTransitCivilianAidDestination(
                CargoSourceSectorID,
                CargoDestinationSectorID
            );

    if (CargoDestinationSectorID != PreviousDestination)
    {
        ForceNetUpdate();
    }

    return CargoDestinationSectorID;
}

float ABHFieldTransport::LoadRecoveredMilitarySupply(
    float AvailableSupply,
    FName RecoverySourceSectorID
)
{
    if (!HasAuthority())
    {
        return 0.0f;
    }

    const float SafeAvailableSupply =
        FMath::Max(0.0f, AvailableSupply);

    if (SafeAvailableSupply <= KINDA_SMALL_NUMBER ||
        (
            CurrentCargoSupply > KINDA_SMALL_NUMBER &&
            CargoType == EBHWarConvoyCargoType::CivilianAid
        ))
    {
        return 0.0f;
    }

    const float RemainingCapacity = FMath::Max(
        0.0f,
        GetCargoCapacity() - CurrentCargoSupply
    );
    const float LoadedSupply = FMath::Min(
        SafeAvailableSupply,
        RemainingCapacity
    );

    if (LoadedSupply <= KINDA_SMALL_NUMBER)
    {
        return 0.0f;
    }

    const bool bWasEmpty =
        CurrentCargoSupply <= KINDA_SMALL_NUMBER;
    CurrentCargoSupply += LoadedSupply;
    CargoType = EBHWarConvoyCargoType::MilitarySupply;
    CargoDestinationSectorID = NAME_None;

    if (bWasEmpty)
    {
        CargoSourceSectorID = RecoverySourceSectorID;
    }

    RefreshMilitaryCargoDestination();
    UpdateTransportLabel();
    ForceNetUpdate();

    UE_LOG(
        LogTemp,
        Display,
        TEXT(
            "BH_FIELD_TRANSPORT_SALVAGE_LOADED id=%s "
            "source=%s amount=%.1f cargo=%.1f"
        ),
        *PersistenceID.ToString(),
        *RecoverySourceSectorID.ToString(),
        LoadedSupply,
        CurrentCargoSupply
    );
    return LoadedSupply;
}

void ABHFieldTransport::ConfigureAuthoredCargo(
    float Supply,
    FName SourceSectorID,
    FName DestinationSectorID
)
{
    CurrentCargoSupply = FMath::Clamp(
        Supply,
        0.0f,
        GetCargoCapacity()
    );
    CargoSourceSectorID =
        CurrentCargoSupply > KINDA_SMALL_NUMBER
            ? SourceSectorID
            : NAME_None;
    CargoDestinationSectorID =
        CurrentCargoSupply > KINDA_SMALL_NUMBER
            ? DestinationSectorID
            : NAME_None;
    CargoType = EBHWarConvoyCargoType::MilitarySupply;
    OnRep_TransportState();
}

bool ABHFieldTransport::ServiceVehicle()
{
    if (!HasAuthority())
    {
        return false;
    }

    const bool bChanged = NeedsService();
    CurrentFuel = FMath::Max(1.0f, MaximumFuel);
    CurrentHull = FMath::Max(1.0f, MaximumHull);
    CurrentSpeed = 0.0f;
    bLowFuelWarningIssued = false;
    bCriticalFuelWarningIssued = false;
    bOutOfFuelWarningIssued = false;
    bHullDisabledWarningIssued = false;
    UpdateTransportLabel();
    ForceNetUpdate();
    return bChanged;
}

bool ABHFieldTransport::RecoverAndService(
    const FTransform& RecoveryTransform
)
{
    if (!HasAuthority() || IsValid(Occupant))
    {
        return false;
    }

    SetActorTransform(
        RecoveryTransform,
        false,
        nullptr,
        ETeleportType::TeleportPhysics
    );
    ServiceVehicle();
    bWaterborneTransport
        ? UpdateWaterPosition(1.0f)
        : UpdateGroundPosition(1.0f);
    ForceNetUpdate();

    UE_LOG(
        LogTemp,
        Display,
        TEXT(
            "BH_FIELD_TRANSPORT_RECOVERED id=%s location=%s"
        ),
        *PersistenceID.ToString(),
        *GetActorLocation().ToCompactString()
    );
    return true;
}

void ABHFieldTransport::RestorePersistentState(
    const FTransform& SavedTransform,
    ABHCharacter* PlayerCharacter,
    bool bRestoreDriver,
    float SavedFuelFraction,
    float SavedHullFraction,
    float SavedCargoSupply,
    FName SavedCargoSourceSectorID,
    FName SavedCargoDestinationSectorID,
    EBHWarConvoyCargoType SavedCargoType,
    bool bRestoreFieldSquadPassengers,
    bool bUseSavedFieldSquadPassengerManifest
)
{
    if (!HasAuthority())
    {
        return;
    }

    FTransform Pose = SavedTransform;
    if (IsFirstLightBoat()) { BHFirstLight::Landing::RepairLegacyPose(Pose); }
    SetActorTransform(
        Pose,
        false,
        nullptr,
        ETeleportType::TeleportPhysics
    );
    CurrentSpeed = 0.0f;
    ThrottleInput = 0.0f;
    SteeringInput = 0.0f;
    bBrakeInput = false;
    bBoostInput = false;
    CurrentFuel = FMath::Clamp(
        SavedFuelFraction,
        0.0f,
        1.0f
    ) * FMath::Max(1.0f, MaximumFuel);
    CurrentHull = FMath::Clamp(
        SavedHullFraction,
        0.0f,
        1.0f
    ) * FMath::Max(1.0f, MaximumHull);
    CurrentCargoSupply = FMath::Clamp(
        SavedCargoSupply,
        0.0f,
        FMath::Max(1.0f, MaximumCargoSupply)
    );
    CargoSourceSectorID =
        CurrentCargoSupply > KINDA_SMALL_NUMBER
            ? SavedCargoSourceSectorID
            : NAME_None;
    CargoDestinationSectorID =
        CurrentCargoSupply > KINDA_SMALL_NUMBER
            ? SavedCargoDestinationSectorID
            : NAME_None;
    CargoType =
        CurrentCargoSupply > KINDA_SMALL_NUMBER
            ? SavedCargoType
            : EBHWarConvoyCargoType::MilitarySupply;
    RefreshMilitaryCargoDestination();
    RefreshCivilianAidDestination();
    bLowFuelWarningIssued = GetFuelPercentage() <= 0.25f;
    bCriticalFuelWarningIssued = GetFuelPercentage() <= 0.10f;
    bOutOfFuelWarningIssued = CurrentFuel <= KINDA_SMALL_NUMBER;
    bHullDisabledWarningIssued = CurrentHull <= KINDA_SMALL_NUMBER;
    UpdateTransportLabel();
    bWaterborneTransport
        ? UpdateWaterPosition(1.0f)
        : UpdateGroundPosition(1.0f);
    ForceNetUpdate();

    if (bRestoreDriver &&
        IsValid(PlayerCharacter) &&
        !IsValid(Occupant))
    {
        EnterVehicle(
            PlayerCharacter,
            bRestoreFieldSquadPassengers,
            bUseSavedFieldSquadPassengerManifest
        );
    }
}

void ABHFieldTransport::Interact_Implementation(
    AActor* InteractingActor
)
{
    if (!HasAuthority() || IsValid(Occupant))
    {
        return;
    }

    EnterVehicle(Cast<ABHCharacter>(InteractingActor));
}

FText ABHFieldTransport::GetInteractionText_Implementation() const
{
    if (IsValid(Occupant))
    {
        return FText::FromString(TEXT("Field transport occupied"));
    }

    FText DestinationName = FText::GetEmpty();
    if (GetCargoSupply() > KINDA_SMALL_NUMBER &&
        !CargoDestinationSectorID.IsNone())
    {
        const UGameInstance* GameInstance = GetGameInstance();
        const UBHWarSubsystem* WarSubsystem = IsValid(GameInstance)
            ? GameInstance->GetSubsystem<UBHWarSubsystem>()
            : nullptr;
        if (IsValid(WarSubsystem))
        {
            DestinationName = WarSubsystem->GetSectorState(
                CargoDestinationSectorID
            ).DisplayName;
        }

        if (DestinationName.IsEmpty())
        {
            DestinationName = FText::FromName(
                CargoDestinationSectorID
            );
        }
    }

    return BuildBoardingInteractionText(
        IsWaterborne(),
        GetCargoSupply(),
        CargoType,
        DestinationName
    );
}

void ABHFieldTransport::EnterVehicle(
    ABHCharacter* Character,
    bool bBoardFieldSquad,
    bool bUseSavedFieldSquadPassengerManifest
)
{
    if (!IsValid(Character))
    {
        return;
    }

    APlayerController* PlayerController =
        Cast<APlayerController>(Character->GetController());

    if (!IsValid(PlayerController))
    {
        return;
    }

    Occupant = Character;
    ForceNetUpdate();
    bExitInputArmed = false;
    DriverInputStaleSeconds = 0.0f;
    // Disabling collision alone leaves a simulated driver falling through
    // the seat. Replicate MOVE_None until possession restarts the character.
    if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
    {
        Movement->DisableMovement();
    }
    Character->SetActorEnableCollision(false);
    Character->SetActorHiddenInGame(true);
    Character->AttachToActor(
        this,
        FAttachmentTransformRules::KeepWorldTransform
    );
    Character->SetActorRelativeLocation(
        FVector(-55.0f, 0.0f, 55.0f)
    );
    const int32 FireteamPassengers =
        bBoardFieldSquad
            ? Character->BoardFieldSquadTransport(
                this,
                bUseSavedFieldSquadPassengerManifest
            )
            : 0;
    SetOwner(PlayerController);
    PlayerController->Possess(this);
    ClientActivateDriverControls();
    PlayerController->SetControlRotation(
        GetActorRotation() + FRotator(-10.0f, 0.0f, 0.0f)
    );
    PlayerController->ClientMessage(
        *FString::Printf(
            TEXT(
                "FIELD TRANSPORT // FUEL %.0f%% // HULL %.0f%% "
                "// CARGO %.0f/%.0f "
                "// WASD DRIVE // SHIFT BOOST // SPACE BRAKE "
                "// FIRETEAM %d ABOARD "
                "// X LOGISTICS // V CIVILIAN AID "
                "// F OR E EXIT "
                "// M COMMAND // ESC PAUSE"
            ),
            GetFuelPercentage() * 100.0f,
            GetHullPercentage() * 100.0f,
            GetCargoSupply(),
            GetCargoCapacity(),
            FireteamPassengers
        )
    );

    UE_LOG(
        LogTemp,
        Display,
        TEXT(
            "BH_FIELD_TRANSPORT_DRIVER_ENTERED transport=%s "
            "driver=%s local=%d authority=%d fuel=%.1f hull=%.1f"
        ),
        *GetName(),
        *Character->GetName(),
        IsLocallyControlled() ? 1 : 0,
        HasAuthority() ? 1 : 0,
        CurrentFuel,
        CurrentHull
    );
}

void ABHFieldTransport::ExitVehicle()
{
    APlayerController* PlayerController =
        Cast<APlayerController>(GetController());
    ABHCharacter* Character = Occupant;

    if (!IsValid(PlayerController) || !IsValid(Character))
    {
        return;
    }

    FVector ExitLocation = FVector::ZeroVector;
    FRotator ExitRotation = FRotator::ZeroRotator;
    Character->SetActorEnableCollision(true);

    if (!FindSafeExitLocation(
            Character,
            ExitLocation,
            ExitRotation))
    {
        Character->SetActorEnableCollision(false);
        NotifyDriver(IsFirstLightBoat()
            ? TEXT("NO SAFE LANDING // PULL ALONGSIDE A CLEAR BANK")
            : TEXT("EXIT BLOCKED // MOVE THE VEHICLE CLEAR OF OBSTRUCTIONS"));
        return;
    }

    Character->DetachFromActor(
        FDetachmentTransformRules::KeepWorldTransform
    );
    Character->SetActorLocation(
        ExitLocation,
        false,
        nullptr,
        ETeleportType::TeleportPhysics
    );
    Character->SetActorRotation(ExitRotation);
    Character->SetActorHiddenInGame(false);
    Character->DisembarkFieldSquadTransport(this);
    Occupant = nullptr;
    SetOwner(nullptr);
    ForceNetUpdate();
    PlayerController->Possess(Character);
    bExitInputArmed = false;
    ThrottleInput = 0.0f;
    SteeringInput = 0.0f;
    bBrakeInput = false;
    bBoostInput = false;
    DriverInputStaleSeconds = 0.0f;
}

bool ABHFieldTransport::FindSafeExitLocation(
    ABHCharacter* Character,
    FVector& OutExitLocation,
    FRotator& OutExitRotation
) const
{
    UWorld* World = GetWorld();

    if (!IsValid(World) || !IsValid(Character))
    {
        return false;
    }

    const FVector Origin =
        GetActorLocation() + FVector(0.0f, 0.0f, 80.0f);
    const FVector Forward = GetActorForwardVector();
    const FVector Right = GetActorRightVector();
    const TArray<FVector> ExitOffsets = {
        Right * 285.0f,
        Right * -285.0f,
        Forward * -340.0f,
        Forward * 340.0f,
        (Right * 250.0f) + (Forward * -250.0f),
        (Right * -250.0f) + (Forward * -250.0f)
    };
    const FRotator CandidateRotation(
        0.0f,
        GetActorRotation().Yaw,
        0.0f
    );

    for (const FVector& Offset : ExitOffsets)
    {
        FVector CandidateLocation = Origin + Offset;

        if (IsFirstLightBoat())
        {
            // FindTeleportSpot alone accepts an empty capsule over open water.
            // Trace the floor and check the whole capsule before leaving the boat.
            const UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
            if (!IsValid(Capsule)) { return false; }
            FCollisionQueryParams Query(SCENE_QUERY_STAT(BHFirstLightLanding), false, Character);
            Query.AddIgnoredActor(this);
            FHitResult Floor;
            if (!World->LineTraceSingleByChannel(Floor, CandidateLocation + FVector(0, 0, 150),
                    CandidateLocation - FVector(0, 0, 110), ECC_Visibility, Query) ||
                Floor.ImpactNormal.Z < 0.9) { continue; }
            const FVector Point = Floor.ImpactPoint;
            const double Radius = Capsule->GetScaledCapsuleRadius();
            const bool bWest = Point.X <= 8700 - Radius && FMath::Abs(Point.Z) < 10;
            const bool bEast = Point.X >= 12350 + Radius && Point.X <= 13050 - Radius &&
                FMath::Abs(Point.Y - 300) <= 500 - Radius && FMath::Abs(Point.Z - 120) < 2;
            if (!bWest && !bEast) { continue; }
            CandidateLocation = Point + FVector(0, 0, Capsule->GetScaledCapsuleHalfHeight() + 2);
            if (World->OverlapBlockingTestByChannel(CandidateLocation, FQuat::Identity, ECC_Pawn,
                Capsule->GetCollisionShape(), Query)) { continue; }
            OutExitLocation = CandidateLocation;
            OutExitRotation = CandidateRotation;
            return true;
        }

        if (World->FindTeleportSpot(
                Character,
                CandidateLocation,
                CandidateRotation))
        {
            OutExitLocation = CandidateLocation;
            OutExitRotation = CandidateRotation;
            return true;
        }
    }

    return false;
}

void ABHFieldTransport::UpdateDriverInput(float DeltaTime)
{
    (void)DeltaTime;
    ThrottleInput = 0.0f;
    SteeringInput = 0.0f;
    bBrakeInput = false;
    bBoostInput = false;

    APlayerController* PlayerController =
        Cast<APlayerController>(GetController());

    if (!IsValid(PlayerController) || !IsValid(Occupant))
    {
        return;
    }

    if (PlayerController->WasInputKeyJustPressed(EKeys::Escape))
    {
        Occupant->TogglePauseMenu();
        return;
    }

    if (PlayerController->WasInputKeyJustPressed(EKeys::M))
    {
        Occupant->ToggleWarMap();
        return;
    }

    if (PlayerController->WasInputKeyJustPressed(EKeys::X))
    {
        if (HasAuthority())
        {
            TryTransferFieldLogistics();
        }
        else
        {
            ServerRequestFieldLogisticsTransfer();
        }
        return;
    }

    if (PlayerController->WasInputKeyJustPressed(EKeys::V))
    {
        if (HasAuthority())
        {
            TryTransferCivilianAid();
        }
        else
        {
            ServerRequestCivilianAidTransfer();
        }
        return;
    }

    if (PlayerController->IsMoveInputIgnored() ||
        PlayerController->IsLookInputIgnored())
    {
        return;
    }

    if (IsFirstLightBoat())
    {
        float MouseX = 0, MouseY = 0;
        PlayerController->GetInputMouseDelta(MouseX, MouseY);
        if (MouseX != 0 || MouseY != 0)
        {
            const auto* Settings = GetGameInstance() ?
                GetGameInstance()->GetSubsystem<UBHUserSettingsSubsystem>() : nullptr;
            const FVector2D Look = UBHUserSettingsSubsystem::CalculateLookInput(
                {MouseX, MouseY}, Settings ? Settings->GetHorizontalLookSensitivity() : 1.0f,
                Settings ? Settings->GetVerticalLookSensitivity() : 1.0f, 1.0f, false,
                Settings && Settings->IsVerticalLookInverted());
            const FRotator View = CameraBoom->GetRelativeRotation();
            CameraBoom->SetRelativeRotation(FRotator(
                FMath::Clamp(View.Pitch + Look.Y, -69.0, 65.0),
                FMath::Clamp(View.Yaw + Look.X, -154.0, 154.0), 0));
        }
    }

    ThrottleInput +=
        PlayerController->IsInputKeyDown(EKeys::W) ? 1.0f : 0.0f;
    ThrottleInput -=
        PlayerController->IsInputKeyDown(EKeys::S) ? 1.0f : 0.0f;
    SteeringInput +=
        PlayerController->IsInputKeyDown(EKeys::D) ? 1.0f : 0.0f;
    SteeringInput -=
        PlayerController->IsInputKeyDown(EKeys::A) ? 1.0f : 0.0f;
    bBrakeInput =
        PlayerController->IsInputKeyDown(EKeys::SpaceBar);
    bBoostInput =
        PlayerController->IsInputKeyDown(EKeys::LeftShift);

    float MouseX = 0.0f;
    float MouseY = 0.0f;
    PlayerController->GetInputMouseDelta(MouseX, MouseY);
    PlayerController->AddYawInput(MouseX);
    PlayerController->AddPitchInput(MouseY * -0.75f);

    const bool bExitKeyDown =
        PlayerController->IsInputKeyDown(EKeys::F) ||
        PlayerController->IsInputKeyDown(EKeys::E);

    if (!bExitKeyDown)
    {
        bExitInputArmed = true;
    }
    else if (
        bExitInputArmed &&
        (
            PlayerController->WasInputKeyJustPressed(EKeys::F) ||
            PlayerController->WasInputKeyJustPressed(EKeys::E)
        )
    )
    {
        if (FMath::Abs(CurrentSpeed) >
            FMath::Max(0.0f, MaximumSafeExitSpeed))
        {
            bBrakeInput = true;
            PlayerController->ClientMessage(
                TEXT("SLOW DOWN BEFORE EXITING")
            );
            return;
        }

        if (HasAuthority())
        {
            ExitVehicle();
        }
        else
        {
            ServerRequestExitVehicle();
        }
        return;
    }

    if (!HasAuthority())
    {
        ServerSubmitDriverInput(
            ThrottleInput,
            SteeringInput,
            bBrakeInput,
            bBoostInput
        );
    }
}

void ABHFieldTransport::ServerSubmitDriverInput_Implementation(
    float NewThrottleInput,
    float NewSteeringInput,
    bool bNewBrakeInput,
    bool bNewBoostInput
)
{
    if (!IsValid(Occupant) ||
        !IsValid(GetController()))
    {
        return;
    }

    ThrottleInput = FMath::Clamp(
        NewThrottleInput,
        -1.0f,
        1.0f
    );
    SteeringInput = FMath::Clamp(
        NewSteeringInput,
        -1.0f,
        1.0f
    );
    bBrakeInput = bNewBrakeInput;
    bBoostInput = bNewBoostInput;
    DriverInputStaleSeconds = 0.0f;
}

void ABHFieldTransport::ServerRequestExitVehicle_Implementation()
{
    if (IsValid(Occupant) && IsValid(GetController()))
    {
        ExitVehicle();
    }
}

void ABHFieldTransport::
    ServerRequestFieldLogisticsTransfer_Implementation()
{
    if (IsValid(Occupant) && IsValid(GetController()))
    {
        TryTransferFieldLogistics();
    }
}

void ABHFieldTransport::
    ServerRequestCivilianAidTransfer_Implementation()
{
    if (IsValid(Occupant) && IsValid(GetController()))
    {
        TryTransferCivilianAid();
    }
}

void ABHFieldTransport::ClientActivateDriverControls_Implementation()
{
    APlayerController* PlayerController =
        Cast<APlayerController>(GetController());

    if (!IsValid(PlayerController) ||
        !PlayerController->IsLocalController())
    {
        return;
    }

    PlayerController->ResetIgnoreMoveInput();
    PlayerController->ResetIgnoreLookInput();
    PlayerController->SetInputMode(FInputModeGameOnly());
    PlayerController->bShowMouseCursor = false;
    PlayerController->FlushPressedKeys();
    if (IsFirstLightBoat()) { CameraBoom->SetRelativeRotation(FRotator(-9, 0, 0)); }

    UE_LOG(
        LogTemp,
        Display,
        TEXT(
            "BH_FIELD_TRANSPORT_DRIVER_CONTROLS_ACTIVE "
            "transport=%s controller=%s"
        ),
        *GetName(),
        *PlayerController->GetName()
    );
}

void ABHFieldTransport::TryTransferFieldLogistics()
{
    if (!HasAuthority() || !IsValid(Occupant))
    {
        return;
    }

    if (IsValid(GetWorld()))
    {
        if (const ABHWarGameState* WarGameState =
                GetWorld()->GetGameState<ABHWarGameState>())
        {
            const FBHActiveOperationSnapshot OperationSnapshot =
                WarGameState->GetActiveOperationSnapshot();
            if (OperationSnapshot.OperationType ==
                    EBHWarPriorityType::Resupply &&
                OperationSnapshot.OperationState.OperationVariationIndex == 1 &&
                !bWaterborneTransport)
            {
                NotifyDriver(
                    TEXT(
                        "WATER ROUTE REQUIRED // "
                        "USE A WATERBORNE TRANSPORT FOR THIS DELIVERY"
                    )
                );
                return;
            }
        }
    }

    if (CurrentCargoSupply > KINDA_SMALL_NUMBER &&
        CargoType == EBHWarConvoyCargoType::CivilianAid)
    {
        NotifyDriver(
            TEXT(
                "CARGO RESERVED FOR CIVILIAN AID // "
                "PRESS V AT THE ASSIGNED COMMUNITY"
            )
        );
        return;
    }

    if (FMath::Abs(CurrentSpeed) > 50.0f)
    {
        NotifyDriver(
            TEXT("LOGISTICS TRANSFER BLOCKED // STOP THE VEHICLE")
        );
        return;
    }

    UWorld* World = GetWorld();
    ABHSectorResupplyStation* NearestStation = nullptr;
    float NearestDistanceSquared =
        FMath::Square(FMath::Max(100.0f, LogisticsStationRadius));

    if (IsValid(World))
    {
        for (TActorIterator<ABHSectorResupplyStation> It(World);
            It;
            ++It)
        {
            ABHSectorResupplyStation* Candidate = *It;

            if (!IsValid(Candidate))
            {
                continue;
            }

            const float DistanceSquared = FVector::DistSquared(
                GetActorLocation(),
                Candidate->GetActorLocation()
            );

            if (DistanceSquared <= NearestDistanceSquared)
            {
                NearestStation = Candidate;
                NearestDistanceSquared = DistanceSquared;
            }
        }
    }

    if (!IsValid(NearestStation))
    {
        NotifyDriver(
            TEXT(
                "NO LOGISTICS POINT IN RANGE // "
                "PARK BESIDE A FRIENDLY RESUPPLY STATION"
            )
        );
        return;
    }

    UGameInstance* GameInstance = World->GetGameInstance();
    UBHWarSubsystem* WarSubsystem = IsValid(GameInstance)
        ? GameInstance->GetSubsystem<UBHWarSubsystem>()
        : nullptr;
    UBHSaveSubsystem* SaveSubsystem = IsValid(GameInstance)
        ? GameInstance->GetSubsystem<UBHSaveSubsystem>()
        : nullptr;
    const FName StationSectorID = NearestStation->GetSectorID();
    const FBHWarSectorState StationSector =
        IsValid(WarSubsystem)
            ? WarSubsystem->GetSectorState(StationSectorID)
            : FBHWarSectorState();
    if (!IsValid(WarSubsystem) ||
        StationSector.SectorID.IsNone() ||
        StationSector.Owner != EBHWarFaction::Friendly)
    {
        NotifyDriver(
            TEXT(
                "LOGISTICS TRANSFER BLOCKED // "
                "SECTOR IS NOT UNDER FRIENDLY CONTROL"
            )
        );
        return;
    }

    if (CurrentCargoSupply > KINDA_SMALL_NUMBER)
    {
        const FName DeliveredFromSectorID =
            CargoSourceSectorID;
        const float DeliveredSupply =
            WarSubsystem->DeliverFieldLogisticsSupply(
                DeliveredFromSectorID,
                StationSectorID,
                CurrentCargoSupply
            );

        if (DeliveredSupply <= KINDA_SMALL_NUMBER)
        {
            NotifyDriver(
                TEXT(
                    "DELIVERY BLOCKED // "
                    "DESTINATION SUPPLY IS FULL"
                )
            );
            return;
        }

        CurrentCargoSupply = FMath::Max(
            0.0f,
            CurrentCargoSupply - DeliveredSupply
        );

        if (CurrentCargoSupply <= KINDA_SMALL_NUMBER)
        {
            CurrentCargoSupply = 0.0f;
            CargoSourceSectorID = NAME_None;
            CargoDestinationSectorID = NAME_None;
            CargoType = EBHWarConvoyCargoType::MilitarySupply;
        }
        else
        {
            RefreshMilitaryCargoDestination();
        }

        NotifyDriver(FString::Printf(
            TEXT(
                "FIELD LOGISTICS DELIVERED // %.0f SUPPLY TO %s "
                "// REMAINING %.0f"
            ),
            DeliveredSupply,
            *StationSector.DisplayName.ToString().ToUpper(),
            CurrentCargoSupply
        ));

        bool bCompletedResupplyOperation = false;

        if (WarSubsystem->
            DoesFieldLogisticsDeliveryCompleteOperation(
                DeliveredFromSectorID,
                StationSectorID,
                DeliveredSupply
            ))
        {
            for (TActorIterator<ABHCharacter> It(World); It; ++It)
            {
                ABHCharacter* AssignedCharacter = *It;

                if (IsValid(AssignedCharacter) &&
                    AssignedCharacter->IsRuntimeWarOperation() &&
                    AssignedCharacter->GetAssignedWarSectorID() ==
                        StationSectorID &&
                    AssignedCharacter->GetAssignedWarPriorityType() ==
                        EBHWarPriorityType::Resupply &&
                    AssignedCharacter->GetCurrentObjectiveID() ==
                        BHObjectiveIds::DeliverResupply)
                {
                    bCompletedResupplyOperation =
                        AssignedCharacter->CompleteObjective(
                            BHObjectiveIds::DeliverResupply
                        );
                    break;
                }
            }
        }

        if (bCompletedResupplyOperation)
        {
            NotifyDriver(
                TEXT(
                    "OPERATION LIFELINE COMPLETE // "
                    "SUPPLY LINE RESTORED"
                )
            );
        }
    }
    else
    {
        const float LoadedSupply =
            WarSubsystem->WithdrawFieldLogisticsSupply(
                StationSectorID,
                GetCargoCapacity()
            );

        if (LoadedSupply <= KINDA_SMALL_NUMBER)
        {
            NotifyDriver(
                TEXT(
                    "CARGO UNAVAILABLE // "
                    "SECTOR MUST RETAIN ITS 25 SUPPLY RESERVE"
                )
            );
            return;
        }

        CurrentCargoSupply = LoadedSupply;
        CargoSourceSectorID = StationSectorID;
        CargoType = EBHWarConvoyCargoType::MilitarySupply;
        const FName DestinationSectorID =
            RefreshMilitaryCargoDestination();
        const FBHWarSectorState DestinationSector =
            WarSubsystem->GetSectorState(DestinationSectorID);
        NotifyDriver(FString::Printf(
            TEXT(
                "FIELD LOGISTICS LOADED // %.0f SUPPLY FROM %s "
                "// ROUTE %s"
            ),
            LoadedSupply,
            *StationSector.DisplayName.ToString().ToUpper(),
            DestinationSector.DisplayName.IsEmpty()
                ? TEXT("AWAITING CAPACITY")
                : *DestinationSector.DisplayName
                    .ToString()
                    .ToUpper()
        ));
    }

    UpdateTransportLabel();
    ForceNetUpdate();

    if (IsValid(SaveSubsystem) &&
        !SaveSubsystem->SaveProgressForCharacter(Occupant))
    {
        NotifyDriver(
            TEXT("LOGISTICS UPDATED // CHECKPOINT SAVE FAILED")
        );
    }
}

void ABHFieldTransport::TryTransferCivilianAid()
{
    if (!HasAuthority() || !IsValid(Occupant))
    {
        return;
    }

    if (FMath::Abs(CurrentSpeed) > 50.0f)
    {
        NotifyDriver(
            TEXT("AID TRANSFER BLOCKED // STOP THE VEHICLE")
        );
        return;
    }

    UWorld* World = GetWorld();
    ABHSectorResupplyStation* NearestStation = nullptr;
    float NearestDistanceSquared =
        FMath::Square(FMath::Max(100.0f, LogisticsStationRadius));

    if (IsValid(World))
    {
        for (TActorIterator<ABHSectorResupplyStation> It(World);
            It;
            ++It)
        {
            ABHSectorResupplyStation* Candidate = *It;

            if (!IsValid(Candidate))
            {
                continue;
            }

            const float DistanceSquared = FVector::DistSquared(
                GetActorLocation(),
                Candidate->GetActorLocation()
            );

            if (DistanceSquared <= NearestDistanceSquared)
            {
                NearestStation = Candidate;
                NearestDistanceSquared = DistanceSquared;
            }
        }
    }

    if (!IsValid(NearestStation))
    {
        NotifyDriver(
            TEXT(
                "NO COMMUNITY LOGISTICS POINT IN RANGE // "
                "PARK BESIDE A SECTOR RESUPPLY STATION"
            )
        );
        return;
    }

    UGameInstance* GameInstance = World->GetGameInstance();
    UBHWarSubsystem* WarSubsystem = IsValid(GameInstance)
        ? GameInstance->GetSubsystem<UBHWarSubsystem>()
        : nullptr;
    UBHSaveSubsystem* SaveSubsystem = IsValid(GameInstance)
        ? GameInstance->GetSubsystem<UBHSaveSubsystem>()
        : nullptr;
    const FName StationSectorID = NearestStation->GetSectorID();
    const FBHWarSectorState StationSector =
        IsValid(WarSubsystem)
            ? WarSubsystem->GetSectorState(StationSectorID)
            : FBHWarSectorState();

    if (!IsValid(WarSubsystem) ||
        StationSector.SectorID.IsNone())
    {
        NotifyDriver(
            TEXT("AID TRANSFER BLOCKED // UNKNOWN SECTOR")
        );
        return;
    }

    const bool bHadCargoBeforeTransfer =
        CurrentCargoSupply > KINDA_SMALL_NUMBER;

    if (CurrentCargoSupply > KINDA_SMALL_NUMBER)
    {
        if (CargoType !=
            EBHWarConvoyCargoType::CivilianAid)
        {
            NotifyDriver(
                TEXT(
                    "MILITARY SUPPLY ALREADY LOADED // "
                    "PRESS X TO DELIVER IT FIRST"
                )
            );
            return;
        }

        const FName PreviousDestinationSectorID =
            CargoDestinationSectorID;
        RefreshCivilianAidDestination();

        if (CargoDestinationSectorID.IsNone())
        {
            NotifyDriver(
                TEXT(
                    "AID ROUTE PAUSED // "
                    "NO COMMUNITY CAN RECEIVE CARGO"
                )
            );
            return;
        }

        if (CargoDestinationSectorID !=
                PreviousDestinationSectorID &&
            StationSectorID != CargoDestinationSectorID)
        {
            const FBHWarSectorState UpdatedDestination =
                WarSubsystem->GetSectorState(
                    CargoDestinationSectorID
                );
            NotifyDriver(FString::Printf(
                TEXT(
                    "AID ROUTE UPDATED // DELIVER TO %s"
                ),
                UpdatedDestination.DisplayName.IsEmpty()
                    ? *CargoDestinationSectorID
                        .ToString()
                        .ToUpper()
                    : *UpdatedDestination.DisplayName
                        .ToString()
                        .ToUpper()
            ));
            UpdateTransportLabel();
            ForceNetUpdate();

            const bool bCheckpointSaved =
                IsValid(SaveSubsystem) &&
                SaveSubsystem->SaveProgressForCharacter(Occupant);
            UE_LOG(
                LogTemp,
                Display,
                TEXT(
                    "BH_FIELD_CIVILIAN_AID_CHECKPOINT stage=route "
                    "owner=%s result=%s"
                ),
                *GetNameSafe(Occupant),
                bCheckpointSaved ? TEXT("success") : TEXT("failure")
            );
            if (!bCheckpointSaved)
            {
                NotifyDriver(
                    TEXT(
                        "AID ROUTE UPDATED // "
                        "CHECKPOINT SAVE FAILED"
                    )
                );
            }
            return;
        }

        if (StationSectorID != CargoDestinationSectorID)
        {
            const FBHWarSectorState Destination =
                WarSubsystem->GetSectorState(
                    CargoDestinationSectorID
                );
            NotifyDriver(FString::Printf(
                TEXT(
                    "AID DESTINATION MISMATCH // DELIVER TO %s"
                ),
                Destination.DisplayName.IsEmpty()
                    ? *CargoDestinationSectorID.ToString().ToUpper()
                    : *Destination.DisplayName.ToString().ToUpper()
            ));
            return;
        }

        if (!WarSubsystem->DeliverFieldCivilianAidSupply(
                CargoSourceSectorID,
                CargoDestinationSectorID,
                CurrentCargoSupply))
        {
            NotifyDriver(
                TEXT(
                    "AID DELIVERY BLOCKED // "
                    "COMMUNITY NETWORK CANNOT RECEIVE CARGO"
                )
            );
            return;
        }

        NotifyDriver(FString::Printf(
            TEXT(
                "CIVILIAN AID DELIVERED // %s // "
                "LOCAL SUPPORT AND INTELLIGENCE IMPROVED"
            ),
            StationSector.DisplayName.IsEmpty()
                ? *StationSectorID.ToString().ToUpper()
                : *StationSector.DisplayName.ToString().ToUpper()
        ));
        CurrentCargoSupply = 0.0f;
        CargoSourceSectorID = NAME_None;
        CargoDestinationSectorID = NAME_None;
        CargoType = EBHWarConvoyCargoType::MilitarySupply;
    }
    else
    {
        if (StationSector.Owner != EBHWarFaction::Friendly)
        {
            NotifyDriver(
                TEXT(
                    "AID LOADING BLOCKED // "
                    "START AT A FRIENDLY CONNECTED SECTOR"
                )
            );
            return;
        }

        const FName DestinationSectorID =
            WarSubsystem->
                GetRecommendedFieldCivilianAidDestination(
                    StationSectorID
                );

        if (DestinationSectorID.IsNone())
        {
            NotifyDriver(
                TEXT(
                    "NO CIVILIAN AID REQUEST // "
                    "SUPPLY OR COMMUNITY NEED IS INSUFFICIENT"
                )
            );
            return;
        }

        const float LoadedAid =
            WarSubsystem->WithdrawFieldCivilianAidSupply(
                StationSectorID,
                DestinationSectorID
            );

        if (LoadedAid <= KINDA_SMALL_NUMBER)
        {
            NotifyDriver(
                TEXT(
                    "AID CARGO UNAVAILABLE // "
                    "FRIENDLY NETWORK REQUIRES 10 SUPPLY"
                )
            );
            return;
        }

        CurrentCargoSupply = LoadedAid;
        CargoSourceSectorID = StationSectorID;
        CargoDestinationSectorID = DestinationSectorID;
        CargoType = EBHWarConvoyCargoType::CivilianAid;
        const FBHWarSectorState Destination =
            WarSubsystem->GetSectorState(DestinationSectorID);
        NotifyDriver(FString::Printf(
            TEXT(
                "CIVILIAN AID LOADED // %.0f SUPPLY // "
                "DELIVER TO %s // HUD ROUTE ACTIVE"
            ),
            LoadedAid,
            Destination.DisplayName.IsEmpty()
                ? *DestinationSectorID.ToString().ToUpper()
                : *Destination.DisplayName.ToString().ToUpper()
        ));
    }

    UpdateTransportLabel();
    ForceNetUpdate();

    const bool bCheckpointSaved =
        IsValid(SaveSubsystem) &&
        SaveSubsystem->SaveProgressForCharacter(Occupant);
    UE_LOG(
        LogTemp,
        Display,
        TEXT(
            "BH_FIELD_CIVILIAN_AID_CHECKPOINT stage=%s owner=%s "
            "result=%s"
        ),
        bHadCargoBeforeTransfer ? TEXT("delivery") : TEXT("load"),
        *GetNameSafe(Occupant),
        bCheckpointSaved ? TEXT("success") : TEXT("failure")
    );
    if (!bCheckpointSaved)
    {
        NotifyDriver(
            TEXT("CIVILIAN AID UPDATED // CHECKPOINT SAVE FAILED")
        );
    }
}

void ABHFieldTransport::UpdateMovement(float DeltaTime)
{
    CollisionDamageCooldownRemaining = FMath::Max(
        0.0f,
        CollisionDamageCooldownRemaining - DeltaTime
    );

    if (CurrentHull <= KINDA_SMALL_NUMBER ||
        CurrentFuel <= KINDA_SMALL_NUMBER)
    {
        CurrentSpeed = FMath::FInterpTo(
            CurrentSpeed,
            0.0f,
            DeltaTime,
            AccelerationResponse * 3.0f
        );

        if (CurrentFuel <= KINDA_SMALL_NUMBER &&
            !bOutOfFuelWarningIssued)
        {
            bOutOfFuelWarningIssued = true;
            NotifyDriver(
                TEXT(
                    "FIELD TRANSPORT OUT OF FUEL // "
                    "SERVICE AT A FRIENDLY RESUPPLY POINT"
                )
            );
        }

        return;
    }

    const FBHBattlefieldConditionProfile Conditions =
        UBHBattlefieldConditions::GetCurrentProfile(this);
    const float TractionMultiplier = FMath::Max(
        0.25f,
        Conditions.VehicleTractionMultiplier
    );
    const float TractionResponse = FMath::Clamp(
        TractionMultiplier,
        0.0f,
        1.0f
    );
    const float WaterHandlingMultiplier = CalculateWaterSpeedMultiplier(
        bWaterborneTransport,
        WaterSpeedMultiplier
    );
    const float CargoControlMultiplier =
        GetCargoControlMultiplier();
    const float ForwardLimit =
        (bBoostInput ? BoostForwardSpeed : MaximumForwardSpeed) *
        TractionMultiplier *
        WaterHandlingMultiplier *
        GetCargoSpeedMultiplier() *
        GetHullMobilityMultiplier();
    float TargetSpeed = 0.0f;

    if (ThrottleInput > 0.0f)
    {
        TargetSpeed = ForwardLimit * ThrottleInput;
    }
    else if (ThrottleInput < 0.0f)
    {
        TargetSpeed = MaximumReverseSpeed *
            TractionMultiplier *
            WaterHandlingMultiplier *
            GetCargoSpeedMultiplier() *
            GetHullMobilityMultiplier() *
            ThrottleInput;
    }

    const float Response = bBrakeInput
        ? AccelerationResponse *
            FMath::Lerp(2.5f, 4.0f, TractionResponse) *
            CargoControlMultiplier
        : AccelerationResponse * CargoControlMultiplier;
    CurrentSpeed = FMath::FInterpTo(
        CurrentSpeed,
        bBrakeInput ? 0.0f : TargetSpeed,
        DeltaTime,
        Response
    );

    if (FMath::Abs(CurrentSpeed) < 2.0f)
    {
        CurrentSpeed = 0.0f;
    }

    const float SpeedRatio = FMath::Clamp(
        FMath::Abs(CurrentSpeed) /
            FMath::Max(1.0f, MaximumForwardSpeed),
        0.0f,
        1.0f
    );

    if (!FMath::IsNearlyZero(SteeringInput) &&
        SpeedRatio > 0.01f)
    {
        const float DirectionSign =
            CurrentSpeed >= 0.0f ? 1.0f : -1.0f;
        AddActorWorldRotation(
            FRotator(
                0.0f,
                SteeringInput *
                    SteeringRate *
                    TractionResponse *
                    CargoControlMultiplier *
                    DirectionSign *
                    FMath::Lerp(0.30f, 1.0f, SpeedRatio) *
                    DeltaTime,
                0.0f
            )
        );
    }

    if (FMath::IsNearlyZero(CurrentSpeed))
    {
        return;
    }

    const FVector PreviousLocation = GetActorLocation();
    const float CollisionImpactSpeed = FMath::Abs(CurrentSpeed);
    FVector DesiredLocation =
        PreviousLocation +
        GetActorForwardVector() * CurrentSpeed * DeltaTime;
    const FVector CollisionExtent =
        VehicleCollision->GetScaledBoxExtent();
    bool bAtBank = false;
    if (IsFirstLightBoat())
    {
        const FVector OnWater = BHFirstLight::Landing::ConstrainToChannel(
            DesiredLocation, GetActorQuat(), CollisionExtent);
        bAtBank = !OnWater.Equals(DesiredLocation, 0.01);
        DesiredLocation = OnWater;
    }
    const float TravelDirection =
        CurrentSpeed >= 0.0f ? 1.0f : -1.0f;
    const FVector LeadingEdgeOffset =
        GetActorForwardVector() *
        (CollisionExtent.X + 5.0f) *
        TravelDirection;
    const FVector SweepLift(
        0.0f,
        0.0f,
        FMath::Max(35.0f, CollisionExtent.Z * 0.65f)
    );
    const FVector SweepExtent(
        12.0f,
        FMath::Max(20.0f, CollisionExtent.Y - 12.0f),
        FMath::Max(20.0f, CollisionExtent.Z * 0.55f)
    );
    const FVector SweepStart =
        PreviousLocation + LeadingEdgeOffset + SweepLift;
    const FVector SweepEnd =
        DesiredLocation + LeadingEdgeOffset + SweepLift;
    FCollisionQueryParams MovementQuery(
        SCENE_QUERY_STAT(BHFieldTransportMovement),
        false,
        this
    );

    if (IsValid(Occupant))
    {
        MovementQuery.AddIgnoredActor(Occupant);
    }

    FHitResult Hit;
    const bool bMovementBlocked =
        GetWorld()->SweepSingleByChannel(
            Hit,
            SweepStart,
            SweepEnd,
            GetActorQuat(),
            VehicleCollision->GetCollisionObjectType(),
            FCollisionShape::MakeBox(SweepExtent),
            MovementQuery
        );

    if (!bMovementBlocked)
    {
        SetActorLocation(
            DesiredLocation,
            false,
            nullptr,
            ETeleportType::None
        );
    }

    if (bAtBank) { CurrentSpeed = 0.0f; }
    const float DistanceKilometers =
        FVector::Dist2D(PreviousLocation, GetActorLocation()) /
        100000.0f;
    const float BoostBurnMultiplier = bBoostInput ? 1.35f : 1.0f;
    CurrentFuel = FMath::Max(
        0.0f,
        CurrentFuel -
            DistanceKilometers *
            FMath::Max(0.01f, FuelBurnPerKilometer) *
            BoostBurnMultiplier *
            GetCargoFuelBurnMultiplier() *
            GetHullFuelBurnMultiplier() *
            Conditions.VehicleFuelBurnMultiplier
    );

    const float FuelPercentage = GetFuelPercentage();

    if (FuelPercentage <= 0.10f &&
        !bCriticalFuelWarningIssued)
    {
        bCriticalFuelWarningIssued = true;
        NotifyDriver(TEXT("FIELD TRANSPORT FUEL CRITICAL // 10%"));
    }
    else if (FuelPercentage <= 0.25f &&
        !bLowFuelWarningIssued)
    {
        bLowFuelWarningIssued = true;
        NotifyDriver(TEXT("FIELD TRANSPORT LOW FUEL // 25%"));
    }

    UpdateTransportLabel();

    if (bMovementBlocked)
    {
        UE_LOG(
            LogTemp,
            Verbose,
            TEXT(
                "BH_FIELD_TRANSPORT_MOVEMENT_BLOCKED "
                "transport=%s blocker=%s location=%s normal=%s"
            ),
            *GetName(),
            IsValid(Hit.GetActor())
                ? *Hit.GetActor()->GetName()
                : TEXT("World"),
            *Hit.ImpactPoint.ToCompactString(),
            *Hit.ImpactNormal.ToCompactString()
        );

        if (HasAuthority() &&
            CollisionDamageCooldownRemaining <= 0.0f)
        {
            const float ImpactDamage = CalculateCollisionDamage(
                CollisionImpactSpeed,
                CollisionDamageSpeedThreshold,
                CollisionDamagePer100CentimetersPerSecond,
                MaximumCollisionDamage
            );

            if (ImpactDamage > KINDA_SMALL_NUMBER)
            {
                CollisionDamageCooldownRemaining =
                    FMath::Max(0.0f, CollisionDamageCooldown);
                TakeDamage(
                    ImpactDamage,
                    FDamageEvent(),
                    IsValid(Occupant)
                        ? Occupant->GetController()
                        : nullptr,
                    Hit.GetActor()
                );
                NotifyDriver(FString::Printf(
                    TEXT(
                        "FIELD TRANSPORT IMPACT // "
                        "HULL DAMAGE %.0f"
                    ),
                    ImpactDamage
                ));
                ForceNetUpdate();
            }
        }

        CurrentSpeed = 0.0f;
    }
}

float ABHFieldTransport::GetHullMobilityMultiplier() const
{
    return CalculateHullMobilityMultiplier(
        GetHullPercentage(),
        CriticalHullFraction,
        MinimumDamagedSpeedMultiplier
    );
}

bool ABHFieldTransport::IsWaterborne() const
{
    return bWaterborneTransport;
}

float ABHFieldTransport::GetHullFuelBurnMultiplier() const
{
    return CalculateHullFuelBurnMultiplier(
        GetHullPercentage(),
        CriticalHullFraction,
        CriticalHullFuelBurnMultiplier
    );
}

void ABHFieldTransport::UpdateGroundPosition(float DeltaTime)
{
    UWorld* World = GetWorld();

    if (!IsValid(World))
    {
        return;
    }

    const FVector CurrentLocation = GetActorLocation();
    const FVector TraceStart =
        CurrentLocation + FVector(0.0f, 0.0f, 600.0f);
    const FVector TraceEnd =
        CurrentLocation - FVector(0.0f, 0.0f, 3000.0f);
    FCollisionQueryParams QueryParams(
        SCENE_QUERY_STAT(BHFieldTransportGround),
        false,
        this
    );

    if (IsValid(Occupant))
    {
        QueryParams.AddIgnoredActor(Occupant);
    }

    FHitResult GroundHit;

    if (!World->LineTraceSingleByChannel(
            GroundHit,
            TraceStart,
            TraceEnd,
            ECC_Visibility,
            QueryParams
        ))
    {
        return;
    }

    FVector TargetLocation = CurrentLocation;
    TargetLocation.Z = GroundHit.ImpactPoint.Z + GroundClearance;
    const float FollowSpeed =
        DeltaTime >= 0.99f ? 1000.0f : 12.0f;
    SetActorLocation(
        FMath::VInterpTo(
            CurrentLocation,
            TargetLocation,
            DeltaTime,
            FollowSpeed
        )
    );
}

void ABHFieldTransport::UpdateWaterPosition(float DeltaTime)
{
    (void)DeltaTime;
    FVector SurfaceLocation = GetActorLocation();
    SurfaceLocation.Z = WaterSurfaceZ;
    SetActorLocation(SurfaceLocation, false, nullptr, ETeleportType::None);
}

void ABHFieldTransport::UpdateTransportLabel()
{
    if (bFittedCargo)
    {
        const bool bLoaded = CurrentCargoSupply > KINDA_SMALL_NUMBER;
        if (WatercraftDeckMesh->IsVisible() != bLoaded)
        {
            WatercraftDeckMesh->SetVisibility(bLoaded);
            WatercraftConsoleMesh->SetVisibility(bLoaded);
        }
        return;
    }
    if (!IsValid(TransportLabel))
    {
        return;
    }

    FText DestinationName = FText::GetEmpty();
    if (GetCargoSupply() > KINDA_SMALL_NUMBER &&
        !CargoDestinationSectorID.IsNone())
    {
        const UGameInstance* GameInstance = GetGameInstance();
        const UBHWarSubsystem* WarSubsystem = IsValid(GameInstance)
            ? GameInstance->GetSubsystem<UBHWarSubsystem>()
            : nullptr;
        if (IsValid(WarSubsystem))
        {
            DestinationName = WarSubsystem->GetSectorState(
                CargoDestinationSectorID
            ).DisplayName;
        }

        if (DestinationName.IsEmpty())
        {
            DestinationName = FText::FromName(
                CargoDestinationSectorID
            );
        }
    }

    const FString CargoText = BuildCargoStatusLabel(
        GetCargoSupply(),
        GetCargoCapacity(),
        CargoType,
        DestinationName
    );
    const FString ReadinessText = FString::Printf(
        TEXT(
            "FIELD TRANSPORT\n"
            "FUEL %.0f%% // HULL %.0f%% // "
            "MOBILITY %.0f%% // %s"
        ),
        GetFuelPercentage() * 100.0f,
        GetHullPercentage() * 100.0f,
        GetMobilityPercentage() * 100.0f,
        *CargoText
    );
    TransportLabel->SetText(FText::FromString(ReadinessText));

    const bool bDisabled =
        CurrentHull <= KINDA_SMALL_NUMBER ||
        CurrentFuel <= KINDA_SMALL_NUMBER;
    TransportLabel->SetTextRenderColor(
        bDisabled
            ? FColor(220, 55, 45, 255)
            : GetFuelPercentage() <= 0.25f ||
                GetHullPercentage() <= 0.35f
                ? FColor(255, 190, 35, 255)
                : FColor(245, 174, 48, 255)
    );
}

void ABHFieldTransport::OnRep_TransportState()
{
    CurrentFuel = FMath::Clamp(
        CurrentFuel,
        0.0f,
        FMath::Max(1.0f, MaximumFuel)
    );
    CurrentHull = FMath::Clamp(
        CurrentHull,
        0.0f,
        FMath::Max(1.0f, MaximumHull)
    );
    CurrentCargoSupply = FMath::Clamp(
        CurrentCargoSupply,
        0.0f,
        FMath::Max(1.0f, MaximumCargoSupply)
    );
    UpdateTransportLabel();
}

void ABHFieldTransport::NotifyDriver(
    const FString& Message
) const
{
    if (const APlayerController* PlayerController =
            Cast<APlayerController>(GetController()))
    {
        const_cast<APlayerController*>(PlayerController)
            ->ClientMessage(Message);
    }
}
