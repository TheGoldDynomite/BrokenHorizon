#include "BHFirstLightBridge.h"

#include "BHAmmoSupply.h"
#include "BHCharacter.h"
#include "BHMedicalSupply.h"
#include "BHOpenWorldOperationDirector.h"
#include "BHOperationSiteMarker.h"
#include "BHSectorResupplyStation.h"
#include "Components/BoxComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "NavigationSystem.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace BHBridge
{
// In centimetres relative to the checkpoint. The road follows X. The
// continuous road and the screened footway meet at both bridge abutments.
enum ESurface : uint8 { Concrete, Road, Steel, Blue, Olive, Rust, Plaster, Yellow, River, Count };
constexpr double DeckStart = ABHFirstLightBridge::DeckStart;
constexpr double DeckEnd = ABHFirstLightBridge::DeckEnd;
constexpr double Midspan = (DeckStart + DeckEnd) * 0.5;
constexpr double Span = DeckEnd - DeckStart;
const FVector BoundsCenter(890, 0, 150);
const FVector BoundsExtent(3150, 1580, 400);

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

    void BuildDeck()
    {
        Box(River, {Midspan, 0, -222}, {Span + 450, 24000, 20}, false);
        Box(Road, {Midspan, 0, -26}, {Span, 1060, 52});
        Box(Concrete, {Midspan, -750, -26}, {Span, 440, 52});
        for (int X : {980, 2060})
        {
            Box(Concrete, {double(X), -220, -172}, {110, 1540, 230}, false);
            Box(Steel, {double(X), -220, -70}, {180, 1590, 36}, false);
        }

        // Steel through-truss. Only the parapets and substantial columns
        // block movement. Rivets, braces and paint do not fragment navigation.
        for (double Side : {-1.0, 1.0})
        {
            const double Y = Side * 505;
            Box(Steel, {Midspan, Y, 55}, {Span, 44, 110});
            Box(Yellow, {Midspan, Y, 108}, {Span, 48, 9}, false);
            Box(Blue, {Midspan, Y, 475}, {Span + 54, 52, 54}, false);
            for (int Bay = 0; Bay <= 4; ++Bay)
            {
                const double X = DeckStart + Bay * 400;
                Box(Blue, {X, Y, 234}, {50, 54, 468});
                Box(Steel, {X, Y, 128}, {65, 62, 48}, false);
                Box(Yellow, {X, Y, 168}, {52, 56, 14}, false);
                if (Bay < 4)
                {
                    Beam(Blue, {X, Y, Bay % 2 ? 456.0 : 126.0},
                        {X + 400, Y, Bay % 2 ? 126.0 : 456.0}, 29);
                }
            }
        }
        for (int Bay = 0; Bay <= 4; ++Bay)
        {
            const double X = DeckStart + Bay * 400;
            Box(Blue, {X, 0, 475}, {46, 1040, 44}, false);
            if (Bay < 4)
            {
                Beam(Steel, {X, -472, 467}, {X + 400, 472, 467}, 13);
                Beam(Steel, {X, 472, 467}, {X + 400, -472, 467}, 13);
            }
        }

        // A screened footpath on the right when facing west. Both ends open
        // onto the banks and have space for two soldiers to pass.
        Box(Olive, {Midspan, -521, 166}, {Span - 80, 24, 132});
        Box(Blue, {Midspan, -748, 272}, {Span + 60, 481, 27});
        Box(Concrete, {Midspan, -948, 65}, {Span, 44, 130});
        for (int Bay = 0; Bay <= 8; ++Bay)
        {
            Box(Steel, {DeckStart + Bay * 200, -947, 195}, {19, 21, 150}, false);
        }
        Box(Yellow, {Midspan, -945, 135}, {Span, 27, 12}, false);
        for (double X : {1160.0, 1900.0})
        {
            Barricade(X, X < Midspan ? 322 : -322, 280, 108);
        }
    }

    void BuildBanks()
    {
        // All traversable surfaces share Z=0. Keep one continuous central
        // lane and ample space outside the portal for side approaches.
        for (bool bEast : {false, true})
        {
            const double Length = bEast ? 1660 : 2920;
            const double X = bEast ? DeckEnd + Length / 2 : DeckStart - Length / 2;
            Box(Road, {X, 0, -160}, {Length, 1100, 320});
            for (double Side : {-1.0, 1.0})
            {
                Box(Concrete, {X, Side * 1035, -160}, {Length, 970, 320});
                Box(Steel, {X, Side * 1485, 141}, {Length, 70, 282});
                Box(Olive, {X, Side * 1485, 292}, {Length, 88, 20}, false);
                for (double Post = X - Length * 0.5 + 60; Post < X + Length * 0.5; Post += 380)
                {
                    Box(Concrete, {Post, Side * 1450, 142}, {26, 30, 284}, false);
                }
            }
            const double Edge = bEast ? DeckEnd + 35 : DeckStart - 35;
            Box(Concrete, {Edge, 1000, 68}, {70, 960, 136});
            Box(Concrete, {Edge, -1210, 68}, {70, 530, 136});
            Box(Concrete, {bEast ? 3940.0 : -2160.0, 0, 182}, {80, 3000, 364});
        }
        for (int X = -1930; X < 3900; X += 340)
        {
            Box(Yellow, {double(X), 0, 0.65}, {172, 11, 1.2}, false);
        }
        for (double Side : {-1.0, 1.0})
        {
            Box(Plaster, {900, Side * 416, 0.55}, {5990, 8, 1}, false);
        }
        Box(Plaster, {2740, 0, 0.8}, {28, 813, 1.5}, false);
        Barricade(2720, 301, 265, 137);
        Barricade(2600, -323, 246, 110);
        Container(3500, 1000, Olive);
        Container(3550, -1135, Rust);
        Container(-1430, 1100, Blue);
        Container(-1700, -1170, Olive);
        Barricade(380, 315, 250, 115);
        Barricade(378, -310, 220, 130);
        // Continue the footway screen to the first cover on the bank.
        // A player leaving the canopy can pause here and clear one angle.
        Box(Olive, {490, -509, 103}, {566, 32, 206});
        Box(Concrete, {490, -509, 35}, {570, 48, 70}, false);
        Box(Yellow, {490, -509, 198}, {570, 36, 12}, false);
        Barricade(75, -1060, 470, 169);
        Barricade(-460, 355, 228, 102);
        Barricade(-1050, -340, 200, 148);
        // Fill the open frame of the existing Dovren checkpoint kit. Its
        // outer panels, roof and doorway are separate pieces in First Light.
        Box(Concrete, {-500, -1050, 191}, {682, 414, 382});
        Box(Olive, {-500, -1050, 411}, {736, 459, 60}, false);
        Box(Yellow, {-500, -1050, 373}, {708, 432, 12}, false);
        Box(Steel, {-152, -1050, 209}, {22, 345, 120}, false);
        Box(Steel, {-508, -834, 207}, {566, 22, 130}, false);
        for (int I = -1; I <= 1; ++I)
        {
            Box(Olive, {-134, -1050.0 + I * 95, 209}, {15, 13, 126}, false);
            Box(Olive, {-508.0 + I * 145, -818, 207}, {16, 15, 130}, false);
        }
        Box(Olive, {-145, -1050, 140}, {54, 376, 18}, false);
        Box(Olive, {-500, -822, 138}, {598, 50, 18}, false);
        Box(Steel, {-678, -1136, 563}, {12, 12, 252}, false);
        Box(Steel, {-678, -1136, 654}, {12, 135, 9}, false);
        Box(Steel, {-678, -1136, 603}, {12, 86, 9}, false);

        Box(Plaster, {-305, 1015, 146}, {530, 510, 292});
        Box(Olive, {-305, 1015, 303}, {595, 560, 35}, false);
        Box(Steel, {-36, 1010, 171}, {12, 332, 95}, false);
        Box(Blue, {-369, 751, 165}, {186, 20, 94}, false);
        for (double Y : {875.0, 1000.0, 1125.0})
        {
            Box(Concrete, {-26, Y, 172}, {13, 9, 104}, false);
        }
        for (double Y : {-490.0, 490.0})
        {
            Box(Steel, {-1420, Y, 265}, {42, 42, 530});
            Box(Yellow, {-1420, Y, 153}, {48, 48, 23}, false);
        }
        Box(Olive, {-1420, 0, 472}, {42, 1022, 128}, false);
        Box(Yellow, {-1394, 0, 419}, {12, 980, 10}, false);
        // The access road continues through a closed freight gate.
        Box(Steel, {-2110, 0, 171}, {25, 1190, 342}, false);
        for (int Side : {-1, 1})
        {
            const double Y = Side * 292.0;
            Box(Blue, {-2088, Y, 166}, {24, 564, 306}, false);
            for (int Slat = 0; Slat < 7; ++Slat)
            {
                Box(Steel, {-2073, Y, 40.0 + Slat * 42}, {8, 562, 6}, false);
            }
            Box(Concrete, {-2110, Side * 616.0, 204}, {90, 84, 408});
            Box(Yellow, {-2110, Side * 616.0, 413}, {72, 65, 15}, false);
            // Freight stacks screen the two entrances to the rear lane.
            // Leave the road and paths around the outer corners open.
            const double StackY = Side * 533.0;
            Box(Olive, {-1588, StackY, 110}, {146, 556, 220});
            for (int Tier : {0, 1})
            {
                Box(Steel, {-1588, StackY, 9.0 + Tier * 110}, {152, 560, 18}, false);
                for (double Strap : {-198.0, -74.0, 74.0, 198.0})
                {
                    Box(Steel, {-1588, StackY + Strap, 60.0 + Tier * 110}, {156, 13, 100}, false);
                }
            }
            Box(Yellow, {-1511, StackY, 170}, {10, 76, 24}, false);
        }
        Box(Steel, {-3440, 1100, 270}, {1180, 1420, 1090}, false);
        Box(Olive, {-3440, 1100, 814}, {1290, 1470, 36}, false);
        for (int Stack = 0; Stack < 2; ++Stack)
        {
            const double Y = 830.0 + Stack * 360;
            const double Z = 1480.0 + Stack * 280;
            Box(Rust, {-3690, Y, Z / 2}, {140, 140, Z}, false);
            for (int Band = 0; Band < 2; ++Band)
            {
                Box(Plaster, {-3690, Y, Z - 70 - Band * 142}, {145, 145, 72}, false);
            }
            Box(Steel, {-3690, Y, Z}, {174, 174, 28}, false);
        }
        // Silhouettes above the perimeter break up the skyline.
        for (int Side : {-1, 1})
        {
            for (int Section = 0; Section < 7; ++Section)
            {
                const double X = -2600.0 - Section * 450;
                const double Y = Side * (5450.0 + (Section % 3) * 490);
                Box(Steel, {X, Y, 95}, {1700, 2400, 940.0 + (Section % 4) * 330}, false);
                Box(Olive, {X, Y, 570.0 + (Section % 4) * 165}, {1750, 2460, 40}, false);
            }
        }
    }
};
}

ABHFirstLightBridge::ABHFirstLightBridge()
{
    PrimaryActorTick.bCanEverTick = false;
    SetActorHiddenInGame(true);
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("BridgeRoot")));
    GetRootComponent()->SetMobility(EComponentMobility::Static);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Block(TEXT("/Engine/BasicShapes/Cube.Cube"));
    Cube = Block.Object;

    // Hard references keep the project materials available to the cooker.
    static const TCHAR* const Names[] = {
        TEXT("Concrete"), TEXT("Road"), TEXT("Roof"), TEXT("DepotBlue"), TEXT("Military"),
        TEXT("Rust"), TEXT("Plaster"), TEXT("Warning")
    };
    static_assert(UE_ARRAY_COUNT(Names) + 1 == BHBridge::Count);
    for (const TCHAR* Name : Names)
    {
        const FString Path = FString::Printf(
            TEXT("/Game/BrokenHorizon/Environment/WorldKit/Materials/M_BH_%s.M_BH_%s"), Name, Name);
        ConstructorHelpers::FObjectFinder<UMaterialInterface> Finish(*Path);
        Materials.Add(Finish.Object);
    }
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Water(
        TEXT("/Game/BrokenHorizon/Environment/Materials/M_BH_WaterSurface.M_BH_WaterSurface"));
    Materials.Add(Water.Object);

    UBoxComponent* Area = CreateDefaultSubobject<UBoxComponent>(TEXT("CrossingArea"));
    Area->SetupAttachment(GetRootComponent());
    Area->SetRelativeLocation(BHBridge::BoundsCenter);
    Area->InitBoxExtent(BHBridge::BoundsExtent);
    Area->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Area->SetCollisionResponseToAllChannels(ECR_Ignore);
    Area->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
    Area->SetCanEverAffectNavigation(false);
}

bool ABHFirstLightBridge::Supports(const ABHOperationSiteMarker& Marker)
{
    const UWorld* World = Marker.GetWorld();
    return Marker.GetOperationSitePersistenceID() == TEXT("FirstLightAttackB") &&
        Marker.GetOperationFamily() == TEXT("Attack") && Marker.GetOperationVariation() == TEXT("B_Offset") &&
        IsValid(World) && World->IsGameWorld() && World->GetNetMode() == NM_Standalone &&
        World->GetMapName().EndsWith(TEXT("L_FirstLight_Graybox"));
}

bool ABHFirstLightBridge::ContainsPosition(const FVector& Location, const FVector& Marker)
{
    const FVector Local = Location - Marker + FVector(0, 0, 40);
    return FBox::BuildAABB(BHBridge::BoundsCenter, BHBridge::BoundsExtent).IsInsideOrOn(Local);
}

FVector ABHFirstLightBridge::EnemyOffset(int32 Wave, int32 Index, int32 Attempt)
{
    // Offsets start at the marker, 40 cm above the road. Keep spawning
    // soldiers on the west bank, away from the kit, truss and entry squad.
    static const FVector Slots[] = {
        {105, 325, 65}, {90, -325, 65}, {-740, 370, 65}, {-705, -190, 65},
        {-1850, 710, 65}, {-1830, -685, 65}, {-1880, -448, 65}, {-1880, 440, 65}
    };
    const int32 First = Wave <= 1 ? 0 : (Wave % 2 == 0 ? 4 : 6);
    // Retry within the same bank formation so a blocked rear slot never
    // produces a reinforcement in full view at the checkpoint.
    const int32 Start = Wave <= 1 ? 0 : 4;
    const int32 Slot = Start + (First - Start + FMath::Max(0, Index) + FMath::Max(0, Attempt)) % 4;
    return Slots[Slot];
}

FVector ABHFirstLightBridge::CounterattackOffset(int32 Wave, int32 Index, int32 Attempt)
{
    // Slots start behind the east abutment. Each formation can retry
    // within its lane before drawing from the other column.
    static constexpr int32 Road[] = {0, 1, 2, 3, 4, 5};
    static constexpr int32 Walkway[] = {3, 4, 5, 0, 1, 2};
    static constexpr int32 Split[] = {1, 3, 0, 4, 2, 5};
    static const FVector Slots[] = {
        {3040, 330, 65}, {2740, 0, 65}, {3190, -245, 65},
        {2540, -705, 65}, {2850, -820, 65}, {3030, -600, 65}
    };
    const int32* Order = Wave <= 1 ? Road : Wave == 2 ? Walkway : Split;
    return Slots[Order[(FMath::Max(0, Index) + FMath::Max(0, Attempt)) % UE_ARRAY_COUNT(Slots)]];
}

ABHSectorResupplyStation* ABHFirstLightBridge::CreateDefenseStation(ABHOpenWorldOperationDirector& Director)
{
    if (!Director.IsDefendingCapturedBridge() || !bBuilt) { return nullptr; }
    FActorSpawnParameters Params;
    Params.Owner = &Director;
    Params.ObjectFlags |= RF_Transient;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Station = GetWorld()->SpawnActor<ABHSectorResupplyStation>(
        GetActorLocation() + FVector(-154, -161, 48), FRotator::ZeroRotator, Params);
    if (!IsValid(Station)) { return nullptr; }
    Station->ConfigureStation(TEXT("SouthBridge"));
    if (auto* Body = Station->FindComponentByClass<UStaticMeshComponent>())
    {
        Body->SetCanEverAffectNavigation(false);
        Body->SetForceDisableNanite(true);
        Body->SetRelativeScale3D(FVector(0.98, 1.26, 0.96));
        Body->SetMaterial(0, Materials[BHBridge::Olive]);
    }
    for (double Y : {-45.0, 45.0})
    {
        auto* Band = NewObject<UStaticMeshComponent>(Station);
        Band->SetupAttachment(Station->GetRootComponent());
        Band->SetStaticMesh(Cube);
        Band->SetForceDisableNanite(true);
        Band->SetRelativeLocation(FVector(0, Y, 1));
        Band->SetRelativeScale3D(FVector(1.005, 0.10, 0.98));
        Band->SetMaterial(0, Materials[BHBridge::Yellow]);
        Band->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Band->SetCanEverAffectNavigation(false);
        Band->RegisterComponent();
    }
    auto* Label = NewObject<UTextRenderComponent>(Station);
    Label->SetupAttachment(Station->GetRootComponent());
    Label->SetRelativeLocation(FVector(-50, 0, 8));
    Label->SetRelativeRotation(FRotator(0, 180, 0));
    Label->SetHorizontalAlignment(EHTA_Center);
    Label->SetVerticalAlignment(EVRTA_TextCenter);
    Label->SetWorldSize(15);
    Label->SetText(NSLOCTEXT("BrokenHorizon", "BridgeSupplyCase", "SQUAD\nSUPPLY"));
    Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Label->SetCanEverAffectNavigation(false);
    Label->RegisterComponent();
    return Station;
}

FVector ABHFirstLightBridge::PatrolOffset(int32 Index)
{
    static const FVector Patrol[] = {
        {0, 0, 0}, {540, 0, 0}, {80, -470, 0}, {-810, 0, 0}, {140, 605, 0}
    };
    return Patrol[FMath::Max(Index, 0) % UE_ARRAY_COUNT(Patrol)];
}

ABHFirstLightBridge* ABHFirstLightBridge::PrepareForDeployment(UWorld* World, const FVector& Marker)
{
    if (!IsValid(World)) { return nullptr; }
    for (TActorIterator<ABHFirstLightBridge> It(World); It; ++It)
    {
        if (It->GetActorLocation().Equals(Marker - FVector(0, 0, 40), 1.0) && It->EnsureBuilt())
        {
            return *It;
        }
    }
    return nullptr;
}

bool ABHFirstLightBridge::EnsureBuilt()
{
    // A hidden nav island can still attract a formation projection from
    // the adjacent compound. Register it only when this site is in use.
    if (bBuilt) { return true; }
    if (!IsValid(Cube) || !GetWorld()->IsGameWorld()) { return false; }
    bBuilt = true;
    BuildCrossing();
    AddNavigationBounds();
    return true;
}

void ABHFirstLightBridge::BuildCrossing()
{
    BHBridge::FLayout Layout;
    Layout.BuildDeck();
    Layout.BuildBanks();
    int32 Pieces = 0;
    for (int32 Index = 0; Index < BHBridge::Count; ++Index)
    {
        for (bool bSolid : {true, false})
        {
            const auto& Instances = bSolid ? Layout.Solid[Index] : Layout.Detail[Index];
            if (Instances.IsEmpty()) { continue; }
            UMaterialInterface* Material = Materials[Index];
            const auto Prepare = [this, Material, bSolid, Index](UStaticMeshComponent* Mesh)
            {
                Mesh->SetupAttachment(GetRootComponent());
                Mesh->SetMobility(EComponentMobility::Static);
                Mesh->SetStaticMesh(Cube);
                Mesh->SetForceDisableNanite(true);
                Mesh->SetMaterial(0, Material);
                Mesh->SetGenerateOverlapEvents(false);
                Mesh->SetCollisionProfileName(bSolid ? UCollisionProfile::BlockAll_ProfileName :
                    UCollisionProfile::NoCollision_ProfileName);
                Mesh->SetCanEverAffectNavigation(bSolid);
                Mesh->SetCastShadow(Index != BHBridge::River);
            };
            // The original kit materials have static-mesh shaders. Asking
            // for an unavailable instanced permutation shows the default grid.
            if (IsValid(Material) && Material->GetUsageByFlag(MATUSAGE_InstancedStaticMeshes))
            {
                auto* Batch = NewObject<UInstancedStaticMeshComponent>(this);
                Prepare(Batch);
                Batch->AddInstances(Instances, false, false, false);
                Batch->RegisterComponent();
            }
            else
            {
                for (const FTransform& Piece : Instances)
                {
                    auto* Mesh = NewObject<UStaticMeshComponent>(this);
                    Prepare(Mesh);
                    Mesh->SetRelativeTransform(Piece);
                    Mesh->RegisterComponent();
                }
            }
            Pieces += Instances.Num();
        }
    }

    auto* Sign = NewObject<UTextRenderComponent>(this);
    Sign->SetupAttachment(GetRootComponent());
    Sign->SetRelativeLocation(FVector(-1388, 0, 479));
    Sign->SetHorizontalAlignment(EHTA_Center);
    Sign->SetVerticalAlignment(EVRTA_TextCenter);
    Sign->SetWorldSize(70);
    Sign->SetTextRenderColor(FColor(255, 230, 146));
    Sign->SetText(NSLOCTEXT("BrokenHorizon", "WestBankCheckpoint", "WEST BANK   //   03"));
    Sign->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Sign->SetCanEverAffectNavigation(false);
    Sign->RegisterComponent();
    UE_LOG(LogTemp, Display, TEXT("BH_FIRST_LIGHT_BRIDGE center=%s pieces=%d deck_start=%.0f deck_end=%.0f"),
        *GetActorLocation().ToCompactString(), Pieces, BHBridge::DeckStart, BHBridge::DeckEnd);
}

void ABHFirstLightBridge::AddNavigationBounds()
{
    // First Light uses dynamic Recast. A runtime volume has no editor
    // brush, so give it a non-blocking box for its world bounds.
    FActorSpawnParameters Spawn;
    Spawn.Owner = this;
    Spawn.ObjectFlags |= RF_Transient;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    NavigationBounds = GetWorld()->SpawnActor<ANavMeshBoundsVolume>(
        GetActorLocation() + BHBridge::BoundsCenter, FRotator::ZeroRotator, Spawn);
    if (!IsValid(NavigationBounds)) { return; }

    auto* Box = NewObject<UBoxComponent>(NavigationBounds);
    Box->SetupAttachment(NavigationBounds->GetRootComponent());
    Box->SetMobility(EComponentMobility::Static);
    Box->InitBoxExtent(BHBridge::BoundsExtent);
    Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Box->SetCanEverAffectNavigation(false);
    Box->RegisterComponent();
    if (auto* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
    {
        Nav->OnNavigationBoundsUpdated(NavigationBounds);
    }
}

void ABHFirstLightBridge::NotifyActorBeginOverlap(AActor* OtherActor)
{
    Super::NotifyActorBeginOverlap(OtherActor);
    // The prototype map has a sun but no sky. Supply the background only
    // while the local player is at the crossing, respecting authored lighting.
    // A terminal debrief can restore a player here without a director.
    if (!Cast<ABHCharacter>(OtherActor) || !EnsureBuilt()) { return; }
    SetActorHiddenInGame(false);
    if (!DropHandler.IsValid())
    {
        DropHandler = GetWorld()->AddOnActorSpawnedHandler(
            FOnActorSpawned::FDelegate::CreateUObject(this, &ABHFirstLightBridge::OnActorSpawned));
    }
    if (!IsValid(Sky) && !TActorIterator<ASkyAtmosphere>(GetWorld()))
    {
        Sky = NewObject<USkyAtmosphereComponent>(this);
        Sky->SetupAttachment(GetRootComponent());
        Sky->RegisterComponent();
    }
    if (!IsValid(Haze) && !TActorIterator<AExponentialHeightFog>(GetWorld()))
    {
        Haze = NewObject<UExponentialHeightFogComponent>(this);
        Haze->SetupAttachment(GetRootComponent());
        Haze->SetFogDensity(0.032f);
        Haze->SetFogHeightFalloff(0.24f);
        Haze->SetStartDistance(800.0f);
        Haze->SetFogInscatteringColor(FLinearColor(0.25f, 0.34f, 0.41f));
        Haze->RegisterComponent();
    }
}

void ABHFirstLightBridge::OnActorSpawned(AActor* Actor)
{
    auto* Drop = Cast<ABHSupplyBase>(Actor);
    if (!IsValid(Drop) || !FBox::BuildAABB(GetActorLocation() + BHBridge::BoundsCenter,
            BHBridge::BoundsExtent).IsInsideOrOn(Drop->GetActorLocation())) { return; }

    // Soldiers finish deferred spawns after this callback. Wait until the
    // pickup knows its type, amount and final transform.
    GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateUObject(
        this, &ABHFirstLightBridge::PlaceSupply, TWeakObjectPtr<ABHSupplyBase>(Drop)));
}

void ABHFirstLightBridge::PlaceSupply(TWeakObjectPtr<ABHSupplyBase> Drop)
{
    if (!Drop.IsValid() || !Drop->IsRuntimeSupply() || Drop->IsConsumed()) { return; }
    const bool bAmmo = Drop->IsA<ABHAmmoSupply>();
    if (!bAmmo && !Drop->IsA<ABHMedicalSupply>()) { return; }
    auto* Mesh = Drop->FindComponentByClass<UStaticMeshComponent>();
    if (!IsValid(Mesh)) { return; }

    // Keep the existing interactable and one-use rules. Both kinds are
    // dropped at chest height by the AI. Separate them on the shared deck.
    FVector Ground = Drop->GetActorLocation();
    Ground.Z = GetActorLocation().Z;
    Ground.Y += bAmmo ? -21 : 21;
    Drop->SetActorLocation(Ground);
    Mesh->SetStaticMesh(Cube);
    Mesh->SetForceDisableNanite(true);
    Mesh->SetRelativeLocation(FVector(0, 0, 10));
    Mesh->SetRelativeScale3D(FVector(0.38, 0.30, 0.20));
    Mesh->SetMaterial(0, Materials[bAmmo ? BHBridge::Blue : BHBridge::Rust]);
    Mesh->SetCanEverAffectNavigation(false);

    const auto Mark = [this, Drop, bAmmo](FVector Location, FVector Size)
    {
        auto* Stripe = NewObject<UStaticMeshComponent>(Drop.Get());
        Stripe->SetupAttachment(Drop->GetRootComponent());
        Stripe->SetStaticMesh(Cube);
        Stripe->SetForceDisableNanite(true);
        Stripe->SetRelativeLocation(Location);
        Stripe->SetRelativeScale3D(Size / 100.0);
        Stripe->SetMaterial(0, Materials[bAmmo ? BHBridge::Yellow : BHBridge::Plaster]);
        Stripe->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Stripe->SetCanEverAffectNavigation(false);
        Stripe->RegisterComponent();
    };
    if (bAmmo)
    {
        for (double X : {-9.0, 0.0, 9.0}) { Mark({X, 0, 11}, {4, 31, 20}); }
    }
    else
    {
        Mark({0, 0, 20.4}, {24, 7, 1});
        Mark({0, 0, 20.5}, {7, 24, 1});
    }
}

void ABHFirstLightBridge::NotifyActorEndOverlap(AActor* OtherActor)
{
    Super::NotifyActorEndOverlap(OtherActor);
    if (!Cast<ABHCharacter>(OtherActor)) { return; }
    SetActorHiddenInGame(true);
    GetWorld()->RemoveOnActorSpawnedHandler(DropHandler);
    DropHandler.Reset();
    if (IsValid(Sky)) { Sky->DestroyComponent(); Sky = nullptr; }
    if (IsValid(Haze)) { Haze->DestroyComponent(); Haze = nullptr; }
}

void ABHFirstLightBridge::EndPlay(const EEndPlayReason::Type Reason)
{
    if (UWorld* World = GetWorld()) { World->RemoveOnActorSpawnedHandler(DropHandler); }
    if (Reason == EEndPlayReason::Destroyed && IsValid(NavigationBounds))
    {
        NavigationBounds->Destroy();
    }
    Super::EndPlay(Reason);
}
