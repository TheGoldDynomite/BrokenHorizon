#include "BHOperationDestination.h"

#include "BHOperationSiteMarker.h"
#include "BHSectorAnchor.h"
#include "BHWarOperationRules.h"
#include "EngineUtils.h"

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

    // An authored marker takes precedence even on maps without sector anchors.
    for (TActorIterator<ABHOperationSiteMarker> It(World); It; ++It)
    {
        if (IsValid(*It) && It->GetOperationFamily() == Result.Family &&
            It->GetOperationVariation() == Result.Variation)
        {
            Result.Center = It->GetActorLocation();
            Result.bAuthored = true;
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
