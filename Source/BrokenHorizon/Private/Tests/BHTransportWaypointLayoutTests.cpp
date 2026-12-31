#if WITH_DEV_AUTOMATION_TESTS

#include "BHTransportWaypointLayout.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBHTransportWaypointLayoutTest,
    "BrokenHorizon.UI.TransportWaypoint.ReservesVisiblePanels",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter
)

bool FBHTransportWaypointLayoutTest::RunTest(const FString& Parameters)
{
    (void)Parameters;
    const FSlateRect Safe(48, 27, 1872, 1053);
    const FSlateRect Empty(0, 0, 0, 0);
    const auto Clear = FBHTransportWaypointLayout::Resolve(1920, 0.f, Safe, Empty, Empty, Empty);
    TestEqual(TEXT("Center bearing"), Clear.MarkerX, 960.f);
    TestEqual(TEXT("Clear marker keeps original height"), Clear.MarkerY, 214.f);
    TestTrue(TEXT("Label backing stays inside the safe area"),
        Clear.TextLeft - 8.f >= Safe.Left && Clear.TextRight + 8.f <= Safe.Right);

    // Simulate a 150% objective and vitals plus a wrapped Local AO and squad readout.
    const FSlateRect Objective(48, 45, 676, 302);
    const FSlateRect Vitals(1110, 36, 1854, 208);
    const FSlateRect Status(1188, 220, 1848, 524);
    const auto Right = FBHTransportWaypointLayout::Resolve(1920, .75f * PI, Safe, Objective, Vitals, Status);
    TestTrue(TEXT("Right marker retains bearing"), FMath::IsNearlyEqual(Right.MarkerX, 1564.8f, .01f));
    TestTrue(TEXT("Icon and text clear the entire status column"),
        Right.MarkerY - 12.f > Status.Bottom && Right.TextTop - 3.f > Right.MarkerY + 12.f);

    const auto Left = FBHTransportWaypointLayout::Resolve(1920, -PI, Safe, Objective, Vitals, Status);
    TestTrue(TEXT("Left marker clears the objective"), Left.MarkerY - 12.f > Objective.Bottom);
    TestTrue(TEXT("Left label cannot wrap behind status"), Left.TextRight + 8.f < Status.Left);

    const auto Middle = FBHTransportWaypointLayout::Resolve(1920, 0.f, Safe, Objective, Vitals, Status);
    TestTrue(TEXT("Centered backing fits between the panels"),
        Middle.TextLeft - 8.f > Objective.Right && Middle.TextRight + 8.f < Status.Left &&
        Middle.TextRight - Middle.TextLeft >= 220.f && Middle.MarkerY == Clear.MarkerY);

    const FSlateRect WideObjective(48, 45, 940, 302);
    const auto Narrow = FBHTransportWaypointLayout::Resolve(1920, 0.f, Safe, WideObjective, Vitals, Status);
    TestTrue(TEXT("Narrow gap drops the label below the objective without shifting the icon"),
        Narrow.MarkerY == Clear.MarkerY && Narrow.TextTop - 3.f > WideObjective.Bottom &&
        Narrow.TextRight - Narrow.TextLeft >= 220.f && Narrow.TextRight + 8.f < Status.Left);
    return true;
}

#endif
