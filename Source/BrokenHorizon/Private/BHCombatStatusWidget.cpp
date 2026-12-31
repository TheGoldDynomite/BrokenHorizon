#include "BHCombatStatusWidget.h"
#include "BHDefenseAMultiplayerTest.h"
#include "BHFieldKitLayout.h"
#include "BHTransportWaypointLayout.h"
#include "BHOperationDestination.h"

#include "BHUIStyle.h"
#include "BHUserSettingsSubsystem.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/PanelWidget.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Engine/GameInstance.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

namespace
{

constexpr float DefaultSquadCommandMarkerY = 314.0f;
constexpr float CasualtySquadCommandMarkerY = 338.0f;
constexpr float SquadWaypointLaneSpacing = 50.0f;

int32 DrawScreenTint(
    const FGeometry& Geometry,
    FSlateWindowElementList& DrawElements,
    int32 LayerId,
    const FLinearColor& Color
)
{
    FSlateDrawElement::MakeBox(
        DrawElements,
        LayerId,
        Geometry.ToPaintGeometry(),
        FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")),
        ESlateDrawEffect::None,
        Color
    );

    return LayerId;
}

int32 DrawPolyline(
    const FGeometry& Geometry,
    FSlateWindowElementList& DrawElements,
    int32 LayerId,
    const TArray<FVector2D>& Points,
    const FLinearColor& Color,
    float Thickness
)
{
    TArray<FVector2f> SlatePoints;
    SlatePoints.Reserve(Points.Num());

    for (const FVector2D& Point : Points)
    {
        SlatePoints.Add(
            FVector2f(
                static_cast<float>(Point.X),
                static_cast<float>(Point.Y)
            )
        );
    }

    FSlateDrawElement::MakeLines(
        DrawElements,
        LayerId,
        Geometry.ToPaintGeometry(),
        SlatePoints,
        ESlateDrawEffect::None,
        Color,
        true,
        Thickness
    );

    return LayerId;
}

int32 DrawDirectionChevron(
    const FGeometry& Geometry,
    FSlateWindowElementList& DrawElements,
    int32 LayerId,
    float AngleRadians,
    const FLinearColor& Color
)
{
    const FVector2D WidgetSize = Geometry.GetLocalSize();

    if (WidgetSize.X <= 1.0 || WidgetSize.Y <= 1.0)
    {
        return LayerId;
    }

    const FVector2D Center = WidgetSize * 0.5;
    const FVector2D Direction(
        FMath::Sin(AngleRadians),
        -FMath::Cos(AngleRadians)
    );
    const FVector2D Tangent(-Direction.Y, Direction.X);
    const FVector2D Radius(
        WidgetSize.X * 0.34,
        WidgetSize.Y * 0.30
    );
    const FVector2D Tip =
        Center +
        FVector2D(
            Direction.X * Radius.X,
            Direction.Y * Radius.Y
        );
    const FVector2D ChevronBase = Tip - (Direction * 28.0);
    const TArray<FVector2D> Points = {
        ChevronBase + (Tangent * 18.0),
        Tip,
        ChevronBase - (Tangent * 18.0)
    };

    return DrawPolyline(
        Geometry,
        DrawElements,
        LayerId,
        Points,
        Color,
        6.0f
    );
}

// MakeText does not wrap to its paint geometry. Build and measure the lines we actually draw.
struct FWrappedHUDText
{
    TArray<FString> Lines;
    float LineHeight = 0.0f;
    float Width = 0.0f;
    float MeasuredWidth = 0.0f;
    float Height() const { return Lines.Num() * LineHeight; }
};

FWrappedHUDText WrapHUDText(const FString& Text, const FSlateFontInfo& Font, float MaxWidth,
    float MeasurementScale = 1.0f, float WrapScale = 1.0f, bool bPairItems = false)
{
    FWrappedHUDText Result;
    const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
    const float SafeWrapScale = FMath::Max(0.01f, WrapScale);
    Result.LineHeight = Measure->GetMaxCharacterHeight(Font, SafeWrapScale) / SafeWrapScale + 2.0f;
    Result.Width = FMath::Max(1.0f, MaxWidth);
    TArray<FString> Paragraphs;
    Text.ParseIntoArrayLines(Paragraphs, false);
    for (FString Remaining : Paragraphs)
    {
        while (Measure->Measure(FStringView(Remaining), Font, SafeWrapScale).X / SafeWrapScale > Result.Width && Remaining.Len() > 1)
        {
            int32 End = FMath::Clamp(Measure->FindLastWholeCharacterIndexBeforeOffset(
                FStringView(Remaining), Font, FMath::FloorToInt(Result.Width * SafeWrapScale), SafeWrapScale) + 1, 1, Remaining.Len());
            int32 WordEnd = End;
            while (WordEnd > 0 && !FChar::IsWhitespace(Remaining[WordEnd - 1])) { --WordEnd; }
            const int32 PairEnd = bPairItems ? FBHFieldKitLayout::PairBreak(Remaining, End) : INDEX_NONE;
            if (PairEnd > 0) { End = PairEnd; }
            else if (WordEnd > 0) { End = WordEnd; }
            Result.Lines.Add(Remaining.Left(End).TrimEnd());
            Remaining = Remaining.Mid(End).TrimStart();
        }
        Result.Lines.Add(Remaining);
    }
    // Measure the final lines at their painted font scale, then return to local coordinates.
    // Font hinting can change their physical width even when wrapping remains unchanged.
    const float SafeMeasurementScale = FMath::Max(0.01f, MeasurementScale);
    for (const FString& Line : Result.Lines)
    {
        Result.MeasuredWidth = FMath::Max(Result.MeasuredWidth,
            static_cast<float>(Measure->Measure(FStringView(Line), Font, SafeMeasurementScale).X) / SafeMeasurementScale);
    }
    return Result;
}

void DrawWrappedHUDText(const FGeometry& Geometry, FSlateWindowElementList& DrawElements,
    int32 LayerId, const FWrappedHUDText& Text, const FVector2D& Position,
    const FSlateFontInfo& Font, const FLinearColor& Color)
{
    for (int32 Index = 0; Index < Text.Lines.Num(); ++Index)
    {
        FSlateDrawElement::MakeText(DrawElements, LayerId,
            Geometry.ToPaintGeometry(FVector2D(Text.Width, Text.LineHeight),
                FSlateLayoutTransform(Position + FVector2D(0.0f, Index * Text.LineHeight))),
            Text.Lines[Index], Font, ESlateDrawEffect::None, Color);
    }
}

int32 DrawOperationWaypoint(
    const FGeometry& Geometry,
    FSlateWindowElementList& DrawElements,
    int32 LayerId,
    float DirectionAngleRadians,
    const FString& Label,
    const FVector2D& SafeInset,
    float HealthLaneLeft,
    const FBHCounterattackDisplay& Counterattack
)
{
    const FVector2D WidgetSize = Geometry.GetLocalSize();

    if (WidgetSize.X <= 1.0 || WidgetSize.Y <= 1.0)
    {
        return LayerId;
    }

    const float NormalizedBearing = FMath::Clamp(
        DirectionAngleRadians / PI,
        -1.0f,
        1.0f
    );
    const float CenterX = WidgetSize.X * 0.5f;
    const float BearingRadius = FMath::Max(0.0f, FMath::Min(
        CenterX - SafeInset.X - 28.0f, HealthLaneLeft - 28.0f - CenterX));
    const float MarkerX = CenterX + NormalizedBearing * BearingRadius;
    const float MarkerY = SafeInset.Y + 10.0f;
    const TArray<FVector2D> MarkerPoints = {
        FVector2D(MarkerX - 10.0f, MarkerY + 12.0f),
        FVector2D(MarkerX, MarkerY),
        FVector2D(MarkerX + 10.0f, MarkerY + 12.0f)
    };

    const FLinearColor Amber(1.0f, 0.66f, 0.12f, 1.0f);
    const FLinearColor Green(0.26f, 0.94f, 0.66f, 1.0f);
    const FLinearColor Accent = Counterattack.bOverrun ? FLinearColor(1.f, 0.16f, 0.09f, 1.f)
        : Counterattack.bSecuring ? Green : Amber;
    DrawPolyline(
        Geometry,
        DrawElements,
        LayerId,
        MarkerPoints,
        Accent,
        4.0f
    );

    const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 15);
    const float TextX = SafeInset.X + 18.0f;
    const float TextWidth = FMath::Max(1.0f, FMath::Min(680.0f, FMath::Min(
        (WidgetSize.X - 2.0f * SafeInset.X) * 0.58f, HealthLaneLeft - 24.0f - TextX)));
    const float PaintScale = Geometry.GetAccumulatedLayoutTransform().GetScale();
    const FWrappedHUDText Wrapped = WrapHUDText(Label, Font, TextWidth, PaintScale, PaintScale);
    const FVector2D TextPosition(TextX, MarkerY + 28.0f);
    const FVector2D Padding(16.0f, 10.0f);
    const FVector2D PanelPosition = TextPosition - Padding;
    const float MeterHeight = Counterattack.WaveCount > 0 ? 11.0f : 0.0f;
    const FVector2D PanelSize = FVector2D(Wrapped.MeasuredWidth, Wrapped.Height() + MeterHeight) + Padding * 2.0f;
    const FSlateBrush* Brush = FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
    FSlateDrawElement::MakeBox(DrawElements, LayerId,
        Geometry.ToPaintGeometry(PanelSize, FSlateLayoutTransform(PanelPosition)),
        Brush, ESlateDrawEffect::None, FLinearColor(0.016f, 0.026f, 0.028f, 0.90f));
    FSlateDrawElement::MakeBox(DrawElements, LayerId,
        Geometry.ToPaintGeometry(FVector2D(4.0f, PanelSize.Y), FSlateLayoutTransform(PanelPosition)),
        Brush, ESlateDrawEffect::None, Accent);
    if (Counterattack.WaveCount > 0)
    {
        const FVector2D MeterOrigin(TextX, TextPosition.Y + Wrapped.Height() + 6.f);
        const auto Bar = [&](float Offset, float Width, const FLinearColor& Color)
        {
            if (Width > 0.f)
            {
                FSlateDrawElement::MakeBox(DrawElements, LayerId + 1,
                    Geometry.ToPaintGeometry(FVector2D(Width, 5.f),
                        FSlateLayoutTransform(MeterOrigin + FVector2D(Offset, 0.f))),
                    Brush, ESlateDrawEffect::None, Color);
            }
        };
        const FLinearColor Track(0.13f, 0.17f, 0.18f, 1.f);
        if (Counterattack.TimedProgress >= 0.f)
        {
            Bar(0.f, Wrapped.MeasuredWidth, Track);
            Bar(0.f, Wrapped.MeasuredWidth * Counterattack.TimedProgress, Accent);
        }
        else
        {
            const int32 Segments = FMath::Clamp(Counterattack.WaveCount, 1, 16);
            constexpr float Gap = 5.f;
            const float Width = (Wrapped.MeasuredWidth - Gap * (Segments - 1)) / Segments;
            for (int32 Index = 0; Index < Segments; ++Index)
            {
                Bar(Index * (Width + Gap), Width,
                    Index < Counterattack.ClearedWaves ? Green : Index == Counterattack.ClearedWaves ? Amber : Track);
            }
        }
    }
    DrawWrappedHUDText(Geometry, DrawElements, LayerId + 1, Wrapped,
        TextPosition, Font, Counterattack.bOverrun ? FLinearColor(1.f, 0.46f, 0.35f, 1.f) :
            Counterattack.bSecuring ? FLinearColor(0.58f, 1.f, 0.80f, 1.f) : FLinearColor(1.0f, 0.82f, 0.40f, 1.0f));

    return LayerId + 1;
}

int32 DrawCasualtyWaypoint(
    const FGeometry& Geometry,
    FSlateWindowElementList& DrawElements,
    int32 LayerId,
    float DirectionAngleRadians,
    float RecoverySecondsRemaining,
    const FString& Label
)
{
    const FVector2D WidgetSize = Geometry.GetLocalSize();

    if (WidgetSize.X <= 1.0 || WidgetSize.Y <= 1.0)
    {
        return LayerId;
    }

    const float NormalizedBearing = FMath::Clamp(
        DirectionAngleRadians / PI,
        -1.0f,
        1.0f
    );
    const float MarkerX =
        (WidgetSize.X * 0.5f) +
        (NormalizedBearing * WidgetSize.X * 0.42f);
    const float MarkerY = 264.0f;
    const float Urgency = FMath::GetMappedRangeValueClamped(
        FVector2D(120.0f, 0.0f),
        FVector2D(0.0f, 1.0f),
        FMath::Max(0.0f, RecoverySecondsRemaining)
    );
    const FLinearColor MarkerColor(
        1.0f,
        FMath::Lerp(0.72f, 0.20f, Urgency),
        FMath::Lerp(0.20f, 0.16f, Urgency),
        0.98f
    );
    const TArray<FVector2D> MarkerPoints = {
        FVector2D(MarkerX - 10.0f, MarkerY),
        FVector2D(MarkerX + 10.0f, MarkerY),
        FVector2D(MarkerX, MarkerY),
        FVector2D(MarkerX, MarkerY - 10.0f),
        FVector2D(MarkerX, MarkerY + 10.0f)
    };

    DrawPolyline(
        Geometry,
        DrawElements,
        LayerId,
        MarkerPoints,
        MarkerColor,
        4.0f
    );

    const float LabelWidth = 500.0f;
    const FVector2D TextPosition(
        FMath::Clamp(
            MarkerX - (LabelWidth * 0.5f),
            18.0f,
            FMath::Max(
                18.0f,
                WidgetSize.X - LabelWidth - 18.0f
            )
        ),
        MarkerY + 13.0f
    );

    const float LabelHeight = Label.Contains(TEXT("\n"))
        ? 44.0f
        : 26.0f;

    FSlateDrawElement::MakeText(
        DrawElements,
        LayerId + 1,
        Geometry.ToPaintGeometry(
            FVector2D(LabelWidth, LabelHeight),
            FSlateLayoutTransform(TextPosition)
        ),
        Label,
        FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 15),
        ESlateDrawEffect::None,
        MarkerColor
    );

    return LayerId + 1;
}

int32 DrawSquadCommandWaypoint(
    const FGeometry& Geometry,
    FSlateWindowElementList& DrawElements,
    int32 LayerId,
    float DirectionAngleRadians,
    const FString& Label,
    const FLinearColor& MarkerColor,
    float MarkerY
)
{
    const FVector2D WidgetSize = Geometry.GetLocalSize();

    if (WidgetSize.X <= 1.0 || WidgetSize.Y <= 1.0)
    {
        return LayerId;
    }

    const float NormalizedBearing = FMath::Clamp(
        DirectionAngleRadians / PI,
        -1.0f,
        1.0f
    );
    const float MarkerX =
        (WidgetSize.X * 0.5f) +
        (NormalizedBearing * WidgetSize.X * 0.42f);
    const TArray<FVector2D> MarkerPoints = {
        FVector2D(MarkerX - 10.0f, MarkerY + 10.0f),
        FVector2D(MarkerX, MarkerY - 9.0f),
        FVector2D(MarkerX + 10.0f, MarkerY + 10.0f),
        FVector2D(MarkerX, MarkerY + 4.0f),
        FVector2D(MarkerX - 10.0f, MarkerY + 10.0f)
    };

    DrawPolyline(
        Geometry,
        DrawElements,
        LayerId,
        MarkerPoints,
        MarkerColor,
        4.0f
    );

    const float LabelWidth = 460.0f;
    const FVector2D TextPosition(
        FMath::Clamp(
            MarkerX - (LabelWidth * 0.5f),
            18.0f,
            FMath::Max(
                18.0f,
                WidgetSize.X - LabelWidth - 18.0f
            )
        ),
        MarkerY + 13.0f
    );

    FSlateDrawElement::MakeText(
        DrawElements,
        LayerId + 1,
        Geometry.ToPaintGeometry(
            FVector2D(LabelWidth, 26.0f),
            FSlateLayoutTransform(TextPosition)
        ),
        Label,
        FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 15),
        ESlateDrawEffect::None,
        MarkerColor
    );

    return LayerId + 1;
}

int32 DrawResupplyWaypoint(
    const FGeometry& Geometry,
    FSlateWindowElementList& DrawElements,
    int32 LayerId,
    float DirectionAngleRadians,
    const FString& Label
)
{
    const FVector2D WidgetSize = Geometry.GetLocalSize();

    if (WidgetSize.X <= 1.0 || WidgetSize.Y <= 1.0)
    {
        return LayerId;
    }

    const float NormalizedBearing = FMath::Clamp(
        DirectionAngleRadians / PI,
        -1.0f,
        1.0f
    );
    const float MarkerX =
        (WidgetSize.X * 0.5f) +
        (NormalizedBearing * WidgetSize.X * 0.42f);
    const float MarkerY = 116.0f;
    const FLinearColor MarkerColor(
        0.20f,
        0.92f,
        0.62f,
        0.98f
    );
    const TArray<FVector2D> MarkerPoints = {
        FVector2D(MarkerX - 9.0f, MarkerY),
        FVector2D(MarkerX, MarkerY + 9.0f),
        FVector2D(MarkerX + 9.0f, MarkerY),
        FVector2D(MarkerX, MarkerY - 9.0f),
        FVector2D(MarkerX - 9.0f, MarkerY)
    };

    DrawPolyline(
        Geometry,
        DrawElements,
        LayerId,
        MarkerPoints,
        MarkerColor,
        3.0f
    );

    const float LabelWidth = 420.0f;
    const FVector2D TextPosition(
        FMath::Clamp(
            MarkerX - (LabelWidth * 0.5f),
            18.0f,
            FMath::Max(18.0f, WidgetSize.X - LabelWidth - 18.0f)
        ),
        MarkerY + 13.0f
    );

    FSlateDrawElement::MakeText(
        DrawElements,
        LayerId + 1,
        Geometry.ToPaintGeometry(
            FVector2D(LabelWidth, 26.0f),
            FSlateLayoutTransform(TextPosition)
        ),
        Label,
        FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 15),
        ESlateDrawEffect::None,
        MarkerColor
    );

    return LayerId + 1;
}

int32 DrawConvoyWaypoint(
    const FGeometry& Geometry,
    FSlateWindowElementList& DrawElements,
    int32 LayerId,
    float DirectionAngleRadians,
    const FString& Label,
    const FLinearColor& MarkerColor
)
{
    const FVector2D WidgetSize = Geometry.GetLocalSize();

    if (WidgetSize.X <= 1.0 || WidgetSize.Y <= 1.0)
    {
        return LayerId;
    }

    const float NormalizedBearing = FMath::Clamp(
        DirectionAngleRadians / PI,
        -1.0f,
        1.0f
    );
    const float MarkerX =
        (WidgetSize.X * 0.5f) +
        (NormalizedBearing * WidgetSize.X * 0.42f);
    const float MarkerY = 164.0f;
    const TArray<FVector2D> MarkerPoints = {
        FVector2D(MarkerX - 11.0f, MarkerY),
        FVector2D(MarkerX, MarkerY + 11.0f),
        FVector2D(MarkerX + 11.0f, MarkerY),
        FVector2D(MarkerX, MarkerY - 11.0f),
        FVector2D(MarkerX - 11.0f, MarkerY)
    };

    DrawPolyline(
        Geometry,
        DrawElements,
        LayerId,
        MarkerPoints,
        MarkerColor,
        4.0f
    );

    DrawPolyline(
        Geometry,
        DrawElements,
        LayerId + 1,
        {
            FVector2D(MarkerX - 7.0f, MarkerY + 7.0f),
            FVector2D(MarkerX + 7.0f, MarkerY - 7.0f)
        },
        MarkerColor,
        3.0f
    );

    const float LabelWidth = 520.0f;
    const FVector2D TextPosition(
        FMath::Clamp(
            MarkerX - (LabelWidth * 0.5f),
            18.0f,
            FMath::Max(18.0f, WidgetSize.X - LabelWidth - 18.0f)
        ),
        MarkerY + 15.0f
    );

    FSlateDrawElement::MakeText(
        DrawElements,
        LayerId + 2,
        Geometry.ToPaintGeometry(
            FVector2D(LabelWidth, 28.0f),
            FSlateLayoutTransform(TextPosition)
        ),
        Label,
        FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 16),
        ESlateDrawEffect::None,
        MarkerColor
    );

    return LayerId + 2;
}

int32 DrawTransportWaypoint(
    const FGeometry& Geometry,
    FSlateWindowElementList& DrawElements,
    int32 LayerId,
    float DirectionAngleRadians,
    const FString& Label,
    bool bImmobilized,
    const FSlateRect& SafeRect,
    const FSlateRect& VitalsRect,
    const FSlateRect& ObjectiveRect,
    const FSlateRect& StatusPanels,
    float HUDScale
)
{
    const FVector2D WidgetSize = Geometry.GetLocalSize();

    if (WidgetSize.X <= 1.0 || WidgetSize.Y <= 1.0)
    {
        return LayerId;
    }

    const FBHTransportWaypointLayout Lane = FBHTransportWaypointLayout::Resolve(
        static_cast<float>(WidgetSize.X), DirectionAngleRadians, SafeRect, ObjectiveRect, VitalsRect, StatusPanels);
    const float MarkerX = Lane.MarkerX;
    const float MarkerY = Lane.MarkerY;
    const FLinearColor MarkerColor = bImmobilized
        ? FLinearColor(1.0f, 0.28f, 0.08f, 0.98f)
        : FLinearColor(0.30f, 0.72f, 1.0f, 0.98f);
    const TArray<FVector2D> VehicleOutline = {
        FVector2D(MarkerX - 13.0f, MarkerY - 6.0f),
        FVector2D(MarkerX + 13.0f, MarkerY - 6.0f),
        FVector2D(MarkerX + 16.0f, MarkerY + 7.0f),
        FVector2D(MarkerX - 16.0f, MarkerY + 7.0f),
        FVector2D(MarkerX - 13.0f, MarkerY - 6.0f)
    };

    DrawPolyline(
        Geometry,
        DrawElements,
        LayerId,
        VehicleOutline,
        MarkerColor,
        3.0f
    );

    DrawPolyline(
        Geometry,
        DrawElements,
        LayerId + 1,
        {
            FVector2D(MarkerX - 10.0f, MarkerY + 10.0f),
            FVector2D(MarkerX - 6.0f, MarkerY + 10.0f)
        },
        MarkerColor,
        5.0f
    );
    DrawPolyline(
        Geometry,
        DrawElements,
        LayerId + 1,
        {
            FVector2D(MarkerX + 6.0f, MarkerY + 10.0f),
            FVector2D(MarkerX + 10.0f, MarkerY + 10.0f)
        },
        MarkerColor,
        5.0f
    );

    const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), FMath::RoundToInt(15.f * HUDScale));
    const float FontScale = Geometry.GetAccumulatedLayoutTransform().GetScale();
    const float Width = FMath::Min(680.f * HUDScale, Lane.TextRight - Lane.TextLeft);
    const FWrappedHUDText WrappedLabel = WrapHUDText(Label, Font, Width, FontScale, FontScale);
    const FVector2D TextPosition(FMath::Clamp(MarkerX - WrappedLabel.MeasuredWidth * .5f,
        Lane.TextLeft, FMath::Max(Lane.TextLeft, Lane.TextRight - WrappedLabel.MeasuredWidth)), Lane.TextTop);
    // Give the cyan text contrast against daylight without shading the full lane.
    const FVector2D Padding(8.0f, 3.0f);
    const FVector2D LabelSize(WrappedLabel.MeasuredWidth, WrappedLabel.Height());
    FSlateDrawElement::MakeBox(DrawElements, LayerId + 1,
        Geometry.ToPaintGeometry(LabelSize + Padding * 2.0f, FSlateLayoutTransform(TextPosition - Padding)),
        FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")), ESlateDrawEffect::None,
        FLinearColor(0.016f, 0.026f, 0.028f, 0.80f));
    DrawWrappedHUDText(Geometry, DrawElements, LayerId + 2, WrappedLabel, TextPosition, Font, MarkerColor);

    return LayerId + 2;
}
}

void UBHCombatStatusWidget::SetObjectivePanel(UWidget* Panel)
{
    if (ObjectivePanel.Get() == Panel) { return; }
    ObjectivePanel = Panel;
    ObjectiveBackdrop.Reset();

    // The viewport slot is unscaled. The objective's border and text are
    // scaled independently within that slot, so cache the rendered panel.
    const auto* Objective = Cast<UUserWidget>(Panel);
    if (IsValid(Objective) && IsValid(Objective->WidgetTree))
    {
        Objective->WidgetTree->ForEachWidget([this](UWidget* Child)
        {
            if (!ObjectiveBackdrop.IsValid() && IsValid(Child) && Child->IsA<UBorder>())
            {
                ObjectiveBackdrop = Child;
            }
        });
    }
}

void UBHCombatStatusWidget::InitializeVitalsLayout()
{
    if (IsValid(VitalsGroup) || !IsValid(WidgetTree) || !IsValid(HealthBar) || !IsValid(StaminaBar)) { return; }
    struct FChildLayout
    {
        UWidget* Widget;
        FVector2D Position;
        FVector2D Size;
        bool bAutoSize;
        int32 ZOrder;
    };
    TArray<FChildLayout> Children;
    UCanvasPanel* SharedCanvas = nullptr;
    FVector2D BoundsMin(TNumericLimits<double>::Max(), TNumericLimits<double>::Max());
    FVector2D BoundsMax(TNumericLimits<double>::Lowest(), TNumericLimits<double>::Lowest());
    // Validate the authored fixed-slot layout completely before moving any bound widget.
    for (UWidget* Child : {static_cast<UWidget*>(HealthBar.Get()), static_cast<UWidget*>(StaminaBar.Get()),
                          static_cast<UWidget*>(HealthText.Get()), static_cast<UWidget*>(StaminaText.Get())})
    {
        if (!IsValid(Child)) { continue; }
        UCanvasPanel* Canvas = Cast<UCanvasPanel>(Child->GetParent());
        const UCanvasPanelSlot* CanvasSlot = Cast<UCanvasPanelSlot>(Child->Slot);
        if (!IsValid(Canvas) || !IsValid(CanvasSlot) || (SharedCanvas && SharedCanvas != Canvas)) { return; }
        const FAnchors Anchors = CanvasSlot->GetAnchors();
        const FVector2D Size = CanvasSlot->GetSize();
        if (!Anchors.Minimum.IsNearlyZero() || !Anchors.Maximum.IsNearlyZero() ||
            !CanvasSlot->GetAlignment().IsNearlyZero() || Size.X <= 0.0f || Size.Y <= 0.0f) { return; }
        SharedCanvas = Canvas;
        const FVector2D Position = CanvasSlot->GetPosition();
        BoundsMin.X = FMath::Min(BoundsMin.X, Position.X);
        BoundsMin.Y = FMath::Min(BoundsMin.Y, Position.Y);
        BoundsMax.X = FMath::Max(BoundsMax.X, Position.X + Size.X);
        BoundsMax.Y = FMath::Max(BoundsMax.Y, Position.Y + Size.Y);
        Children.Add({Child, Position, Size, CanvasSlot->GetAutoSize(), CanvasSlot->GetZOrder()});
    }
    if (!IsValid(SharedCanvas) || Children.IsEmpty()) { return; }
    VitalsGroup = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("NativeVitalsGroup"));
    UCanvasPanelSlot* GroupSlot = SharedCanvas->AddChildToCanvas(VitalsGroup);
    GroupSlot->SetAnchors(FAnchors(1.0f, 0.0f));
    GroupSlot->SetAlignment(FVector2D(1.0f, 0.0f));
    GroupSlot->SetPosition(FVector2D(-34.0f, BoundsMin.Y));
    GroupSlot->SetSize(BoundsMax - BoundsMin);
    GroupSlot->SetAutoSize(false);
    // Keep the values legible against bright skies. The background shares
    // the authored safe-area layout and never receives pointer input.
    auto* Backdrop = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("NativeVitalsBackdrop"));
    Backdrop->SetBrushColor(FLinearColor(0.012f, 0.022f, 0.022f, 0.85f));
    Backdrop->SetVisibility(ESlateVisibility::HitTestInvisible);
    UCanvasPanelSlot* BackdropSlot = VitalsGroup->AddChildToCanvas(Backdrop);
    BackdropSlot->SetAnchors(FAnchors(0, 0, 1, 1));
    BackdropSlot->SetOffsets(FMargin(-12, -8));
    BackdropSlot->SetZOrder(-1);
    int32 GroupZOrder = Children[0].ZOrder;
    for (const FChildLayout& Child : Children)
    {
        Child.Widget->RemoveFromParent();
        Child.Widget->SetRenderTransform(FWidgetTransform());
        Child.Widget->SetRenderTransformPivot(FVector2D::ZeroVector);
        UCanvasPanelSlot* ChildSlot = VitalsGroup->AddChildToCanvas(Child.Widget);
        ChildSlot->SetAnchors(FAnchors(0.0f, 0.0f));
        ChildSlot->SetAlignment(FVector2D::ZeroVector);
        ChildSlot->SetPosition(Child.Position - BoundsMin);
        ChildSlot->SetSize(Child.Size);
        ChildSlot->SetAutoSize(Child.bAutoSize);
        ChildSlot->SetZOrder(Child.ZOrder);
        GroupZOrder = FMath::Max(GroupZOrder, Child.ZOrder);
    }
    GroupSlot->SetZOrder(GroupZOrder);
}

void UBHCombatStatusWidget::NativeOnInitialized()
{
    // Install the group and safe-area root before Blueprint initialization can request Slate.
    InitializeVitalsLayout();
    BHUIStyle::Apply(*this, EBHUIStyleContext::Gameplay);
    Super::NativeOnInitialized();
}

void UBHCombatStatusWidget::NativeConstruct()
{
    Super::NativeConstruct();
    InitializeVitalsLayout();
    BHUIStyle::Apply(*this, EBHUIStyleContext::Gameplay);
}

void UBHCombatStatusWidget::SetHealth(
    float CurrentHealth,
    float MaxHealth
)
{
    InitializeVitalsLayout();
    BHUIStyle::Apply(*this, EBHUIStyleContext::Gameplay);

    const float SafeMaxHealth = FMath::Max(1.0f, MaxHealth);
    CurrentHealthPercentage = FMath::Clamp(
        CurrentHealth / SafeMaxHealth,
        0.0f,
        1.0f
    );

    if (IsValid(HealthBar))
    {
        HealthBar->SetPercent(CurrentHealthPercentage);
    }

    if (IsValid(HealthText))
    {
        HealthText->SetText(
            FText::Format(
                NSLOCTEXT(
                    "BrokenHorizon",
                    "CombatHealthFormat",
                    "{0} / {1}"
                ),
                FText::AsNumber(FMath::RoundToInt(CurrentHealth)),
                FText::AsNumber(FMath::RoundToInt(SafeMaxHealth))
            )
        );
    }
}

void UBHCombatStatusWidget::SetStamina(
    float CurrentStamina,
    float MaxStamina
)
{
    InitializeVitalsLayout();
    BHUIStyle::Apply(*this, EBHUIStyleContext::Gameplay);

    const float SafeMaxStamina = FMath::Max(1.0f, MaxStamina);

    if (IsValid(StaminaBar))
    {
        StaminaBar->SetPercent(
            FMath::Clamp(
                CurrentStamina / SafeMaxStamina,
                0.0f,
                1.0f
            )
        );
    }

    if (IsValid(StaminaText))
    {
        StaminaText->SetText(
            FText::Format(
                NSLOCTEXT(
                    "BrokenHorizon",
                    "CombatStaminaFormat",
                    "{0} / {1}"
                ),
                FText::AsNumber(FMath::RoundToInt(CurrentStamina)),
                FText::AsNumber(FMath::RoundToInt(SafeMaxStamina))
            )
        );
    }
}

void UBHCombatStatusWidget::NotifyPlayerDamaged(
    float DamageAmount,
    float HealthPercentage,
    FVector DamageSourceDirection,
    AActor* DamageCauser
)
{
    CurrentHealthPercentage = FMath::Clamp(
        HealthPercentage,
        0.0f,
        1.0f
    );
    DamageFeedbackRemaining = FMath::Max(
        DamageFeedbackRemaining,
        FMath::Max(0.05f, DamageFlashDuration)
    );
    DamageDirectionAngleRadians =
        ResolveRelativeDirectionAngle(DamageSourceDirection);

    InvalidateLayoutAndVolatility();

    OnPlayerDamaged(
        DamageAmount,
        CurrentHealthPercentage,
        DamageSourceDirection,
        DamageCauser
    );
}

void UBHCombatStatusWidget::NotifyNearMiss(
    FVector SourceDirection,
    float Intensity
)
{
    const float ClampedIntensity = FMath::Clamp(
        Intensity,
        0.0f,
        1.0f
    );

    if (ClampedIntensity <= KINDA_SMALL_NUMBER)
    {
        return;
    }

    NearMissIntensity = FMath::Max(
        NearMissIntensity,
        ClampedIntensity
    );
    NearMissFeedbackRemaining = FMath::Max(
        NearMissFeedbackRemaining,
        FMath::Max(0.05f, NearMissFeedbackDuration)
    );
    NearMissDirectionAngleRadians =
        ResolveRelativeDirectionAngle(SourceDirection);

    InvalidateLayoutAndVolatility();
    OnNearMiss(SourceDirection, ClampedIntensity);
}

void UBHCombatStatusWidget::SetSuppression(
    float SuppressionPercentage
)
{
    const float ClampedSuppression = FMath::Clamp(
        SuppressionPercentage,
        0.0f,
        1.0f
    );
    if (FMath::IsNearlyEqual(
            CurrentSuppressionPercentage,
            ClampedSuppression,
            0.001f))
    {
        return;
    }

    CurrentSuppressionPercentage = ClampedSuppression;
    InvalidateLayoutAndVolatility();
}

void UBHCombatStatusWidget::SetControlledBreathing(bool bHolding)
{
    if (bControlledBreathing == bHolding)
    {
        return;
    }

    bControlledBreathing = bHolding;
    InvalidateLayoutAndVolatility();
}

void UBHCombatStatusWidget::NotifyGrenadeThreat(
    AActor* SourceActor,
    FVector SourceDirection,
    float DistanceCentimeters,
    float TimeUntilDetonation
)
{
    if (!IsValid(SourceActor))
    {
        return;
    }

    FGrenadeThreatState* ExistingThreat =
        GrenadeThreats.FindByPredicate(
            [SourceActor](const FGrenadeThreatState& Threat)
            {
                return Threat.SourceActor.Get() == SourceActor;
            }
        );

    if (!ExistingThreat)
    {
        ExistingThreat = &GrenadeThreats.AddDefaulted_GetRef();
        ExistingThreat->SourceActor = SourceActor;
    }

    ExistingThreat->DirectionAngleRadians =
        ResolveRelativeDirectionAngle(SourceDirection);
    ExistingThreat->DistanceCentimeters =
        FMath::Max(0.0f, DistanceCentimeters);
    ExistingThreat->TimeUntilDetonation =
        FMath::Max(0.0f, TimeUntilDetonation);
    ExistingThreat->RefreshRemaining = 0.35f;

    InvalidateLayoutAndVolatility();
}

void UBHCombatStatusWidget::NotifyArmoredThreat(
    AActor* SourceActor,
    FVector SourceDirection,
    float DistanceCentimeters,
    bool bActive
)
{
    if (!IsValid(SourceActor))
    {
        return;
    }

    if (!bActive)
    {
        ArmoredThreats.RemoveAll(
            [SourceActor](const FArmoredThreatState& Threat)
            {
                return Threat.SourceActor.Get() == SourceActor;
            }
        );
        InvalidateLayoutAndVolatility();
        return;
    }

    FArmoredThreatState* ExistingThreat =
        ArmoredThreats.FindByPredicate(
            [SourceActor](const FArmoredThreatState& Threat)
            {
                return Threat.SourceActor.Get() == SourceActor;
            }
        );

    if (!ExistingThreat)
    {
        ExistingThreat = &ArmoredThreats.AddDefaulted_GetRef();
        ExistingThreat->SourceActor = SourceActor;
    }

    ExistingThreat->DirectionAngleRadians =
        ResolveRelativeDirectionAngle(SourceDirection);
    ExistingThreat->DistanceCentimeters =
        FMath::Max(0.0f, DistanceCentimeters);

    InvalidateLayoutAndVolatility();
}

void UBHCombatStatusWidget::SetInjuryState(
    bool bBleeding,
    float BleedRate,
    bool bInArmInjured,
    bool bInLegInjured,
    int32 FieldDressings
)
{
    bIsBleeding = bBleeding;
    CurrentBleedRate = FMath::Max(0.0f, BleedRate);
    bArmInjured = bInArmInjured;
    bLegInjured = bInLegInjured;
    FieldDressingCount = FMath::Max(0, FieldDressings);
    InvalidateLayoutAndVolatility();
}

void UBHCombatStatusWidget::SetMedicalState(
    int32 Medkits,
    float InHelmetDurabilityPercentage,
    float InBodyArmorDurabilityPercentage,
    bool bTreatmentActive,
    float TreatmentProgress
)
{
    MedkitCount = FMath::Max(0, Medkits);
    HelmetDurabilityPercentage = FMath::Clamp(
        InHelmetDurabilityPercentage,
        0.0f,
        1.0f
    );
    BodyArmorDurabilityPercentage = FMath::Clamp(
        InBodyArmorDurabilityPercentage,
        0.0f,
        1.0f
    );
    bMedicalTreatmentActive = bTreatmentActive;
    MedicalTreatmentProgress = FMath::Clamp(
        TreatmentProgress,
        0.0f,
        1.0f
    );
    InvalidateLayoutAndVolatility();
}

void UBHCombatStatusWidget::SetFragGrenadeCount(
    int32 GrenadeCount
)
{
    FragGrenadeCount = FMath::Max(0, GrenadeCount);
    InvalidateLayoutAndVolatility();
}

void UBHCombatStatusWidget::SetSmokeGrenadeCount(
    int32 GrenadeCount
)
{
    SmokeGrenadeCount = FMath::Max(0, GrenadeCount);
    InvalidateLayoutAndVolatility();
}

void UBHCombatStatusWidget::SetOperationWaypoint(
    bool bVisible,
    bool bOperationActive,
    const FText& SectorDisplayName,
    const FText& OperationStatus,
    const FVector& WorldDirection,
    float DistanceCentimeters,
    bool bTravelEstimateVisible,
    float EstimatedTravelMinutes,
    float EstimatedRangeKilometers,
    bool bFuelShortfall
)
{
    bOperationWaypointVisible =
        bVisible && !SectorDisplayName.IsEmpty();
    bOperationWaypointActive =
        bOperationWaypointVisible && bOperationActive;
    OperationSectorDisplayName = SectorDisplayName;
    OperationStatusText = OperationStatus;
    OperationDistanceCentimeters =
        FMath::Max(0.0f, DistanceCentimeters);
    OperationDirectionAngleRadians =
        ResolveRelativeDirectionAngle(WorldDirection);
    bOperationTravelEstimateVisible =
        bOperationWaypointVisible && bTravelEstimateVisible;
    OperationEstimatedTravelMinutes =
        FMath::Max(0.0f, EstimatedTravelMinutes);
    OperationEstimatedRangeKilometers =
        FMath::Max(0.0f, EstimatedRangeKilometers);
    bOperationFuelShortfall =
        bOperationTravelEstimateVisible && bFuelShortfall;
    InvalidateLayoutAndVolatility();
#if !UE_BUILD_SHIPPING
    BHDefenseAMultiplayerTest::ObserveHUD(this, bOperationWaypointVisible,
        bOperationWaypointActive, OperationStatusText);
#endif
}

void UBHCombatStatusWidget::SetOperationArrivalDeadlineRisk(
    bool bAtRisk
)
{
    bOperationArrivalDeadlineRisk =
        bOperationTravelEstimateVisible && bAtRisk;
    InvalidateLayoutAndVolatility();
}

void UBHCombatStatusWidget::SetCasualtyWaypoint(
    bool bVisible,
    int32 IncapacitatedOperatives,
    const FVector& WorldDirection,
    float DistanceCentimeters,
    float RecoverySecondsRemaining
)
{
    CasualtyWaypointOperativeCount =
        FMath::Max(0, IncapacitatedOperatives);
    bCasualtyWaypointVisible =
        bVisible && CasualtyWaypointOperativeCount > 0;
    CasualtyWaypointDistanceCentimeters =
        FMath::Max(0.0f, DistanceCentimeters);
    CasualtyWaypointDirectionAngleRadians =
        ResolveRelativeDirectionAngle(WorldDirection);
    CasualtyWaypointRecoverySecondsRemaining =
        FMath::Max(0.0f, RecoverySecondsRemaining);
    InvalidateLayoutAndVolatility();
}

void UBHCombatStatusWidget::SetSquadCommandWaypoint(
    bool bVisible,
    const FVector& WorldDirection,
    float DistanceCentimeters
)
{
    bSquadCommandWaypointVisible = bVisible;
    SquadCommandWaypointDistanceCentimeters =
        FMath::Max(0.0f, DistanceCentimeters);
    SquadCommandWaypointDirectionAngleRadians =
        ResolveRelativeDirectionAngle(WorldDirection);
    InvalidateLayoutAndVolatility();
}

void UBHCombatStatusWidget::SetResupplyWaypoint(
    bool bVisible,
    const FText& SectorDisplayName,
    const FVector& WorldDirection,
    float DistanceCentimeters
)
{
    bResupplyWaypointVisible =
        bVisible && !SectorDisplayName.IsEmpty();
    ResupplySectorDisplayName = SectorDisplayName;
    ResupplyDistanceCentimeters =
        FMath::Max(0.0f, DistanceCentimeters);
    ResupplyDirectionAngleRadians =
        ResolveRelativeDirectionAngle(WorldDirection);
    InvalidateLayoutAndVolatility();
}

void UBHCombatStatusWidget::SetLogisticsWaypoint(
    bool bVisible,
    const FText& SectorDisplayName,
    const FVector& WorldDirection,
    float DistanceCentimeters,
    float CargoSupply
)
{
    bLogisticsWaypointVisible =
        bVisible &&
        !SectorDisplayName.IsEmpty() &&
        CargoSupply > KINDA_SMALL_NUMBER;
    LogisticsSectorDisplayName = SectorDisplayName;
    LogisticsDistanceCentimeters =
        FMath::Max(0.0f, DistanceCentimeters);
    LogisticsDirectionAngleRadians =
        ResolveRelativeDirectionAngle(WorldDirection);
    LogisticsCargoSupply = FMath::Max(0.0f, CargoSupply);
    InvalidateLayoutAndVolatility();
}

void UBHCombatStatusWidget::SetSalvageWaypoint(
    bool bVisible,
    const FVector& WorldDirection,
    float DistanceCentimeters,
    float RecoverableSupply
)
{
    bSalvageWaypointVisible =
        bVisible &&
        RecoverableSupply > KINDA_SMALL_NUMBER;
    SalvageDistanceCentimeters =
        FMath::Max(0.0f, DistanceCentimeters);
    SalvageDirectionAngleRadians =
        ResolveRelativeDirectionAngle(WorldDirection);
    SalvageSupply = FMath::Max(
        0.0f,
        RecoverableSupply
    );
    InvalidateLayoutAndVolatility();
}

void UBHCombatStatusWidget::SetConvoyWaypoint(
    bool bVisible,
    EBHWarFaction ConvoyOwner,
    const FVector& WorldDirection,
    float DistanceCentimeters,
    float SupplyPayload,
    float IntegrityPercentage
)
{
    bConvoyWaypointVisible = bVisible;
    ConvoyWaypointOwner = ConvoyOwner;
    ConvoyDistanceCentimeters =
        FMath::Max(0.0f, DistanceCentimeters);
    ConvoySupplyPayload = FMath::Max(0.0f, SupplyPayload);
    ConvoyIntegrityPercentage = FMath::Clamp(
        IntegrityPercentage,
        0.0f,
        1.0f
    );
    ConvoyDirectionAngleRadians =
        ResolveRelativeDirectionAngle(WorldDirection);
    InvalidateLayoutAndVolatility();
}

void UBHCombatStatusWidget::SetEngineeringChargeState(
    int32 CarriedCharges,
    int32 ActiveCharges
)
{
    EngineeringChargeCount = FMath::Max(0, CarriedCharges);
    ActiveEngineeringChargeCount = FMath::Max(0, ActiveCharges);
    InvalidateLayoutAndVolatility();
}

void UBHCombatStatusWidget::SetCarryLoad(
    float TotalKilograms,
    EBHCarryLoadState LoadState,
    float MovementSpeedMultiplier,
    float StaminaDrainMultiplier
)
{
    const float NewLoad = FMath::Max(0.0f, TotalKilograms);
    const float NewSpeed = FMath::Clamp(MovementSpeedMultiplier, 0.0f, 1.0f);
    const float NewDrain = FMath::Max(1.0f, StaminaDrainMultiplier);
    if (!FMath::IsNearlyEqual(CarryLoadKilograms, NewLoad, 0.01f) ||
        CarryLoadState != LoadState ||
        !FMath::IsNearlyEqual(CarryMovementSpeedMultiplier, NewSpeed, 0.001f) ||
        !FMath::IsNearlyEqual(CarryStaminaDrainMultiplier, NewDrain, 0.001f))
    {
        CarryLoadKilograms = NewLoad;
        CarryLoadState = LoadState;
        CarryMovementSpeedMultiplier = NewSpeed;
        CarryStaminaDrainMultiplier = NewDrain;
        InvalidateLayoutAndVolatility();
    }
}

void UBHCombatStatusWidget::SetSquadPingWaypoint(
    bool bVisible,
    const FVector& WorldDirection,
    float DistanceCentimeters,
    const FString& ContextLabel,
    const FString& IssuerLabel,
    bool bTrackedTarget,
    bool bLineOfSightVisible
)
{
    bSquadPingWaypointVisible =
        bVisible && !ContextLabel.IsEmpty();
    SquadPingWaypointDistanceCentimeters =
        FMath::Max(0.0f, DistanceCentimeters);
    SquadPingWaypointDirectionAngleRadians =
        ResolveRelativeDirectionAngle(WorldDirection);
    SquadPingContextLabel = ContextLabel;
    SquadPingIssuerLabel = IssuerLabel;
    bSquadPingTrackedTarget = bTrackedTarget;
    bSquadPingLineOfSightVisible =
        !bTrackedTarget || bLineOfSightVisible;
    InvalidateLayoutAndVolatility();
}

void UBHCombatStatusWidget::SetConvoyOperationProfile(
    EBHRouteOperationVariation Variation,
    float DeadlineSecondsRemaining
)
{
    ConvoyOperationVariation = Variation;
    ConvoyDeadlineSecondsRemaining = FMath::Max(
        0.0f,
        DeadlineSecondsRemaining
    );
    InvalidateLayoutAndVolatility();
}

void UBHCombatStatusWidget::SetTransportWaypoint(
    bool bVisible,
    const FVector& WorldDirection,
    float DistanceCentimeters,
    float FuelPercentage,
    float HullPercentage,
    bool bImmobilized
)
{
    bTransportWaypointVisible = bVisible;
    TransportWaypointDistanceCentimeters =
        FMath::Max(0.0f, DistanceCentimeters);
    TransportWaypointFuelPercentage = FMath::Clamp(
        FuelPercentage,
        0.0f,
        1.0f
    );
    TransportWaypointHullPercentage = FMath::Clamp(
        HullPercentage,
        0.0f,
        1.0f
    );
    bTransportWaypointImmobilized = bImmobilized;
    TransportWaypointDirectionAngleRadians =
        ResolveRelativeDirectionAngle(WorldDirection);
    InvalidateLayoutAndVolatility();
}

void UBHCombatStatusWidget::SetVehicleReadiness(
    bool bVisible,
    float FuelPercentage,
    float HullPercentage,
    float SpeedKPH,
    bool bImmobilized
)
{
    bVehicleReadinessVisible = bVisible;
    VehicleFuelPercentage = FMath::Clamp(
        FuelPercentage,
        0.0f,
        1.0f
    );
    VehicleHullPercentage = FMath::Clamp(
        HullPercentage,
        0.0f,
        1.0f
    );
    VehicleSpeedKPH = FMath::Max(0.0f, SpeedKPH);
    bVehicleImmobilized = bVisible && bImmobilized;
    InvalidateLayoutAndVolatility();
}

void UBHCombatStatusWidget::SetVehicleLogisticsStatus(
    bool bVisible,
    float CargoSupply,
    EBHWarConvoyCargoType CargoType,
    const FText& DestinationName
)
{
    VehicleCargoStatusLine = bVisible
        ? BuildVehicleCargoStatusLine(
            CargoSupply,
            CargoType,
            DestinationName.ToString()
        )
        : FString();
    InvalidateLayoutAndVolatility();
}

void UBHCombatStatusWidget::SetStrategicSituation(
    bool bVisible,
    const FText& SectorDisplayName,
    EBHWarFaction SectorOwner,
    float SectorSupply,
    float SupplyFlowPerTurn,
    int32 WarTurn
)
{
    bStrategicSituationVisible =
        bVisible && !SectorDisplayName.IsEmpty();
    StrategicSectorDisplayName = SectorDisplayName;
    StrategicSectorOwner = SectorOwner;
    StrategicSectorSupply = FMath::Clamp(
        SectorSupply,
        0.0f,
        100.0f
    );
    StrategicSupplyFlowPerTurn = SupplyFlowPerTurn;
    StrategicWarTurn = FMath::Max(0, WarTurn);
    InvalidateLayoutAndVolatility();
}

void UBHCombatStatusWidget::SetEnemyResponsePressure(
    float ResponsePressure
)
{
    StrategicEnemyResponsePressure = FMath::Clamp(
        ResponsePressure,
        0.0f,
        100.0f
    );
    InvalidateLayoutAndVolatility();
}

void UBHCombatStatusWidget::SetCivilianSupport(
    float CivilianSupport
)
{
    StrategicCivilianSupport = FMath::Clamp(
        CivilianSupport,
        0.0f,
        100.0f
    );
    InvalidateLayoutAndVolatility();
}

void UBHCombatStatusWidget::SetFieldReconStatus(
    bool bActive,
    float IntelConfidence,
    float MovementProgress,
    float MovementRequired,
    float ObservationProgress,
    float ObservationRequired,
    float ReportCooldownRemaining
)
{
    bFieldReconActive = bActive;
    StrategicIntelConfidence = FMath::Clamp(
        IntelConfidence,
        0.0f,
        100.0f
    );
    ReconMovementRequired = FMath::Max(1.0f, MovementRequired);
    ReconMovementProgress = FMath::Clamp(
        MovementProgress,
        0.0f,
        ReconMovementRequired
    );
    ReconObservationRequired = FMath::Max(
        1.0f,
        ObservationRequired
    );
    ReconObservationProgress = FMath::Clamp(
        ObservationProgress,
        0.0f,
        ReconObservationRequired
    );
    ReconReportCooldownRemaining = FMath::Max(
        0.0f,
        ReportCooldownRemaining
    );
    InvalidateLayoutAndVolatility();
}

void UBHCombatStatusWidget::SetFieldSquadStatus(
    bool bVisible,
    int32 LivingOperatives,
    int32 MaximumOperatives,
    bool bHolding,
    bool bEmbarked
)
{
    const int32 SafeMaximum = FMath::Max(1, MaximumOperatives);
    const int32 SafeLiving = FMath::Clamp(
        LivingOperatives,
        0,
        SafeMaximum
    );
    const bool bSafeVisible = bVisible && SafeLiving > 0;
    if (bFieldSquadStatusVisible == bSafeVisible &&
        LivingFieldSquadOperatives == SafeLiving &&
        MaximumFieldSquadOperatives == SafeMaximum &&
        bFieldSquadHolding == bHolding &&
        bFieldSquadEmbarked == bEmbarked)
    {
        return;
    }

    bFieldSquadStatusVisible = bSafeVisible;
    LivingFieldSquadOperatives = SafeLiving;
    MaximumFieldSquadOperatives = SafeMaximum;
    bFieldSquadHolding = bHolding;
    bFieldSquadEmbarked = bEmbarked;
    InvalidateLayoutAndVolatility();
}

void UBHCombatStatusWidget::SetFieldSquadServiceNeeds(
    int32 MembersNeedingService,
    int32 MembersRequiringEvacuation
)
{
    const int32 SafeMembersNeedingService = FMath::Clamp(
        MembersNeedingService,
        0,
        LivingFieldSquadOperatives
    );
    const int32 SafeMembersRequiringEvacuation = FMath::Clamp(
        MembersRequiringEvacuation,
        0,
        SafeMembersNeedingService
    );

    if (FieldSquadMembersNeedingService ==
            SafeMembersNeedingService &&
        FieldSquadMembersRequiringEvacuation ==
            SafeMembersRequiringEvacuation)
    {
        return;
    }

    FieldSquadMembersNeedingService =
        SafeMembersNeedingService;
    FieldSquadMembersRequiringEvacuation =
        SafeMembersRequiringEvacuation;
    InvalidateLayoutAndVolatility();
}

void UBHCombatStatusWidget::SetFieldSquadReadiness(
    float AverageReadiness,
    float LowestReadiness
)
{
    const float SafeAverageReadiness = FMath::Clamp(
        AverageReadiness,
        0.0f,
        1.0f
    );
    const float SafeLowestReadiness = FMath::Min(
        SafeAverageReadiness,
        FMath::Clamp(LowestReadiness, 0.0f, 1.0f)
    );

    if (FMath::IsNearlyEqual(
            FieldSquadAverageReadiness,
            SafeAverageReadiness
        ) &&
        FMath::IsNearlyEqual(
            FieldSquadLowestReadiness,
            SafeLowestReadiness
        ))
    {
        return;
    }

    FieldSquadAverageReadiness = SafeAverageReadiness;
    FieldSquadLowestReadiness = SafeLowestReadiness;
    InvalidateLayoutAndVolatility();
}

void UBHCombatStatusWidget::SetFieldSquadContextStatus(
    const FString& ActionLabel,
    const FString& TargetLabel,
    bool bReachedTarget
)
{
    const FString NewStatusLine =
        BuildFieldSquadContextStatusLine(
            ActionLabel,
            TargetLabel,
            bReachedTarget
        );

    if (FieldSquadContextStatusLine == NewStatusLine)
    {
        return;
    }

    FieldSquadContextStatusLine = NewStatusLine;
    InvalidateLayoutAndVolatility();
}

FString UBHCombatStatusWidget::BuildFieldSquadStatusLabel(
    int32 LivingOperatives,
    int32 MaximumOperatives,
    bool bHolding,
    bool bEmbarked,
    int32 MembersNeedingService,
    int32 MembersRequiringEvacuation,
    float AverageReadiness,
    float LowestReadiness,
    const FString& ContextStatusLine,
    const FString& SquadOrderPrompt
)
{
    const int32 SafeMaximum = FMath::Max(1, MaximumOperatives);
    const int32 SafeLiving = FMath::Clamp(
        LivingOperatives,
        0,
        SafeMaximum
    );
    const int32 SafeMembersNeedingService = FMath::Clamp(
        MembersNeedingService,
        0,
        SafeLiving
    );
    const int32 SafeMembersRequiringEvacuation = FMath::Clamp(
        MembersRequiringEvacuation,
        0,
        SafeMembersNeedingService
    );
    const FString SafeSquadOrderPrompt = SquadOrderPrompt.IsEmpty()
        ? FString(TEXT("C"))
        : SquadOrderPrompt;
    const FString StatusLine = bEmbarked
        ? FString(TEXT("MOUNTED // VEHICLE PROTECTED"))
        : bHolding
            ? FString::Printf(
                TEXT("ORDER HOLD // [%s] FOLLOW"),
                *SafeSquadOrderPrompt
            )
            : FString::Printf(
                TEXT("ORDER FOLLOW // AIM + [%s] MOVE/HOLD"),
                *SafeSquadOrderPrompt
            );

    const FString ConditionLine =
        SafeMembersRequiringEvacuation > 0
        ? FString::Printf(
            TEXT("FIRETEAM // %d/%d // MEDEVAC %d"),
            SafeLiving,
            SafeMaximum,
            SafeMembersRequiringEvacuation
        )
        : SafeMembersNeedingService > 0
        ? FString::Printf(
            TEXT("FIRETEAM // %d/%d // SERVICE %d"),
            SafeLiving,
            SafeMaximum,
            SafeMembersNeedingService
        )
        : FString::Printf(
            TEXT("FIRETEAM // %d/%d // READY"),
            SafeLiving,
            SafeMaximum
        );

    if (AverageReadiness < 0.0f || LowestReadiness < 0.0f)
    {
        return ContextStatusLine.IsEmpty()
            ? FString::Printf(
                TEXT("%s\n%s"),
                *ConditionLine,
                *StatusLine
            )
            : FString::Printf(
                TEXT("%s\n%s\n%s"),
                *ConditionLine,
                *ContextStatusLine,
                *StatusLine
            );
    }

    const int32 AveragePercent = FMath::RoundToInt(
        FMath::Clamp(AverageReadiness, 0.0f, 1.0f) * 100.0f
    );
    const int32 LowestPercent = FMath::Min(
        AveragePercent,
        FMath::RoundToInt(
            FMath::Clamp(LowestReadiness, 0.0f, 1.0f) * 100.0f
        )
    );

    return ContextStatusLine.IsEmpty()
        ? FString::Printf(
            TEXT("%s\nCOHESION %d%% // LOWEST %d%%\n%s"),
            *ConditionLine,
            AveragePercent,
            LowestPercent,
            *StatusLine
        )
        : FString::Printf(
            TEXT("%s\nCOHESION %d%% // LOWEST %d%%\n%s\n%s"),
            *ConditionLine,
            AveragePercent,
            LowestPercent,
            *ContextStatusLine,
            *StatusLine
        );
}

FString UBHCombatStatusWidget::BuildFieldSquadDebriefStatusLabel(
    int32 LivingOperatives,
    int32 IncapacitatedOperatives,
    int32 MembersRequiringEvacuation,
    int32 MembersNeedingService
)
{
    const int32 SafeLiving = FMath::Max(0, LivingOperatives);
    const int32 SafeIncapacitated = FMath::Clamp(
        IncapacitatedOperatives,
        0,
        SafeLiving
    );
    const int32 SafeEvacuation = FMath::Clamp(
        MembersRequiringEvacuation,
        0,
        FMath::Max(0, SafeLiving - SafeIncapacitated)
    );
    const int32 SafeService = FMath::Clamp(
        MembersNeedingService,
        0,
        SafeLiving
    );
    const int32 CombatEffective = FMath::Max(
        0,
        SafeLiving - SafeIncapacitated - SafeEvacuation
    );

    const TCHAR* Recommendation =
        SafeEvacuation > 0
            ? TEXT("RECOVER MEDEVAC CASUALTIES BEFORE NEXT DEPLOYMENT")
        : SafeIncapacitated > 0
            ? TEXT("STABILIZE DOWNED OPERATIVES BEFORE NEXT DEPLOYMENT")
        : SafeService > 0
            ? TEXT("SERVICE FIRETEAM AT FRIENDLY SUPPORT")
        : CombatEffective > 0
            ? TEXT("FIRETEAM READY FOR NEXT DEPLOYMENT")
            : TEXT("RECRUIT A FIELD FIRETEAM BEFORE NEXT DEPLOYMENT");

    return FString::Printf(
        TEXT(
            "NEXT DEPLOYMENT // EFFECTIVE %d/%d // DOWN %d // MEDEVAC %d\n"
            "%s"
        ),
        CombatEffective,
        SafeLiving,
        SafeIncapacitated,
        SafeEvacuation,
        Recommendation
    );
}

FString UBHCombatStatusWidget::BuildResupplyWaypointLabel(
    const FString& SectorDisplayName,
    int32 MembersNeedingService
)
{
    FString SafeSectorDisplayName =
        SectorDisplayName.TrimStartAndEnd();
    if (SafeSectorDisplayName.IsEmpty())
    {
        SafeSectorDisplayName = TEXT("FRIENDLY SUPPORT");
    }

    const int32 SafeMembersNeedingService =
        FMath::Max(0, MembersNeedingService);
    return SafeMembersNeedingService > 0
        ? FString::Printf(
            TEXT(
                "FIRETEAM SERVICE // %d NEED SERVICE // %s"
            ),
            SafeMembersNeedingService,
            *SafeSectorDisplayName
        )
        : SafeSectorDisplayName;
}

FString UBHCombatStatusWidget::BuildVehicleCargoStatusLine(
    float CargoSupply,
    EBHWarConvoyCargoType CargoType,
    const FString& DestinationDisplayName
)
{
    const float SafeCargoSupply = FMath::Max(0.0f, CargoSupply);

    if (SafeCargoSupply <= KINDA_SMALL_NUMBER)
    {
        return FString();
    }

    const TCHAR* CargoLabel =
        CargoType == EBHWarConvoyCargoType::CivilianAid
            ? TEXT("AID")
            : TEXT("SUPPLY");
    FString SafeDestination = DestinationDisplayName.TrimStartAndEnd();
    SafeDestination = SafeDestination.IsEmpty()
        ? TEXT("DESTINATION PENDING")
        : SafeDestination.ToUpper();

    return FString::Printf(
        TEXT("%s %.0f // TO %s"),
        CargoLabel,
        SafeCargoSupply,
        *SafeDestination
    );
}

FString UBHCombatStatusWidget::BuildFieldSquadContextStatusLine(
    const FString& ActionLabel,
    const FString& TargetLabel,
    bool bReachedTarget
)
{
    FString SafeAction = ActionLabel.TrimStartAndEnd().ToUpper();
    FString SafeTarget = TargetLabel.TrimStartAndEnd().ToUpper();

    if (SafeAction.IsEmpty() || SafeTarget.IsEmpty())
    {
        return FString();
    }

    constexpr int32 MaximumContextLabelLength = 28;
    SafeAction.LeftInline(
        MaximumContextLabelLength,
        EAllowShrinking::No
    );
    SafeTarget.LeftInline(
        MaximumContextLabelLength,
        EAllowShrinking::No
    );
    return FString::Printf(
        TEXT("CONTEXT %s // %s // %s"),
        *SafeAction,
        bReachedTarget ? TEXT("ACTIVE") : TEXT("MOVING"),
        *SafeTarget
    );
}

FString UBHCombatStatusWidget::BuildSquadCommandWaypointLabel(
    float DistanceCentimeters,
    const FString& SquadOrderPrompt
)
{
    const float SafeDistanceCentimeters =
        FMath::Max(0.0f, DistanceCentimeters);
    const FString SafeSquadOrderPrompt = SquadOrderPrompt.IsEmpty()
        ? FString(TEXT("C"))
        : SquadOrderPrompt;

    return SafeDistanceCentimeters >= 100000.0f
        ? FString::Printf(
            TEXT("SQUAD HOLD POINT // %.1f KM // [%s] FOLLOW"),
            SafeDistanceCentimeters / 100000.0f,
            *SafeSquadOrderPrompt
        )
        : FString::Printf(
            TEXT("SQUAD HOLD POINT // %.0f M // [%s] FOLLOW"),
            SafeDistanceCentimeters / 100.0f,
            *SafeSquadOrderPrompt
        );
}

FString UBHCombatStatusWidget::BuildSquadPingWaypointLabel(
    float DistanceCentimeters,
    const FString& ContextLabel,
    const FString& IssuerLabel,
    bool bTrackedTarget,
    bool bLineOfSightVisible
)
{
    FString SafeContext = ContextLabel.ToUpper();
    FString SafeIssuer = IssuerLabel.ToUpper();
    SafeContext.LeftInline(24, EAllowShrinking::No);
    SafeIssuer.LeftInline(18, EAllowShrinking::No);
    const float SafeDistance = FMath::Max(0.0f, DistanceCentimeters);
    const FString DistanceText = SafeDistance >= 100000.0f
        ? FString::Printf(TEXT("%.1f KM"), SafeDistance / 100000.0f)
        : FString::Printf(TEXT("%.0f M"), SafeDistance / 100.0f);
    const TCHAR* TrackingState = !bTrackedTarget
        ? TEXT("")
        : bLineOfSightVisible
            ? TEXT(" // TRACKED")
            : TEXT(" // LAST KNOWN");
    return FString::Printf(
        TEXT("PING // %s // %s // %s%s"),
        SafeContext.IsEmpty() ? TEXT("LOCATION") : *SafeContext,
        *DistanceText,
        SafeIssuer.IsEmpty() ? TEXT("SQUAD") : *SafeIssuer,
        TrackingState
    );
}

FString UBHCombatStatusWidget::BuildArmoredThreatWarningLabel(
    float DistanceCentimeters
)
{
    return FString::Printf(
        TEXT("ARMORED CONTACT // %.0f M"),
        FMath::Max(0.0f, DistanceCentimeters) / 100.0f
    );
}

bool UBHCombatStatusWidget::IsSquadPingTargetVisible(
    bool bBlockingHit,
    const AActor* HitActor,
    const AActor* TrackedActor
)
{
    return IsValid(TrackedActor) &&
        (!bBlockingHit || HitActor == TrackedActor);
}

void UBHCombatStatusWidget::NativeTick(
    const FGeometry& MyGeometry,
    float InDeltaTime
)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    const float SafeDeltaTime = FMath::Max(0.0f, InDeltaTime);
    DamageFeedbackRemaining = FMath::Max(
        0.0f,
        DamageFeedbackRemaining - SafeDeltaTime
    );
    NearMissFeedbackRemaining = FMath::Max(
        0.0f,
        NearMissFeedbackRemaining - SafeDeltaTime
    );
    const bool bHadGrenadeThreats = !GrenadeThreats.IsEmpty();
    const bool bHadArmoredThreats = !ArmoredThreats.IsEmpty();

    for (int32 ThreatIndex = GrenadeThreats.Num() - 1;
        ThreatIndex >= 0;
        --ThreatIndex)
    {
        FGrenadeThreatState& Threat = GrenadeThreats[ThreatIndex];
        Threat.TimeUntilDetonation = FMath::Max(
            0.0f,
            Threat.TimeUntilDetonation - SafeDeltaTime
        );
        Threat.RefreshRemaining = FMath::Max(
            0.0f,
            Threat.RefreshRemaining - SafeDeltaTime
        );

        if (!Threat.SourceActor.IsValid() ||
            Threat.RefreshRemaining <= 0.0f)
        {
            GrenadeThreats.RemoveAtSwap(ThreatIndex);
        }
    }

    for (int32 ThreatIndex = ArmoredThreats.Num() - 1;
        ThreatIndex >= 0;
        --ThreatIndex)
    {
        FArmoredThreatState& Threat = ArmoredThreats[ThreatIndex];
        const AActor* Source = Threat.SourceActor.Get();
        if (!IsValid(Source))
        {
            ArmoredThreats.RemoveAtSwap(ThreatIndex);
        }
        else if (const APawn* Viewer = GetOwningPlayerPawn())
        {
            // Contact is event-driven. Its range and bearing change while
            // the player walks, turns, or takes control of a vehicle.
            const FVector ToSource = Source->GetActorLocation() - Viewer->GetActorLocation();
            Threat.DistanceCentimeters = ToSource.Size();
            Threat.DirectionAngleRadians = ResolveRelativeDirectionAngle(ToSource);
        }
    }

    LowHealthPulseTime += SafeDeltaTime;
    InjuryPulseTime += SafeDeltaTime;
    GrenadeWarningPulseTime += SafeDeltaTime;
    ArmoredThreatPulseTime += SafeDeltaTime;

    if (NearMissFeedbackRemaining <= 0.0f)
    {
        NearMissIntensity = 0.0f;
    }

    const bool bLowHealth =
        CurrentHealthPercentage > 0.0f &&
        CurrentHealthPercentage <= LowHealthThreshold;

    if (IsValid(HealthBar))
    {
        const float Pulse =
            0.5f + (0.5f * FMath::Sin(LowHealthPulseTime * 6.0f));
        HealthBar->SetRenderOpacity(
            bLowHealth
                ? FMath::Lerp(0.55f, 1.0f, Pulse)
                : 1.0f
        );
    }

    if (DamageFeedbackRemaining > 0.0f ||
        NearMissFeedbackRemaining > 0.0f ||
        bHadGrenadeThreats ||
        !GrenadeThreats.IsEmpty() ||
        bHadArmoredThreats ||
        !ArmoredThreats.IsEmpty() ||
        bLowHealth ||
        bIsBleeding ||
        bMedicalTreatmentActive)
    {
        InvalidateLayoutAndVolatility();
    }
}

int32 UBHCombatStatusWidget::NativePaint(
    const FPaintArgs& Args,
    const FGeometry& AllottedGeometry,
    const FSlateRect& MyCullingRect,
    FSlateWindowElementList& OutDrawElements,
    int32 LayerId,
    const FWidgetStyle& InWidgetStyle,
    bool bParentEnabled
) const
{
    int32 MaxLayer = Super::NativePaint(
        Args,
        AllottedGeometry,
        MyCullingRect,
        OutDrawElements,
        LayerId,
        InWidgetStyle,
        bParentEnabled
    );
    const UGameInstance* GameInstance = GetGameInstance();
    const UBHUserSettingsSubsystem* UserSettings = GameInstance
        ? GameInstance->GetSubsystem<UBHUserSettingsSubsystem>()
        : nullptr;
    const FMargin SafeArea = BHUIStyle::CalculateSafeAreaInsets(
        IsValid(UserSettings) ? UserSettings->GetUISafeAreaScale() : 0.95f);
    const FVector2D NativeSize = AllottedGeometry.GetLocalSize();
    const FVector2D NativeSafeInset(NativeSize.X * SafeArea.Left, NativeSize.Y * SafeArea.Top);
    float HealthLaneLeft = NativeSize.X * 0.72f;
    const auto ReserveHealthLane = [&](const UWidget* HealthWidget)
    {
        if (IsValid(HealthWidget) && HealthWidget->IsVisible())
        {
            const FGeometry& HealthGeometry = HealthWidget->GetPaintSpaceGeometry();
            const FVector2D LocalOrigin = AllottedGeometry.AbsoluteToLocal(HealthGeometry.GetAbsolutePosition());
            if (HealthGeometry.GetLocalSize().X > 1.0f && LocalOrigin.X > NativeSize.X * 0.5f)
            {
                HealthLaneLeft = FMath::Min(HealthLaneLeft, static_cast<float>(LocalOrigin.X));
            }
        }
    };
    ReserveHealthLane(HealthBar);
    ReserveHealthLane(HealthText);
    const auto GetBindingPrompt = [UserSettings](
        FName BindingID,
        const TCHAR* Fallback
    )
    {
        const FString Prompt = IsValid(UserSettings)
            ? UserSettings->GetInputBindingPrompt(BindingID)
            : FString();
        // Some actions have only a keyboard binding in the default layout.
        if (!Prompt.IsEmpty() && IsValid(UserSettings) && UserSettings->IsUsingGamepadPrompts() &&
            !UserSettings->GetInputBinding(BindingID, true).IsValid())
        {
            return FString::Printf(TEXT("KEY %s"), *Prompt);
        }
        return Prompt.IsEmpty() ? FString(Fallback) : Prompt;
    };
    const FString SquadOrderPrompt = GetBindingPrompt(
        FName(TEXT("SquadOrder")),
        TEXT("C")
    );
    const float CommandWaypointY = bCasualtyWaypointVisible
        ? CasualtySquadCommandMarkerY
        : DefaultSquadCommandMarkerY;
    const float PingWaypointY = bSquadCommandWaypointVisible
        ? CommandWaypointY + SquadWaypointLaneSpacing
        : CommandWaypointY;

    if (bOperationWaypointVisible)
    {
        const FString Distance = BHOperationRoute::FormatDistance(OperationDistanceCentimeters);
        const FString TravelLabel =
            bOperationTravelEstimateVisible
                ? FString::Printf(
                    TEXT(" // ETA %d MIN"),
                    FMath::Max(
                        1,
                        FMath::CeilToInt(
                            OperationEstimatedTravelMinutes
                        )
                    )
                )
                : FString();

        FString WaypointLabel = FString::Printf(
            TEXT("%s // %s // %s%s"),
            bOperationWaypointActive ? TEXT("ACTIVE OP") : TEXT("OPERATION"),
            *OperationSectorDisplayName.ToString().ToUpper(), *Distance, *TravelLabel);
        if (!OperationStatusText.IsEmpty())
        {
            if (bOperationFuelShortfall)
            {
                WaypointLabel += TEXT("\n");
                WaypointLabel += FString::Printf(
                    TEXT("FUEL SHORTFALL // RANGE %.1f KM // RESUPPLY%s"),
                    OperationEstimatedRangeKilometers,
                    bOperationArrivalDeadlineRisk
                        ? TEXT("\nLATE ARRIVAL RISK // CHANGE VEHICLE OR ROUTE") : TEXT(""));
            }
            else
            {
                if (bOperationArrivalDeadlineRisk)
                {
                    WaypointLabel += TEXT("\nLATE ARRIVAL RISK // ETA EXCEEDS WINDOW");
                }
                WaypointLabel += TEXT("\n");
                WaypointLabel += OperationStatusText.ToString();
            }
        }

        MaxLayer = DrawOperationWaypoint(
            AllottedGeometry,
            OutDrawElements,
            MaxLayer + 1,
            OperationDirectionAngleRadians,
            WaypointLabel,
            NativeSafeInset,
            HealthLaneLeft,
            Counterattack
        );
    }

    if (bCasualtyWaypointVisible)
    {
        const int32 RecoveryTotalSeconds = FMath::CeilToInt(
            CasualtyWaypointRecoverySecondsRemaining
        );
        const int32 RecoveryMinutes =
            RecoveryTotalSeconds / 60;
        const int32 RecoverySeconds =
            RecoveryTotalSeconds % 60;
        const FString WaypointLabel = FString::Printf(
            TEXT(
                "OPERATIVE DOWN x%d // %.1f KM // "
                "%d:%02d\nSTABILIZE WITH FIELD DRESSING"
            ),
            CasualtyWaypointOperativeCount,
            CasualtyWaypointDistanceCentimeters / 100000.0f,
            RecoveryMinutes,
            RecoverySeconds
        );
        MaxLayer = DrawCasualtyWaypoint(
            AllottedGeometry,
            OutDrawElements,
            MaxLayer + 1,
            CasualtyWaypointDirectionAngleRadians,
            CasualtyWaypointRecoverySecondsRemaining,
            WaypointLabel
        );
    }

    if (bSquadCommandWaypointVisible)
    {
        MaxLayer = DrawSquadCommandWaypoint(
            AllottedGeometry,
            OutDrawElements,
            MaxLayer + 1,
            SquadCommandWaypointDirectionAngleRadians,
            BuildSquadCommandWaypointLabel(
                SquadCommandWaypointDistanceCentimeters,
                SquadOrderPrompt
            ),
            FLinearColor(0.32f, 0.78f, 1.0f, 0.98f),
            CommandWaypointY
        );
    }

    if (bSquadPingWaypointVisible)
    {
        MaxLayer = DrawSquadCommandWaypoint(
            AllottedGeometry,
            OutDrawElements,
            MaxLayer + 1,
            SquadPingWaypointDirectionAngleRadians,
            BuildSquadPingWaypointLabel(
                SquadPingWaypointDistanceCentimeters,
                SquadPingContextLabel,
                SquadPingIssuerLabel,
                bSquadPingTrackedTarget,
                bSquadPingLineOfSightVisible
            ),
            bSquadPingLineOfSightVisible
                ? FLinearColor(1.0f, 0.72f, 0.12f, 0.98f)
                : FLinearColor(0.82f, 0.58f, 0.18f, 0.72f),
            PingWaypointY
        );
    }

    if (bResupplyWaypointVisible)
    {
        const FString WaypointLabel = FString::Printf(
            TEXT("RESUPPLY // %s // %.1f KM"),
            *ResupplySectorDisplayName.ToString(),
            ResupplyDistanceCentimeters / 100000.0f
        );
        MaxLayer = DrawResupplyWaypoint(
            AllottedGeometry,
            OutDrawElements,
            MaxLayer + 1,
            ResupplyDirectionAngleRadians,
            WaypointLabel
        );
    }

    if (bLogisticsWaypointVisible)
    {
        const FString WaypointLabel = FString::Printf(
            TEXT("LOGISTICS // DELIVER %.0f // %s // %.1f KM"),
            LogisticsCargoSupply,
            *LogisticsSectorDisplayName.ToString(),
            LogisticsDistanceCentimeters / 100000.0f
        );
        MaxLayer = DrawResupplyWaypoint(
            AllottedGeometry,
            OutDrawElements,
            MaxLayer + 1,
            LogisticsDirectionAngleRadians,
            WaypointLabel
        );
    }

    if (bSalvageWaypointVisible)
    {
        const FString DistanceLabel =
            SalvageDistanceCentimeters >= 100000.0f
                ? FString::Printf(
                    TEXT("%.1f KM"),
                    SalvageDistanceCentimeters / 100000.0f
                )
                : FString::Printf(
                    TEXT("%.0f M"),
                    SalvageDistanceCentimeters / 100.0f
                );
        const FString WaypointLabel = FString::Printf(
            TEXT(
                "CONVOY WRECK // RECOVER %.0f SUPPLY // %s"
            ),
            SalvageSupply,
            *DistanceLabel
        );
        MaxLayer = DrawResupplyWaypoint(
            AllottedGeometry,
            OutDrawElements,
            MaxLayer + 1,
            SalvageDirectionAngleRadians,
            WaypointLabel
        );
    }

    if (bConvoyWaypointVisible)
    {
        const bool bFriendlyConvoy =
            ConvoyWaypointOwner == EBHWarFaction::Friendly;
        const FString DistanceLabel =
            ConvoyDistanceCentimeters >= 100000.0f
                ? FString::Printf(
                    TEXT("%.1f KM"),
                    ConvoyDistanceCentimeters / 100000.0f
                )
                : FString::Printf(
                    TEXT("%.0f M"),
                    ConvoyDistanceCentimeters / 100.0f
                );
        const TCHAR* VariationLabel = TEXT("STANDARD ROUTE");
        switch (ConvoyOperationVariation)
        {
        case EBHRouteOperationVariation::Ambush:
            VariationLabel = TEXT("HEAVY AMBUSH");
            break;
        case EBHRouteOperationVariation::DamagedVehicle:
            VariationLabel = TEXT("DAMAGED VEHICLE");
            break;
        case EBHRouteOperationVariation::TimeCritical:
            VariationLabel = TEXT("TIME CRITICAL");
            break;
        default:
            break;
        }
        const FString DeadlineLabel =
            ConvoyOperationVariation ==
                    EBHRouteOperationVariation::TimeCritical
                ? FString::Printf(
                    TEXT(" // %02d:%02d REMAINING"),
                    FMath::FloorToInt(ConvoyDeadlineSecondsRemaining) / 60,
                    FMath::FloorToInt(ConvoyDeadlineSecondsRemaining) % 60
                )
                : FString();
        const FString WaypointLabel = bFriendlyConvoy
            ? FString::Printf(
                TEXT(
                    "FRIENDLY CONVOY // %s%s // %.0f SUPPLY // "
                    "%d%% INTEGRITY // %s // DEFEND"
                ),
                VariationLabel,
                *DeadlineLabel,
                ConvoySupplyPayload,
                FMath::RoundToInt(
                    ConvoyIntegrityPercentage * 100.0f
                ),
                *DistanceLabel
            )
            : FString::Printf(
                TEXT(
                    "HOSTILE CONVOY // %s // %.0f SUPPLY // "
                    "%d%% INTEGRITY // %s // INTERDICT"
                ),
                VariationLabel,
                ConvoySupplyPayload,
                FMath::RoundToInt(
                    ConvoyIntegrityPercentage * 100.0f
                ),
                *DistanceLabel
            );
        const FLinearColor MarkerColor = bFriendlyConvoy
            ? FLinearColor(0.14f, 0.82f, 1.0f, 0.98f)
            : FLinearColor(1.0f, 0.24f, 0.08f, 0.98f);
        MaxLayer = DrawConvoyWaypoint(
            AllottedGeometry,
            OutDrawElements,
            MaxLayer + 1,
            ConvoyDirectionAngleRadians,
            WaypointLabel,
            MarkerColor
        );
    }

    // These two native panels share the same safe right column below the rendered vitals.
    FSlateRect StatusSafeRect(NativeSafeInset.X, NativeSafeInset.Y,
        NativeSize.X - NativeSafeInset.X, NativeSize.Y - NativeSafeInset.Y);
    const auto LocalRenderedBounds = [&AllottedGeometry](const UWidget* Widget, FSlateRect& OutRect)
    {
        if (!IsValid(Widget) || !Widget->IsVisible()) { return false; }
        // Tick space includes the desktop offset of a floating PIE window.
        const FGeometry& Geometry = Widget->GetPaintSpaceGeometry();
        if (Geometry.GetLocalSize().X <= 0.0f || Geometry.GetLocalSize().Y <= 0.0f) { return false; }
        const FSlateRect AbsoluteRect = Geometry.GetRenderBoundingRect();
        const FVector2D A = AllottedGeometry.AbsoluteToLocal(FVector2D(AbsoluteRect.Left, AbsoluteRect.Top));
        const FVector2D B = AllottedGeometry.AbsoluteToLocal(FVector2D(AbsoluteRect.Right, AbsoluteRect.Bottom));
        if (!FMath::IsFinite(A.X) || !FMath::IsFinite(A.Y) || !FMath::IsFinite(B.X) || !FMath::IsFinite(B.Y)) { return false; }
        OutRect = FSlateRect(FMath::Min(A.X, B.X), FMath::Min(A.Y, B.Y), FMath::Max(A.X, B.X), FMath::Max(A.Y, B.Y));
        return OutRect.Right > OutRect.Left && OutRect.Bottom > OutRect.Top;
    };
    FSlateRect ParentRect;
    if (IsValid(VitalsGroup) && LocalRenderedBounds(VitalsGroup->GetParent(), ParentRect))
    {
        StatusSafeRect = FSlateRect(FMath::Clamp(ParentRect.Left, 0.0f, static_cast<float>(NativeSize.X)),
            FMath::Clamp(ParentRect.Top, 0.0f, static_cast<float>(NativeSize.Y)),
            FMath::Clamp(ParentRect.Right, 0.0f, static_cast<float>(NativeSize.X)),
            FMath::Clamp(ParentRect.Bottom, 0.0f, static_cast<float>(NativeSize.Y)));
    }
    const float HUDScale = BHUIStyle::GetHUDScale(*this);
    const float PaintScale = AllottedGeometry.GetAccumulatedLayoutTransform().GetScale();
    const float StatusColumnRight = StatusSafeRect.Right - 24.f;
    const float MaxColumnWidth = FMath::Max(72.f, StatusColumnRight - StatusSafeRect.Left - 18.f);
    float StatusColumnTop = FMath::Max(StatusSafeRect.Top + 24.f, bStrategicSituationVisible ? 132.f : 24.f);
    FSlateRect VitalsRect(0, 0, 0, 0);
    if (LocalRenderedBounds(VitalsGroup, VitalsRect))
    {
        // Include the border that extends outside the authored vital bars.
        VitalsRect.Left -= 12.f * HUDScale;
        VitalsRect.Bottom += 8.f * HUDScale;
        StatusColumnTop = FMath::Max(StatusColumnTop, VitalsRect.Bottom + 12.f);
    }

    FSlateRect StatusPanels(StatusColumnRight, StatusColumnTop, StatusColumnRight, StatusColumnTop);
    const auto PlaceStatusPanel = [&](const FVector2D& Size)
    {
        const FVector2D Position(StatusColumnRight - Size.X, StatusColumnTop);
        StatusPanels.Left = FMath::Min(StatusPanels.Left, static_cast<float>(Position.X));
        StatusPanels.Bottom = StatusColumnTop + static_cast<float>(Size.Y);
        StatusColumnTop = StatusPanels.Bottom + 12.f;
        return Position;
    };

    if (bStrategicSituationVisible)
    {
        const FLinearColor FactionColor =
            StrategicSectorOwner == EBHWarFaction::Friendly
                ? FLinearColor(
                    0.18f,
                    0.80f,
                    0.92f,
                    0.96f
                )
                : StrategicSectorOwner == EBHWarFaction::Enemy
                    ? FLinearColor(
                        1.0f,
                        0.24f,
                        0.12f,
                        0.96f
                    )
                    : FLinearColor(
                        1.0f,
                        0.68f,
                        0.18f,
                        0.96f
                    );
        const TCHAR* FactionLabel =
            StrategicSectorOwner == EBHWarFaction::Friendly
                ? TEXT("FRIENDLY")
                : StrategicSectorOwner == EBHWarFaction::Enemy
                    ? TEXT("ENEMY")
                    : TEXT("CONTESTED");
        const TCHAR* ResponseLabel =
            StrategicEnemyResponsePressure >= 75.0f
                ? TEXT("CRACKDOWN")
                : StrategicEnemyResponsePressure >= 50.0f
                    ? TEXT("HUNTING")
                    : StrategicEnemyResponsePressure >= 25.0f
                        ? TEXT("WATCHFUL")
                        : TEXT("DORMANT");
        FString ReconLabel;

        if (bFieldReconActive)
        {
            ReconLabel = ReconReportCooldownRemaining > 0.0f
                ? FString::Printf(
                    TEXT(
                        "INTEL %.0f%% // REPORT READY %.0fS"
                    ),
                    StrategicIntelConfidence,
                    ReconReportCooldownRemaining
                )
                : FString::Printf(
                    TEXT(
                        "INTEL %.0f%% // RECON M %.0f/%.0fM "
                        "// OBS %.0f/%.0fS"
                    ),
                    StrategicIntelConfidence,
                    ReconMovementProgress / 100.0f,
                    ReconMovementRequired / 100.0f,
                    ReconObservationProgress,
                    ReconObservationRequired
                );
        }
        else
        {
            ReconLabel = FString::Printf(
                TEXT("INTEL %.0f%%"),
                StrategicIntelConfidence
            );
        }

        const FString SituationLabel = FString::Printf(
            TEXT(
                "LOCAL AO // %s // T%03d\n"
                "%s // SUP %.0f // FLOW %+.1f\n"
                "LOCALS %.0f%% // RESPONSE %s %.0f%%\n"
                "%s"
            ),
            *StrategicSectorDisplayName.ToString(),
            StrategicWarTurn,
            FactionLabel,
            StrategicSectorSupply,
            StrategicSupplyFlowPerTurn,
            StrategicCivilianSupport,
            ResponseLabel,
            StrategicEnemyResponsePressure,
            *ReconLabel
        );
        const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), FMath::RoundToInt(14.f * HUDScale));
        const float Width = FMath::Min(440.f * HUDScale, MaxColumnWidth);
        const FWrappedHUDText Wrapped = WrapHUDText(SituationLabel, Font, Width - 36.f, PaintScale, PaintScale);
        const FVector2D PanelSize(Width, FMath::Max(130.f * HUDScale, Wrapped.Height() + 40.f));
        const FVector2D PanelPosition = PlaceStatusPanel(PanelSize);

        FSlateDrawElement::MakeBox(
            OutDrawElements,
            MaxLayer + 1,
            AllottedGeometry.ToPaintGeometry(
                PanelSize,
                FSlateLayoutTransform(PanelPosition)
            ),
            FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")),
            ESlateDrawEffect::None,
            FLinearColor(0.015f, 0.025f, 0.035f, 0.80f)
        );

        const TArray<FVector2D> PanelBorder = {
            PanelPosition,
            PanelPosition + FVector2D(PanelSize.X, 0.0f),
            PanelPosition + PanelSize,
            PanelPosition + FVector2D(0.0f, PanelSize.Y),
            PanelPosition
        };
        DrawPolyline(
            AllottedGeometry,
            OutDrawElements,
            MaxLayer + 2,
            PanelBorder,
            FactionColor,
            2.0f
        );

        const FVector2D SupplyBarPosition = PanelPosition + FVector2D(18.f, PanelSize.Y - 19.f);
        const FVector2D SupplyBarSize(PanelSize.X - 36.f, 5.f);
        FSlateDrawElement::MakeBox(
            OutDrawElements,
            MaxLayer + 2,
            AllottedGeometry.ToPaintGeometry(
                SupplyBarSize,
                FSlateLayoutTransform(SupplyBarPosition)
            ),
            FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")),
            ESlateDrawEffect::None,
            FLinearColor(0.12f, 0.15f, 0.18f, 0.94f)
        );
        FSlateDrawElement::MakeBox(
            OutDrawElements,
            MaxLayer + 3,
            AllottedGeometry.ToPaintGeometry(
                FVector2D(
                    SupplyBarSize.X *
                        FMath::Clamp(
                            StrategicSectorSupply / 100.0f,
                            0.0f,
                            1.0f
                        ),
                    SupplyBarSize.Y
                ),
                FSlateLayoutTransform(SupplyBarPosition)
            ),
            FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")),
            ESlateDrawEffect::None,
            FactionColor
        );
        DrawWrappedHUDText(AllottedGeometry, OutDrawElements, MaxLayer + 4, Wrapped,
            PanelPosition + FVector2D(18.f, 12.f), Font, FLinearColor(0.92f, 0.95f, 0.98f, 0.98f));
        MaxLayer += 4;
    }

    if (bFieldSquadStatusVisible)
    {
        const FSlateFontInfo FieldFont = FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 14);
        const FString FieldLabel = BuildFieldSquadStatusLabel(
            LivingFieldSquadOperatives, MaximumFieldSquadOperatives, bFieldSquadHolding,
            bFieldSquadEmbarked, FieldSquadMembersNeedingService, FieldSquadMembersRequiringEvacuation,
            FieldSquadAverageReadiness, FieldSquadLowestReadiness, FieldSquadContextStatusLine, SquadOrderPrompt);
        const float Width = FMath::Min(400.f, MaxColumnWidth);
        const FWrappedHUDText WrappedField = WrapHUDText(FieldLabel, FieldFont, Width - 36.f, PaintScale, PaintScale);
        const FVector2D PanelSize(Width, FMath::Max(FieldSquadContextStatusLine.IsEmpty() ? 84.f : 104.f,
            WrappedField.Height() + 18.f));
        const FVector2D PanelPosition = PlaceStatusPanel(PanelSize);
        const FLinearColor FireteamColor =
            FieldSquadMembersNeedingService > 0
                ? FLinearColor(1.0f, 0.44f, 0.12f, 0.98f)
                : FieldSquadLowestReadiness < 0.35f
                ? FLinearColor(1.0f, 0.20f, 0.16f, 0.98f)
                : FieldSquadLowestReadiness < 0.65f
                ? FLinearColor(1.0f, 0.66f, 0.14f, 0.98f)
                : bFieldSquadEmbarked
                ? FLinearColor(0.20f, 0.88f, 0.64f, 0.98f)
                : bFieldSquadHolding
                    ? FLinearColor(1.0f, 0.66f, 0.14f, 0.98f)
                    : FLinearColor(0.18f, 0.80f, 0.92f, 0.98f);
        FSlateDrawElement::MakeBox(
            OutDrawElements,
            MaxLayer + 1,
            AllottedGeometry.ToPaintGeometry(
                PanelSize,
                FSlateLayoutTransform(PanelPosition)
            ),
            FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")),
            ESlateDrawEffect::None,
            FLinearColor(0.015f, 0.025f, 0.035f, 0.84f)
        );
        DrawPolyline(
            AllottedGeometry,
            OutDrawElements,
            MaxLayer + 2,
            {
                PanelPosition,
                PanelPosition + FVector2D(PanelSize.X, 0.0f),
                PanelPosition + PanelSize,
                PanelPosition + FVector2D(0.0f, PanelSize.Y),
                PanelPosition
            },
            FireteamColor,
            2.0f
        );
        DrawWrappedHUDText(AllottedGeometry, OutDrawElements, MaxLayer + 3, WrappedField,
            PanelPosition + FVector2D(18.0f, 9.0f), FieldFont, FLinearColor(0.94f, 0.97f, 1.0f, 0.98f));
        MaxLayer += 3;
    }

    if (bTransportWaypointVisible)
    {
        const FString DistanceLabel =
            TransportWaypointDistanceCentimeters >= 100000.0f
                ? FString::Printf(
                    TEXT("%.1f KM"),
                    TransportWaypointDistanceCentimeters /
                        100000.0f
                )
                : FString::Printf(
                    TEXT("%.0f M"),
                    TransportWaypointDistanceCentimeters / 100.0f
                );
        const FString WaypointLabel =
            bTransportWaypointImmobilized
                ? FString::Printf(
                    TEXT(
                        "FIELD TRANSPORT // IMMOBILIZED // "
                        "FUEL %d%% // HULL %d%% // %s // "
                        "RECOVER AT FRIENDLY RESUPPLY"
                    ),
                    FMath::RoundToInt(
                        TransportWaypointFuelPercentage * 100.0f
                    ),
                    FMath::RoundToInt(
                        TransportWaypointHullPercentage * 100.0f
                    ),
                    *DistanceLabel
                )
                : FString::Printf(
                    TEXT(
                        "FIELD TRANSPORT // FUEL %d%% // "
                        "HULL %d%% // %s"
                    ),
                    FMath::RoundToInt(
                        TransportWaypointFuelPercentage * 100.0f
                    ),
                    FMath::RoundToInt(
                        TransportWaypointHullPercentage * 100.0f
                    ),
                    *DistanceLabel
                );

        FSlateRect ObjectiveRect(0, 0, 0, 0);
        if (ObjectivePanel.IsValid() && ObjectivePanel->IsVisible() &&
            !LocalRenderedBounds(ObjectiveBackdrop.Get(), ObjectiveRect))
        {
            LocalRenderedBounds(ObjectivePanel.Get(), ObjectiveRect);
        }
        MaxLayer = DrawTransportWaypoint(
            AllottedGeometry,
            OutDrawElements,
            MaxLayer + 1,
            TransportWaypointDirectionAngleRadians,
            WaypointLabel,
            bTransportWaypointImmobilized,
            StatusSafeRect,
            VitalsRect,
            ObjectiveRect,
            StatusPanels,
            HUDScale
        );
    }

    if (bVehicleReadinessVisible)
    {
        const FVector2D WidgetSize =
            AllottedGeometry.GetLocalSize();
        const bool bCargoStatusVisible =
            !VehicleCargoStatusLine.IsEmpty();
        const float PanelHeight = bCargoStatusVisible
            ? 108.0f
            : 86.0f;
        const FVector2D PanelSize(420.0f, PanelHeight);
        const FVector2D PanelPosition(
            FMath::Max(
                18.0f,
                (WidgetSize.X - PanelSize.X) * 0.5f
            ),
            FMath::Max(
                18.0f,
                WidgetSize.Y - PanelSize.Y - 28.0f
            )
        );
        const bool bFuelCritical =
            VehicleFuelPercentage <= 0.10f;
        const bool bHullCritical =
            VehicleHullPercentage <= 0.20f;
        const FLinearColor ReadinessColor =
            bVehicleImmobilized || bFuelCritical || bHullCritical
                ? FLinearColor(1.0f, 0.18f, 0.08f, 0.98f)
                : VehicleFuelPercentage <= 0.25f ||
                    VehicleHullPercentage <= 0.35f
                    ? FLinearColor(
                        1.0f,
                        0.68f,
                        0.12f,
                        0.98f
                    )
                    : FLinearColor(
                        0.20f,
                        0.88f,
                        0.64f,
                        0.98f
                    );
        const FString ReadinessLabel = bCargoStatusVisible
            ? FString::Printf(
                TEXT(
                    "FIELD TRANSPORT // %s\n"
                    "SPEED %03d KM/H // FUEL %d%% // HULL %d%%\n"
                    "%s"
                ),
                bVehicleImmobilized
                    ? TEXT("IMMOBILIZED")
                    : TEXT("MOBILE"),
                FMath::RoundToInt(VehicleSpeedKPH),
                FMath::RoundToInt(VehicleFuelPercentage * 100.0f),
                FMath::RoundToInt(VehicleHullPercentage * 100.0f),
                *VehicleCargoStatusLine
            )
            : FString::Printf(
                TEXT(
                    "FIELD TRANSPORT // %s\n"
                    "SPEED %03d KM/H // FUEL %d%% // HULL %d%%"
                ),
                bVehicleImmobilized
                    ? TEXT("IMMOBILIZED")
                    : TEXT("MOBILE"),
                FMath::RoundToInt(VehicleSpeedKPH),
                FMath::RoundToInt(VehicleFuelPercentage * 100.0f),
                FMath::RoundToInt(VehicleHullPercentage * 100.0f)
            );

        FSlateDrawElement::MakeBox(
            OutDrawElements,
            MaxLayer + 1,
            AllottedGeometry.ToPaintGeometry(
                PanelSize,
                FSlateLayoutTransform(PanelPosition)
            ),
            FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")),
            ESlateDrawEffect::None,
            FLinearColor(0.015f, 0.025f, 0.035f, 0.88f)
        );
        DrawPolyline(
            AllottedGeometry,
            OutDrawElements,
            MaxLayer + 2,
            {
                PanelPosition,
                PanelPosition + FVector2D(PanelSize.X, 0.0f),
                PanelPosition + PanelSize,
                PanelPosition + FVector2D(0.0f, PanelSize.Y),
                PanelPosition
            },
            ReadinessColor,
            2.0f
        );
        FSlateDrawElement::MakeText(
            OutDrawElements,
            MaxLayer + 3,
            AllottedGeometry.ToPaintGeometry(
                FVector2D(384.0f, bCargoStatusVisible ? 72.0f : 50.0f),
                FSlateLayoutTransform(
                    PanelPosition + FVector2D(18.0f, 10.0f)
                )
            ),
            ReadinessLabel,
            FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 15),
            ESlateDrawEffect::None,
            FLinearColor(0.94f, 0.97f, 1.0f, 0.98f)
        );

        const FVector2D BarSize(184.0f, 6.0f);
        const float BarY = bCargoStatusVisible ? 92.0f : 70.0f;
        const FVector2D FuelBarPosition =
            PanelPosition + FVector2D(18.0f, BarY);
        const FVector2D HullBarPosition =
            PanelPosition + FVector2D(218.0f, BarY);

        for (const FVector2D& BarPosition :
            { FuelBarPosition, HullBarPosition })
        {
            FSlateDrawElement::MakeBox(
                OutDrawElements,
                MaxLayer + 2,
                AllottedGeometry.ToPaintGeometry(
                    BarSize,
                    FSlateLayoutTransform(BarPosition)
                ),
                FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")),
                ESlateDrawEffect::None,
                FLinearColor(0.12f, 0.15f, 0.18f, 0.96f)
            );
        }

        FSlateDrawElement::MakeBox(
            OutDrawElements,
            MaxLayer + 3,
            AllottedGeometry.ToPaintGeometry(
                FVector2D(
                    BarSize.X * VehicleFuelPercentage,
                    BarSize.Y
                ),
                FSlateLayoutTransform(FuelBarPosition)
            ),
            FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")),
            ESlateDrawEffect::None,
            ReadinessColor
        );
        FSlateDrawElement::MakeBox(
            OutDrawElements,
            MaxLayer + 3,
            AllottedGeometry.ToPaintGeometry(
                FVector2D(
                    BarSize.X * VehicleHullPercentage,
                    BarSize.Y
                ),
                FSlateLayoutTransform(HullBarPosition)
            ),
            FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")),
            ESlateDrawEffect::None,
            ReadinessColor
        );
        MaxLayer += 3;
    }

    const FArmoredThreatState* ActiveArmoredThreat = nullptr;

    for (const FArmoredThreatState& Threat : ArmoredThreats)
    {
        if (!Threat.SourceActor.IsValid())
        {
            continue;
        }

        if (!ActiveArmoredThreat ||
            Threat.DistanceCentimeters <
                ActiveArmoredThreat->DistanceCentimeters)
        {
            ActiveArmoredThreat = &Threat;
        }
    }

    if (ActiveArmoredThreat)
    {
        const FVector2D WidgetSize =
            AllottedGeometry.GetLocalSize();
        const float Pulse =
            0.5f +
            (0.5f * FMath::Sin(ArmoredThreatPulseTime * 7.0f));
        const FLinearColor WarningColor(
            1.0f,
            FMath::Lerp(0.28f, 0.62f, Pulse),
            0.02f,
            FMath::Lerp(0.82f, 1.0f, Pulse)
        );

        MaxLayer = DrawDirectionChevron(
            AllottedGeometry,
            OutDrawElements,
            MaxLayer + 1,
            ActiveArmoredThreat->DirectionAngleRadians,
            WarningColor
        );

        if (WidgetSize.X > 1.0f && WidgetSize.Y > 1.0f)
        {
            const FVector2D PanelSize(360.0f, 46.0f);
            const FVector2D PanelPosition(
                (WidgetSize.X - PanelSize.X) * 0.5f,
                WidgetSize.Y * 0.55f
            );
            const FString WarningLabel =
                BuildArmoredThreatWarningLabel(
                    ActiveArmoredThreat->DistanceCentimeters
                );

            FSlateDrawElement::MakeBox(
                OutDrawElements,
                MaxLayer + 1,
                AllottedGeometry.ToPaintGeometry(
                    PanelSize,
                    FSlateLayoutTransform(PanelPosition)
                ),
                FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")),
                ESlateDrawEffect::None,
                FLinearColor(0.10f, 0.035f, 0.0f, 0.86f)
            );
            DrawPolyline(
                AllottedGeometry,
                OutDrawElements,
                MaxLayer + 2,
                {
                    PanelPosition,
                    PanelPosition +
                        FVector2D(PanelSize.X, 0.0f),
                    PanelPosition + PanelSize,
                    PanelPosition +
                        FVector2D(0.0f, PanelSize.Y),
                    PanelPosition
                },
                WarningColor,
                3.0f
            );
            FSlateDrawElement::MakeText(
                OutDrawElements,
                MaxLayer + 3,
                AllottedGeometry.ToPaintGeometry(
                    FVector2D(324.0f, 28.0f),
                    FSlateLayoutTransform(
                        PanelPosition + FVector2D(18.0f, 10.0f)
                    )
                ),
                WarningLabel,
                FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 18),
                ESlateDrawEffect::None,
                WarningColor
            );
            MaxLayer += 3;
        }
    }

    const FGrenadeThreatState* ActiveGrenadeThreat = nullptr;

    for (const FGrenadeThreatState& Threat : GrenadeThreats)
    {
        if (!Threat.SourceActor.IsValid())
        {
            continue;
        }

        if (!ActiveGrenadeThreat ||
            Threat.TimeUntilDetonation <
                ActiveGrenadeThreat->TimeUntilDetonation ||
            (
                FMath::IsNearlyEqual(
                    Threat.TimeUntilDetonation,
                    ActiveGrenadeThreat->TimeUntilDetonation,
                    0.05f
                ) &&
                Threat.DistanceCentimeters <
                    ActiveGrenadeThreat->DistanceCentimeters
            ))
        {
            ActiveGrenadeThreat = &Threat;
        }
    }

    if (ActiveGrenadeThreat)
    {
        const FVector2D WidgetSize =
            AllottedGeometry.GetLocalSize();
        const float Pulse =
            0.5f +
            (0.5f * FMath::Sin(GrenadeWarningPulseTime * 12.0f));
        const FLinearColor WarningColor(
            1.0f,
            FMath::Lerp(0.12f, 0.48f, Pulse),
            0.02f,
            FMath::Lerp(0.78f, 1.0f, Pulse)
        );

        MaxLayer = DrawDirectionChevron(
            AllottedGeometry,
            OutDrawElements,
            MaxLayer + 1,
            ActiveGrenadeThreat->DirectionAngleRadians,
            WarningColor
        );

        if (WidgetSize.X > 1.0f && WidgetSize.Y > 1.0f)
        {
            const FVector2D PanelSize(330.0f, 46.0f);
            const FVector2D PanelPosition(
                (WidgetSize.X - PanelSize.X) * 0.5f,
                WidgetSize.Y * 0.62f
            );
            const FString WarningLabel = FString::Printf(
                TEXT("GRENADE // %.0f M // %.1f S"),
                ActiveGrenadeThreat->DistanceCentimeters / 100.0f,
                ActiveGrenadeThreat->TimeUntilDetonation
            );

            FSlateDrawElement::MakeBox(
                OutDrawElements,
                MaxLayer + 1,
                AllottedGeometry.ToPaintGeometry(
                    PanelSize,
                    FSlateLayoutTransform(PanelPosition)
                ),
                FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")),
                ESlateDrawEffect::None,
                FLinearColor(0.08f, 0.01f, 0.0f, 0.84f)
            );
            DrawPolyline(
                AllottedGeometry,
                OutDrawElements,
                MaxLayer + 2,
                {
                    PanelPosition,
                    PanelPosition +
                        FVector2D(PanelSize.X, 0.0f),
                    PanelPosition + PanelSize,
                    PanelPosition +
                        FVector2D(0.0f, PanelSize.Y),
                    PanelPosition
                },
                WarningColor,
                3.0f
            );
            FSlateDrawElement::MakeText(
                OutDrawElements,
                MaxLayer + 3,
                AllottedGeometry.ToPaintGeometry(
                    FVector2D(294.0f, 28.0f),
                    FSlateLayoutTransform(
                        PanelPosition + FVector2D(18.0f, 10.0f)
                    )
                ),
                WarningLabel,
                FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 18),
                ESlateDrawEffect::None,
                WarningColor
            );
            MaxLayer += 3;
        }
    }

    if (NearMissFeedbackRemaining > 0.0f)
    {
        const float Fade = FMath::Clamp(
            NearMissFeedbackRemaining /
                FMath::Max(0.05f, NearMissFeedbackDuration),
            0.0f,
            1.0f
        );
        const float Opacity =
            Fade *
            NearMissIntensity *
            FMath::Max(0.0f, MaximumNearMissOpacity);

        MaxLayer = DrawScreenTint(
            AllottedGeometry,
            OutDrawElements,
            MaxLayer + 1,
            FLinearColor(0.16f, 0.12f, 0.08f, Opacity)
        );
        MaxLayer = DrawDirectionChevron(
            AllottedGeometry,
            OutDrawElements,
            MaxLayer + 1,
            NearMissDirectionAngleRadians,
            FLinearColor(1.0f, 0.55f, 0.12f, Fade)
        );
    }

    if (DamageFeedbackRemaining > 0.0f)
    {
        const float HitFlashScale = UserSettings
            ? UserSettings->GetHitFlashScale()
            : 1.0f;
        const float Fade = FMath::Clamp(
            DamageFeedbackRemaining /
                FMath::Max(0.05f, DamageFlashDuration),
            0.0f,
            1.0f
        );

        MaxLayer = DrawScreenTint(
            AllottedGeometry,
            OutDrawElements,
            MaxLayer + 1,
            FLinearColor(
                0.75f,
                0.0f,
                0.0f,
                Fade * FMath::Max(0.0f, MaximumDamageFlashOpacity) *
                    FMath::Clamp(HitFlashScale, 0.0f, 1.0f)
            )
        );
        MaxLayer = DrawDirectionChevron(
            AllottedGeometry,
            OutDrawElements,
            MaxLayer + 1,
            DamageDirectionAngleRadians,
            FLinearColor(1.0f, 0.08f, 0.04f, Fade)
        );
    }

    const bool bLowHealth =
        CurrentHealthPercentage > 0.0f &&
        CurrentHealthPercentage <= LowHealthThreshold;

    if (bLowHealth)
    {
        const FVector2D WidgetSize = AllottedGeometry.GetLocalSize();
        const float Severity = 1.0f - FMath::Clamp(
            CurrentHealthPercentage /
                FMath::Max(0.01f, LowHealthThreshold),
            0.0f,
            1.0f
        );
        const float Pulse =
            0.5f + (0.5f * FMath::Sin(LowHealthPulseTime * 6.0f));
        const float Alpha =
            FMath::Lerp(0.18f, 0.52f, Severity) *
            FMath::Lerp(0.55f, 1.0f, Pulse);
        const float Inset = 8.0f;
        const TArray<FVector2D> BorderPoints = {
            FVector2D(Inset, Inset),
            FVector2D(WidgetSize.X - Inset, Inset),
            FVector2D(
                WidgetSize.X - Inset,
                WidgetSize.Y - Inset
            ),
            FVector2D(Inset, WidgetSize.Y - Inset),
            FVector2D(Inset, Inset)
        };

        MaxLayer = DrawPolyline(
            AllottedGeometry,
            OutDrawElements,
            MaxLayer + 1,
            BorderPoints,
            FLinearColor(0.9f, 0.0f, 0.0f, Alpha),
            8.0f
        );
    }

    const FVector2D WidgetSize = AllottedGeometry.GetLocalSize();

    if (WidgetSize.X > 1.0f && WidgetSize.Y > 1.0f)
    {
        const FString FieldDressingPrompt = GetBindingPrompt(
            FName(TEXT("FieldDressing")),
            TEXT("H")
        );
        const FString MedkitPrompt = GetBindingPrompt(
            FName(TEXT("Medkit")),
            TEXT("J")
        );
        const FString GrenadePrompt = GetBindingPrompt(
            FName(TEXT("Grenade")),
            TEXT("G")
        );
        const FString SmokeGrenadePrompt = GetBindingPrompt(
            FName(TEXT("SmokeGrenade")),
            TEXT("K")
        );
        const FString EngineeringPrompt = GetBindingPrompt(
            FName(TEXT("Engineering")),
            TEXT("V")
        );
        FSlateRect OrdersRect(0, 0, 0, 0);
        if (ObjectivePanel.IsValid() && ObjectivePanel->IsVisible() &&
            !LocalRenderedBounds(ObjectiveBackdrop.Get(), OrdersRect))
        {
            LocalRenderedBounds(ObjectivePanel.Get(), OrdersRect);
        }
        const FBHFieldKitLayout Kit = FBHFieldKitLayout::Resolve(StatusSafeRect, OrdersRect, HUDScale);
        const FSlateFontInfo KitFont = FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), Kit.FontSize);
        const FString BoundItems = FString::Printf(
            TEXT("DRESSINGS: %d  [%s]  MEDKITS: %d [%s]\n"
                 "FRAGS: %d  [%s]  SMOKES: %d  [%s]\n"
                 "CHARGES: %d [%s]  ARMED: %d"),
            FieldDressingCount, *FieldDressingPrompt,
            MedkitCount, *MedkitPrompt,
            FragGrenadeCount, *GrenadePrompt,
            SmokeGrenadeCount, *SmokeGrenadePrompt,
            EngineeringChargeCount, *EngineeringPrompt, ActiveEngineeringChargeCount);
        const bool bArmorLow = HelmetDurabilityPercentage <= 0.25f || BodyArmorDurabilityPercentage <= 0.25f;
        const FString Protection = FString::Printf(
            TEXT("ARMOR  H:%d%%  V:%d%%    BREATH %s"),
            FMath::RoundToInt(HelmetDurabilityPercentage * 100.0f),
            FMath::RoundToInt(BodyArmorDurabilityPercentage * 100.0f),
            bControlledBreathing ? TEXT("HELD") : TEXT("READY"));
        const FString Load = FString::Printf(
            TEXT("%.1f KG  %s    SPEED %d%%  ENDURANCE %d%%"),
            CarryLoadKilograms,
            CarryLoadState == EBHCarryLoadState::Overloaded ? TEXT("OVERLOADED") :
                CarryLoadState == EBHCarryLoadState::Heavy ? TEXT("HEAVY") : TEXT("FIGHTING"),
            FMath::RoundToInt(CarryMovementSpeedMultiplier * 100.0f),
            FMath::RoundToInt(100.0f / CarryStaminaDrainMultiplier));

        // Paint urgent text separately. A bleeding warning must never make
        // every item pulse or suggest spending a dressing the player lacks.
        FString InjuryStatus;
        FLinearColor InjuryColor = BHUIStyle::Warning;
        if (bLegInjured && bArmInjured)
        {
            InjuryStatus += TEXT("ARM AND LEG WOUNDS\nAIM AND MOVEMENT REDUCED\n");
        }
        else if (bLegInjured) { InjuryStatus += TEXT("LEG WOUND - MOVEMENT REDUCED\n"); }
        else if (bArmInjured) { InjuryStatus += TEXT("ARM WOUND - ACCURACY REDUCED\n"); }
        if (CurrentSuppressionPercentage > 0.05f)
        {
            InjuryStatus += FString::Printf(TEXT("SUPPRESSION  %d%%\n"),
                FMath::RoundToInt(CurrentSuppressionPercentage * 100.0f));
        }
        if (bMedicalTreatmentActive)
        {
            InjuryStatus = FString::Printf(TEXT("USING MEDKIT  %d%%\n%s"),
                FMath::RoundToInt(MedicalTreatmentProgress * 100.0f), *InjuryStatus);
            InjuryColor = FLinearColor(0.35f, 0.9f, 1.f);
        }
        if (bIsBleeding)
        {
            if (FieldDressingCount <= 0)
            {
                InjuryStatus = FString::Printf(TEXT("BLEEDING  %.1f HP/S\nNO DRESSINGS - FIND A POUCH\n%s"),
                    CurrentBleedRate, *InjuryStatus);
            }
            else if (FieldDressingPrompt.Contains(TEXT(" ")))
            {
                InjuryStatus = FString::Printf(TEXT("BLEEDING  %.1f HP/S\nPRESS [%s]\n%s"),
                    CurrentBleedRate, *FieldDressingPrompt, *InjuryStatus);
            }
            else
            {
                InjuryStatus = FString::Printf(TEXT("BLEEDING  %.1f HP/S - PRESS [%s]\n%s"),
                    CurrentBleedRate, *FieldDressingPrompt, *InjuryStatus);
            }
            InjuryColor = IsValid(UserSettings)
                ? BHUIStyle::ResolveDangerColor(UserSettings->GetColorVisionMode())
                : BHUIStyle::Danger;
        }
        InjuryStatus.TrimEndInline();

        const FWrappedHUDText Alert = InjuryStatus.IsEmpty() ? FWrappedHUDText() :
            WrapHUDText(InjuryStatus, KitFont, Kit.TextWidth, PaintScale, PaintScale);
        const FWrappedHUDText Supplies = WrapHUDText(BoundItems, KitFont, Kit.TextWidth, PaintScale, PaintScale, true);
        const FWrappedHUDText Armor = WrapHUDText(Protection, KitFont, Kit.TextWidth, PaintScale, PaintScale, true);
        const FWrappedHUDText Weight = WrapHUDText(Load, KitFont, Kit.TextWidth, PaintScale, PaintScale, true);

        const bool bHighContrast = IsValid(UserSettings) && UserSettings->IsHighContrastHUDEnabled();
        FLinearColor Backdrop = BHUIStyle::Charcoal;
        if (bHighContrast) { Backdrop.A = 1.f; }
        const float Gap = 8.f;
        const float AlertHeight = Alert.Lines.IsEmpty() ? 0.f : Alert.Height() + Gap;
        float Height = AlertHeight + Supplies.Height();
        float Width = FMath::Max(Alert.MeasuredWidth, Supplies.MeasuredWidth);
        const bool bShowArmor = Kit.Fits(Height, Gap + Armor.Height());
        if (bShowArmor)
        {
            Height += Gap + Armor.Height();
            Width = FMath::Max(Width, Armor.MeasuredWidth);
        }
        const bool bShowLoad = bShowArmor && Kit.Fits(Height, Weight.Height());
        if (bShowLoad)
        {
            Height += Weight.Height();
            Width = FMath::Max(Width, Weight.MeasuredWidth);
        }

        const FVector2D Start(Kit.Left, Kit.Bottom - Height);
        const auto Box = [&](FVector2D Origin, FVector2D Size, FLinearColor Tint)
        {
            FSlateDrawElement::MakeBox(OutDrawElements, MaxLayer + 1,
                AllottedGeometry.ToPaintGeometry(Size, FSlateLayoutTransform(Origin)),
                FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")), ESlateDrawEffect::None, Tint);
        };
        Box(Start - FVector2D(12, 10), FVector2D(Width + 24, Height + 20), Backdrop);
        if (!Alert.Lines.IsEmpty())
        {
            FLinearColor Stripe = InjuryColor;
            if (bIsBleeding && !bHighContrast && !(IsValid(UserSettings) && UserSettings->IsReducedMotionEnabled()))
            {
                Stripe.A = 0.8f + 0.2f * FMath::Sin(InjuryPulseTime * 7.f);
            }
            Box(Start - FVector2D(12, 0), FVector2D(5.f, Alert.Height()), Stripe);
            DrawWrappedHUDText(AllottedGeometry, OutDrawElements, MaxLayer + 2,
                Alert, Start, KitFont, bHighContrast ? FLinearColor::White : InjuryColor);
        }
        const FLinearColor Primary = bHighContrast ? FLinearColor::White : BHUIStyle::White;
        const FLinearColor Secondary = bHighContrast ? FLinearColor::White : BHUIStyle::Muted;
        DrawWrappedHUDText(AllottedGeometry, OutDrawElements, MaxLayer + 2,
            Supplies, Start + FVector2D(0, AlertHeight), KitFont, Primary);
        if (bShowArmor)
        {
            const FVector2D Line = Start + FVector2D(0, AlertHeight + Supplies.Height() + Gap);
            DrawWrappedHUDText(AllottedGeometry, OutDrawElements, MaxLayer + 2,
                Armor, Line, KitFont, bArmorLow && !bHighContrast ? BHUIStyle::Warning : Secondary);
            if (bShowLoad)
            {
                DrawWrappedHUDText(AllottedGeometry, OutDrawElements, MaxLayer + 2,
                    Weight, Line + FVector2D(0, Armor.Height()), KitFont, Secondary);
            }
        }
        MaxLayer += 2;
    }

    return MaxLayer;
}

float UBHCombatStatusWidget::ResolveRelativeDirectionAngle(
    const FVector& SourceDirection
) const
{
    const FVector FlatSourceDirection(
        SourceDirection.X,
        SourceDirection.Y,
        0.0
    );

    if (FlatSourceDirection.IsNearlyZero())
    {
        return 0.0f;
    }

    FRotator ViewRotation = FRotator::ZeroRotator;
    FVector ViewLocation = FVector::ZeroVector;

    if (const APlayerController* PlayerController = GetOwningPlayer())
    {
        PlayerController->GetPlayerViewPoint(
            ViewLocation,
            ViewRotation
        );
    }

    const FRotator YawRotation(
        0.0,
        ViewRotation.Yaw,
        0.0
    );
    const FVector ForwardDirection =
        FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
    const FVector RightDirection =
        FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);
    const FVector NormalizedSource =
        FlatSourceDirection.GetSafeNormal();

    return FMath::Atan2(
        FVector::DotProduct(NormalizedSource, RightDirection),
        FVector::DotProduct(NormalizedSource, ForwardDirection)
    );
}
