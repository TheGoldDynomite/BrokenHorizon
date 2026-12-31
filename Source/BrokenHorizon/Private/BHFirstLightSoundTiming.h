#pragma once

#include "CoreMinimal.h"

namespace BHFirstLight::Sound
{
inline constexpr int32 ReloadCount = 3;

// The donor magazine moves away at 14% and seats at 62%. The audio
// transients have fixed lead-ins even when a second tap speeds up the pose.
inline float ReloadStart(int32 Stage, float Duration)
{
    constexpr float Pose[] = {0.14f, 0.35f, 0.62f};
    constexpr float LeadIn[] = {0.10f, 0.06f, 0.07f};
    static_assert(UE_ARRAY_COUNT(Pose) == ReloadCount && UE_ARRAY_COUNT(LeadIn) == ReloadCount);
    check(Stage >= 0 && Stage < ReloadCount);
    return FMath::Max(0.f, Duration * Pose[Stage] - LeadIn[Stage]);
}
}
