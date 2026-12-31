#pragma once

#include "BHFieldKitLayout.h"
#include "CoreMinimal.h"
#include "Layout/SlateRect.h"

// Match the right column used by the combat widget. Reserve the center
// strip for the optic and the largest interaction prompt, including on
// the narrow safe area setting. Font measurement is done at paint DPI.
struct FBHContactWarningLayout
{
    float Scale;
    float Width;
    int32 FontSize;

    static FBHContactWarningLayout Resolve(const FSlateRect& Safe, float HUDScale)
    {
        const float Scale = FMath::Clamp(HUDScale, 0.75f, 1.5f);
        const float Available = (Safe.Right - Safe.Left) * FBHFieldKitLayout::ColumnFraction - 36.f;
        return {Scale, FMath::Clamp(Available, 1.f, 412.f * Scale), FMath::RoundToInt(18.f * Scale)};
    }

    float LabelLeft() const { return 48.f * Scale; }
    float LabelWidth() const { return FMath::Max(1.f, Width - LabelLeft() - 12.f * Scale); }
    FVector2D PanelSize(float TextHeight) const
    {
        return FVector2D(Width, FMath::Max(44.f * Scale, TextHeight + 16.f * Scale));
    }

    static FVector2D Bearing(float Angle)
    {
        return FVector2D(FMath::Sin(Angle), -FMath::Cos(Angle));
    }

    static float Emphasis(float Time, bool bUrgent, bool bSteady)
    {
        if (bSteady) { return 1.0f; }
        return 0.86f + 0.14f * FMath::Sin(Time * (bUrgent ? 12.f : 7.f));
    }
};
