#if WITH_DEV_AUTOMATION_TESTS

#include "BHFieldKitLayout.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBHFieldKitLayoutTest,
    "BrokenHorizon.UI.FieldKit.ScaleAndBindings",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter
)

bool FBHFieldKitLayoutTest::RunTest(const FString& Parameters)
{
    (void)Parameters;
    const FSlateRect Safe(48, 27, 1872, 1053);
    const FSlateRect Orders(55, 40, 663, 323);
    const auto Standard = FBHFieldKitLayout::Resolve(Safe, Orders, 1.f);
    const auto Large = FBHFieldKitLayout::Resolve(Safe, Orders, 1.5f);
    TestEqual(TEXT("Default kit type"), Standard.FontSize, 16);
    TestEqual(TEXT("150 percent kit type"), Large.FontSize, 24);
    TestEqual(TEXT("Minimum HUD scale"), FBHFieldKitLayout::Resolve(Safe, Orders, .75f).FontSize, 12);
    TestTrue(TEXT("Scale does not move the anchor"),
        Large.Left == Standard.Left && Large.Bottom == Standard.Bottom);
    TestTrue(TEXT("Background clears orders, inset and sight"),
        Large.Left - 12.f >= Safe.Left && Large.Left + Large.TextWidth + 12.f < 720.f &&
        Large.Bottom + 10.f <= Safe.Bottom && Large.Bottom - Large.TextHeight - 10.f > Orders.Bottom);
    const auto Inset = FBHFieldKitLayout::Resolve(FSlateRect(192, 108, 1728, 972), Orders, 1.5f);
    TestTrue(TEXT("Use available width at 80 percent safe area"), Inset.Left > Large.Left &&
        Inset.TextWidth < Large.TextWidth && Inset.Bottom < Large.Bottom);
    TestTrue(TEXT("Keep whole rows when room is tight"),
        Inset.Fits(Inset.TextHeight - 40.f, 40.f) && !Inset.Fits(Inset.TextHeight - 40.f, 41.f));

    for (const float Scale : {0.75f, 1.f, 1.5f})
    {
        const float PromptLeft = (1920.f - (FBHFieldKitLayout::PromptWidth(1920.f, Scale) + 30.f) * Scale) * .5f;
        TestTrue(TEXT("Centered prompt clears kit including both backdrops"),
            Inset.Left + Inset.TextWidth + 12.f + 10.f <= PromptLeft);
    }
    TestEqual(TEXT("Retain the wider prompt on an ultrawide display"),
        FBHFieldKitLayout::PromptWidth(3200.f, 1.f), 600.f);
    const FString Pair(TEXT("DRESSINGS: 3  [L SHOULDER]  MEDKITS: 2 [R STICK]"));
    const int32 End = FBHFieldKitLayout::PairBreak(Pair, Pair.Len() - 3);
    TestTrue(TEXT("Keep both action keys with their labels"), End > 0 &&
        Pair.Left(End) == TEXT("DRESSINGS: 3  [L SHOULDER]") &&
        Pair.Mid(End).TrimStart() == TEXT("MEDKITS: 2 [R STICK]"));
    TestEqual(TEXT("Never extend past measured width"), FBHFieldKitLayout::PairBreak(Pair, 4), INDEX_NONE);
    TestEqual(TEXT("Fall back to words for an unpaired action"),
        FBHFieldKitLayout::PairBreak(TEXT("FRAGS: 1  [R SHOULDER]"), 12), INDEX_NONE);
    const FString Load(TEXT("29.4 KG  HEAVY    SPEED 92%  ENDURANCE 83%"));
    TestEqual(TEXT("Keep percentages with their labels"), FBHFieldKitLayout::PairBreak(Load, 27), 14);
    return true;
}
#endif
