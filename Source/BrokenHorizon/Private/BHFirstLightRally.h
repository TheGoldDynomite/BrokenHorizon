#pragma once

#include "CoreMinimal.h"

namespace BHFirstLight
{
enum class ERallyHold : uint8 { None, Aid, Medkit, Replacement };

// Both a casualty and a stabilized player have 1 HP. Neither can walk
// to staging. A replacement is ready only once the normal respawn finishes.
inline ERallyHold MemberHold(bool bAlive, bool bIncapacitated, bool bStabilized)
{
    if (!bAlive) { return ERallyHold::Replacement; }
    if (!bIncapacitated) { return ERallyHold::None; }
    return bStabilized ? ERallyHold::Medkit : ERallyHold::Aid;
}
}
