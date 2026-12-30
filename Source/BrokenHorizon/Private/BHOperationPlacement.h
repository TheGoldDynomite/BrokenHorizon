#pragma once

#include "CoreMinimal.h"

class ACharacter;

namespace BHOperationPlacement
{
// Queries only. A specified approach confines the sweep to the intended
// bank at the requested distance. Failure leaves both outputs untouched.
bool TryFindGroundedInsertion(
    ACharacter& Character,
    const FVector& Center,
    float PreferredDistance,
    FVector& OutLocation,
    FRotator& OutRotation,
    const FVector& RequiredApproach = FVector::ZeroVector
);
}
