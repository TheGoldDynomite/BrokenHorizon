#include "BHFirstLightSite.h"
#include "BHFirstLightLayout.h"

#include "BHAmmoSupply.h"
#include "BHBattlefieldConditions.h"
#include "BHCharacter.h"
#include "BHMedicalSupply.h"
#include "BHOpenWorldOperationDirector.h"
#include "BHSectorResupplyStation.h"
#include "BHWarSubsystem.h"
#include "Components/BoxComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "NavigationSystem.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

ABHFirstLightSite::ABHFirstLightSite()
{
    PrimaryActorTick.bCanEverTick = false;
    SetActorHiddenInGame(true);
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("SiteRoot")));
    GetRootComponent()->SetMobility(EComponentMobility::Static);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Block(TEXT("/Engine/BasicShapes/Cube.Cube"));
    Cube = Block.Object;

    // Hard references keep the project materials available to the cooker.
    static const TCHAR* const Names[] = {
        TEXT("Concrete"), TEXT("Road"), TEXT("Roof"), TEXT("DepotBlue"), TEXT("Military"),
        TEXT("Rust"), TEXT("Plaster"), TEXT("Warning")
    };
    static_assert(UE_ARRAY_COUNT(Names) + 1 == BHFirstLight::Count);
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
}

void ABHFirstLightSite::ConfigureArea(const FVector& Center, const FVector& Extent)
{
    BoundsCenter = Center;
    BoundsExtent = Extent;
    UBoxComponent* Area = CreateDefaultSubobject<UBoxComponent>(TEXT("SiteArea"));
    Area->SetupAttachment(GetRootComponent());
    Area->SetRelativeLocation(BoundsCenter);
    Area->InitBoxExtent(BoundsExtent);
    Area->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Area->SetCollisionResponseToAllChannels(ECR_Ignore);
    Area->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
    Area->SetCanEverAffectNavigation(false);
}

ABHSectorResupplyStation* ABHFirstLightSite::CreatePreparationStation(ABHOpenWorldOperationDirector& Director,
    FName SourceSector, const FVector& LocalPosition, FRotator Facing)
{
    if (SourceSector.IsNone() || !bBuilt) { return nullptr; }
    FActorSpawnParameters Params;
    Params.Owner = &Director;
    Params.ObjectFlags |= RF_Transient;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Station = GetWorld()->SpawnActor<ABHSectorResupplyStation>(
        GetActorLocation() + LocalPosition, Facing, Params);
    if (!IsValid(Station)) { return nullptr; }
    Station->ConfigureStation(SourceSector);
    if (auto* Body = Station->FindComponentByClass<UStaticMeshComponent>())
    {
        Body->SetCanEverAffectNavigation(false);
        Body->SetForceDisableNanite(true);
        Body->SetRelativeScale3D(FVector(0.98, 1.26, 0.96));
        Body->SetMaterial(0, Materials[BHFirstLight::Olive]);
    }
    for (double Y : {-45.0, 45.0})
    {
        auto* Band = NewObject<UStaticMeshComponent>(Station);
        Band->SetupAttachment(Station->GetRootComponent());
        Band->SetStaticMesh(Cube);
        Band->SetForceDisableNanite(true);
        Band->SetRelativeLocation(FVector(0, Y, 1));
        Band->SetRelativeScale3D(FVector(1.005, 0.10, 0.98));
        Band->SetMaterial(0, Materials[BHFirstLight::Yellow]);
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

bool ABHFirstLightSite::EnsureBuilt(bool bAddNavigation)
{
    // A hidden nav island can still attract a formation projection from
    // the adjacent compound. Register it only when this site is in use.
    if (bBuilt) { return true; }
    if (!IsValid(Cube) || !GetWorld()->IsGameWorld()) { return false; }
    bBuilt = true;
    BuildSite();
    if (bAddNavigation) { AddNavigationBounds(); }
    return true;
}

UMaterialInterface* ABHFirstLightSite::GetSurfaceMaterial(int32 Index) const
{
    return Materials.IsValidIndex(Index) ? Materials[Index].Get() : nullptr;
}

void ABHFirstLightSite::SetSurfaceMaterial(int32 Index, UMaterialInterface* Material)
{
    if (Materials.IsValidIndex(Index) && IsValid(Material))
    {
        Materials[Index] = Material;
    }
}

int32 ABHFirstLightSite::BuildGeometry(const BHFirstLight::FLayout& Layout)
{
    int32 Pieces = 0;
    for (int32 Index = 0; Index < BHFirstLight::Count; ++Index)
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
                Mesh->SetCastShadow(Index != BHFirstLight::River);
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
    return Pieces;
}

void ABHFirstLightSite::AddSign(const FVector& Location, FRotator Facing, float Size, const FText& Message, FColor Tint)
{
    auto* Sign = NewObject<UTextRenderComponent>(this);
    Sign->SetupAttachment(GetRootComponent());
    Sign->SetRelativeLocation(Location);
    Sign->SetRelativeRotation(Facing);
    Sign->SetHorizontalAlignment(EHTA_Center);
    Sign->SetVerticalAlignment(EVRTA_TextCenter);
    Sign->SetWorldSize(Size);
    Sign->SetTextRenderColor(Tint);
    Sign->SetText(Message);
    Sign->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Sign->SetCanEverAffectNavigation(false);
    Sign->RegisterComponent();
}

void ABHFirstLightSite::AddNavigationBounds()
{
    // First Light uses dynamic Recast. A runtime volume has no editor
    // brush, so give it a non-blocking box for its world bounds.
    FActorSpawnParameters Spawn;
    Spawn.Owner = this;
    Spawn.ObjectFlags |= RF_Transient;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    NavigationBounds = GetWorld()->SpawnActor<ANavMeshBoundsVolume>(
        GetActorLocation() + BoundsCenter, FRotator::ZeroRotator, Spawn);
    if (!IsValid(NavigationBounds)) { return; }

    auto* Box = NewObject<UBoxComponent>(NavigationBounds);
    Box->SetupAttachment(NavigationBounds->GetRootComponent());
    Box->SetMobility(EComponentMobility::Static);
    Box->InitBoxExtent(BoundsExtent);
    Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Box->SetCanEverAffectNavigation(false);
    Box->RegisterComponent();
    if (auto* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
    {
        Nav->OnNavigationBoundsUpdated(NavigationBounds);
    }
}

void ABHFirstLightSite::NotifyActorBeginOverlap(AActor* OtherActor)
{
    Super::NotifyActorBeginOverlap(OtherActor);
    // The prototype map has a sun but no sky. Supply the background only
    // while the local player is at the site, respecting authored lighting.
    // A terminal debrief can restore a player here without a director.
    if (!Cast<ABHCharacter>(OtherActor) || (!bBuilt && !CanEnterSite()) || !EnsureBuilt()) { return; }
    if (!DropHandler.IsValid())
    {
        DropHandler = GetWorld()->AddOnActorSpawnedHandler(
            FOnActorSpawned::FDelegate::CreateUObject(this, &ABHFirstLightSite::OnActorSpawned));
    }
    ShowScene();
}

void ABHFirstLightSite::ShowScene()
{
    SetActorHiddenInGame(false);
    if (!IsValid(Sky) && !TActorIterator<ASkyAtmosphere>(GetWorld()))
    {
        Sky = NewObject<USkyAtmosphereComponent>(this);
        Sky->SetupAttachment(GetRootComponent());
        Sky->RegisterComponent();
    }
    // The next order can start on this same floor without another overlap.
    // Refresh it on turn changes so a cold load gives the same lighting.
    const auto* Game = GetGameInstance();
    ActiveWar = IsValid(Game) ? Game->GetSubsystem<UBHWarSubsystem>() : nullptr;
    if (ActiveWar.IsValid())
    {
        ActiveWar->OnWarStateChanged.AddUniqueDynamic(this, &ABHFirstLightSite::RefreshConditions);
    }
    RefreshConditions(ActiveWar.IsValid() ? ActiveWar->GetTurnNumber() : 0, NAME_None, EBHWarPriorityType::None);
}

void ABHFirstLightSite::RefreshConditions(int32 TurnNumber, FName, EBHWarPriorityType)
{
    if (LastVisibleTurn == TurnNumber || IsHidden()) { return; }
    LastVisibleTurn = TurnNumber;
    const auto Conditions = ActiveWar.IsValid() ? UBHBattlefieldConditions::BuildProfileForTurn(TurnNumber) :
        UBHBattlefieldConditions::GetCurrentProfile(this);
    const bool bFog = Conditions.Weather == EBHBattlefieldWeather::Fog;
    const bool bStorm = Conditions.Weather == EBHBattlefieldWeather::Storm;
    const bool bRain = Conditions.Weather == EBHBattlefieldWeather::Rain;
    const bool bNight = Conditions.DayPhase == EBHDayPhase::Night;
    const bool bDusk = Conditions.DayPhase == EBHDayPhase::Dusk;
    const bool bDawn = Conditions.DayPhase == EBHDayPhase::Dawn;
    if (!IsValid(Haze) && !TActorIterator<AExponentialHeightFog>(GetWorld()))
    {
        Haze = NewObject<UExponentialHeightFogComponent>(this);
        Haze->SetupAttachment(GetRootComponent());
        Haze->SetFogHeightFalloff(0.24f);
        Haze->SetFogInscatteringColor(FLinearColor(0.25f, 0.34f, 0.41f));
        Haze->RegisterComponent();
    }
    if (IsValid(Haze))
    {
        Haze->SetFogDensity(bFog ? 0.18f : bStorm ? 0.12f : bRain ? 0.072f : 0.032f);
        Haze->SetStartDistance(bFog || bStorm ? 400.0f : 800.0f);
    }
    const bool bGrade = bDusk || bNight || bDawn || !FMath::IsNearlyZero(DaylightExposureBias);
    if (bGrade && !IsValid(Grading))
    {
        Grading = NewObject<UPostProcessComponent>(this);
        Grading->SetupAttachment(GetRootComponent());
        Grading->bUnbound = true;
        Grading->Priority = 2;
        Grading->RegisterComponent();
    }
    if (IsValid(Grading))
    {
        Grading->bEnabled = bGrade;
        auto& Settings = Grading->Settings;
        Settings.bOverride_AutoExposureBias = true;
        Settings.AutoExposureBias = bNight ? -1.45f : bDawn ? -0.45f : bDusk ? -0.8f : DaylightExposureBias;
        Settings.bOverride_ColorGain = bDusk || bNight || bDawn;
        Settings.ColorGain = bNight ? FVector4(0.67, 0.82, 1.0, 0.88) :
            bDawn ? FVector4(0.84, 0.93, 1.0, 0.96) : FVector4(1.0, 0.87, 0.83, 0.94);
    }
    UE_LOG(LogTemp, Display, TEXT("BH_SITE_CONDITIONS site=%s turn=%d phase=%d weather=%d"),
        *GetName(), TurnNumber, static_cast<int32>(Conditions.DayPhase), static_cast<int32>(Conditions.Weather));
}

void ABHFirstLightSite::OnActorSpawned(AActor* Actor)
{
    auto* Drop = Cast<ABHSupplyBase>(Actor);
    if (!IsValid(Drop) || !FBox::BuildAABB(GetActorLocation() + BoundsCenter,
            BoundsExtent).IsInsideOrOn(Drop->GetActorLocation())) { return; }

    // Soldiers finish deferred spawns after this callback. Wait until the
    // pickup knows its type, amount and final transform.
    GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateUObject(
        this, &ABHFirstLightSite::PlaceSupply, TWeakObjectPtr<ABHSupplyBase>(Drop)));
}

void ABHFirstLightSite::PlaceSupply(TWeakObjectPtr<ABHSupplyBase> Drop)
{
    if (!Drop.IsValid() || !Drop->IsRuntimeSupply() || Drop->IsConsumed()) { return; }
    const bool bAmmo = Drop->IsA<ABHAmmoSupply>();
    if (!bAmmo && !Drop->IsA<ABHMedicalSupply>()) { return; }
    auto* Mesh = Drop->FindComponentByClass<UStaticMeshComponent>();
    if (!IsValid(Mesh)) { return; }

    // Keep the existing interactable and one-use rules. Both kinds are
    // dropped at chest height by the AI. Separate them on the ground.
    FVector Ground = Drop->GetActorLocation();
    Ground.Z = GetActorLocation().Z;
    Ground.Y += bAmmo ? -21 : 21;
    Drop->SetActorLocation(Ground);
    Mesh->SetStaticMesh(Cube);
    Mesh->SetForceDisableNanite(true);
    Mesh->SetRelativeLocation(FVector(0, 0, 10));
    Mesh->SetRelativeScale3D(FVector(0.38, 0.30, 0.20));
    Mesh->SetMaterial(0, Materials[bAmmo ? BHFirstLight::Blue : BHFirstLight::Rust]);
    Mesh->SetCanEverAffectNavigation(false);

    const auto Mark = [this, Drop, bAmmo](FVector Location, FVector Size)
    {
        auto* Stripe = NewObject<UStaticMeshComponent>(Drop.Get());
        Stripe->SetupAttachment(Drop->GetRootComponent());
        Stripe->SetStaticMesh(Cube);
        Stripe->SetForceDisableNanite(true);
        Stripe->SetRelativeLocation(Location);
        Stripe->SetRelativeScale3D(Size / 100.0);
        Stripe->SetMaterial(0, Materials[bAmmo ? BHFirstLight::Yellow : BHFirstLight::Plaster]);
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

void ABHFirstLightSite::NotifyActorEndOverlap(AActor* OtherActor)
{
    Super::NotifyActorEndOverlap(OtherActor);
    if (!Cast<ABHCharacter>(OtherActor)) { return; }
    SetActorHiddenInGame(true);
    LeaveSite();
}

void ABHFirstLightSite::LeaveSite()
{
    if (ActiveWar.IsValid()) { ActiveWar->OnWarStateChanged.RemoveDynamic(this, &ABHFirstLightSite::RefreshConditions); }
    ActiveWar.Reset();
    LastVisibleTurn = INDEX_NONE;
    if (UWorld* World = GetWorld(); IsValid(World) && DropHandler.IsValid())
    {
        World->RemoveOnActorSpawnedHandler(DropHandler);
    }
    DropHandler.Reset();
    if (IsValid(Sky)) { Sky->DestroyComponent(); Sky = nullptr; }
    if (IsValid(Grading)) { Grading->DestroyComponent(); Grading = nullptr; }
    if (IsValid(Haze)) { Haze->DestroyComponent(); Haze = nullptr; }
}

void ABHFirstLightSite::EndPlay(const EEndPlayReason::Type Reason)
{
    LeaveSite();
    if (Reason == EEndPlayReason::Destroyed && IsValid(NavigationBounds))
    {
        NavigationBounds->Destroy();
    }
    Super::EndPlay(Reason);
}
