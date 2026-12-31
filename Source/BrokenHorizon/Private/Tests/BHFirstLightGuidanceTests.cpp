#if WITH_DEV_AUTOMATION_TESTS

#include "BHFirstLightGuidance.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBHFirstLightGuidanceTest,
    "BrokenHorizon.FirstLight.Guidance.AuthoredRouteOnly",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter
)

bool FBHFirstLightGuidanceTest::RunTest(const FString& Parameters)
{
    (void)Parameters;
    auto* Mission = NewObject<UBHMissionData>();
    auto* Objectives = NewObject<UBHObjectiveComponent>();
    const FName Order[] = {BHObjectiveIds::FindRedKeycard, BHObjectiveIds::UnlockSecurityDoor,
        BHObjectiveIds::EliminateGuard, BHObjectiveIds::ReachExtraction};
    for (FName Step : Order)
    {
        FBHObjectiveDefinition& Definition = Mission->Objectives.AddDefaulted_GetRef();
        Definition.ObjectiveID = Step;
        Definition.DisplayText = FText::FromName(Step);
    }
    Objectives->StartMission(Mission);
    TestTrue(TEXT("Authored First Light sequence recognized"), BHFirstLight::ApplyOpeningGuidance(*Objectives));
    const FName Security(TEXT("FirstLightSecurityDoor"));
    TestTrue(TEXT("Early Security interaction cannot spend a charge"),
        BHFirstLight::RequireAdminCard(Security, *Objectives));
    TestFalse(TEXT("Other doors remain breachable"),
        BHFirstLight::RequireAdminCard(TEXT("OtherDoor"), *Objectives));
    const TCHAR* Landmarks[] = {TEXT("01 Admin"), TEXT("02 Security"), TEXT("03 Comms"), TEXT("04 Rally")};
    for (int32 Step = 0; Step < UE_ARRAY_COUNT(Order); ++Step)
    {
        const FText Cue = Objectives->ResolveObjectiveDisplayText(Order[Step]);
        TestTrue(TEXT("Cue names the matching sign"), Cue.ToString().Contains(Landmarks[Step]));
    }
    TestEqual(TEXT("Guidance does not move the current step"), Objectives->GetCurrentObjectiveID(), Order[0]);
    TestTrue(TEXT("Guidance does not complete the mission"), Objectives->GetCompletedObjectiveIDs().IsEmpty());
    TestEqual(TEXT("The source asset is unchanged"), Mission->Objectives[0].DisplayText.ToString(), Order[0].ToString());
    TestTrue(TEXT("Completing Admin advances normally"), Objectives->CompleteObjectiveByID(Order[0]));
    TestFalse(TEXT("The pre-card guard ends on collection"), BHFirstLight::RequireAdminCard(Security, *Objectives));

    Objectives->ClearMissionState();
    Objectives->StartRuntimeMission(Mission->Objectives);
    TestFalse(TEXT("Even an identical runtime order keeps its own text"), BHFirstLight::ApplyOpeningGuidance(*Objectives));
    TestFalse(TEXT("Later operations still allow breaching"), BHFirstLight::RequireAdminCard(Security, *Objectives));
    TestEqual(TEXT("Runtime guard cue stays intact"),
        Objectives->ResolveObjectiveDisplayText(Order[2]).ToString(), Order[2].ToString());

    Objectives->ClearMissionState();
    Mission->Objectives.Swap(0, 1);
    Objectives->StartMission(Mission);
    TestFalse(TEXT("Another authored sequence is left alone"), BHFirstLight::ApplyOpeningGuidance(*Objectives));
    return true;
}

#endif
