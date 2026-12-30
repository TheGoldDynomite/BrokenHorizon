#pragma once

#include "CoreMinimal.h"
#include "BHCombatantArchetype.generated.h"

UENUM(BlueprintType)
enum class EBHCombatantArchetype : uint8
{
    Rifleman,
    Scout,
    Gunner
};
