#include "BHExtractionZone.h"
#include "BHFirstLightRally.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBHFirstLightRallyTest,
    "BrokenHorizon.FirstLight.Rally.CasualtyReadiness",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter
)

bool FBHFirstLightRallyTest::RunTest(const FString& Parameters)
{
    using namespace BHFirstLight;
    (void)Parameters;
    TestTrue(TEXT("A wounded walking player may finish"), MemberHold(true, false, false) == ERallyHold::None);
    TestTrue(TEXT("A downed player at one HP requires aid"), MemberHold(true, true, false) == ERallyHold::Aid);
    TestTrue(TEXT("A dressing alone cannot release Rally"), MemberHold(true, true, true) == ERallyHold::Medkit);
    TestTrue(TEXT("A dead player is still waiting for a replacement"),
        MemberHold(false, false, false) == ERallyHold::Replacement);
    TestTrue(TEXT("Lethal damage takes precedence over a previous stabilization"),
        MemberHold(false, true, true) == ERallyHold::Replacement);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBHExtractionReadinessPolicyTest,
    "BrokenHorizon.Gameplay.Extraction.ReadinessPolicy",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter
)

bool FBHExtractionReadinessPolicyTest::RunTest(const FString& Parameters)
{
    (void)Parameters;

    const FName RequiredObjectiveID(TEXT("EliminateGuard"));
    const FName ExtractionObjectiveID(TEXT("ReachExtraction"));
    const FName WrongObjectiveID(TEXT("UnlockSecurityDoor"));
    const TArray<FName> CompletedObjectives = { RequiredObjectiveID };
    const TArray<FName> MissingRequiredObjective;

    TestTrue(
        TEXT("Extraction accepts the required completed objective"),
        ABHExtractionZone::CanCompleteExtraction(
            RequiredObjectiveID,
            ExtractionObjectiveID,
            ExtractionObjectiveID,
            CompletedObjectives
        )
    );
    TestFalse(
        TEXT("Extraction rejects a missing required objective"),
        ABHExtractionZone::CanCompleteExtraction(
            RequiredObjectiveID,
            ExtractionObjectiveID,
            ExtractionObjectiveID,
            MissingRequiredObjective
        )
    );
    TestFalse(
        TEXT("Extraction rejects the wrong current objective"),
        ABHExtractionZone::CanCompleteExtraction(
            RequiredObjectiveID,
            ExtractionObjectiveID,
            WrongObjectiveID,
            CompletedObjectives
        )
    );
    TestFalse(
        TEXT("Extraction rejects an unset extraction objective"),
        ABHExtractionZone::CanCompleteExtraction(
            RequiredObjectiveID,
            NAME_None,
            NAME_None,
            CompletedObjectives
        )
    );
    TestTrue(
        TEXT("Extraction accepts an optional prerequisite"),
        ABHExtractionZone::CanCompleteExtraction(
            NAME_None,
            ExtractionObjectiveID,
            ExtractionObjectiveID,
            MissingRequiredObjective
        )
    );

    return true;
}
