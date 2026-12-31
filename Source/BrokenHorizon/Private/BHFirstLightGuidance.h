#pragma once

#include "BHMissionData.h"
#include "BHObjectiveComponent.h"

namespace BHFirstLight
{
// The same level hosts follow-up orders, some of which reuse EliminateGuard.
// Only the authored four-stop introduction should point players to these signs.
inline bool IsOpeningRoute(const UBHObjectiveComponent& Objectives)
{
    const UBHMissionData* Mission = Objectives.GetActiveMissionData();
    if (!IsValid(Mission) || Objectives.IsRuntimeMission()) { return false; }
    const auto& Steps = Mission->Objectives;
    return Steps.Num() == 4 &&
        Steps[0].ObjectiveID == BHObjectiveIds::FindRedKeycard &&
        Steps[1].ObjectiveID == BHObjectiveIds::UnlockSecurityDoor &&
        Steps[2].ObjectiveID == BHObjectiveIds::EliminateGuard &&
        Steps[3].ObjectiveID == BHObjectiveIds::ReachExtraction;
}

inline bool RequireAdminCard(FName DoorID, const UBHObjectiveComponent& Objectives)
{
    return DoorID == TEXT("FirstLightSecurityDoor") &&
        Objectives.GetCurrentObjectiveID() == BHObjectiveIds::FindRedKeycard && IsOpeningRoute(Objectives);
}

inline bool ApplyOpeningGuidance(UBHObjectiveComponent& Objectives)
{
    if (!IsOpeningRoute(Objectives)) { return false; }
    Objectives.SetObjectiveDisplayOverride(BHObjectiveIds::FindRedKeycard,
        NSLOCTEXT("BrokenHorizon", "FirstLightFindCard", "Take the red keycard inside 01 Admin"));
    Objectives.SetObjectiveDisplayOverride(BHObjectiveIds::UnlockSecurityDoor,
        NSLOCTEXT("BrokenHorizon", "FirstLightUseCard", "Use the card at 02 Security"));
    Objectives.SetObjectiveDisplayOverride(BHObjectiveIds::EliminateGuard,
        NSLOCTEXT("BrokenHorizon", "FirstLightClearComms", "Clear the guards at 03 Comms"));
    Objectives.SetObjectiveDisplayOverride(BHObjectiveIds::ReachExtraction,
        NSLOCTEXT("BrokenHorizon", "FirstLightToRally", "Double back. Take an outer lane to 04 Rally"));
    return true;
}
}
