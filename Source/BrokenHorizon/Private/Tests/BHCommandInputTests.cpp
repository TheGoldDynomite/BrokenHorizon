#if WITH_DEV_AUTOMATION_TESTS

#include "BHCharacter.h"
#include "BHCommandInput.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBHReportBindingPromptTest, "BrokenHorizon.UI.FirstLight.ReportBindingPrompts",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBHReportBindingPromptTest::RunTest(const FString& Parameters)
{
    using namespace BHCommandInput;
    using EMode = EBHInputPromptMode;
    const FKey AcceptKey = EKeys::Virtual_Gamepad_Accept.GetVirtualKey();
    const FString KeyboardAccept = EKeys::Enter.GetDisplayName(false).ToString().ToUpper();
    const FString PadAccept = UBHUserSettingsSubsystem::BuildInputBindingPrompt(FKey(), AcceptKey);

    TestEqual(TEXT("Default keyboard has the field map key"),
        ReportHint(Mode(nullptr), EKeys::M, EKeys::Gamepad_Special_Left, false).ToString(),
        FString::Printf(TEXT("[%s / M] OPEN COMMAND"), *KeyboardAccept));
    TestEqual(TEXT("Long report advertises the keyboard rebind and paging"),
        ReportHint(EMode::KeyboardMouse, EKeys::N, EKeys::Gamepad_Special_Left, true).ToString(),
        FString::Printf(TEXT("[PGUP/DN] SCROLL    [%s / N] OPEN COMMAND"), *KeyboardAccept));
    TestEqual(TEXT("Gamepad uses the platform accept button and remapped shoulder"),
        ReportHint(EMode::Gamepad, EKeys::N, EKeys::Gamepad_LeftShoulder, true).ToString(),
        FString::Printf(TEXT("[D-PAD UP/DOWN] SCROLL    [%s / L SHOULDER] OPEN COMMAND"), *PadAccept));
    TestEqual(TEXT("Both groups keys by device and folds a duplicate keyboard confirm"),
        ReportHint(EMode::Both, EKeys::Enter, EKeys::Gamepad_Special_Left, false).ToString(),
        FString::Printf(TEXT("[%s / %s / VIEW] OPEN COMMAND"), *KeyboardAccept, *PadAccept));
    TestEqual(TEXT("Both shows the two deployment buttons"),
        Accept(EMode::Both), KeyboardAccept + TEXT(" / ") + PadAccept);

    for (const FKey& Key : {EKeys::PageUp, EKeys::PageDown, EKeys::Up, EKeys::Down, EKeys::Home,
        EKeys::End, EKeys::Gamepad_DPad_Up, EKeys::Gamepad_DPad_Down})
    {
        TestFalse(TEXT("A scroll binding cannot also dismiss an overflowing report"), ReportKey(Key, true).IsValid());
        TestTrue(TEXT("The same binding stays available on a short report"), ReportKey(Key, false) == Key);
    }
    bool bVisible = false;
    bool bPrevious = false;
    for (int32 Frame = 0; Frame < 60; ++Frame)
    {
        const bool bMeasuredOverflow = Frame % 2 == 0;
        bVisible = ScrollHint(bVisible, bPrevious, bMeasuredOverflow);
        TestFalse(TEXT("Alternating stale geometry cannot flash a scroll hint"), bVisible);
        bPrevious = bMeasuredOverflow;
    }
    TestTrue(TEXT("Two consecutive overflow measurements reveal the controls"), ScrollHint(false, true, true));
    TestTrue(TEXT("A single stale frame preserves the scroll hint"), ScrollHint(true, true, false));
    TestFalse(TEXT("When text fits again, hide scroll controls"), ScrollHint(true, false, false));
    TestEqual(TEXT("Hidden gamepad binding never pulls in the other device"),
        ReportHint(EMode::Gamepad, EKeys::N, ReportKey(EKeys::Gamepad_DPad_Up, true), true).ToString(),
        FString::Printf(TEXT("[D-PAD UP/DOWN] SCROLL    [%s] OPEN COMMAND"), *PadAccept));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBHCommandInputSafetyTest, "BrokenHorizon.UI.FirstLight.CommandInputSafety",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBHCommandInputSafetyTest::RunTest(const FString& Parameters)
{
    using namespace BHCommandInput;
    for (const FKey& Key : {EKeys::Enter, EKeys::SpaceBar, EKeys::Virtual_Gamepad_Accept.GetVirtualKey(),
        EKeys::R, EKeys::T, EKeys::H, EKeys::BackSpace, EKeys::F6, EKeys::F7, EKeys::F8})
    {
        TestFalse(TEXT("A held action cannot confirm or spend a second time"), CanRepeat(Key, true));
        TestFalse(TEXT("Field map actions require a fresh key"), CanRepeat(Key, false));
    }
    for (const FKey& Key : {EKeys::Left, EKeys::Right, EKeys::A, EKeys::D,
        EKeys::Gamepad_DPad_Left, EKeys::Gamepad_DPad_Right})
    {
        TestTrue(TEXT("Browsing may repeat"), CanRepeat(Key, true));
        TestFalse(TEXT("A held D-pad cannot change the field map difficulty"), CanRepeat(Key, false));
    }
    const UFunction* Waiting = ABHCharacter::StaticClass()->FindFunctionByName(TEXT("ClientHostReportPending"));
    TestTrue(TEXT("Only the requesting player receives the host wait message"),
        Waiting && Waiting->HasAllFunctionFlags(FUNC_Net | FUNC_NetClient | FUNC_NetReliable) &&
        !Waiting->HasAnyFunctionFlags(FUNC_NetServer | FUNC_NetMulticast));

    const FBackKeys Rebound = ResolveBackKeys(EKeys::R, EKeys::N, false, true);
    TestTrue(TEXT("A remapped exit wins over a paid shortcut"), Rebound.Contains(EKeys::R));
    TestTrue(TEXT("A remapped pause closes Command"), Rebound.Contains(EKeys::N));
    TestFalse(TEXT("M no longer closes after remapping"), Rebound.Contains(EKeys::M));
    TestTrue(TEXT("Escape is an emergency exit"), Rebound.Contains(EKeys::Escape));
    const FBackKeys Reserved = ResolveBackKeys(EKeys::Enter, EKeys::D, false, true);
    TestFalse(TEXT("An invalid key never closes a panel"), Reserved.Contains(FKey()));
    TestFalse(TEXT("Deploy is never labelled Return"), Reserved.Contains(EKeys::Enter));
    TestFalse(TEXT("Selecting an order cannot dismiss the panel"), Reserved.Contains(EKeys::D));
    TestTrue(TEXT("A field map has no deployment conflict"),
        ResolveBackKeys(EKeys::Enter, EKeys::D, false, false).Contains(EKeys::Enter));
    TestTrue(TEXT("The controller retains a way back if both return keys are reserved"),
        ResolveBackKeys(EKeys::Gamepad_DPad_Right, EKeys::Virtual_Gamepad_Accept.GetVirtualKey(), true, true)
            .Contains(EKeys::Virtual_Gamepad_Back.GetVirtualKey()));
    return true;
}

#endif
