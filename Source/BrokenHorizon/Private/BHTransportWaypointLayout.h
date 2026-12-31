#pragma once

#include "Layout/SlateRect.h"
#include "Math/NumericLimits.h"
#include "Math/UnrealMathUtility.h"

// All positions are in the combat widget's local paint space. Keep the icon
// on its bearing and make room for the entire label, including its backing.
struct FBHTransportWaypointLayout
{
    float MarkerX;
    float MarkerY;
    float TextLeft;
    float TextRight;
    float TextTop;

    static FBHTransportWaypointLayout Resolve(float ViewWidth, float BearingRadians,
        const FSlateRect& Safe, const FSlateRect& Objective, const FSlateRect& Vitals, const FSlateRect& Status)
    {
        const float Bearing = FMath::Clamp(BearingRadians / PI, -1.f, 1.f);
        const float X = ViewWidth * (.5f + Bearing * .42f);
        float Y = FMath::Max(214.f, Safe.Top + 16.f);
        for (const FSlateRect* Panel : {&Objective, &Vitals, &Status})
        {
            if (Panel->Right > Panel->Left && X + 18.f > Panel->Left && X - 18.f < Panel->Right &&
                Y + 14.f > Panel->Top && Y - 12.f < Panel->Bottom)
            {
                Y = Panel->Bottom + 22.f;
            }
        }

        const float Left = Safe.Left + 18.f;
        const float Right = FMath::Max(Left + 1.f, Safe.Right - 18.f);
        float Top = Y + 16.f;
        // The objective occupies the left edge and vitals, Local AO and
        // fireteam occupy the right. Wrapping must not run into the next row.
        for (int32 Attempt = 0; Attempt < 4; ++Attempt)
        {
            float Start = Left;
            float End = Right;
            float NextRow = TNumericLimits<float>::Max();
            for (const FSlateRect* Panel : {&Objective, &Vitals, &Status})
            {
                if (Panel->Right <= Panel->Left || Top >= Panel->Bottom + 12.f) { continue; }
                if (Panel == &Objective) { Start = FMath::Max(Start, Panel->Right + 16.f); }
                else { End = FMath::Min(End, Panel->Left - 16.f); }
                NextRow = FMath::Min(NextRow, Panel->Bottom + 12.f);
            }
            if (End - Start >= 220.f || NextRow == TNumericLimits<float>::Max())
            {
                return {X, Y, Start, End, Top};
            }
            Top = NextRow;
        }
        return {X, Y, Left, Right, Top};
    }
};
