#pragma once

#include "CoreMinimal.h"

// Surveyed playable bounds, in centimetres. The original water plane began
// at 4300 inside Comms. FL_Ground actually ends at 8700. The east quay
// runs from 12350 to 13050 and is 120 cm above the waterline.
namespace BHFirstLight::Landing
{
inline const FVector RouteCenter(10700, 300, 0);
inline const FVector RouteHalf(2000, 900, 120);
inline const FVector Berth(8925, 300, 0);

inline bool IsRoute(const FVector& Center, const FVector& Half)
{
    return (Center.Equals({8500, 300, 0}, 0.1) && Half.Equals({4200, 900, 120}, 0.1)) ||
        (Center.Equals(RouteCenter, 0.1) && Half.Equals(RouteHalf, 0.1));
}

inline bool RepairLegacyPose(FTransform& Pose)
{
    const FVector Point = Pose.GetLocation();
    // Original editor Z, or the waterline Z written by the first game tick.
    if (FVector::DistSquared2D(Point, {5000, 300, 0}) > 1.0 ||
        (FMath::Abs(Point.Z) > 1.0 && FMath::Abs(Point.Z - 110.0) > 1.0) ||
        Pose.GetRotation().GetForwardVector().Z < 0.999) { return false; }
    Pose.SetLocation(Berth);
    Pose.SetRotation(FQuat::Identity);
    return true;
}

inline FVector ConstrainToChannel(FVector Point, const FQuat& Rotation, const FVector& Hull)
{
    // Keep all corners on water even when turning in place at a bank.
    const FVector Margin = Rotation.GetForwardVector().GetAbs() * Hull.X +
        Rotation.GetRightVector().GetAbs() * Hull.Y;
    // Leave the shallows, the two corner stones and the timber fenders clear.
    const FVector Low = FVector(8700, -200, 0) + Margin;
    const FVector High = FVector(12290, 800, 0) - Margin;
    Point.X = FMath::Clamp(Point.X, Low.X, High.X);
    Point.Y = FMath::Clamp(Point.Y, Low.Y, High.Y);
    return Point;
}
}
