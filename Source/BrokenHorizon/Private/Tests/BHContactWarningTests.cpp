#if WITH_DEV_AUTOMATION_TESTS

#include "BHContactWarningLayout.h"
#include "BHTransportWaypointLayout.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBHContactWarningTest,
    "BrokenHorizon.UI.Contacts.SightAndBoardingPrompt",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBHContactWarningTest::RunTest(const FString& Parameters)
{
    using FWarning = FBHContactWarningLayout;
    // At 720p the project renders approximately 1920 x 1080 logical units.
    for (float Width : {1920.f, 2660.f})
    {
        for (float Margin : {0.f, 0.025f, 0.1f})
        {
            const FSlateRect Safe(Width * Margin, 1080.f * Margin, Width * (1.f - Margin), 1080.f * (1.f - Margin));
            const FSlateRect Objective(Safe.Left, Safe.Top, Safe.Left + 540.f, Safe.Top + 180.f);
            const FSlateRect Vitals(Safe.Right - 710.f, Safe.Top, Safe.Right - 18.f, Safe.Top + 156.f);
            for (float Scale : {0.75f, 1.f, 1.5f})
            {
                const FWarning Layout = FWarning::Resolve(Safe, Scale);
                TestEqual(TEXT("Scales native contact text"), Layout.FontSize, FMath::RoundToInt(18.f * Scale));
                const float PromptRight = 0.5f * (Width + (FBHFieldKitLayout::PromptWidth(Width, Scale) + 30.f) * Scale);
                const float Right = Safe.Right - 24.f;
                const float Left = Right - Layout.Width;
                TestTrue(TEXT("Leave room for the largest prompt and optic"), Left > PromptRight + 8.f);
                TestTrue(TEXT("Reserve the bearing and end padding"),
                    Layout.LabelLeft() >= 42.f * Scale && Layout.LabelWidth() > 230.f &&
                    Left + Layout.LabelLeft() + Layout.LabelWidth() <= Right - 8.f);
                // Two alerts, including a wrapped countdown, followed by a transport waypoint.
                const float Top = Vitals.Bottom + 12.f;
                const FVector2D First = Layout.PanelSize(62.f * Scale);
                const FVector2D Second = Layout.PanelSize(31.f * Scale);
                const FSlateRect Status(Left, Top, Right, Top + First.Y + 12.f + Second.Y);
                TestTrue(TEXT("Keep both alerts above the weapon panel"),
                    Status.Bottom < Safe.Bottom - 320.f && First.Y > Second.Y && Second.Y >= 44.f * Scale);
                const auto Vehicle = FBHTransportWaypointLayout::Resolve(
                    Width, 0.7f * PI, Safe, Objective, Vitals, Status);
                TestTrue(TEXT("Transport waypoint does not hide the danger label"),
                    Vehicle.MarkerX + 18.f <= Left || Vehicle.MarkerX - 18.f >= Right ||
                    Vehicle.MarkerY + 14.f <= Top || Vehicle.MarkerY - 12.f >= Status.Bottom);
            }
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBHContactBearingTest,
    "BrokenHorizon.UI.Contacts.BearingAndReducedMotion",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBHContactBearingTest::RunTest(const FString& Parameters)
{
    using FWarning = FBHContactWarningLayout;
    TestTrue(TEXT("Forward above, rear below, right and left match the screen"),
        FWarning::Bearing(0.f).Equals(FVector2D(0, -1), 0.001) &&
        FWarning::Bearing(PI).Equals(FVector2D(0, 1), 0.001) &&
        FWarning::Bearing(HALF_PI).Equals(FVector2D(1, 0), 0.001) &&
        FWarning::Bearing(-HALF_PI).Equals(FVector2D(-1, 0), 0.001));
    for (bool bUrgent : {false, true})
    {
        TestEqual(TEXT("Steady accent on request"), FWarning::Emphasis(0.4f, bUrgent, true), 1.f);
        TestEqual(TEXT("Steady across time"), FWarning::Emphasis(2.7f, bUrgent, true), 1.f);
        TestTrue(TEXT("Animation remains available"),
            !FMath::IsNearlyEqual(FWarning::Emphasis(0.4f, bUrgent, false), FWarning::Emphasis(2.7f, bUrgent, false)));
    }
    return true;
}

#endif
