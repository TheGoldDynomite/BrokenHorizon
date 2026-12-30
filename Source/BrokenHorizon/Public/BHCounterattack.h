#pragma once

#include "CoreMinimal.h"

struct FBHOpenWorldOperationState;

// Local presentation of the friendly compound. No new save or replication fields.
struct FBHCounterattackDisplay
{
    FText Status;
    int32 WaveCount = 0;
    int32 ClearedWaves = 0;
    float TimedProgress = -1.0f;
    bool bOverrun = false;
    bool bSecuring = false;
};

namespace BHCounterattack
{
    FVector SpawnOffset(int32 Wave, int32 EnemyIndex, int32 AttemptIndex);

    FBHCounterattackDisplay Describe(const FBHOpenWorldOperationState& State,
        float HoldDuration, float BreachDuration, bool bOverrun, bool bHoldingCenter);
}
