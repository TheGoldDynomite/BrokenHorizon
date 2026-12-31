#pragma once

#include "CoreMinimal.h"

class UStaticMeshComponent;

// All sizes are centimetres. Detail pieces never affect traces or Recast.
namespace BHFirstLight
{
bool FitStore(UStaticMeshComponent& Target, FName ID);
bool FitBoat(UStaticMeshComponent& Hull, UStaticMeshComponent& Crate, UStaticMeshComponent& Case);

enum ESurface : uint8 { Concrete, Road, Steel, Blue, Olive, Rust, Plaster, Yellow, River, Count };

struct FLayout
{
    TArray<FTransform> Solid[Count];
    TArray<FTransform> Detail[Count];

    void Box(ESurface Surface, FVector Center, FVector Size, bool bSolid = true, FRotator Rotation = FRotator::ZeroRotator)
    {
        auto& Batch = bSolid ? Solid[Surface] : Detail[Surface];
        Batch.Emplace(Rotation, Center, Size / 100.0);
    }

    void Beam(ESurface Surface, const FVector& From, const FVector& To, double Thickness)
    {
        Box(Surface, (From + To) * 0.5, FVector((To - From).Size(), Thickness, Thickness),
            false, (To - From).Rotation());
    }

    void Barricade(double X, double Y, double Width, double Height)
    {
        Box(Concrete, {X, Y, Height / 2}, {60, Width, Height});
        Box(Steel, {X, Y, 11}, {83, Width + 4, 22}, false);
        Box(Yellow, {X, Y, Height - 12}, {63, Width + 1, 14}, false);
        for (double Along = 25; Along < Width - 15; Along += 52)
        {
            Box(Steel, {X, Y - Width / 2 + Along, Height - 12}, {65, 22, 15}, false, FRotator(0, 0, 25));
        }
    }

    void Container(double X, double Y, ESurface Paint)
    {
        Box(Paint, {X, Y, 126}, {590, 240, 252});
        for (int Side : {-1, 1})
        {
            for (int Rib = -260; Rib <= 260; Rib += 26)
            {
                Box(Paint, {X + Rib, Y + 122 * Side, 126}, {12, 6, 234}, false);
            }
            for (int Rail : {8, 245})
            {
                Box(Steel, {X, Y + 122 * Side, double(Rail)}, {600, 10, 14}, false);
            }
            Box(Steel, {X + 298, Y + Side * 110, 126}, {9, 14, 250}, false);
            Box(Steel, {X + 298, Y + Side * 45, 126}, {10, 5, 230}, false);
            Box(Plaster, {X + 301, Y + Side * 50, 110}, {8, 42, 4}, false);
        }
        Box(Yellow, {X + 297, Y - 78, 183}, {4, 30, 30}, false, FRotator(0, 0, 45));
    }
};
}
