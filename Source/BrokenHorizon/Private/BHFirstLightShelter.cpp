#include "BHFirstLightShelter.h"

#include "BHCharacter.h"
#include "BHFirstLightLayout.h"
#include "BHSessionSubsystem.h"
#include "BHWarSubsystem.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Controller.h"
#include "Misc/App.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
double BayCenter(bool bLeft)
{
    return bLeft ? -293.0 : 346.0;
}
}

ABHFirstLightShelter::ABHFirstLightShelter()
{
    DaylightExposureBias = -0.85f;
    static ConstructorHelpers::FObjectFinder<USkeletalMesh> Mesh(
        TEXT("/Game/BrokenHorizon/Presentation/Characters/SKM_FirstLight_EnemyPlaceholder.SKM_FirstLight_EnemyPlaceholder"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> Idle(
        TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle.MM_Idle"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Shell(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    Operative = Mesh.Object;
    Resting = Idle.Object;
    Helmet = Shell.Object;
}

bool ABHFirstLightShelter::IsInsideShelter(const ABHCharacter& Player)
{
    const UWorld* World = Player.GetWorld();
    const FBox Shelter(FVector(-150, -410, -10), FVector(750, 410, 380));
    return Player.IsCampaignEpilogueAcknowledged() && IsValid(World) && World->GetNetMode() == NM_Standalone &&
        Shelter.IsInsideOrOn(Player.GetActorLocation()) && World->GetMapName().EndsWith(TEXT("L_FirstLight_Graybox"));
}

ABHFirstLightShelter* ABHFirstLightShelter::FindOrCreate(ABHCharacter& Player)
{
    UWorld* World = Player.GetWorld();
    if (!IsValid(World) || !World->IsGameWorld() || World->GetNetMode() == NM_DedicatedServer ||
        !World->GetMapName().EndsWith(TEXT("L_FirstLight_Graybox"))) { return nullptr; }
    if (World->GetNetMode() != NM_Standalone)
    {
        // Input setup can precede PlayerState replication on a fresh join.
        // The local player controller already owns this view at that point.
        const AController* Controller = Player.GetController();
        if (!FApp::CanEverRender() || !IsValid(Controller) || !Controller->IsLocalPlayerController()) { return nullptr; }
    }

    for (TActorIterator<ABHFirstLightShelter> It(World); It; ++It)
    {
        if (It->GetOwner() == &Player) { return *It; }
        if (IsValid(It->GetOwner())) { return nullptr; }
        It->Destroy();
    }

    FActorSpawnParameters Spawn;
    Spawn.Owner = &Player;
    Spawn.ObjectFlags |= RF_Transient;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Scene = World->SpawnActor<ABHFirstLightShelter>(FVector::ZeroVector, FRotator::ZeroRotator, Spawn);
    if (IsValid(Scene))
    {
        Player.OnActorBeginOverlap.AddUniqueDynamic(Scene, &ABHFirstLightShelter::HandleSiteTransition);
        Player.OnActorEndOverlap.AddUniqueDynamic(Scene, &ABHFirstLightShelter::HandleSiteTransition);
    }
    return Scene;
}

void ABHFirstLightShelter::PrepareCorridor(ABHCharacter& Player)
{
    if (auto* Scene = FindOrCreate(Player)) { Scene->QueueRefresh(); }
}

void ABHFirstLightShelter::QueueRefresh()
{
    // Possession, checkpoint placement and paired end/begin overlaps can
    // all happen in one frame. Inspect the final set of sites once.
    if (!PendingRefresh.IsValid() && !GetWorld()->bIsTearingDown)
    {
        PendingRefresh = GetWorldTimerManager().SetTimerForNextTick(this, &ABHFirstLightShelter::RefreshCorridor);
    }
}

void ABHFirstLightShelter::HandleSiteTransition(AActor* Player, AActor* Site)
{
    if (Player != GetOwner() || !IsValid(Site) || !Site->IsA<ABHFirstLightSite>()) { return; }
    if (!IsHidden())
    {
        SetActorHiddenInGame(true);
        LeaveSite();
    }
    QueueRefresh();
}

void ABHFirstLightShelter::RefreshCorridor()
{
    PendingRefresh.Invalidate();
    auto* Player = Cast<ABHCharacter>(GetOwner());
    if (!IsValid(Player) || !Player->IsLocallyControlled() || !IsHidden()) { return; }
    // Continue first spawns a pawn here, even when its saved position is
    // on a distant battlefield. Wait for placement before building anything.
    auto* Game = GetGameInstance();
    auto* Session = IsValid(Game) ? Game->GetSubsystem<UBHSessionSubsystem>() : nullptr;
    if (IsValid(Session) && Session->IsOpeningSoloCampaign())
    {
        PendingSession = Session;
        Session->OnSessionStateChanged.AddUniqueDynamic(this, &ABHFirstLightShelter::HandleSoloReady);
        return;
    }
    TArray<AActor*> Battlefields;
    Player->GetOverlappingActors(Battlefields, ABHFirstLightSite::StaticClass());
    if (Battlefields.IsEmpty() && EnsureBuilt(false))
    {
        ShowScene();
    }
}

void ABHFirstLightShelter::HandleSoloReady(EBHSessionState State, FText Message)
{
    if (auto* Session = PendingSession.Get())
    {
        Session->OnSessionStateChanged.RemoveDynamic(this, &ABHFirstLightShelter::HandleSoloReady);
        PendingSession.Reset();
    }
    if (State == EBHSessionState::Idle)
    {
        // Apply the restored scene before the first gameplay frame. Letting
        // the camera meter the undecorated map first creates a bright flash.
        GetWorldTimerManager().ClearTimer(PendingRefresh);
        RefreshCorridor();
    }
}

void ABHFirstLightShelter::EndPlay(const EEndPlayReason::Type Reason)
{
    GetWorldTimerManager().ClearTimer(PendingRefresh);
    if (auto* Session = PendingSession.Get())
    {
        Session->OnSessionStateChanged.RemoveDynamic(this, &ABHFirstLightShelter::HandleSoloReady);
    }
    if (auto* Player = Cast<ABHCharacter>(GetOwner()))
    {
        Player->OnActorBeginOverlap.RemoveDynamic(this, &ABHFirstLightShelter::HandleSiteTransition);
        Player->OnActorEndOverlap.RemoveDynamic(this, &ABHFirstLightShelter::HandleSiteTransition);
    }
    Super::EndPlay(Reason);
}

void ABHFirstLightShelter::Present(ABHCharacter& Player)
{
    // The same shelter is used before deployment. Add survivor figures
    // only after a successful return or a restored, acknowledged ending.
    const FBox Corridor(FVector(-300, -1500, -100), FVector(8700, 1500, 900));
    if (Player.GetNetMode() != NM_Standalone || !Player.IsCampaignEpilogueAcknowledged() ||
        !Corridor.IsInsideOrOn(Player.GetActorLocation())) { return; }
    const auto* Game = Player.GetGameInstance();
    const auto* War = IsValid(Game) ? Game->GetSubsystem<UBHWarSubsystem>() : nullptr;
    if (!IsValid(War) || War->GetCampaignOutcome() != EBHWarCampaignOutcome::FriendlyVictory ||
        War->HasCommittedOperation()) { return; }

    auto* Scene = FindOrCreate(Player);
    if (!IsValid(Scene) || Scene->bSurvivorsStaged || !Scene->EnsureBuilt(false)) { return; }
    Scene->ShowScene();
    Scene->bSurvivorsStaged = true;
    const auto Roster = Player.GetOperationSupportRoster();
    for (int32 Slot = 0; Slot < Roster.Num(); ++Slot)
    {
        Scene->ShowSurvivor(Roster[Slot], Slot);
    }
    UE_LOG(LogTemp, Display, TEXT("BH_STAGING_PRESENTATION roster=%d"), Roster.Num());
}

void ABHFirstLightShelter::ShowSurvivor(const FBHFieldSquadMemberState& Member, int32 Slot)
{
    using namespace BHFirstLight;
    if (Member.MemberID.IsNone() || Member.bIncapacitated || Member.Health <= 0 ||
        !IsValid(Operative) || !IsValid(Resting)) { return; }

    // These are animated views of the saved roster, never AI pawns.
    // Keep the middle of the approach road clear for the player.
    const bool bLeft = (Slot % 2) == 0;
    const double Forward = (bLeft ? 484 : 461) + 96 * (Slot / 2);
    const FRotator Facing(0, bLeft ? 146 : -133, 0);
    auto* Figure = NewObject<USkeletalMeshComponent>(this);
    Figure->SetupAttachment(GetRootComponent());
    Figure->SetRelativeLocation({Forward, bLeft ? -190.0 : 248.0, 7.0});
    Figure->SetRelativeRotation(FRotator(0, Facing.Yaw - 90, 0));
    Figure->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Figure->SetGenerateOverlapEvents(false);
    Figure->SetCanEverAffectNavigation(false);
    Figure->SetSkeletalMeshAsset(Operative);
    Figure->ComponentTags.Add(TEXT("BHStagedSurvivor"));
    Figure->ComponentTags.Add(Member.MemberID);
    Figure->RegisterComponent();
    Figure->PlayAnimation(Resting, true);
    Figure->SetPosition(bLeft ? 0.15f : Resting->GetPlayLength() * 0.52f, false);

    // Use the same reference-pose fitting as the field soldier. The helmet
    // and radio follow the idle animation without any character logic.
    const auto Gear = [this, Figure, Facing](UStaticMesh* Mesh, FName Bone, FVector Offset, FVector Size, ESurface Finish)
    {
        const int32 Index = Figure->GetBoneIndex(Bone);
        if (Index == INDEX_NONE || !IsValid(Mesh)) { return; }
        const FTransform Bind = FTransform(Operative->GetComposedRefPoseMatrix(Index)) * Figure->GetRelativeTransform();
        const FTransform Fit(Facing, Bind.GetLocation() + Facing.RotateVector(Offset), Size / 100.0);
        auto* Part = NewObject<UStaticMeshComponent>(this);
        Part->SetupAttachment(Figure, Bone);
        Part->SetStaticMesh(Mesh);
        Part->SetMaterial(0, GetSurfaceMaterial(Finish));
        Part->SetRelativeTransform(Fit.GetRelativeTransform(Bind));
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetCanEverAffectNavigation(false);
        Part->RegisterComponent();
    };
    const ESurface Paint = Member.Archetype == EBHCombatantArchetype::Scout ? Blue : Olive;
    Gear(Helmet, TEXT("head"), {1, 0, 14}, {28, 25, 17}, Paint);
    Gear(GetBlockMesh(), TEXT("head"), {10, 0, 8}, {6, 20, 5}, Steel);
    Gear(GetBlockMesh(), TEXT("spine_03"), {8, 0, 19}, {15, 31, 30}, Paint);
    Gear(GetBlockMesh(), TEXT("spine_03"), {-10, 0, 18}, {11, 30, 30}, Paint);
    Gear(GetBlockMesh(), TEXT("spine_03"), {1, 0, 0}, {24, 32, 7}, Steel);
    for (double Side : {-1.0, 1.0})
    {
        Gear(GetBlockMesh(), TEXT("head"), {0, 10 * Side, 7}, {10, 5, 10}, Steel);
        Gear(GetBlockMesh(), TEXT("spine_03"), {5, 11 * Side, 35}, {20, 6, 10}, Paint);
        Gear(GetBlockMesh(), TEXT("spine_03"), {15, 11 * Side, 24}, {4, 5, 23}, Steel);
    }
    for (double Y : {-10.0, 0.0, 10.0})
    {
        Gear(GetBlockMesh(), TEXT("spine_03"), {16, Y, 7}, {8, 9, 12}, Paint);
        Gear(GetBlockMesh(), TEXT("spine_03"), {20, Y, 11}, {2, 9, 3}, Steel);
    }
    Gear(GetBlockMesh(), TEXT("spine_03"), {17, -10, 21}, {6, 8, 14}, Steel);
    Gear(GetBlockMesh(), TEXT("spine_03"), {16, 2, 24}, {2, 11, 4}, Yellow);

    if (Slot < 2)
    {
        AddSign({684, BayCenter(bLeft), 253}, FRotator(0, 180, 0), 21,
            FText::Format(NSLOCTEXT("BrokenHorizon", "ShelterHealth", "{0} HP"),
                FMath::Max(1, FMath::RoundToInt(Member.Health))));
    }
}

void ABHFirstLightShelter::BuildSite()
{
    using namespace BHFirstLight;
    FinishGraybox();
    FinishAccessCard();
    FinishSupplyCases();
    FLayout Detail;
    // Trim on the existing shelter and approach. All dressing is nonblocking.
    const auto Panel = [&Detail](ESurface Surface, FVector Center, FVector Size)
    {
        Detail.Box(Surface, Center, Size, false);
    };
    Panel(Steel, {161, 0, 359}, {650, 838, 18});
    Panel(Olive, {462, 0, 338}, {36, 810, 60});
    Panel(Blue, {440, 0, 329}, {12, 465, 51});
    Panel(Yellow, {432, 0, 303}, {14, 468, 5});
    const FRotator Front(0, 180, 0);
    AddSign({431, 0, 324}, Front, 32, NSLOCTEXT("BrokenHorizon", "ShelterSign", "KORONA  /  STAGING"));

    // Cargo tie-downs on the intact cover beside the player's starting point.
    for (double X : {161.0, 214.0, 270.0, 332.0})
    {
        Panel(Steel, {X, -260, 91}, {9, 125, 182});
        Panel(Yellow, {X, -195, 147}, {11, 5, 11});
    }
    Panel(Steel, {250, -260, 179}, {222, 126, 6});
    Panel(Steel, {250, -260, 11}, {222, 126, 20});
    Panel(Plaster, {301, -197, 132}, {27, 7, 9});
    Panel(Yellow, {301, -197, 121}, {27, 7, 4});
    for (double Side : {-1.0, 1.0})
    {
        Panel(Steel, {300, Side * 385, 54}, {905, 20, 108});
        Panel(Yellow, {300, Side * 374, 112}, {905, 7, 9});
        for (double X : {50.0, 249.0, 461.0, 731.0})
        {
            Panel(Steel, {X, Side * 378, 175}, {34, 37, 350});
            Panel(Yellow, {X, Side * 378, 132}, {36, 42, 44});
            Panel(Steel, {X, Side * 378, 132}, {37, 44, 9});
        }
        Detail.Beam(Steel, {455, Side * 364, 209}, {455, Side * 248, 320}, 21);
        Panel(Rust, {544, Side * 322, 347}, {412, 30, 22});
        Panel(Steel, {736, Side * 343, 176}, {34, 64, 352});
        const double Bay = BayCenter(Side < 0);
        Panel(Steel, {700, Bay, 282}, {10, 136, 112});
        Panel(Blue, {693, Bay, 274}, {8, 128, 84});
        Panel(Yellow, {687, Bay, 232}, {5, 128, 5});
        AddSign({684, Bay, 286}, Front, 29, Side < 0
            ? NSLOCTEXT("BrokenHorizon", "ShelterLeft", "01")
            : NSLOCTEXT("BrokenHorizon", "ShelterRight", "02"));
        Panel(Plaster, {742, Side * 263, 7.6}, {1475, 7, 0.6});
        for (double X = 80; X < 1040; X += 105)
        {
            Panel(Yellow, {X, Side * 116, 7.7}, {64, 7, 0.6});
        }
        // Warning bands follow the existing cover, with a clear path on both sides.
        Panel(Steel, {1399, Side * 81, 101}, {6, 18, 202});
        Panel(Yellow, {1395, Side * 81, 147}, {8, 20, 25});
        Panel(Olive, {2900, Side * 592, 346}, {1510, 44, 23});
        Panel(Steel, {2141, Side * 390, 318}, {25, 424, 31});
        Panel(Steel, {2136, Side * 390, 206}, {21, 235, 118});
        for (double BayOffset : {-72.0, 0.0, 72.0})
        {
            Panel(Blue, {2124, Side * 390 + BayOffset, 210}, {9, 62, 95});
        }
        Panel(Steel, {2130, Side * 390, 65}, {26, 422, 120});
        Panel(Olive, {2130, Side * 390, 139}, {36, 425, 16});
        for (double Y : {198.0, 582.0})
        {
            Panel(Steel, {2132, Side * Y, 180}, {39, 29, 360});
            Panel(Yellow, {2109, Side * Y, 138}, {11, 30, 24});
        }
        for (double X : {360.0, 845.0})
        {
            Panel(Steel, {X, Side * 341, 286}, {52, 85, 22});
            Panel(Plaster, {X - 4, Side * 341, 271}, {36, 62, 10});
            AddLamp({X - 30, Side * 282, 242}, Side < 0
                ? FLinearColor(1, 0.64f, 0.32f) : FLinearColor(0.60f, 0.81f, 1));
        }
    }
    Panel(Olive, {2890, 0, 357}, {1534, 1260, 28});
    Panel(Steel, {2120, 0, 353}, {33, 1266, 32});
    Panel(Steel, {1395, 0, 26}, {18, 182, 42});
    Panel(Steel, {1395, 0, 105}, {12, 148, 24});
    for (double Y = -56; Y < 70; Y += 38)
    {
        Detail.Box(Yellow, {1386, Y, 105}, {7, 17, 28}, false, FRotator(0, 0, 30));
    }
    Panel(Steel, {1395, 0, 158}, {8, 136, 60});
    Panel(Yellow, {1389, 0, 129}, {5, 138, 5});
    AddSign({1388, 0, 164}, Front, 30, NSLOCTEXT("BrokenHorizon", "AdminApproach", "ADMIN"));
    // A short radio mast and bracing identify the secured administration building.
    for (double Z = 320; Z < 1000; Z += 110)
    {
        for (double Side : {-1.0, 1.0})
        {
            const FVector Base(2710, -402 + 52 * Side, Z);
            Detail.Beam(Rust, Base, Base + FVector(0, 0, 110), 10);
            Detail.Beam(Steel, Base, Base + FVector(0, -104 * Side, 110), 7);
        }
    }
    Panel(Steel, {2710, -402, 1090}, {96, 165, 15});
    Panel(Plaster, {2710, -402, 1194}, {24, 24, 201});
    Panel(Rust, {2710, -402, 1297}, {33, 33, 14});
    DressCheckpoint(Detail);
    FinishFieldEquipment(Detail);
    const int32 Pieces = BuildGeometry(Detail);
    UE_LOG(LogTemp, Display, TEXT("BH_KORONA_CORRIDOR pieces=%d"), Pieces);
}
