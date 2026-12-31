#pragma once

#include "CoreMinimal.h"

class ABHCharacter;
class APawn;
class UObject;

namespace BHPlayerResolver
{
    // Check the pawn selected by the controller, including its actual driver.
    // A wounded player awaiting treatment is alive at 1 HP.
    BROKENHORIZON_API bool CanBeTargeted(const APawn* Pawn);

    BROKENHORIZON_API APawn* FindCombatPawn(
        const UObject* WorldContextObject,
        int32 PlayerIndex = 0
    );

    BROKENHORIZON_API ABHCharacter* Find(
        const UObject* WorldContextObject,
        int32 PlayerIndex = 0
    );
}
