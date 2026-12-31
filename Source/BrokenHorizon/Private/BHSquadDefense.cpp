#include "BHCharacter.h"

#include "BHHealthComponent.h"
#include "BHInjuryComponent.h"
#include "BHObjectiveComponent.h"
#include "BHOpenWorldOperationDirector.h"
#include "BHOperationDestination.h"
#include "BHOperationPlacement.h"
#include "BHWeaponComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"

bool ABHCharacter::PlanSquadDefense(TMap<ABHCharacter*, FTransform>& Positions) const
{
    const auto* Director = OpenWorldOperationDirector.Get();
    if (GetNetMode() == NM_Standalone || !IsValid(Director) || !Director->IsDefendingCapturedCompound())
    {
        return true;
    }

    // Reserve all positions before committing the order. A blocked deployment
    // leaves the other players at the shelter and costs the squad nothing.
    const FVector Center = Director->GetOperationCenter();
    const FVector Radial = (GetActorLocation() - Center).GetSafeNormal2D();
    if (Radial.IsNearlyZero()) { return false; }

    for (auto It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        APlayerController* PC = It->Get();
        ABHCharacter* Member = IsValid(PC) ? Cast<ABHCharacter>(PC->GetPawn()) : nullptr;
        if (!IsValid(Member) || Member == this) { continue; }
        if (Member->bIsHandlingMissionComplete || Member->bIsHandlingDeath ||
            Member->bPlayerIncapacitated || !IsValid(Member->ObjectiveComponent) ||
            !IsValid(Member->HealthComponent) || Member->HealthComponent->IsDead())
        {
            return false;
        }

        for (const float Angle : {15.f, -15.f, 30.f, -30.f, 45.f, -45.f, 60.f, -60.f, 90.f, -90.f})
        {
            FVector Location;
            FRotator Facing;
            const FVector Offset = Radial.RotateAngleAxis(Angle, FVector::UpVector);
            if (!BHOperationPlacement::TryFindGroundedInsertion(*Member, Center,
                    BHOperationRoute::SquadInsertionDistance, Location, Facing, Offset) ||
                FMath::Abs(Location.Z - GetActorLocation().Z) > 100.0)
            {
                continue;
            }
            bool bReserved = false;
            for (const auto& Slot : Positions)
            {
                const float Clearance = Member->GetCapsuleComponent()->GetScaledCapsuleRadius() +
                    Slot.Key->GetCapsuleComponent()->GetScaledCapsuleRadius() + 20.f;
                if (FVector::DistSquared2D(Location, Slot.Value.GetLocation()) < FMath::Square(Clearance))
                {
                    bReserved = true;
                    break;
                }
            }
            if (bReserved) { continue; }
            Positions.Add(Member, FTransform(Facing, Location));
            break;
        }
        if (!Positions.Contains(Member)) { return false; }
    }
    return true;
}

bool ABHCharacter::JoinSquadDefense(ABHCharacter& Commander, const FTransform& Position, bool bRestoring)
{
    auto* Director = Commander.OpenWorldOperationDirector.Get();
    auto* PC = Cast<APlayerController>(GetController());
    if (!HasAuthority() || &Commander == this || Commander.GetWorld() != GetWorld() ||
        !IsValid(Director) || !Director->IsDefendingCapturedCompound() || !IsValid(PC) ||
        !IsValid(ObjectiveComponent) || !IsValid(HealthComponent) || !IsValid(InjuryComponent) ||
        !IsValid(WeaponComponent) || Position.ContainsNaN())
    {
        return false;
    }

    if (!SetActorLocationAndRotation(Position.GetLocation(), Position.GetRotation(),
            false, nullptr, ETeleportType::TeleportPhysics))
    {
        return false;
    }
    GetCharacterMovement()->StopMovementImmediately();
    PC->SetControlRotation(Position.Rotator());
    PC->ClientSetRotation(Position.Rotator(), true);
    OwnedKeycards = Commander.OwnedKeycards;
    CollectedKeycardPersistenceIDs = Commander.CollectedKeycardPersistenceIDs;
    bOperationDebriefAcknowledged = false;
    if (!AdoptSharedWarOperationAuthority(Director, Commander.AssignedWarSectorID,
        Commander.AssignedWarSupplySourceSectorID, Commander.AssignedWarPriorityType))
    {
        return false;
    }
    ClientConfirmOperationDeployment(AssignedWarSectorID, AssignedWarSupplySourceSectorID, AssignedWarPriorityType);
    ForceNetUpdate();
    UE_LOG(LogTemp, Display, TEXT("BH_SQUAD_DEFENSE_MEMBER stage=%s player=%s hp=%.2f ammo=%d reserve=%d dressings=%d medkits=%d"),
        bRestoring ? TEXT("restore") : TEXT("deploy"), *GetName(), HealthComponent->GetCurrentHealth(),
        WeaponComponent->GetMagazineAmmo(), WeaponComponent->GetReserveAmmo(),
        InjuryComponent->GetFieldDressingCount(), InjuryComponent->GetMedkitCount());
    return true;
}
