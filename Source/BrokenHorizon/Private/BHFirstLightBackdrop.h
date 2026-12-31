#pragma once

#include "CoreMinimal.h"
#include "Brushes/SlateDynamicImageBrush.h"
#include "Misc/App.h"
#include "Misc/Paths.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"

// Show the First Light gameplay capture behind the controls. The original
// outpost drawing stays available if the optional frame cannot be read.
class SBHFirstLightBackdrop final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SBHFirstLightBackdrop) {}
    SLATE_END_ARGS()

    void Construct(const FArguments&)
    {
        Photo = LoadOutpostFrame();
        SetCanTick(false);
        SetVisibility(EVisibility::HitTestInvisible);
    }

    FVector2D ComputeDesiredSize(float) const override { return {1600, 900}; }

    int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
        FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle&, bool) const override
    {
        const FVector2f Size(Geometry.GetLocalSize());
        if (Size.X <= 0 || Size.Y <= 0) { return Layer; }
        const FSlateRenderTransform& Transform = Geometry.GetAccumulatedRenderTransform();
        if (Size != LastSize || Transform != LastTransform)
        {
            LastSize = Size;
            LastTransform = Transform;
            BuildScene();
        }
        if (Photo.IsValid())
        {
            const FVector2f Source(Photo->GetImageSize());
            const FVector2f Fill = Source * FMath::Max(Size.X / Source.X, Size.Y / Source.Y);
            // Keep the partner's eyes to the right of the controls as the sides crop.
            const FVector2f Origin(FMath::Clamp(Size.X * .61f - Fill.X * .55f, Size.X - Fill.X, 0.f),
                (Size.Y - Fill.Y) * .30f);
            Out.PushClip(FSlateClippingZone(Geometry));
            FSlateDrawElement::MakeBox(Out, Layer++, Geometry.ToPaintGeometry(Fill, FSlateLayoutTransform(Origin)),
                Photo.Get(), ESlateDrawEffect::None, FLinearColor::White);
            Out.PopClip();
        }
        const FSlateBrush& Brush = *FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
        const auto Handle = FSlateApplication::Get().GetRenderer()->GetResourceHandle(Brush, {1, 1}, 1.f);
        FSlateDrawElement::MakeCustomVerts(Out, Layer, Handle, Vertices, Indices, nullptr, 0, 0);
        return Layer;
    }

private:
    static TSharedPtr<FSlateDynamicImageBrush> LoadOutpostFrame()
    {
        // Multiple PIE windows share the upload. Release it with the last title screen.
        static TWeakPtr<FSlateDynamicImageBrush> Cached;
        if (auto Existing = Cached.Pin()) { return Existing; }
        if (!FApp::CanEverRender() || !FSlateApplication::IsInitialized() || !IsInGameThread()) { return {}; }
        const FString Path = FPaths::ProjectContentDir() / TEXT("Slate/FirstLight/Korona.png");
        if (!FPaths::FileExists(Path)) { return {}; }
        const FName Resource(*Path);
        const FIntPoint Size = FSlateApplication::Get().GetRenderer()->GenerateDynamicImageResource(Resource);
        if (Size.X <= 0 || Size.Y <= 0) { return {}; }
        TSharedPtr<FSlateDynamicImageBrush> Frame = MakeShared<FSlateDynamicImageBrush>(Resource, FVector2f(Size));
        Cached = Frame;
        return Frame;
    }

    TSharedPtr<FSlateDynamicImageBrush> Photo;
    using V = FVector2f;
    mutable V LastSize = V::ZeroVector;
    mutable FSlateRenderTransform LastTransform;
    mutable TArray<FSlateVertex> Vertices;
    mutable TArray<SlateIndex> Indices;

    void BuildScene() const
    {
        Vertices.Reset();
        Indices.Reset();
        const float Zoom = FMath::Min(LastSize.X / 1600, LastSize.Y / 900);
        const V Edge = (V(1600, 900) - LastSize / Zoom) * 0.5f;
        const float L = Edge.X, R = 1600 - L, T = Edge.Y, B = 900 - T;
        const auto Point = [&](V P, FColor C)
        {
            Indices.Add(static_cast<SlateIndex>(Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(
                LastTransform, (P - Edge) * Zoom, V(.5f, .5f), C))));
        };
        const auto Triangle = [&](V A, V D, V E, FColor C)
        {
            Point(A, C); Point(D, C); Point(E, C);
        };
        const auto Blend = [&](float X, float Y, float EndX, float EndY, FColor Start, FColor End, bool Horizontal = false)
        {
            Point({X, Y}, Start); Point({EndX, Y}, Horizontal ? End : Start); Point({EndX, EndY}, End);
            Point({X, Y}, Start); Point({EndX, EndY}, End); Point({X, EndY}, Horizontal ? Start : End);
        };
        if (Photo.IsValid())
        {
            // Maintain local contrast over sunlit surfaces without changing the capture.
            Blend(L, T, R, B, {9, 20, 22, 22}, {9, 20, 22, 10});
            Blend(L, 392, R, 664, {6, 16, 19, 0}, {6, 16, 19, 226});
            Blend(L, 664, R, B, {6, 16, 19, 226}, {6, 16, 19, 251});
            Blend(L, T, 383, B, {5, 14, 17, 251}, {5, 14, 17, 232}, true);
            Blend(383, T, 794, B, {5, 14, 17, 232}, {5, 14, 17, 0}, true);
            return;
        }
        const auto Line = [&](V A, V D, float Width, FColor C)
        {
            const V Offset = V(A.Y - D.Y, D.X - A.X).GetSafeNormal() * Width * .5f;
            Triangle(A - Offset, A + Offset, D + Offset, C);
            Triangle(A - Offset, D + Offset, D - Offset, C);
        };
        const auto Disc = [&](V Center, float Radius, FColor Start, FColor End, int32 Steps = 72)
        {
            V Previous = Center + V(Radius, 0);
            for (int32 I = 1; I <= Steps; ++I)
            {
                const float Angle = UE_TWO_PI * I / Steps;
                const V Next = Center + V(FMath::Cos(Angle), FMath::Sin(Angle)) * Radius;
                Point(Center, Start); Point(Previous, End); Point(Next, End);
                Previous = Next;
            }
        };

        Blend(L, T, R, 415, {13, 44, 62, 202}, {247, 167, 95, 242});
        Blend(L, 415, R, B, {247, 167, 95, 242}, {30, 46, 48});
        const V Sun(1096, 286);
        Disc(Sun, 405, {255, 182, 71, 249}, {255, 158, 55, 0});
        Disc(Sun, 176, {255, 238, 159}, {255, 201, 83, 0});
        Disc(Sun, 99, {255, 252, 209}, {255, 234, 162});
        for (int32 I = 0; I < 4; ++I)
        {
            const float Y = 286.f + 14 * I;
            Triangle({847, Y}, {1193, Y + 2}, {1012, Y + 4 + I}, {232, 153, 86, 86});
        }

        FRandomStream Random(1809);
        const auto Ridge = [&](std::initializer_list<V> Peaks, FColor Rock, float Pines)
        {
            V A(L, Peaks.begin()->Y);
            for (V D : Peaks)
            {
                if (D.X <= A.X) { continue; }
                Triangle(A, D, {D.X, B}, Rock);
                Triangle(A, {D.X, B}, {A.X, B}, Rock);
                if (Pines > 0)
                {
                    for (float X = FMath::Max(A.X, 480.f); X < FMath::Min(D.X, 2430.f); X += Random.FRandRange(5, 11))
                    {
                        const float H = Pines * Random.FRandRange(.32f, 1.2f);
                        const float Y = FMath::Lerp(A.Y, D.Y, (X - A.X) / (D.X - A.X)) + 5;
                        for (int32 J = 0; J < 3; ++J)
                        {
                            const float Base = Y - H * J * .27f, W = H * (.185f - .045f * J);
                            Triangle({X, Base - H * .52f}, {X - W, Base}, {X + W, Base}, Rock);
                        }
                    }
                }
                A = D;
            }
        };

        Ridge({{475, 372}, {595, 255}, {663, 307}, {717, 284}, {802, 336}, {844, 325},
            {890, 362}, {988, 351}, {1096, 404}, {1254, 299}, {1309, 325}, {1407, 236},
            {1433, 248}, {1518, 179}, {1611, 282}, {R, 307}}, {167, 120, 91}, 0);
        Triangle({1518, 179}, {1433, 248}, {1487, 239}, {217, 164, 110});
        Triangle({1407, 236}, {1309, 325}, {1363, 304}, {214, 148, 96});
        Triangle({717, 284}, {802, 336}, {749, 320}, {212, 147, 101});
        Ridge({{356, 329}, {577, 245}, {707, 369}, {751, 361}, {874, 437}, {934, 394},
            {1068, 458}, {1198, 403}, {1284, 381}, {1414, 332}, {1516, 355}, {R, 296}},
            {99, 93, 84}, 11);
        Blend(L, 335, R, 495, {245, 171, 109, 0}, {245, 171, 109, 140});
        Ridge({{366, 331}, {542, 319}, {759, 428}, {889, 477}, {981, 465}, {1125, 519},
            {1368, 462}, {1502, 396}, {R, 348}}, {66, 80, 75}, 28);
        Blend(L, 403, R, 564, {216, 167, 119, 0}, {216, 167, 119, 130});

        // The relay mast, signal light, guy wires and control building.
        const FColor Steel(26, 40, 42), Wire(35, 41, 39, 196), Lamp(255, 197, 85);
        for (float BaseX : {1158.f, 1474.f})
        {
            Line({1324, 210}, {BaseX, 549}, 1.6f, Wire);
            Line({1324, 296}, {BaseX, 549}, 1.1f, Wire);
        }
        Line({1324, 97}, {1324, 241}, 4, Steel);
        for (int32 J = 0; J < 12; ++J)
        {
            const float Y = 164.f + J * 32, W = 5.f + 2 * J;
            const V A(1324 - W, Y), D(1324 + W, Y);
            const V E(A.X - 2, Y + 32), F(D.X + 2, Y + 32);
            Line(A, E, 4, Steel); Line(D, F, 4, Steel);
            Line(A, D, 3, Steel); Line(A, F, 2, Steel); Line(D, E, 2, Steel);
        }
        Line({1298, 205}, {1350, 205}, 6, Steel);
        Line({1300, 167}, {1300, 212}, 3, Steel);
        Line({1346, 150}, {1346, 210}, 3, Steel);
        Line({1300, 172}, {1300, 194}, 8, Steel);
        Line({1346, 165}, {1346, 190}, 7, Steel);
        Line({1290, 291}, {1357, 291}, 6, Steel);
        Line({1298, 260}, {1298, 291}, 4, Steel);
        Disc({1298, 273}, 12, Steel, Steel, 24);
        Disc({1324, 97}, 19, {255, 85, 24, 220}, {255, 68, 18, 0}, 24);
        Disc({1324, 97}, 4, {255, 254, 178}, {255, 91, 21}, 16);
        Blend(1168, 506, 1275, 556, Steel, Steel);
        Line({1162, 506}, {1280, 506}, 7, Steel);
        Line({1186, 444}, {1186, 506}, 4, Steel);
        Line({1175, 452}, {1197, 452}, 3, Steel);
        for (int32 I = 0; I < 4; ++I)
        {
            const float X = 1180.f + 18 * I;
            Line({X, 523}, {X + 10, 523}, 6, Lamp);
        }
        for (float X : {961.f, 1038.f, 1112.f})
        {
            const float Y = 507 - (X - 961) * .27f;
            Line({X, Y}, {X, Y + 116}, 5, Steel);
            Line({X - 11, Y + 6}, {X + 11, Y + 6}, 3, Steel);
            const float Span = X == 961 ? 77 : 74;
            for (int32 J = 0; J < 6; ++J)
            {
                const auto Cable = [&](float U) { return V(X + Span * U, Y + 6 - Span * U * .27f + 40 * U * (1 - U)); };
                Line(Cable(J / 6.f), Cable((J + 1) / 6.f), 1.7f, Wire);
            }
        }

        Ridge({{468, 426}, {684, 514}, {921, 597}, {1030, 579}, {1174, 543}, {1306, 544},
            {1436, 524}, {R, 476}}, Steel, 0);
        Ridge({{485, 404}, {664, 521}, {787, 585}, {977, 657}, {1194, 619}, {1355, 578},
            {1482, 538}, {R, 420}}, {14, 31, 34}, 77);
        Blend(L, 490, R, 865, {6, 18, 23, 0}, {6, 18, 23, 235});
        Blend(L, 865, R, B, {6, 18, 23, 235}, {6, 18, 23, 255});
        Blend(L, T, 487, B, {7, 19, 24, 255}, {7, 19, 24, 248}, true);
        Blend(487, T, 854, B, {7, 19, 24, 248}, {7, 19, 24, 0}, true);
    }
};
