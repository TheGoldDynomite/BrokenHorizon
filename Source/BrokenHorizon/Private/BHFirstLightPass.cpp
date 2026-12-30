#include "BHFirstLightPass.h"

#include "BHFirstLightLayout.h"
#include "BHOpenWorldOperationDirector.h"
#include "BHOperationSiteMarker.h"
#include "BHUserSettingsSubsystem.h"
#include "BHWarSubsystem.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace BHPass
{
const FVector FloorOffset(0, 0, 40);
const FVector Center(0, 1050, 350);
const FVector Extent(1650, 3520, 630);
const FVector RadioLocation(0, -170, 122);
}

ABHPassRadio::ABHPassRadio()
{
    Panel = CreateDefaultSubobject<UBoxComponent>(TEXT("RadioPanel"));
    SetRootComponent(Panel);
    Panel->InitBoxExtent(FVector(64, 42, 44));
    Panel->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Panel->SetCollisionResponseToAllChannels(ECR_Ignore);
    Panel->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    Panel->SetGenerateOverlapEvents(false);
    Panel->SetCanEverAffectNavigation(false);

    Indicator = CreateDefaultSubobject<UTextRenderComponent>(TEXT("SignalReady"));
    Indicator->SetupAttachment(Panel);
    Indicator->SetRelativeLocation(FVector(13, 37, 3));
    Indicator->SetRelativeRotation(FRotator(0, 90, 0));
    Indicator->SetVerticalAlignment(EVRTA_TextCenter);
    Indicator->SetHorizontalAlignment(EHTA_Center);
    Indicator->SetWorldSize(6.5f);
    Indicator->SetTextRenderColor(FColor(22, 35, 28));
    Indicator->SetText(NSLOCTEXT("BrokenHorizon", "PassRadioOn", "LINK READY"));
    Indicator->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Indicator->SetCanEverAffectNavigation(false);
}

FText ABHPassRadio::GetInteractionText_Implementation() const
{
    const auto* Director = Cast<ABHOpenWorldOperationDirector>(GetOwner());
    if (!IsValid(Director) || !Director->IsAwaitingPassSignal()) { return FText::GetEmpty(); }
    const auto* Settings = GetGameInstance() ? GetGameInstance()->GetSubsystem<UBHUserSettingsSubsystem>() : nullptr;
    return FText::Format(NSLOCTEXT("BrokenHorizon", "PassRadioUse", "[{0}] Transmit // North Pass secure"),
        FText::FromString(IsValid(Settings) ? Settings->GetInputBindingPrompt(TEXT("Interact")) : TEXT("F")));
}

void ABHPassRadio::Interact_Implementation(AActor* InteractingActor)
{
    auto* Director = Cast<ABHOpenWorldOperationDirector>(GetOwner());
    if (IsValid(Director)) { Director->TransmitPassSignal(*this, InteractingActor); }
}

ABHFirstLightPass::ABHFirstLightPass()
{
    // In full sun the pale rock cut washes out the road signs and sights.
    DaylightExposureBias = -0.95f;
    ConfigureArea(BHPass::Center, BHPass::Extent);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Tree(TEXT("/Engine/BasicShapes/Cone.Cone"));
    Cone = Tree.Object;
}

bool ABHFirstLightPass::Supports(const ABHOperationSiteMarker& Marker)
{
    const UWorld* World = Marker.GetWorld();
    return Marker.GetOperationSitePersistenceID() == TEXT("FirstLightDefenseA") &&
        Marker.GetOperationFamily() == TEXT("Defense") && Marker.GetOperationVariation() == TEXT("A_Hold") &&
        IsValid(World) && World->IsGameWorld() && World->GetNetMode() == NM_Standalone &&
        World->GetMapName().EndsWith(TEXT("L_FirstLight_Graybox"));
}

FVector ABHFirstLightPass::ObjectiveFor(const ABHOperationSiteMarker& Marker)
{
    // Keep the small authored Defense A pad, its cover and all six
    // garrison slots out of the new navigation island.
    return Marker.GetActorLocation() - FVector(8000, 0, 0);
}

bool ABHFirstLightPass::CanEnterSite() const
{
    const auto* Game = GetGameInstance();
    const auto* War = IsValid(Game) ? Game->GetSubsystem<UBHWarSubsystem>() : nullptr;
    if (!IsValid(War)) { return false; }
    if (War->HasCommittedOperation())
    {
        return War->GetCommittedOperationSectorID() == TEXT("NorthPass") &&
            War->GetCommittedOperationType() == EBHWarPriorityType::Attack;
    }
    // After transmission there is no director when the saved player reappears.
    const auto& Last = War->GetCampaignProgression().LastAfterAction;
    return Last.SectorID == TEXT("NorthPass") && Last.OperationType == EBHWarPriorityType::Attack;
}

bool ABHFirstLightPass::ContainsPosition(const FVector& Location, const FVector& Objective)
{
    return FBox::BuildAABB(Objective - BHPass::FloorOffset + BHPass::Center, BHPass::Extent)
        .IsInsideOrOn(Location);
}

ABHFirstLightPass* ABHFirstLightPass::PrepareForDeployment(UWorld* World, const FVector& Objective)
{
    if (!IsValid(World)) { return nullptr; }
    for (TActorIterator<ABHFirstLightPass> It(World); It; ++It)
    {
        if (It->GetActorLocation().Equals(Objective - BHPass::FloorOffset, 1.0) && It->EnsureBuilt())
        {
            return *It;
        }
    }
    return nullptr;
}

FVector ABHFirstLightPass::EnemyOffset(int32 Wave, int32 Index, int32 Attempt)
{
    // Keep the two exits of the rock cut open even for a larger garrison.
    static const FVector Guard[] = {
        {-360, 245, 65}, {360, 245, 65}, {-1090, -240, 65}, {1090, -240, 65},
        {0, -650, 65}, {-510, -580, 65}, {510, -580, 65}, {0, 515, 65}
    };
    const int32 Slot = FMath::Max(Index, 0) + FMath::Max(Attempt, 0);
    if (Wave <= 1) { return Guard[Slot % UE_ARRAY_COUNT(Guard)]; }
    const double Side = Index % 2 ? 1.0 : -1.0;
    const int32 Row = (FMath::Max(Index, 0) / 2 + FMath::Max(Attempt, 0)) % 6;
    return FVector(Side * (950 + (Row % 2) * 235), -1800 - (Row / 2) * 205, 65);
}

FVector ABHFirstLightPass::PatrolOffset(int32 Index)
{
    static const FVector Points[] = {
        {0, 300, 0}, {-880, 430, 0}, {880, 430, 0},
        {930, -940, 0}, {-930, -940, 0}, {0, -665, 0}
    };
    return Points[FMath::Max(0, Index) % UE_ARRAY_COUNT(Points)];
}

ABHSectorResupplyStation* ABHFirstLightPass::CreateStagingStation(
    ABHOpenWorldOperationDirector& Director, FName Source)
{
    return CreatePreparationStation(Director, Source, FVector(-161, ApproachDistance - 156, 48), FRotator(0, -90, 0));
}

ABHPassRadio* ABHFirstLightPass::CreateRadio(ABHOpenWorldOperationDirector& Director)
{
    FActorSpawnParameters Spawn;
    Spawn.Owner = &Director;
    Spawn.ObjectFlags |= RF_Transient;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    return GetWorld()->SpawnActor<ABHPassRadio>(GetActorLocation() + BHPass::RadioLocation,
        FRotator::ZeroRotator, Spawn);
}

namespace BHPass
{
using namespace BHFirstLight;

struct FPassLayout final : FLayout
{
    void BuildRoad()
    {
        Box(Road, {0, 1050, -24}, {3280, 7000, 48});
        for (double Side : {-1.0, 1.0})
        {
            Box(Concrete, {Side * 1520, 1050, 160}, {130, 6950, 320});
            Box(Steel, {Side * 1510, 1050, 308}, {146, 6950, 35}, false);
            Box(Plaster, {Side * 1220, 1050, 0.4}, {12, 6900, 0.6}, false);
            Box(Yellow, {Side * 13, 2380, 0.5}, {7, 4000, 0.6}, false);
            for (double Y = -2180; Y <= 4380; Y += 415)
            {
                Box(Steel, {Side * 1448, Y, 153}, {26, 40, 304}, false);
                Box(Yellow, {Side * 1432, Y, 128}, {10, 45, 20}, false);
                Box(Plaster, {Side * 700, Y, 0.5}, {10, 175, 0.7}, false);
            }
            for (double Y : {2500.0, 4020.0})
            {
                Box(Rust, {Side * 1335, Y, 72}, {35, 28, 144});
                Box(Plaster, {Side * 1335, Y, 95}, {37, 29, 18}, false);
            }
            // The booths protected the centre but left a straight firing
            // lane from the sentries to both sides of the insertion.
            // Stagger the screens so each shoulder has a position to
            // recover, then a 3.5 m gap around its outside edge.
            const double ScreenX = Side * 795;
            Box(Olive, {ScreenX, 2320, 91}, {610, 74, 182});
            Box(Concrete, {ScreenX, 2320, 24}, {618, 99, 48}, false);
            Box(Steel, {ScreenX, 2320, 177}, {617, 85, 15}, false);
            for (double Offset : {-282.0, -141.0, 0.0, 141.0, 282.0})
            {
                Box(Steel, {ScreenX + Offset, 2320, 103}, {11, 84, 143}, false);
                Box(Yellow, {ScreenX + Offset, 2320, 135}, {13, 88, 36}, false);
            }
            // Break the sentry sight line onto the outside of the bend.
            // Leave the 3.46 m lane between the stack and the booth open.
            const double StackX = Side * 1220;
            Box(Blue, {StackX, 1030, 105}, {420, 140, 210});
            for (double Z : {7.0, 105.0, 203.0})
            {
                Box(Steel, {StackX, 1030, Z}, {426, 146, 14}, false);
            }
            for (double Offset : {-190.0, 0.0, 190.0})
            {
                Box(Steel, {StackX + Offset, 1030, 105}, {14, 147, 210}, false);
                Box(Yellow, {StackX + Offset, 1030, 158}, {15, 149, 29}, false);
            }
            Box(Concrete, {Side * 1210, 100, 44}, {320, 69, 88});
            Box(Yellow, {Side * 1210, 100, 80}, {324, 73, 9}, false);
            Box(Plaster, {Side * 607, 2150, 0.6}, {1200, 21, 0.7}, false);
        }
        // Approach cover with a clear shoulder either side.
        Barrier(3080, 968, 163);
        Barrier(938, 414, 97);
        Barrier(-1040, 585, 146);
        for (double Y : {-2310.0, 4440.0})
        {
            Box(Concrete, {0, Y, 130}, {3160, 95, 260});
            Box(Steel, {0, Y, 264}, {3160, 105, 30}, false);
        }
        for (double X = -1010; X <= 1010; X += 145)
        {
            Box(Plaster, {X, 730, 0.5}, {76, 245, 0.6}, false);
        }
    }

    void Barrier(double Y, double Width, double Height)
    {
        Box(Concrete, {0, Y, Height / 2}, {Width, 74, Height});
        Box(Steel, {0, Y, 12}, {Width + 6, 92, 24}, false);
        Box(Yellow, {0, Y, Height - 20}, {Width + 2, 77, 22}, false);
        for (double X = -Width / 2 + 28; X < Width / 2 - 15; X += 55)
        {
            Box(Steel, {X, Y, Height - 20}, {24, 79, 23}, false, FRotator(-26, 0, 0));
        }
    }

    void Booth(double Side)
    {
        const double X = Side * 515;
        Box(Olive, {X, 1480, 127}, {298, 430, 254});
        Box(Concrete, {X, 1480, 18}, {310, 440, 36}, false);
        Box(Steel, {X, 1480, 173}, {304, 436, 106}, false);
        for (double Edge : {-1.0, 1.0})
        {
            Box(Plaster, {X + Edge * 134, 1480, 175}, {17, 442, 112}, false);
            Box(Plaster, {X, 1480 + Edge * 206, 175}, {312, 15, 112}, false);
            Box(Plaster, {X + Edge * 152, 1480, 175}, {8, 16, 110}, false);
        }
        Box(Plaster, {X, 1480, 114}, {319, 444, 10}, false);
        Box(Rust, {X, 1480, 268}, {352, 528, 31}, false);
        Box(Steel, {X, 1480, 285}, {360, 534, 11}, false);
        Box(Blue, {X, 1700, 70}, {180, 18, 58}, false);
        Box(Yellow, {X, 1732, 244}, {90, 28, 16}, false);
        Box(Steel, {X, 1920, 59}, {62, 62, 118});
        Box(Yellow, {X, 1920, 100}, {65, 66, 24}, false);
        // Raised arms leave the customs gate open to the squad.
        const FVector Base(X, 1920, 126);
        const FVector Tip(X - Side * 100, 1920, 420);
        Beam(Plaster, Base, Tip, 17);
        for (double T = 0.1; T < 0.96; T += 0.19)
        {
            Beam(Rust, FMath::Lerp(Base, Tip, T), FMath::Lerp(Base, Tip, T + 0.09), 18);
        }
    }

    void Gantry()
    {
        for (double X : {-515.0, 515.0})
        {
            Box(Steel, {X, 1480, 434}, {26, 32, 315}, false);
            const double Sign = FMath::Sign(X);
            Beam(Steel, {X, 1480, 336}, {X - 127 * Sign, 1480, 450}, 16);
        }
        for (double Z : {451.0, 569.0})
        {
            Box(Steel, {0, 1480, Z}, {1140, 48, 25}, false);
        }
        Box(Plaster, {0, 1510, 510}, {875, 21, 153}, false);
        Box(Steel, {0, 1525, 510}, {856, 14, 134}, false);
        Box(Steel, {0, 1570, 592}, {896, 167, 12}, false);
        Box(Yellow, {0, 1517, 398}, {350, 34, 56}, false);
    }

    void SignalPost()
    {
        const FVector P = RadioLocation;
        Box(Olive, {0, P.Y, 46}, {155, 84, 92});
        Box(Concrete, {0, P.Y, 93}, {165, 86, 10}, false);
        Box(Blue, P, {106, 56, 49}, false);
        Box(Steel, P + FVector(0, 29, 0), {99, 6, 41}, false);
        Box(Yellow, P + FVector(13, 34, 3), {45, 4, 15}, false);
        for (double X : {-38.0, -23.0, -8.0})
        {
            Box(Plaster, P + FVector(X, 34, -6), {8, 9, 10}, false);
        }
        Beam(Steel, P + FVector(-44, -10, 16), P + FVector(-48, -12, 108), 3);
        Box(Blue, {0, P.Y, 54}, {145, 90, 40}, false);
        // A red and white lattice mast marks the objective from either flank.
        for (int32 Level = 0; Level < 9; ++Level)
        {
            const double Z = Level * 178.0;
            const double W = 98.0 - 7.0 * Level;
            const auto Paint = Level % 2 ? Plaster : Rust;
            for (double Side : {-1.0, 1.0})
            {
                const FVector Base(W * Side, -440, Z);
                Beam(Paint, Base, {(W - 7) * Side, -440, Z + 178}, 15);
                Beam(Paint, Base, {-(W - 7) * Side, -440, Z + 178}, 8);
                Beam(Paint, Base, {0, -540, Z + 178}, 9);
            }
            Beam(Paint, {0, -540, Z}, {0, -540, Z + 178}, 14);
            Box(Paint, {0, -440, Z + 178}, {2 * W, 22, 14}, false);
        }
        Box(Concrete, {0, -490, 49}, {254, 172, 98});
        Box(Steel, {0, -470, 1620}, {250, 180, 34}, false);
        for (double X : {-90.0, 0.0, 90.0})
        {
            Box(Plaster, {X, -470, 1720}, {24, 44, 196}, false);
        }
    }
};
}

void ABHFirstLightPass::AddPines()
{
    if (!IsValid(Cone)) { return; }
    // Outside the retaining walls, the trees are scenery only.
    FRandomStream Forest(921);
    for (int32 Index = 0; Index < 52; ++Index)
    {
        const double Side = Index % 2 ? -1.0 : 1.0;
        const double X = Index < 34 ? Side * Forest.FRandRange(1670, 2100) : Forest.FRandRange(-1900, 1900);
        const double Y = Index < 34 ? Forest.FRandRange(-2430, 4620) : (Side < 0 ? -2700.0 : 4810.0);
        const double H = Forest.FRandRange(590, 1440);
        for (double Tier : {0.0, 0.24, 0.48})
        {
            auto* Tree = NewObject<UStaticMeshComponent>(this);
            Tree->SetupAttachment(GetRootComponent());
            Tree->SetMobility(EComponentMobility::Static);
            Tree->SetStaticMesh(Cone);
            Tree->SetForceDisableNanite(true);
            Tree->SetMaterial(0, GetSurfaceMaterial(BHFirstLight::Olive));
            Tree->SetRelativeLocation({X, Y, 190 + H * (Tier + 0.27)});
            const double Radius = H * (0.36 - Tier * 0.34) / 100.0;
            Tree->SetRelativeScale3D({Radius, Radius, H * 0.0057});
            Tree->SetCanEverAffectNavigation(false);
            Tree->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Tree->RegisterComponent();
        }
    }
}

void ABHFirstLightPass::AddLamp(const FVector& Position, FLinearColor Color, float Radius)
{
    auto* Light = NewObject<UPointLightComponent>(this);
    Light->SetupAttachment(GetRootComponent());
    Light->SetRelativeLocation(Position);
    Light->SetMobility(EComponentMobility::Movable);
    Light->SetLightColor(Color);
    Light->SetIntensity(11500.0f);
    Light->SetSourceRadius(24);
    Light->SetAttenuationRadius(Radius);
    Light->SetCastShadows(false);
    Light->RegisterComponent();
}

void ABHFirstLightPass::BuildSite()
{
    using namespace BHFirstLight;
    BHPass::FPassLayout Layout;
    Layout.BuildRoad();
    Layout.Gantry();
    Layout.SignalPost();
    const FRotator Inbound(0, 90, 0);
    const FLinearColor Warm(1, 0.54f, 0.23f), Cold(0.62f, 0.81f, 1);
    FRandomStream Ridge(6311);
    for (double Side : {-1.0, 1.0})
    {
        Layout.Booth(Side);
        AddSign({Side * 515, 1711, 70}, Inbound, 38, Side < 0
            ? NSLOCTEXT("BrokenHorizon", "PassWest", "01")
            : NSLOCTEXT("BrokenHorizon", "PassEast", "02"));
        AddLamp({Side * 515, 1805, 236}, Warm, 920);
        AddLamp({Side * 415, 1670, 610}, Cold, 575);
        AddSign({Side * 795, 2363, 101}, Inbound, 47, Side < 0
            ? NSLOCTEXT("BrokenHorizon", "PassLaneOne", "<    LANE 01")
            : NSLOCTEXT("BrokenHorizon", "PassLaneTwo", "LANE 02    >"));
        for (double Y : {-1370.0, 3210.0})
        {
            Layout.Box(Steel, {Side * 1350, Y, 290}, {24, 24, 580});
            Layout.Beam(Steel, {Side * 1350, Y, 538}, {Side * 1070, Y, 625}, 18);
            Layout.Box(Yellow, {Side * 1060, Y, 621}, {105, 61, 16}, false);
            AddLamp({Side * 1060, Y, 575}, Cold, 1570);
        }
        // Jagged silhouettes beyond the wall. No collision or navigation
        // is needed outside the road and the checkpoint.
        for (double Y = -2700; Y < 5300; Y += 515)
        {
            const double Height = Ridge.FRandRange(720, 1800);
            const FRotator Tilt(Ridge.FRandRange(-21, 21), Ridge.FRandRange(-15, 15), Ridge.FRandRange(-18, 18));
            Layout.Box(Concrete, {Side * 2840, Y, Height * 0.37}, {1440, 1550, Height}, false, Tilt);
            Layout.Box(Steel, {Side * 3480, Y, Height * 0.61}, {1590, 1770, Height * 1.49}, false, Tilt);
        }
        for (double X = -3500; X <= 3500; X += 740)
        {
            const double Y = (Side < 0 ? -5170.0 : 7200.0) + Ridge.FRandRange(-640, 640);
            const double Height = Ridge.FRandRange(1820, 3540);
            const FRotator Tilt(Ridge.FRandRange(-67, -21), Ridge.FRandRange(-32, 32), Ridge.FRandRange(-19, 19));
            Layout.Box(Steel, {X, Y, 0}, {Height * 1.3, 1950, Height}, false, Tilt);
            Layout.Box(Plaster, {X, Y, 118}, {Height * 1.28, 1880, Height}, false, Tilt);
        }
    }
    AddLamp({128, 44, 370}, Warm, 865);
    AddLamp({0, 2965, 195}, Warm, 625);
    AddSign({0, 1535, 514}, Inbound, 97, NSLOCTEXT("BrokenHorizon", "PassName", "NORTH PASS"));
    AddSign({0, 1539, 399}, Inbound, 42, NSLOCTEXT("BrokenHorizon", "PassCustoms", "CUSTOMS"), FColor(28, 33, 38));
    AddSign({0, -123, 54}, Inbound, 22, NSLOCTEXT("BrokenHorizon", "PassDesk", "RADIO"));
    AddSign({-256, 3122, 84}, Inbound, 62, NSLOCTEXT("BrokenHorizon", "PassWestArrow", "<<<"));
    AddSign({256, 3122, 84}, Inbound, 62, NSLOCTEXT("BrokenHorizon", "PassEastArrow", ">>>"));
    const int32 Pieces = BuildGeometry(Layout);
    AddPines();
    UE_LOG(LogTemp, Display, TEXT("BH_PASS_SITE pieces=%d location=%s"), Pieces, *GetActorLocation().ToCompactString());
}
