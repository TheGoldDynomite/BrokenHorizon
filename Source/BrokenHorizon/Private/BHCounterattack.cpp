#include "BHCounterattack.h"
#include "BHWarTypes.h"

namespace
{
enum class ECompoundApproach { Flanks, Corridor, Split };

ECompoundApproach GetCompoundApproach(int32 Wave)
{
    if (Wave == 1) { return ECompoundApproach::Flanks; }
    if (Wave == 2) { return ECompoundApproach::Corridor; }
    return ECompoundApproach::Split;
}

FText GetApproachLabel(int32 Wave, const FBHOpenWorldOperationState& State)
{
    if (State.bDefendingCapturedDepot)
    {
        if (Wave <= 1) { return NSLOCTEXT("BrokenHorizon", "DepotFreightPush", "FREIGHT LANE"); }
        if (Wave == 2) { return NSLOCTEXT("BrokenHorizon", "DepotRailPush", "RAIL SPUR"); }
        if (Wave == 3) { return NSLOCTEXT("BrokenHorizon", "DepotRearPush", "REAR ALLEYS"); }
        return NSLOCTEXT("BrokenHorizon", "DepotGatePush", "BOTH GATE LANES");
    }
    if (State.bDefendingCapturedBridge)
    {
        if (Wave <= 1) { return NSLOCTEXT("BrokenHorizon", "BridgeDefenseRoad", "ROAD"); }
        if (Wave == 2) { return NSLOCTEXT("BrokenHorizon", "BridgeDefenseWalkway", "WALKWAY"); }
        return NSLOCTEXT("BrokenHorizon", "BridgeDefenseSplit", "ROAD + WALKWAY");
    }
    switch (GetCompoundApproach(Wave))
    {
    case ECompoundApproach::Flanks:
        return NSLOCTEXT("BrokenHorizon", "KoronaFlanks", "BOTH FLANKS");
    case ECompoundApproach::Corridor:
        return NSLOCTEXT("BrokenHorizon", "KoronaCorridor", "COMMS CORRIDOR");
    default:
        return NSLOCTEXT("BrokenHorizon", "KoronaSplit", "COMMS + FLANK");
    }
}
}

FVector BHCounterattack::SpawnOffset(int32 Wave, int32 EnemyIndex, int32 AttemptIndex)
{
    // These openings lead to the objective inside First Light's solid perimeter.
    // Try another clear position in the same lane before crossing to the other side.
    static const FVector Slots[] = {
        FVector(900, -680, 95), FVector(900, 680, 95),
        FVector(1000, -145, 95), FVector(1000, 145, 95),
        FVector(480, -680, 95), FVector(480, 680, 95)
    };
    static constexpr int32 Flanks[] = {0, 1, 4, 5, 2, 3};
    static constexpr int32 Corridor[] = {2, 3, 0, 1, 4, 5};
    static constexpr int32 Split[] = {0, 3, 4, 2, 1, 5};
    const auto Approach = GetCompoundApproach(Wave);
    const int32* Order = Approach == ECompoundApproach::Flanks ? Flanks :
        Approach == ECompoundApproach::Corridor ? Corridor : Split;
    // Try every slot exactly once, favoring the requested side for the first three attempts.
    static constexpr int32 Retry[] = {0, 2, 4, 1, 3, 5};
    const int32 Offset = Retry[AttemptIndex % UE_ARRAY_COUNT(Retry)];
    return Slots[Order[(EnemyIndex + Offset) % UE_ARRAY_COUNT(Slots)]];
}

FBHCounterattackDisplay BHCounterattack::Describe(const FBHOpenWorldOperationState& State,
    float HoldDuration, float BreachDuration, bool bOverrun, bool bHoldingCenter)
{
    FBHCounterattackDisplay Display;
    const bool bBridge = State.bDefendingCapturedBridge;
    const bool bDepot = State.bDefendingCapturedDepot;
    if ((!State.bDefendingCapturedCompound && !bBridge && !bDepot) || !State.bOperationActivated)
    {
        return Display;
    }
    Display.WaveCount = FMath::Max(1, State.DefenseWaveCount);
    const int32 Wave = FMath::Clamp(State.CurrentWave, 1, Display.WaveCount);
    Display.ClearedWaves = (State.bWaitingForWave || State.bSecuringObjective) ? Wave : Wave - 1;
    const FText Support = FText::Format(NSLOCTEXT("BrokenHorizon", "KoronaSupport", "SUPPORT {0}/{1}"),
        FText::AsNumber(State.LivingAllyCount), FText::AsNumber(State.FriendlySupportCount));
    if ((bBridge || bDepot) && State.CurrentWave == 0 && State.bWaitingForWave)
    {
        Display.ClearedWaves = 0;
        const FText Prompt = bDepot
            ? (State.bDepotResupplied
                ? NSLOCTEXT("BrokenHorizon", "DepotReady", "PREPARE BAYS // {0} s\nSQUAD RESTOCKED // WATCH FREIGHT // {1}")
                : NSLOCTEXT("BrokenHorizon", "DepotPrepare", "PREPARE BAYS // {0} s\nSQUAD SUPPLY ON LEFT // {1}"))
            : (State.bBridgeResupplied
                ? NSLOCTEXT("BrokenHorizon", "BridgeReady", "PREPARE WEST BANK // {0} s\nSQUAD RESTOCKED // WATCH ROAD // {1}")
                : NSLOCTEXT("BrokenHorizon", "BridgePrepare", "PREPARE WEST BANK // {0} s\nSQUAD SUPPLY ON LEFT // {1}"));
        Display.Status = FText::Format(Prompt,
            FText::AsNumber(FMath::Max(0, FMath::CeilToInt(State.SecondsUntilNextWave))), Support);
        return Display;
    }
    if (bOverrun)
    {
        Display.bOverrun = true;
        Display.TimedProgress = FMath::Clamp(State.DefenseBreachProgress / FMath::Max(1.f, BreachDuration), 0.f, 1.f);
        Display.Status = FText::Format(NSLOCTEXT("BrokenHorizon", "KoronaRetake",
            "LINE BREACHED // {0} s TO RETAKE\nMOVE TO CENTER // HOSTILES {1} // {2}"),
            FText::AsNumber(FMath::Max(0, FMath::CeilToInt(BreachDuration - State.DefenseBreachProgress))),
            FText::AsNumber(State.LivingEnemyCount), Support);
    }
    else if (State.bSecuringObjective)
    {
        Display.bSecuring = true;
        Display.TimedProgress = FMath::Clamp(State.ObjectiveSecureProgress / FMath::Max(0.1f, HoldDuration), 0.f, 1.f);
        Display.Status = FText::Format(bHoldingCenter
            ? NSLOCTEXT("BrokenHorizon", "KoronaHold", "HOLD CENTER // {0} s REMAINING\nALL WAVES CLEAR // {1}")
            : NSLOCTEXT("BrokenHorizon", "KoronaMove", "RETURN TO CENTER // HOLD FOR {0} s\nALL WAVES CLEAR // {1}"),
            FText::AsNumber(FMath::Max(0, FMath::CeilToInt(HoldDuration - State.ObjectiveSecureProgress))), Support);
    }
    else if (State.bWaitingForWave && Wave < Display.WaveCount)
    {
        Display.Status = FText::Format(NSLOCTEXT("BrokenHorizon", "KoronaPrepare",
            "WAVE {0}/{1} CLEAR // {2}\nNEXT ASSAULT IN {3} s // {4}"),
            FText::AsNumber(Wave), FText::AsNumber(Display.WaveCount), Support,
            FText::AsNumber(FMath::Max(0, FMath::CeilToInt(State.SecondsUntilNextWave))), GetApproachLabel(Wave + 1, State));
    }
    else
    {
        Display.Status = FText::Format(NSLOCTEXT("BrokenHorizon", "KoronaCombat",
            "DEFEND // WAVE {0}/{1} // {2}\nHOSTILES {3} // LOSSES {4} // {5}"),
            FText::AsNumber(Wave), FText::AsNumber(Display.WaveCount), GetApproachLabel(Wave, State),
            FText::AsNumber(State.LivingEnemyCount), FText::AsNumber(State.EnemyCasualties), Support);
    }
    return Display;
}
