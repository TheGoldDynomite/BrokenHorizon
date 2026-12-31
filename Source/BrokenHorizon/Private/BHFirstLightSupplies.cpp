#include "BHFirstLightSite.h"

#include "BHAmmoSupply.h"
#include "BHFirstLightLayout.h"
#include "BHMedicalSupply.h"
#include "BHSquadmateAppearanceComponent.h"
#include "BHSupplyBase.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"

namespace
{
bool InCorridor(const UWorld* World, const FVector& Point)
{
    // FL_Ground is 90 by 30 metres. Remote operations on the same map have
    // their own floors and placement rules in ABHFirstLightSite::PlaceSupply.
    return IsValid(World) && !World->bIsTearingDown &&
        World->GetMapName().EndsWith(TEXT("L_FirstLight_Graybox")) &&
        FBox(FVector(-300, -1500, -25), FVector(8700, 1500, 500)).IsInsideOrOn(Point);
}

UStaticMesh* FindEquipment(UWorld& World, bool bAmmo)
{
    for (TActorIterator<APlayerStart> It(&World); It; ++It)
    {
        if (!It->ActorHasTag(TEXT("BH_Auto_FirstLight"))) { continue; }
        if (const auto* Kit = It->FindComponentByClass<UBHSquadmateAppearanceComponent>())
        {
            return bAmmo ? Kit->AmmunitionTin.Get() : Kit->MedicalPouch.Get();
        }
    }
    return nullptr;
}
}

FVector ABHFirstLightSite::SupplyDropLocation(const AActor& Soldier, bool bAmmo)
{
    UWorld* World = Soldier.GetWorld();
    const FVector Origin = Soldier.GetActorLocation();
    if (!InCorridor(World, Origin))
    {
        return Origin + FVector(bAmmo ? 0 : 18, 0, 12);
    }

    // Resolve the root before deferred spawn. Clients, including late joiners,
    // receive the authority's position even when movement is not replicated.
    FVector Point = Origin + FVector(0, bAmmo ? -21 : 21, 0);
    FHitResult Hit;
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(BHFirstLightDropFloor), false, &Soldier);
    if (World->LineTraceSingleByObjectType(Hit, Point, Point - FVector(0, 0, 650),
        FCollisionObjectQueryParams(ECC_WorldStatic), Query) && !Hit.bStartPenetrating &&
        Hit.ImpactNormal.Z >= 0.7)
    {
        Point.Z = Hit.ImpactPoint.Z;
    }
    else
    {
        // The outer lane is at zero. A missing floor must never leave a
        // chest-high pickup or move it to a separate operation.
        Point.Z = 0;
    }
    return Point;
}

void ABHFirstLightSite::FitCorridorDrop(ABHSupplyBase& Drop, UStaticMeshComponent& Target)
{
    UWorld* World = Drop.GetWorld();
    if (!Drop.IsRuntimeSupply() || Drop.IsConsumed() || !InCorridor(World, Drop.GetActorLocation()) ||
        Drop.ActorHasTag(TEXT("BH_FL_DropTarget"))) { return; }

    const bool bAmmo = Drop.IsA<ABHAmmoSupply>();
    if (!bAmmo && !Drop.IsA<ABHMedicalSupply>()) { return; }
    const auto* Defaults = GetDefault<ABHFirstLightSite>();
    UStaticMesh* Box = Defaults->GetBlockMesh();
    if (!IsValid(Box) || (Target.GetStaticMesh() && Target.GetStaticMesh() != Box)) { return; }

    // The scans have no simple collision. Preserve one identical visibility
    // target on every peer, even without any optional art on that machine.
    const FVector Size = bAmmo ? FVector(20, 14, 14) : FVector(29, 20, 12);
    Target.SetCanEverAffectNavigation(false);
    Target.SetGenerateOverlapEvents(false);
    Target.SetStaticMesh(Box);
    Target.SetForceDisableNanite(true);
    Target.SetRelativeLocation(FVector(0, 0, Size.Z * 0.5));
    Target.SetRelativeScale3D(Size / 100.0);
    Drop.Tags.Add(TEXT("BH_FL_DropTarget"));

    if (World->GetNetMode() == NM_DedicatedServer || !FApp::CanEverRender()) { return; }
    Target.SetMaterial(0, Defaults->GetSurfaceMaterial(bAmmo ? BHFirstLight::Blue : BHFirstLight::Rust));
    UStaticMesh* Asset = FindEquipment(*World, bAmmo);
    if (!IsValid(Asset)) { return; }

    const FBox Bounds = Asset->GetBoundingBox();
    if (!Bounds.IsValid || !Bounds.GetSize().Equals(Size, 1.0)) { return; }

    auto* Model = NewObject<UStaticMeshComponent>(&Drop, NAME_None, RF_Transient);
    Model->SetupAttachment(Drop.GetRootComponent());
    Model->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
    Model->SetGenerateOverlapEvents(false);
    Model->SetCanEverAffectNavigation(false);
    Model->SetStaticMesh(Asset);
    Model->SetRelativeLocation(FVector(-Bounds.GetCenter().X, -Bounds.GetCenter().Y, -Bounds.Min.Z));
    Model->ComponentTags.Add(TEXT("BH_FL_DropModel"));
    Model->RegisterComponent();
    if (!Model->IsRegistered())
    {
        Model->DestroyComponent();
        return;
    }
    Target.SetCastShadow(false);
    Target.SetHiddenInGame(true, false);
}
