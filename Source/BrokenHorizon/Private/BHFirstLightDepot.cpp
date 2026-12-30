#include "BHFirstLightDepot.h"

#include "BHFirstLightLayout.h"
#include "BHOpenWorldOperationDirector.h"
#include "BHOperationSiteMarker.h"
#include "BHWarSubsystem.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "UObject/ConstructorHelpers.h"

namespace BHDepot
{
using namespace BHFirstLight;
const FVector BoundsCenter(0, 775, 160);
const FVector BoundsExtent(1980, 3330, 420);
const FVector FloorOffset(0, 0, 40);

struct FYardLayout : FLayout
{
    void BuildHardstand()
    {
        Box(Concrete, {0, 775, -80}, {3860, 6550, 160});
        Box(Road, {0, 1460, 0.2}, {2150, 4900, 0.4}, false);
        for (double X : {-1910.0, 1910.0})
        {
            Box(Steel, {X, 775, 171}, {54, 6550, 342});
            Box(Blue, {X, 775, 342}, {60, 6560, 17}, false);
            for (double Y = -2395; Y < 4000; Y += 365)
            {
                Box(Concrete, {X * 0.98, Y, 175}, {27, 42, 350}, false);
                Box(Yellow, {X * 0.97, Y, 114}, {32, 45, 13}, false);
            }
        }
        for (double Y : {-2470.0, 4010.0})
        {
            Box(Concrete, {0, Y, 184}, {3860, 58, 368});
            Box(Olive, {0, Y, 369}, {3870, 68, 19}, false);
        }
        for (double Side : {-1.0, 1.0})
        {
            for (double X : {540.0, 1010.0})
            {
                for (double Y = 340; Y < 3700; Y += 305)
                {
                    Box(Plaster, {Side * X, Y, 0.8}, {8, 156, 0.7}, false);
                }
            }
            // Forklift crossing and marked limits of the loading apron.
            Box(Yellow, {Side * 615, 0, 0.9}, {13, 886, 1}, false);
            Box(Yellow, {Side * 449, 437, 0.9}, {342, 13, 1}, false);
            for (double X = 230; X < 990; X += 88)
            {
                Box(Plaster, {Side * X, 812, 1}, {35, 220, 1}, false);
            }
        }
        // The left route follows a recessed rail spur beside the containers.
        for (double Y = -2200; Y < 3800; Y += 112)
        {
            Box(Steel, {-1465, Y, 1.1}, {280, 30, 1.4}, false);
        }
        for (double X : {-1537.0, -1393.0})
        {
            Box(Concrete, {X, 800, 2.5}, {13, 6100, 4}, false);
        }
        Container(-1410, 1620, Rust);
        Container(-1440, -885, Blue);
        Container(1430, 2300, Blue);
        Container(1450, 730, Olive);
        // Protect the entry while keeping a ground path on either side.
        Box(Blue, {0, 2650, 103}, {760, 94, 206});
        for (double X : {-390.0, 390.0})
        {
            Box(Steel, {X, 2650, 194}, {32, 111, 388});
            Box(Yellow, {X, 2650, 106}, {36, 116, 25}, false);
            Box(Plaster, {X, 2650, 308}, {40, 116, 11}, false);
        }
        // Mount directions above the initial supply prompt and leave an
        // opening over the blast wall for a view of the yard.
        Box(Steel, {0, 2701, 327}, {754, 13, 105}, false);
        Box(Yellow, {0, 2707, 274}, {754, 12, 6}, false);
        Box(Steel, {0, 2650, 385}, {810, 114, 18}, false);
        Box(Concrete, {0, 2650, 205}, {763, 104, 12}, false);
        // Returning defenders see the reverse side of the gate. The
        // overhead signs leave both access lanes clear for the assault.
        Box(Steel, {0, 2610, 325}, {770, 24, 108}, false);
        for (double Side : {-1.0, 1.0})
        {
            Box(Steel, {Side * 751, 2645, 389}, {808, 37, 24}, false);
            Box(Blue, {Side * 761, 2645, 325}, {618, 31, 107}, false);
            Box(Yellow, {Side * 761, 2645, 271}, {618, 37, 7}, false);
            Box(Steel, {Side * 761, 2591, 399}, {146, 143, 13}, false);
            Box(Plaster, {Side * 761, 2535, 390}, {126, 26, 10}, false);
        }
        for (double X = -325; X < 360; X += 65)
        {
            Box(Olive, {X, 2699, 89}, {15, 8, 178}, false);
        }
        for (double Side : {-1.0, 1.0})
        {
            const FVector Tip(341 * Side, 2714, 327);
            Beam(Yellow, Tip, {310 * Side, 2714, 352}, 6);
            Beam(Yellow, Tip, {310 * Side, 2714, 302}, 6);
            Beam(Yellow, Tip, {291 * Side, 2714, 327}, 6);
            Box(Steel, {Side * 281, 2800, 385}, {19, 229, 14}, false);
            Box(Plaster, {Side * 281, 2900, 371}, {56, 32, 17}, false);
        }
        // Waist-high cover along the exposed approaches. Keep the two
        // paths at X = +/-760 clear of geometry and projections.
        for (double Side : {-1.0, 1.0})
        {
            const double Y = Side < 0 ? 1900 : 1310;
            Box(Concrete, {Side * 350, Y, 57}, {382, 73, 114});
            Box(Yellow, {Side * 350, Y, 105}, {386, 76, 13}, false);
            for (double Band = -155; Band < 177; Band += 62)
            {
                Box(Steel, {Side * 350 + Band, Y, 105}, {26, 78, 14}, false, FRotator(25, 0, 0));
            }
            Box(Olive, {Side * 1020, -1335, 93}, {284, 228, 186});
            Box(Steel, {Side * 1020, -1335, 92}, {288, 232, 12}, false);
            Box(Yellow, {Side * 1020, -1335, 154}, {289, 231, 10}, false);
        }
        Box(Olive, {0, 1650, 86}, {240, 190, 172});
        Box(Steel, {0, 1650, 84}, {244, 194, 14}, false);
    }

    void BuildWarehouse()
    {
        // Finish the existing Eastern Depot kit. Its center is ten metres
        // behind the capture point. Keep both rear alleys continuous.
        Box(Concrete, {0, -1000, 215}, {1550, 994, 430});
        Box(Blue, {0, -1000, 461}, {1660, 1080, 64}, false);
        Box(Steel, {0, -1000, 508}, {1680, 1100, 33}, false);
        Box(Olive, {0, -965, 630}, {960, 630, 218}, false);
        Box(Steel, {0, -965, 748}, {1000, 665, 27}, false);
        for (double X = -380; X <= 380; X += 95)
        {
            Box(Blue, {X, -645, 652}, {72, 26, 91}, false);
            Box(Yellow, {X, -631, 681}, {64, 8, 12}, false);
        }
        for (double X : {-515.0, 0.0, 515.0})
        {
            Box(Steel, {X, -485, 159}, {386, 48, 318}, false);
            for (int Slat = 0; Slat < 10; ++Slat)
            {
                Box(Blue, {X, -456, 28.0 + Slat * 27}, {332, 16, 22}, false);
            }
            for (double Edge : {-192.0, 192.0})
            {
                Box(Yellow, {X + Edge, -449, 81}, {22, 34, 162}, false);
                Box(Steel, {X + Edge, -449, 74}, {24, 38, 31}, false);
            }
            Box(Yellow, {X, -439, 293}, {358, 24, 18}, false);
        }
        Box(Steel, {0, -398, 386}, {1640, 282, 38}, false);
        Box(Olive, {0, -270, 455}, {1590, 22, 132}, false);
        Box(Yellow, {0, -255, 398}, {1580, 12, 10}, false);
        // Rail-mounted crane, high enough for a clear sightline to the bays.
        for (double X : {-1730.0, 1730.0})
        {
            Box(Rust, {X, 180, 545}, {78, 94, 1090});
            Box(Steel, {X, 180, 88}, {177, 191, 176});
            Box(Yellow, {X, 180, 188}, {151, 159, 24}, false);
            Beam(Rust, {X, 180, 610}, {X * 0.66, 180, 949}, 53);
        }
        for (int Row : {945, 1110})
        {
            Box(Rust, {0, 180, double(Row)}, {3670, 112, 71}, false);
        }
        for (double X = -1740; X < 1670; X += 230)
        {
            Beam(Steel, {X, 180, 960}, {X + 115, 180, 1106}, 22);
            Beam(Steel, {X + 115, 180, 1106}, {X + 230, 180, 960}, 22);
        }
        Box(Yellow, {-947, 180, 925}, {278, 206, 66}, false);
        for (double X : {-988.0, -906.0})
        {
            Box(Steel, {X, 180, 745}, {8, 8, 357}, false);
        }
        Box(Yellow, {-947, 180, 570}, {127, 86, 93}, false);
        for (double X : {-3500.0, 3500.0})
        {
            for (int I = 0; I < 6; ++I)
            {
                const double Y = -2350.0 + 1350.0 * I;
                const double Z = 625.0 + (I % 3) * 196;
                Box(Steel, {X, Y, Z * 0.5}, {1210, 1300, Z}, false);
                Box(Olive, {X, Y, Z}, {1250, 1330, 31}, false);
            }
        }
    }
};
}

ABHFirstLightDepot::ABHFirstLightDepot()
{
    ConfigureArea(BHDepot::BoundsCenter, BHDepot::BoundsExtent);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> TankMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    Cylinder = TankMesh.Object;
}

bool ABHFirstLightDepot::Supports(const ABHOperationSiteMarker& Marker)
{
    const UWorld* World = Marker.GetWorld();
    return Marker.GetOperationSitePersistenceID() == TEXT("FirstLightRaidA") &&
        Marker.GetOperationFamily() == TEXT("Raid") && Marker.GetOperationVariation() == TEXT("A_Clean") &&
        IsValid(World) && World->IsGameWorld() && World->GetNetMode() == NM_Standalone &&
        World->GetMapName().EndsWith(TEXT("L_FirstLight_Graybox"));
}

bool ABHFirstLightDepot::CanEnterSite() const
{
    const auto* Game = GetGameInstance();
    const auto* War = IsValid(Game) ? Game->GetSubsystem<UBHWarSubsystem>() : nullptr;
    if (!IsValid(War)) { return false; }
    // Restoring a terminal report has no active director to request the floor.
    const auto& Last = War->GetCampaignProgression().LastAfterAction;
    const bool bActive = War->HasCommittedOperation();
    const auto Sector = bActive ? War->GetCommittedOperationSectorID() : Last.SectorID;
    const auto Type = bActive ? War->GetCommittedOperationType() : Last.OperationType;
    return Sector == TEXT("EasternDepot") &&
        (Type == EBHWarPriorityType::Attack || Type == EBHWarPriorityType::Defend);
}

FVector ABHFirstLightDepot::ObjectiveFor(const ABHOperationSiteMarker& Marker)
{
    return Marker.GetActorLocation() + FVector(0, 1000, 0);
}

bool ABHFirstLightDepot::ContainsPosition(const FVector& Location, const FVector& Objective)
{
    return FBox::BuildAABB(Objective - BHDepot::FloorOffset + BHDepot::BoundsCenter,
        BHDepot::BoundsExtent).IsInsideOrOn(Location);
}

ABHFirstLightDepot* ABHFirstLightDepot::PrepareForDeployment(UWorld* World, const FVector& Objective)
{
    if (!IsValid(World)) { return nullptr; }
    for (TActorIterator<ABHFirstLightDepot> It(World); It; ++It)
    {
        if (It->GetActorLocation().Equals(Objective - BHDepot::FloorOffset, 1.0) && It->EnsureBuilt())
        {
            return *It;
        }
    }
    return nullptr;
}

FVector ABHFirstLightDepot::EnemyOffset(int32 Wave, int32 Index, int32 Attempt)
{
    static const FVector Guard[] = {
        {-320, 205, 65}, {320, 205, 65}, {-1120, -260, 65}, {1120, -260, 65},
        {-1400, 305, 65}, {1400, 305, 65}
    };
    static const FVector Rear[] = {
        {-1260, -1770, 65}, {-1030, -1970, 65}, {-1450, -1990, 65},
        {1260, -1770, 65}, {1030, -1970, 65}, {1450, -1990, 65}
    };
    const int32 Slot = FMath::Max(Index, 0) + FMath::Max(Attempt, 0);
    return Wave <= 1 ? Guard[Slot % UE_ARRAY_COUNT(Guard)] :
        Rear[(Slot + (Wave % 2 == 0 ? 0 : 3)) % UE_ARRAY_COUNT(Rear)];
}

FVector ABHFirstLightDepot::CounterattackOffset(int32 Wave, int32 Index, int32 Attempt)
{
    // Spawn on the far side of the gate or warehouse. Stay in the
    // announced lane on a retry, even if another soldier blocks a slot.
    const int32 Unit = FMath::Max(0, Index);
    const bool bSplit = Wave >= 3;
    const double Side = (bSplit ? Unit % 2 == 0 : Wave <= 1) ? 1.0 : -1.0;
    const int32 Slot = (bSplit ? Unit / 2 : Unit) + FMath::Max(0, Attempt);
    static const FVector Gate[] = {
        {760, 3100, 65}, {1020, 3300, 65}, {560, 3500, 65},
        {960, 3660, 65}, {1150, 3040, 65}, {570, 3240, 65}
    };
    static const FVector Rear[] = {
        {1250, -1790, 65}, {1030, -1980, 65}, {1440, -2130, 65},
        {820, -1730, 65}, {710, -2100, 65}, {1600, -1770, 65}
    };
    FVector Offset = Wave == 3 ? Rear[Slot % UE_ARRAY_COUNT(Rear)] : Gate[Slot % UE_ARRAY_COUNT(Gate)];
    Offset.X *= Side;
    return Offset;
}

FVector ABHFirstLightDepot::PatrolOffset(int32 Index)
{
    static const FVector Corners[] = {
        {0, 0, 50}, {-1150, 350, 50}, {1150, 350, 50}, {-845, 1010, 50}, {845, 1010, 50}
    };
    return Corners[FMath::Max(0, Index) % UE_ARRAY_COUNT(Corners)];
}

ABHSectorResupplyStation* ABHFirstLightDepot::CreateStagingStation(
    ABHOpenWorldOperationDirector& Director, FName StagingSector)
{
    if (Director.IsDefendingCapturedDepot())
    {
        return CreatePreparationStation(Director, TEXT("EasternDepot"), FVector(161, -104, 48), FRotator(0, 90, 0));
    }
    if (!Director.IsDepotAssault()) { return nullptr; }
    return CreatePreparationStation(Director, StagingSector, FVector(-161, 3044, 48), FRotator(0, -90, 0));
}

void ABHFirstLightDepot::AddLamp(const FVector& Position, bool bWarm)
{
    auto* Lamp = NewObject<UPointLightComponent>(this);
    Lamp->SetupAttachment(GetRootComponent());
    Lamp->SetMobility(EComponentMobility::Movable);
    Lamp->SetRelativeLocation(Position);
    Lamp->SetLightColor(bWarm ? FLinearColor(1.0f, 0.51f, 0.20f) : FLinearColor(0.70f, 0.87f, 1.0f));
    Lamp->SetCastShadows(false);
    Lamp->SetAttenuationRadius(1130);
    Lamp->SetSourceRadius(30);
    Lamp->SetIntensity(46500.0f);
    Lamp->RegisterComponent();
}

void ABHFirstLightDepot::AddFuelTanks()
{
    if (!IsValid(Cylinder)) { return; }
    for (int32 Index = 0; Index < 5; ++Index)
    {
        const double X = -1980.0 + Index * 995.0;
        const double Height = Index < 3 ? 1590.0 : 1220.0;
        const auto AddPart = [this, X](double Z, double Diameter, double Length, BHFirstLight::ESurface Surface)
        {
            auto* Mesh = NewObject<UStaticMeshComponent>(this);
            Mesh->SetupAttachment(GetRootComponent());
            Mesh->SetMobility(EComponentMobility::Static);
            Mesh->SetStaticMesh(Cylinder);
            Mesh->SetForceDisableNanite(true);
            Mesh->SetMaterial(0, GetSurfaceMaterial(Surface));
            Mesh->SetRelativeLocation(FVector(X, -3540, Z));
            Mesh->SetRelativeScale3D(FVector(Diameter, Diameter, Length) / 100.0);
            Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Mesh->SetCanEverAffectNavigation(false);
            Mesh->RegisterComponent();
        };
        AddPart(Height * 0.5, 899, Height, BHFirstLight::Concrete);
        AddPart(Height, 916, 41, BHFirstLight::Steel);
        AddPart(Height - 171, 908, 132, BHFirstLight::Rust);
        AddPart(Height - 281, 911, 25, BHFirstLight::Rust);
    }
}

void ABHFirstLightDepot::BuildSite()
{
    BHDepot::FYardLayout Layout;
    Layout.BuildHardstand();
    Layout.BuildWarehouse();
    for (double Side : {-1.0, 1.0})
    {
        for (double Y : {1090.0, 3090.0})
        {
            const double X = Side * 1790;
            Layout.Box(BHFirstLight::Steel, {X, Y, 377}, {25, 25, 754});
            Layout.Box(BHFirstLight::Steel, {X - Side * 160, Y, 750}, {362, 32, 26}, false);
            Layout.Box(BHFirstLight::Yellow, {X - Side * 314, Y, 724}, {85, 144, 35}, false);
            AddLamp({X - Side * 314, Y, 685}, Y < 2000);
        }
        AddLamp({Side * 547, -120, 342}, true);
        AddLamp({Side * 281, 2900, 355}, false);
        AddLamp({Side * 761, 2490, 378}, false);
        AddLamp({Side * 1200, -1090, 397}, true);
    }
    const int32 Pieces = BuildGeometry(Layout);
    AddFuelTanks();
    const FRotator Outward(0, 90, 0);
    const FRotator Inward(0, -90, 0);
    AddSign({0, 2594, 325}, Inward, 78, NSLOCTEXT("BrokenHorizon", "DepotSouthSign", "SOUTH GATE"));
    AddSign({761, 2624, 325}, Inward, 76, NSLOCTEXT("BrokenHorizon", "DepotFreightSign", "FREIGHT"));
    AddSign({-761, 2624, 325}, Inward, 76, NSLOCTEXT("BrokenHorizon", "DepotRailSign", "RAIL SPUR"));
    AddSign({0, 2711, 349}, Outward, 41,
        NSLOCTEXT("BrokenHorizon", "DepotGateSign", "EASTERN LOGISTICS"));
    AddSign({0, 2711, 303}, Outward, 27,
        NSLOCTEXT("BrokenHorizon", "DepotRouteSign", "RAIL SPUR      //      FREIGHT LANE"), FColor(221, 239, 249));
    AddSign({0, -242, 461}, Outward, 75,
        NSLOCTEXT("BrokenHorizon", "DepotApronSign", "DEPOT   //   RECEIVING"));
    for (int32 Bay = 0; Bay < 3; ++Bay)
    {
        AddSign({(Bay - 1) * 515.0, -425, 192}, Outward, 89,
            FText::FromString(FString::Printf(TEXT("0%d"), Bay + 1)));
    }
    // The raid markers would otherwise show through the warehouse.
    for (TActorIterator<ABHOperationSiteMarker> It(GetWorld()); It; ++It)
    {
        if (It->GetOperationFamily() == TEXT("Raid") &&
            ContainsPosition(It->GetActorLocation(), GetActorLocation() + BHDepot::FloorOffset))
        {
            if (auto* Label = It->FindComponentByClass<UTextRenderComponent>()) { Label->SetHiddenInGame(true); }
        }
    }
    UE_LOG(LogTemp, Display, TEXT("BH_FIRST_LIGHT_DEPOT center=%s pieces=%d"),
        *GetActorLocation().ToCompactString(), Pieces);
}
