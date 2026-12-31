#pragma once

#include "BHUserSettingsSubsystem.h"
#include "InputCoreTypes.h"

// The report and Command share a binding, but use it for different actions.
// Prompt preferences never restrict which physical device may be used.
namespace BHCommandInput
{
inline EBHInputPromptMode Mode(const UBHUserSettingsSubsystem* Settings)
{
    if (!IsValid(Settings)) { return EBHInputPromptMode::KeyboardMouse; }
    if (Settings->GetInputPromptMode() == EBHInputPromptMode::Both) { return EBHInputPromptMode::Both; }
    return Settings->IsUsingGamepadPrompts()
        ? EBHInputPromptMode::Gamepad : EBHInputPromptMode::KeyboardMouse;
}

inline FString Choose(EBHInputPromptMode Style, const FString& Keyboard, const FString& Pad)
{
    if (Style == EBHInputPromptMode::KeyboardMouse || Pad.IsEmpty()) { return Keyboard; }
    if (Style == EBHInputPromptMode::Gamepad || Keyboard.IsEmpty() || Pad == Keyboard) { return Pad; }
    return Keyboard + TEXT(" / ") + Pad;
}

inline FString Accept(EBHInputPromptMode Style)
{
    return UBHUserSettingsSubsystem::BuildInputBindingPromptForMode(
        EKeys::Enter, EKeys::Virtual_Gamepad_Accept.GetVirtualKey(), Style, false);
}

inline bool IsScroll(const FKey& Key)
{
    return Key == EKeys::PageDown || Key == EKeys::PageUp || Key == EKeys::Down || Key == EKeys::Up ||
        Key == EKeys::Home || Key == EKeys::End || Key == EKeys::Gamepad_DPad_Down || Key == EKeys::Gamepad_DPad_Up;
}

// Slate reports the previous layout while the new footer wraps. Require two matching
// measurements before changing its height, otherwise a near-full report flickers.
inline bool ScrollHint(bool bVisible, bool bPrevious, bool bCurrent)
{
    return bPrevious == bCurrent ? bCurrent : bVisible;
}

inline FKey ReportKey(const FKey& Binding, bool bScrollable)
{
    // A scroll button must never dismiss the report through the controller poll.
    return bScrollable && IsScroll(Binding) ? FKey() : Binding;
}

inline FText ReportHint(EBHInputPromptMode Style, const FKey& Keyboard, const FKey& Pad, bool bScrollable)
{
    // Group by device, so a map bound to Return doesn't list the key twice in Both mode.
    const FString KeyboardOpen = UBHUserSettingsSubsystem::BuildInputBindingPrompt(EKeys::Enter, Keyboard);
    const FString GamepadOpen = UBHUserSettingsSubsystem::BuildInputBindingPrompt(
        EKeys::Virtual_Gamepad_Accept.GetVirtualKey(), Pad);
    const FText Open = FText::FromString(Choose(Style, KeyboardOpen, GamepadOpen));
    if (!bScrollable)
    {
        return FText::Format(NSLOCTEXT("BrokenHorizon", "ReportOpenCommand", "[{0}] OPEN COMMAND"), Open);
    }
    const FString Scroll = Choose(Style, TEXT("PGUP/DN"), TEXT("D-PAD UP/DOWN"));
    return FText::Format(NSLOCTEXT("BrokenHorizon", "ReportScrollCommand", "[{0}] SCROLL    [{1}] OPEN COMMAND"),
        FText::FromString(Scroll), Open);
}

inline bool CanRepeat(const FKey& Key, bool bDeploymentMode)
{
    return bDeploymentMode && (Key == EKeys::Left || Key == EKeys::A || Key == EKeys::Gamepad_DPad_Left ||
        Key == EKeys::Right || Key == EKeys::D || Key == EKeys::Gamepad_DPad_Right);
}

struct FBackKeys
{
    FKey Map;
    FKey Pause;

    bool Contains(const FKey& Key) const
    {
        return Key.IsValid() && (Key == Map || Key == Pause || Key == EKeys::Escape);
    }

    FString Label() const
    {
        return UBHUserSettingsSubsystem::BuildInputBindingPrompt(Map, Pause);
    }
};

inline FBackKeys ResolveBackKeys(FKey Map, FKey Pause, bool bGamepad, bool bDeploymentMode)
{
    // In deployment, selection and confirmation have dedicated buttons. Do not advertise
    // either as Return when a field binding overlaps. Preserve a way out on both devices.
    const auto Reserved = [bDeploymentMode](const FKey& Key)
    {
        return bDeploymentMode && (CanRepeat(Key, true) || Key == EKeys::Enter || Key == EKeys::SpaceBar ||
            Key == EKeys::Virtual_Gamepad_Accept.GetVirtualKey());
    };
    if (Reserved(Map)) { Map = FKey(); }
    if (Reserved(Pause)) { Pause = FKey(); }
    if (!Map.IsValid() && !Pause.IsValid())
    {
        Pause = bGamepad ? EKeys::Virtual_Gamepad_Back.GetVirtualKey() : EKeys::Escape;
    }
    return {Map, Pause};
}

inline FBackKeys BackKeys(const UBHUserSettingsSubsystem* Settings, bool bGamepad, bool bDeploymentMode)
{
    const FKey Map = IsValid(Settings) ? Settings->GetInputBinding(TEXT("WarMap"), bGamepad)
        : (bGamepad ? EKeys::Gamepad_Special_Left : EKeys::M);
    const FKey Pause = IsValid(Settings) ? Settings->GetInputBinding(TEXT("Pause"), bGamepad)
        : (bGamepad ? EKeys::Gamepad_Special_Right : EKeys::Escape);
    return ResolveBackKeys(Map, Pause, bGamepad, bDeploymentMode);
}
}
