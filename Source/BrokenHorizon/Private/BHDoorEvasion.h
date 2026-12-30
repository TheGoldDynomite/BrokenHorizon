#pragma once

#include "CoreMinimal.h"

// All points are relative to the closed leaf, even on the walk back to staging.
namespace BHDoorEvasion
{
constexpr double AdminLimit = -400.0;
constexpr double ClearOfLeaf = -245.0;

struct FLaneExit
{
    FVector Goal;
    double WallRun;
};

inline FLaneExit PlanExit(const FVector& Here, const FVector& Threat, double Travel)
{
    const double DesiredX = Here.X + (Here.X < Threat.X ? -Travel : Travel);
    return { FVector(FMath::Max(AdminLimit, DesiredX), 0.0, Here.Z),
        DesiredX < AdminLimit ? Travel : 0.0 };
}

inline FVector WallGoal(const FVector& Here, const FVector& Threat, double Travel, bool bAlternate)
{
    const double Away = Here.Y < Threat.Y ? -1.0 : 1.0;
    return FVector(FMath::Min(Here.X, -320.0),
        Here.Y + (bAlternate ? -Away : Away) * Travel, Here.Z);
}

inline bool CanRunAlongWall(const FVector& Here, const FVector& Threat, const FVector& Projected)
{
    // Do not let nav projection turn a dodge back into the doorway, through
    // the wall or towards the grenade, even if the far end is safer.
    const FVector Delta = Projected - Here;
    return Here.X <= ClearOfLeaf && Projected.X <= ClearOfLeaf &&
        Projected.X >= AdminLimit && FMath::Abs(Delta.Y) > 100.0 &&
        Delta.X * (Here.X - Threat.X) + Delta.Y * (Here.Y - Threat.Y) >= 0.0;
}
}
