#pragma once

#include "CoreMinimal.h"
#include "Layout/SlateRect.h"

// The native HUD is drawn in unscaled widget space. The kit shares its
// left edge with orders, with the action prompt and weapon to its right.
struct FBHFieldKitLayout
{
    static constexpr float ColumnFraction = 0.35f;

    int32 FontSize;
    float Left;
    float Bottom;
    float TextWidth;
    float TextHeight;

    static FBHFieldKitLayout Resolve(const FSlateRect& Safe, const FSlateRect& Orders, float HUDScale)
    {
        const float Scale = FMath::Clamp(HUDScale, 0.75f, 1.5f);
        const float Left = Safe.Left + 18.f;
        const float Bottom = Safe.Bottom - 18.f;
        const float Top = FMath::Max(Safe.Top + 18.f, Orders.Bottom + 24.f);
        const float Width = FMath::Min(624.f * Scale, (Safe.Right - Safe.Left) * ColumnFraction - 30.f);
        return {FMath::RoundToInt(16.f * Scale), Left, Bottom,
            FMath::Max(1.f, Width), FMath::Max(0.f, Bottom - Top)};
    }

    // Leave room on both sides of the interaction text, even at 80%
    // safe area. The border contributes 15 units of padding per side.
    static float PromptWidth(float ViewWidth, float HUDScale)
    {
        const float Center = ViewWidth * 0.8f * (1.f - 2.f * ColumnFraction);
        const float Scale = FMath::Clamp(HUDScale, 0.75f, 1.5f);
        return FMath::Clamp((Center - 24.f) / Scale - 30.f, 150.f, 600.f);
    }

    // When a pair will not fit, break between actions before considering
    // a word break inside a multi-word controller binding or a percentage.
    static int32 PairBreak(const FString& Row, int32 LastFitting)
    {
        const int32 Button = Row.Find(TEXT("]  "), ESearchCase::CaseSensitive);
        const int32 Space = Row.Find(TEXT("    "), ESearchCase::CaseSensitive);
        const int32 End = Button == INDEX_NONE ? Space : Button + 1;
        return End > 0 && End <= LastFitting ? End : INDEX_NONE;
    }

    // Preserve the alert and bound actions before fitting secondary
    // load details. Keep groups intact, including wrapped controller keys.
    bool Fits(float Used, float Extra) const { return Used + Extra <= TextHeight; }
};
