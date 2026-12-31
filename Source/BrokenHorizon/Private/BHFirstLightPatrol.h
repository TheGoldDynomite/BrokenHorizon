#pragma once

#include "CoreMinimal.h"

// First Light only. The tagged vehicle is parked on the north side of Rally.
// Keep the same set of hit surfaces on servers, in the graybox and with local art.
namespace BHFirstLight::Patrol
{
inline const FVector Center(8125, 410, 92);
inline const FBox Chassis = FBox::BuildAABB(Center, FVector(221, 84, 40));
inline const FBox Cabin = FBox::BuildAABB(Center + FVector(65, 0, 64), FVector(150, 72, 24));
inline const FBox Mount = FBox::BuildAABB(Center + FVector(0, 0, 130), FVector(23, 23, 40));
inline const FVector WheelExtent(36, 17, 40);

inline bool Matches(const FString& Map, FName ID, bool bTagged, const FVector& Placed)
{
    return bTagged && ID == TEXT("FirstLightArmoredThreat01") &&
        Map.EndsWith(TEXT("L_FirstLight_Graybox")) &&
        (Placed.Equals(FVector(7600, 300, 120), 1.0) || Placed.Equals(Center, 1.0));
}

// The source meshes have +Y forward. Preserve the hinge in the manufacturer's
// model space when the head moves independently of the three stationary feet.
inline constexpr double TruckScale = 0.589;
inline constexpr double MountScale = 0.023;
inline constexpr double BoreHeight = 16;
inline constexpr double BarrelLength = 63;
inline const FVector BodyPivot(Center.X, Center.Y, 10.87);
inline const FVector StandPivot = BodyPivot + FVector(0, 0, 292 * TruckScale + 1466 * MountScale);
inline const FVector HeadOffset(0, 0, 742 * MountScale);
inline const FVector Hinge = StandPivot + HeadOffset;

inline FTransform HeadTransform(const FRotator& Aim)
{
    const FQuat Rotation = Aim.Quaternion() * FRotator(0, -90, 0).Quaternion();
    return FTransform(Rotation, Hinge - Rotation.RotateVector(HeadOffset), FVector(MountScale));
}

inline FVector Breech(const FRotator& Aim)
{
    return Hinge + Aim.RotateVector(FVector(0, 0, BoreHeight));
}

inline FVector Muzzle(const FRotator& Aim)
{
    return Breech(Aim) + Aim.Vector() * BarrelLength;
}

inline bool SolveShot(const FVector& Target, FRotator& Aim)
{
    const FVector Offset = Target - Hinge;
    const double Distance = Offset.Size();
    if (Distance <= 80 || !FMath::IsFinite(Distance))
    {
        return false;
    }
    Aim = Offset.Rotation();
    // The bore lies above the hinge, even after elevation.
    Aim.Pitch -= FMath::RadiansToDegrees(FMath::Asin(BoreHeight / Distance));
    if (Aim.Pitch < -30 || Aim.Pitch > 35)
    {
        return false;
    }

    // World traces ignore the entire owning actor. Do not shoot through our
    // own roof when an opponent gets close to the side of the vehicle.
    const FVector Start = Breech(Aim);
    return !FMath::LineBoxIntersection(Cabin, Start, Target, Target - Start) &&
           !FMath::LineBoxIntersection(Chassis, Start, Target, Target - Start);
}

inline bool Traverse(FRotator& Current, const FRotator& Desired, float Seconds)
{
    Current = FMath::RInterpConstantTo(Current, Desired, Seconds, 120.f);
    if (!Current.Equals(Desired, 0.25))
    {
        return false;
    }
    Current = Desired;
    return true;
}
}
