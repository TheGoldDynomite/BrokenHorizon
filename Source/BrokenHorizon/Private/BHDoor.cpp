#include "BHDoor.h"

#include "BHCharacter.h"
#include "BHFirstLightGuidance.h"
#include "BHFirstLightSounds.h"
#include "BHMissionData.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

ABHDoor::ABHDoor()
{
    PrimaryActorTick.bCanEverTick = true;
    SetReplicates(true);

    DoorRoot = CreateDefaultSubobject<USceneComponent>(TEXT("DoorRoot"));
    SetRootComponent(DoorRoot);

    DoorMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DoorMesh"));
    DoorMesh->SetupAttachment(DoorRoot);
}

void ABHDoor::GetLifetimeReplicatedProps(
    TArray<FLifetimeProperty>& OutLifetimeProps
) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);

    DOREPLIFETIME(ABHDoor, bIsOpen);
    DOREPLIFETIME(ABHDoor, bLocked);
    DOREPLIFETIME(ABHDoor, TargetOpenRotation);
    DOREPLIFETIME(ABHDoor, bBreached);
    DOREPLIFETIME(ABHDoor, bBreachChargePlanted);
}

bool ABHDoor::HasRequiredKeycard(
    FName RequiredKeycardID,
    const TArray<FName>& OwnedKeycardIDs
)
{
    return !RequiredKeycardID.IsNone() &&
        OwnedKeycardIDs.Contains(RequiredKeycardID);
}

bool ABHDoor::CanUnlockWithKeycard(const ABHCharacter& Character) const
{
    return bLocked && HasRequiredKeycard(RequiredKeycard, Character.GetOwnedKeycardIDs());
}

bool ABHDoor::RequiresAdminCard(const ABHCharacter& Character) const
{
    if (!CanBeBreached() || RequiredKeycard != TEXT("RedKeycard") ||
        Character.IsRuntimeWarOperation() || !IsValid(GetWorld()) ||
        !GetWorld()->GetMapName().EndsWith(TEXT("L_FirstLight_Graybox")))
    {
        return false;
    }
    const auto* Objectives = Character.FindComponentByClass<UBHObjectiveComponent>();
    return IsValid(Objectives) && BHFirstLight::RequireAdminCard(PersistenceID, *Objectives);
}

bool ABHDoor::IsAcrossDoorway(const FVector& From, const FVector& Destination) const
{
    // The actor rotates with the leaf. The closed doorway plane stays fixed.
    const FVector Normal = ClosedRotation.Vector();
    const FVector Hinge = GetActorLocation();
    return FVector::DotProduct(From - Hinge, Normal) *
        FVector::DotProduct(Destination - Hinge, Normal) < 0.0;
}

bool ABHDoor::IsPassageOpen() const
{
    // bIsOpen changes at interaction time, before the moving leaf is clear.
    return !bLocked && bIsOpen && IsValid(DoorMesh) &&
        FMath::Abs(FRotator::NormalizeAxis(GetActorRotation().Yaw - ClosedRotation.Yaw)) >= 88.0f;
}

bool ABHDoor::GetOpenPassage(FTransform& OutPassage) const
{
    if (!IsPassageOpen())
    {
        return false;
    }

    // Use the closed leaf's centre in the hinge frame, even as the leaf swings.
    const FVector LocalCentre = DoorMesh->CalcBounds(DoorMesh->GetRelativeTransform()).Origin;
    OutPassage = FTransform(ClosedRotation, GetActorLocation() +
        ClosedRotation.RotateVector(FVector(0.0, LocalCentre.Y, 0.0)));
    return true;
}

bool ABHDoor::TryReservePassage(APawn* Follower)
{
    UWorld* World = GetWorld();
    if (!HasAuthority() || !IsValid(World) || !IsValid(Follower) ||
        Follower->GetWorld() != World || !IsPassageOpen())
    {
        return false;
    }
    const double Now = World->GetTimeSeconds();
    if (PassageOccupant.IsValid() && PassageOccupant.Get() != Follower && Now < PassageExpiresAt)
    {
        return false;
    }
    // A changed order, casualty or grenade evasion stops renewal automatically.
    PassageOccupant = Follower;
    PassageExpiresAt = Now + 0.35;
    return true;
}

void ABHDoor::Interact_Implementation(AActor* InteractingActor)
{
    if (!HasAuthority())
    {
        return;
    }

    ABHCharacter* Character = Cast<ABHCharacter>(InteractingActor);

    if (!IsValid(Character))
    {
        return;
    }

    const bool bAtSecurity = PersistenceID == TEXT("FirstLightSecurityDoor") &&
        GetWorld() && GetWorld()->GetMapName().EndsWith(TEXT("L_FirstLight_Graybox"));
    const bool bWasLocked = bLocked;
    if (bLocked)
    {
        if (!CanUnlockWithKeycard(*Character))
        {
            if (!bBreachChargePlanted && !RequiresAdminCard(*Character) &&
                Character->TryPlaceBreachingCharge(this))
            {
                bBreachChargePlanted = true;
                ForceNetUpdate();
                UE_LOG(LogTemp, Display, TEXT("BH_DOOR_BREACH state=charge_planted door=%s"), *GetName());
            }
            else
            {
                if (bAtSecurity) { MulticastSecurityLatch(EBHSecurityLatch::Denied); }
                Character->ShowPriorityStatusNotification(
                    bAtSecurity && RequiresAdminCard(*Character)
                    ? NSLOCTEXT("BrokenHorizon", "FirstLightCardRequired", "LOCKED // RED CARD IN 01 ADMIN")
                    : FText::Format(
                        NSLOCTEXT(
                            "BrokenHorizon",
                            "DoorAccessDeniedNotification",
                            "ACCESS DENIED // REQUIRED KEYCARD: {0}"
                        ),
                        RequiredKeycard.IsNone()
                            ? NSLOCTEXT(
                                "BrokenHorizon",
                                "DoorAccessDeniedUnconfiguredCredential",
                                "UNCONFIGURED"
                            )
                            : FText::FromName(RequiredKeycard)
                    ),
                    EBHNotificationPriority::High
                );
                UE_LOG(LogTemp, Warning, TEXT("Access Denied"));
            }
            return;
        }

        bLocked = false;

        Character->CompleteSharedObjective(
            BHObjectiveIds::UnlockSecurityDoor
        );

        Character->ShowPriorityStatusNotification(
            PersistenceID == TEXT("FirstLightSecurityDoor")
                ? NSLOCTEXT("BrokenHorizon", "FirstLightDoorUnlocked", "UNLOCKED")
                : NSLOCTEXT("BrokenHorizon", "DoorAccessGrantedNotification",
                    "ACCESS GRANTED // SECURITY DOOR UNLOCKED"),
            EBHNotificationPriority::High
        );

        UE_LOG(LogTemp, Warning, TEXT("Door Unlocked"));
    }

    if (!bIsOpen)
    {
        const FVector DoorToPlayer =
            Character->GetActorLocation() - GetActorLocation();

        const float SideDot = FVector::DotProduct(
            GetActorRightVector(),
            DoorToPlayer
        );

        const float Direction =
            SideDot >= 0.0f ? -1.0f : 1.0f;

        TargetOpenRotation =
            ClosedRotation +
            FRotator(0.0f, OpenAngle * Direction, 0.0f);
    }

    bIsOpen = !bIsOpen;
    bPendingCloseSound = bAtSecurity && !bIsOpen;
    if (bAtSecurity && bIsOpen)
    {
        MulticastSecurityLatch(bWasLocked ? EBHSecurityLatch::Release : EBHSecurityLatch::Open);
    }
    if (!bIsOpen)
    {
        PassageOccupant.Reset();
    }
    ForceNetUpdate();
}

FText ABHDoor::GetInteractionText_Implementation() const
{
    if (bLocked)
    {
        return bBreachChargePlanted
            ? NSLOCTEXT("BrokenHorizon", "DoorBreachChargePlanted", "Breach Charge Planted")
            : NSLOCTEXT("BrokenHorizon", "DoorLockedBreachPrompt", "Press [F] to use keycard or plant breaching charge");
    }
    return bIsOpen
        ? FText::FromString(TEXT("Press [F] to Close Door"))
        : FText::FromString(TEXT("Press [F] to Open Door"));
}

void ABHDoor::BeginPlay()
{
    Super::BeginPlay();

    ClosedRotation = DoorRoot->GetRelativeRotation();
    OpenRotation = ClosedRotation + FRotator(0.0f, OpenAngle, 0.0f);
    TargetOpenRotation = OpenRotation;

    if (PersistenceID.IsNone() &&
        !FParse::Param(
            FCommandLine::Get(),
            TEXT("BHTestEngineeringRuntime")
        ))
    {
        UE_LOG(
            LogTemp,
            Error,
            TEXT("Door %s has no persistence ID."),
            *GetPathName()
        );
    }
}

void ABHDoor::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    const FRotator TargetRotation =
        bIsOpen ? TargetOpenRotation : ClosedRotation;

    const FRotator NewRotation = FMath::RInterpTo(
        DoorRoot->GetRelativeRotation(),
        TargetRotation,
        DeltaTime,
        DoorOpenSpeed
    );

    DoorRoot->SetRelativeRotation(NewRotation);
    if (bPendingCloseSound && !bIsOpen && NewRotation.Equals(ClosedRotation, 3.f))
    {
        bPendingCloseSound = false;
        MulticastSecurityLatch(EBHSecurityLatch::Close);
    }
}

void ABHDoor::MulticastSecurityLatch_Implementation(EBHSecurityLatch Cue)
{
    if (auto* Sounds = UBHFirstLightSounds::Find(*this))
    {
        Sounds->PlayLatch(*this, IsValid(DoorMesh) ? DoorMesh->Bounds.Origin : GetActorLocation(), Cue);
    }
}

FName ABHDoor::GetPersistenceID() const
{
    return PersistenceID;
}

bool ABHDoor::IsUnlocked() const
{
    return !bLocked;
}

void ABHDoor::RestoreUnlockedState(bool bShouldBeUnlocked)
{
    bPendingCloseSound = false;
    bLocked = !bShouldBeUnlocked;

    if (bLocked)
    {
        PassageOccupant.Reset();
        bIsOpen = false;
        TargetOpenRotation = ClosedRotation;
        DoorRoot->SetRelativeRotation(ClosedRotation);
    }
}

bool ABHDoor::BreachDoor(ABHCharacter* BreachingCharacter)
{
    if (!HasAuthority() || !bLocked)
    {
        return false;
    }
    bLocked = false;
    bBreached = true;
    bBreachChargePlanted = false;
    bIsOpen = true;
    TargetOpenRotation = ClosedRotation + FRotator(0.0f, OpenAngle, 0.0f);
    if (IsValid(BreachingCharacter))
    {
        BreachingCharacter->CompleteSharedObjective(
            BHObjectiveIds::UnlockSecurityDoor
        );
        BreachingCharacter->ShowPriorityStatusNotification(
            NSLOCTEXT("BrokenHorizon", "DoorBreachedNotification",
                "BREACH COMPLETE // ENTRY OPEN\n\nDanger-close blast affected both sides of the doorway."),
            EBHNotificationPriority::High
        );
    }
    ForceNetUpdate();
    UE_LOG(LogTemp, Display, TEXT("BH_DOOR_BREACH state=breached door=%s"), *GetName());
    return true;
}

void ABHDoor::SetBreachChargePlanted(bool bPlanted)
{
    if (HasAuthority())
    {
        bBreachChargePlanted = bPlanted && bLocked;
        ForceNetUpdate();
    }
}

bool ABHDoor::CanBeBreached() const
{
    return bLocked && !bBreachChargePlanted;
}
