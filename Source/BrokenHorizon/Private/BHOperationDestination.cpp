#include "BHOperationDestination.h"

#include "BHDoor.h"
#include "BHEnemySoldier.h"
#include "BHFirstLightBridge.h"
#include "BHFirstLightDepot.h"
#include "BHFirstLightPass.h"
#include "BHOperationPlacement.h"
#include "BHOperationSiteMarker.h"
#include "BHSectorAnchor.h"
#include "BHWarOperationRules.h"
#include "BHWarSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerStart.h"

namespace
{
FBHOperationDestination FindSector(const UWorld* World, FName SectorID, const FVector& Fallback)
{
    FBHOperationDestination Result;
    Result.Center = Fallback;
    if (IsValid(World))
    {
        for (TActorIterator<ABHSectorAnchor> It(World); It; ++It)
        {
            if (IsValid(*It) && It->MatchesSector(SectorID))
            {
                Result.Anchor = *It;
                Result.Center = It->GetOperationCenter();
                break;
            }
        }
    }
    return Result;
}
}

bool FBHOperationDestination::IsWithinActivationRange(float DistanceCentimeters) const
{
    return !IsValid(Anchor) || DistanceCentimeters <= Anchor->GetOperationActivationRadius();
}

bool BHOperationRoute::IsKoronaCompoundHeld(const UWorld* World)
{
    if (!IsValid(World) || World->GetNetMode() != NM_Standalone)
    {
        return false;
    }

    const auto* Game = World->GetGameInstance();
    const auto* War = IsValid(Game) ? Game->GetSubsystem<UBHWarSubsystem>() : nullptr;
    return IsValid(War) &&
        War->GetSectorState(TEXT("KoronaCrossroads")).Owner == EBHWarFaction::Friendly &&
        War->GetCampaignProgression().SuccessfulOperations > 0;
}

bool BHOperationRoute::HasFirstLightVictory(const UWorld* World)
{
    if (!IsValid(World) || World->GetNetMode() == NM_Client ||
        !World->GetMapName().EndsWith(TEXT("L_FirstLight_Graybox")))
    {
        return false;
    }

    const auto* Game = World->GetGameInstance();
    const auto* War = IsValid(Game) ? Game->GetSubsystem<UBHWarSubsystem>() : nullptr;
    if (!IsValid(War)) { return false; }

    const auto Result = War->GetCampaignProgression().LastAfterAction;
    return Result.OperationID == FirstLightExtractionID && Result.bSucceeded &&
        Result.SectorID == TEXT("KoronaCrossroads") &&
        War->GetSectorState(Result.SectorID).Owner == EBHWarFaction::Friendly;
}

bool BHOperationRoute::HasKoronaDefenseVictory(const UWorld* World)
{
    if (!IsValid(World) || World->GetNetMode() == NM_Standalone ||
        !World->GetMapName().EndsWith(TEXT("L_FirstLight_Graybox")))
    {
        return false;
    }

    const auto* Game = World->GetGameInstance();
    const auto* War = IsValid(Game) ? Game->GetSubsystem<UBHWarSubsystem>() : nullptr;
    if (!IsValid(War)) { return false; }

    const auto& Progress = War->GetCampaignProgression();
    const auto& Result = Progress.LastAfterAction;
    return Progress.SuccessfulOperations >= 2 && Result.bSucceeded &&
        Result.OperationType == EBHWarPriorityType::Defend && Result.SectorID == TEXT("KoronaCrossroads") &&
        War->GetSectorState(Result.SectorID).Owner == EBHWarFaction::Friendly;
}

TArray<ABHEnemySoldier*> BHOperationRoute::FindAssaultGarrison(const UWorld* World)
{
    TArray<ABHEnemySoldier*> Guards;
    if (IsValid(World))
    {
        for (TActorIterator<ABHEnemySoldier> It(World); It; ++It)
        {
            if (IsValid(*It) && It->ActorHasTag(TEXT("BH_Auto_AttackA_Garrison")) && !It->IsDead())
            {
                Guards.Add(*It);
            }
        }
    }
    return Guards;
}

APlayerStart* BHOperationRoute::FindStagingShelter(
    const UWorld* World, const FVector& CompoundCenter, ABHDoor*& OutDoor)
{
    OutDoor = nullptr;
    if (!IsValid(World)) { return nullptr; }
    for (TActorIterator<ABHDoor> It(World); It; ++It)
    {
        if (It->GetPersistenceID() == TEXT("FirstLightSecurityDoor"))
        {
            OutDoor = *It;
            break;
        }
    }
    if (!IsValid(OutDoor)) { return nullptr; }

    // The strategic FOB is outside the walkable part of First Light.
    for (TActorIterator<APlayerStart> It(World); It; ++It)
    {
        if (OutDoor->IsAcrossDoorway(It->GetActorLocation(), CompoundCenter))
        {
            return *It;
        }
    }
    return nullptr;
}

bool BHOperationRoute::TryFindShelterArrival(ACharacter& Player, FVector& OutLocation, FRotator& OutRotation)
{
    UWorld* World = Player.GetWorld();
    const auto Compound = Resolve(World, TEXT("KoronaCrossroads"), EBHWarPriorityType::Defend,
        0, Player.GetActorLocation(), Player.GetActorForwardVector());
    if (!Compound.bDefendingCapturedCompound) { return false; }
    ABHDoor* Door = nullptr;
    const APlayerStart* Shelter = FindStagingShelter(World, Compound.Center, Door);
    if (!IsValid(Shelter)) { return false; }

    const FVector Start = Shelter->GetActorLocation();
    const FVector Approach = Start - Compound.Center;
    FVector Location;
    FRotator Facing;
    // Reuse the capsule sweep and walkable-floor test. Reject alternative
    // insertion angles outside the shelter, including a roof above it.
    if (!BHOperationPlacement::TryFindGroundedInsertion(Player, Compound.Center,
            static_cast<float>(Approach.Size2D()), Location, Facing, Approach) ||
        FVector::DistSquared2D(Start, Location) > FMath::Square(100.0) ||
        FMath::Abs(Start.Z - Location.Z) > 75.0)
    {
        return false;
    }
    OutLocation = Location;
    OutRotation = Facing;
    return true;
}

bool BHOperationRoute::ReturnFromFirstLight(ACharacter& Player)
{
    UWorld* World = Player.GetWorld();
    AController* Controller = Player.GetController();
    UCharacterMovementComponent* Movement = Player.GetCharacterMovement();
    if (!Player.HasAuthority() || !IsValid(World) || !IsValid(Controller) || !IsValid(Movement) ||
        Player.GetAttachParentActor() || !World->GetMapName().EndsWith(TEXT("L_FirstLight_Graybox")))
    {
        return false;
    }

    // The compound marker and door identify the playable shelter even
    // when the strategic defense order has not been committed.
    ABHDoor* Door = nullptr;
    const APlayerStart* Shelter = nullptr;
    for (TActorIterator<ABHOperationSiteMarker> It(World); It; ++It)
    {
        if (It->GetOperationSitePersistenceID() == TEXT("FirstLightAttackA"))
        {
            Shelter = FindStagingShelter(World, It->GetActorLocation(), Door);
            break;
        }
    }
    if (!IsValid(Shelter) || !IsValid(Door)) { return false; }

    const FVector Start = Shelter->GetActorLocation();
    const FVector Forward = (Door->GetActorLocation() - Start).GetSafeNormal2D();
    const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward);
    if (Forward.IsNearlyZero()) { return false; }

    // Each arrival occupies its capsule before the next player is placed.
    // Search only the shelter floor. Never fall back to a roof or the FOB.
    for (double Depth : {0.0, 120.0, 240.0, 360.0})
    {
        for (double Side : {0.0, 105.0, -105.0, 210.0, -210.0})
        {
            const FVector Slot = Start + Forward * Depth + Right * Side;
            FVector Arrival;
            FRotator Facing;
            if (!BHOperationPlacement::TryFindGroundedInsertion(Player, Slot + Forward * 300.0,
                    300.0f, Arrival, Facing, -Forward) ||
                FMath::Abs(Start.Z - Arrival.Z) > 75.0)
            {
                continue;
            }
            if (Player.SetActorLocationAndRotation(Arrival, Facing, false, nullptr, ETeleportType::TeleportPhysics))
            {
                Movement->StopMovementImmediately();
                Controller->SetControlRotation(Facing);
                if (!Controller->IsLocalController()) { Controller->ClientSetLocation(Arrival, Facing); }
                Player.ForceNetUpdate();
                UE_LOG(LogTemp, Display, TEXT("BH_FIRST_LIGHT_RETURN player=%s location=%s"),
                    *Player.GetName(), *Arrival.ToCompactString());
                return true;
            }
        }
    }
    return false;
}

FBHOperationDestination BHOperationRoute::ResolveDeployment(
    const UWorld* World,
    FName SectorID,
    EBHWarPriorityType Type,
    int32 VariationIndex,
    const FVector& PlayerLocation,
    const FVector& PlayerForward)
{
    // Only these orders start a director in ABHCharacter::StartOpenWorldOperationDirector.
    if (Type == EBHWarPriorityType::Attack || Type == EBHWarPriorityType::Defend ||
        Type == EBHWarPriorityType::Raid)
    {
        return Resolve(World, SectorID, Type, VariationIndex, PlayerLocation, PlayerForward);
    }
    return FindSector(World, SectorID, PlayerLocation);
}

void BHOperationRoute::ApplyForceModifiers(FBHWarOperationForcePackage& Forces, int32 VariationIndex)
{
    Forces.AttackEnemyCount = FMath::Max(3, Forces.AttackEnemyCount);
    Forces.AttackReinforcementWaveCount = FMath::Max(1, Forces.AttackReinforcementWaveCount);
    Forces.AttackReinforcementsPerWave = FMath::Max(2, Forces.AttackReinforcementsPerWave);
    Forces.FriendlySupportCount = FMath::Max(1, Forces.FriendlySupportCount);
    if (VariationIndex == 1)
    {
        ++Forces.AttackEnemyCount;
        Forces.AttackReinforcementWaveCount = FMath::Max(2, Forces.AttackReinforcementWaveCount);
        ++Forces.DefenseEnemiesPerWave;
    }
}

FBHOperationDestination BHOperationRoute::Resolve(
    const UWorld* World,
    FName SectorID,
    EBHWarPriorityType Type,
    int32 VariationIndex,
    const FVector& PlayerLocation,
    const FVector& PlayerForward)
{
    FBHOperationDestination Result = FindSector(World, SectorID, PlayerLocation);
    const bool bAlternate = VariationIndex == 1;
    switch (Type)
    {
        case EBHWarPriorityType::Defend:
            Result.Family = TEXT("Defense");
            Result.Variation = bAlternate ? TEXT("B_Breach") : TEXT("A_Hold");
            break;
        case EBHWarPriorityType::Raid:
            Result.Family = TEXT("Raid");
            Result.Variation = bAlternate ? TEXT("B_Contested") : TEXT("A_Clean");
            break;
        case EBHWarPriorityType::Resupply:
            Result.Family = TEXT("Resupply");
            Result.Variation = bAlternate ? TEXT("B_Water") : TEXT("A_Convoy");
            break;
        default:
            Result.Family = TEXT("Attack");
            Result.Variation = bAlternate && Type == EBHWarPriorityType::Attack
                ? TEXT("B_Offset") : TEXT("A_Baseline");
            break;
    }

    if (!IsValid(World))
    {
        return Result;
    }

    // First Light's separate facility pad has no path from the shelter.
    // Counterattacks on the newly captured site use the same playable compound.
    if (!Result.Anchor && Type == EBHWarPriorityType::Defend && !bAlternate &&
        SectorID == TEXT("KoronaCrossroads") &&
        (IsKoronaCompoundHeld(World) || HasFirstLightVictory(World)))
    {
        for (TActorIterator<ABHOperationSiteMarker> It(World); It; ++It)
        {
            if (It->GetOperationSitePersistenceID() == TEXT("FirstLightAttackA"))
            {
                Result.Center = It->GetActorLocation();
                Result.bAuthored = true;
                Result.bDefendingCapturedCompound = true;
                Result.Variation = TEXT("A_Counterattack");
                return Result;
            }
        }
    }

    // Attack A is still the opening security-door assault. Once the
    // crossroads belong to the squad, North Pass gets its own roadblock.
    if (!Result.Anchor && !bAlternate && Type == EBHWarPriorityType::Attack &&
        SectorID == TEXT("NorthPass") && IsKoronaCompoundHeld(World))
    {
        for (TActorIterator<ABHOperationSiteMarker> It(World); It; ++It)
        {
            if (ABHFirstLightPass::Supports(**It))
            {
                Result.Center = ABHFirstLightPass::ObjectiveFor(**It);
                Result.bAuthored = true;
                Result.bPassAssault = true;
                Result.Variation = TEXT("A_PassCheckpoint");
                return Result;
            }
        }
    }

    // Keep the assault and subsequent defense on the same loading apron.
    // The raid still uses its own marker and rules.
    if (!Result.Anchor && bAlternate &&
        (Type == EBHWarPriorityType::Attack || Type == EBHWarPriorityType::Defend) &&
        SectorID == TEXT("EasternDepot") && World->GetNetMode() == NM_Standalone)
    {
        const bool bDefense = Type == EBHWarPriorityType::Defend;
        const auto* Game = World->GetGameInstance();
        const auto* War = IsValid(Game) ? Game->GetSubsystem<UBHWarSubsystem>() : nullptr;
        for (TActorIterator<ABHOperationSiteMarker> It(World); It; ++It)
        {
            if (ABHFirstLightDepot::Supports(**It) && (!bDefense ||
                (IsValid(War) && War->GetSectorState(SectorID).Owner == EBHWarFaction::Friendly)))
            {
                Result.Center = ABHFirstLightDepot::ObjectiveFor(**It);
                Result.bAuthored = true;
                Result.bDepotAssault = !bDefense;
                Result.bDefendingCapturedDepot = bDefense;
                Result.Variation = bDefense ? TEXT("B_ReceivingBays") : TEXT("B_FreightYard");
                return Result;
            }
        }
    }

    // Keep the follow-up defense on the bridge that just changed hands.
    // The generic Defense B pad is disconnected from both river banks.
    if (!Result.Anchor && bAlternate && Type == EBHWarPriorityType::Defend &&
        SectorID == TEXT("SouthBridge") && World->GetNetMode() == NM_Standalone)
    {
        const auto* Game = World->GetGameInstance();
        const auto* War = IsValid(Game) ? Game->GetSubsystem<UBHWarSubsystem>() : nullptr;
        if (IsValid(War) && War->GetSectorState(SectorID).Owner == EBHWarFaction::Friendly)
        {
            for (TActorIterator<ABHOperationSiteMarker> It(World); It; ++It)
            {
                if (ABHFirstLightBridge::Supports(**It))
                {
                    Result.Center = It->GetActorLocation();
                    Result.bAuthored = true;
                    Result.bDefendingCapturedBridge = true;
                    Result.Variation = TEXT("B_WestBank");
                    return Result;
                }
            }
        }
    }

    // An authored marker takes precedence even on maps without sector anchors.
    for (TActorIterator<ABHOperationSiteMarker> It(World); It; ++It)
    {
        if (IsValid(*It) && It->GetOperationFamily() == Result.Family &&
            It->GetOperationVariation() == Result.Variation)
        {
            Result.Center = It->GetActorLocation();
            Result.bAuthored = true;
            Result.bBridgeAssault = !Result.Anchor && Type == EBHWarPriorityType::Attack &&
                bAlternate && SectorID == TEXT("SouthBridge") && ABHFirstLightBridge::Supports(**It);
            return Result;
        }
    }

    if (bAlternate)
    {
        const FVector Direction = PlayerForward.GetSafeNormal2D();
        Result.Center += Direction.IsNearlyZero()
            ? FVector(1200.0f, -800.0f, 0.0f)
            : FVector(-Direction.Y, Direction.X, 0.0f) * 1400.0f;
    }
    return Result;
}

FString BHOperationRoute::FormatDistance(float DistanceCentimeters)
{
    if (DistanceCentimeters <= 0.0f) { return TEXT("0 M"); }
    if (DistanceCentimeters < 100.0f) { return TEXT("<1 M"); }
    return DistanceCentimeters < 100000.0f
        ? FString::Printf(TEXT("%d M"), FMath::RoundToInt(DistanceCentimeters / 100.0f))
        : FString::Printf(TEXT("%.1f KM"), DistanceCentimeters / 100000.0f);
}

FText BHOperationRoute::SectorLabel(const UWorld* World, FName SectorID)
{
    const UGameInstance* GameInstance = IsValid(World) ? World->GetGameInstance() : nullptr;
    const UBHWarSubsystem* War = GameInstance ? GameInstance->GetSubsystem<UBHWarSubsystem>() : nullptr;
    if (IsValid(War) && !SectorID.IsNone())
    {
        const FBHWarSectorState Sector = War->GetSectorState(SectorID);
        if (Sector.SectorID == SectorID && !Sector.DisplayName.IsEmpty())
        {
            return Sector.DisplayName;
        }
    }
    return FText::FromName(SectorID);
}

FText BHOperationRoute::Label(EBHWarPriorityType Type, int32 VariationIndex)
{
    if (VariationIndex != 1)
    {
        return NSLOCTEXT("BrokenHorizon", "OpenWorldOperationVariationBaseline",
            "ROUTE A // BASELINE APPROACH");
    }
    return Type == EBHWarPriorityType::Resupply
        ? NSLOCTEXT("BrokenHorizon", "OpenWorldOperationVariationWaterCrossing",
            "ROUTE B // WATER CROSSING REQUIRED")
        : NSLOCTEXT("BrokenHorizon", "OpenWorldOperationVariationOffsetApproach",
            "ROUTE B // OFFSET APPROACH");
}
