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

const UBHSquadmateAppearanceComponent* FindEquipment(UWorld& World)
{
    for (TActorIterator<APlayerStart> It(&World); It; ++It)
    {
        if (!It->ActorHasTag(TEXT("BH_Auto_FirstLight"))) { continue; }
        if (const auto* Kit = It->FindComponentByClass<UBHSquadmateAppearanceComponent>())
        {
            return Kit;
        }
    }
    return nullptr;
}
}

bool BHFirstLight::FitBoat(UStaticMeshComponent& Hull, UStaticMeshComponent& Crate,
    UStaticMeshComponent& Case)
{
    UWorld* World = Hull.GetWorld();
    if (!IsValid(World) || World->bIsTearingDown || !FApp::CanEverRender() ||
        World->GetNetMode() == NM_DedicatedServer) { return false; }
    const auto* Kit = FindEquipment(*World);
    if (!IsValid(Kit)) { return false; }
    for (const auto* Mesh : {Kit->CargoBoat.Get(), Kit->SupplyCase.Get(), Kit->RustedCase.Get()})
    {
        if (!IsValid(Mesh) || !Mesh->GetBoundingBox().IsValid ||
            Mesh->GetBoundingBox().GetSize().GetMin() < 0.1 || !IsValid(Mesh->GetMaterial(0))) { return false; }
    }

    // Reuse the three collision-free boat parts so the same transform and
    // cargo state drive every view. The source scan's bow points along +Y.
    if (!Case.AttachToComponent(Hull.GetAttachParent(), FAttachmentTransformRules::KeepRelativeTransform))
    {
        return false;
    }
    const auto Fit = [](UStaticMeshComponent& Part, UStaticMesh* Mesh, FVector Size, FVector Center, double Yaw)
    {
        const FRotator Rotation(0, Yaw, 0);
        const FBox Bounds = Mesh->GetBoundingBox();
        const FVector Scale = Size / Bounds.GetSize();
        Part.SetCanEverAffectNavigation(false);
        Part.SetGenerateOverlapEvents(false);
        Part.EmptyOverrideMaterials();
        Part.SetStaticMesh(Mesh);
        Part.SetRelativeTransform(FTransform(Rotation,
            Center - Rotation.RotateVector(Bounds.GetCenter() * Scale), Scale));
    };
    Fit(Hull, Kit->CargoBoat, {130, 438, 52}, {0, 0, 26}, -90);
    Fit(Crate, Kit->SupplyCase, {61, 57, 24}, {63, -1, 16}, -3);
    Fit(Case, Kit->RustedCase, {39, 12, 20}, {59, 7, 38}, 7);
    return true;
}

bool BHFirstLight::FitStore(UStaticMeshComponent& Target, FName ID)
{
    UWorld* World = Target.GetWorld();
    if (!InCorridor(World, Target.GetComponentLocation()) || World->GetNetMode() == NM_DedicatedServer ||
        !FApp::CanEverRender() || !IsValid(Target.GetOwner())) { return false; }
    if (Target.ComponentHasTag(TEXT("BH_FL_StoreTarget"))) { return true; }
    const auto* Kit = FindEquipment(*World);
    if (!IsValid(Kit)) { return false; }

    // Dimensions are in the mesh's own axes. Rotate about the actual centre,
    // as the helmet pivot, for example, sits at the artist's character origin.
    struct FPiece
    {
        UStaticMesh* Mesh;
        FVector Offset;
        FVector Size;
        FRotator Rotation = FRotator::ZeroRotator;
    };
    TArray<FPiece, TInlineAllocator<6>> Parts;
    const double Floor = 7.0;
    const double Height = Target.Bounds.Origin.Z - Floor;
    if (ID == TEXT("FirstLightAmmoSupply"))
    {
        Parts.Add({Kit->CoveredCrate.Get(), {0, 0, 35}, {68, 58, 70}});
        Parts.Add({Kit->SupplyCase.Get(), {0, 0, 75.5}, {50, 45, 13}});
        Parts.Add({Kit->AmmunitionTin.Get(), {0, 0, Height}, {25, 18, 18}, {0, 90, 0}});
        Parts.Add({Kit->RustedCase.Get(), {16, 0, Height - 1}, {35, 9, 17}, {0, 90, 0}});
    }
    else if (ID == TEXT("FirstLightSalvageCache01"))
    {
        Parts.Add({Kit->CoveredCrate.Get(), {0, 0, 37}, {64, 55, 74}, {0, 177, 0}});
        Parts.Add({Kit->AmmunitionTin.Get(), {-6, 0, Height}, {29, 20, 19}, {0, 90, 0}});
        Parts.Add({Kit->RustedCase.Get(), {11, 1, Height - 1}, {34, 10, 17}, {0, -88, 0}});
    }
    else if (ID == TEXT("FirstLightMedicalSupply"))
    {
        Parts.Add({Kit->CoveredCrate.Get(), {0, 0, 41}, {93, 83, 82}, {0, 180, 0}});
        Parts.Add({Kit->SupplyCase.Get(), {0, 0, 96}, {82, 72, 30}});
        Parts.Add({Kit->MedicalPouch.Get(), {-16, -10, 117}, {34, 23, 14}, {0, 79, 0}});
        Parts.Add({Kit->MedicalPouch.Get(), {13, 3, 117}, {34, 23, 14}, {0, 95, 0}});
    }
    else if (ID == TEXT("FirstLightArmorPlateSupply"))
    {
        for (int32 Index = 0; Index < 3; ++Index)
        {
            Parts.Add({Kit->SupplyCase.Get(), {0, 0, 12.5 + Index * 24}, {58, 53, 25},
                {0, Index == 1 ? 180.0 : 0.0, 0}});
        }
        Parts.Add({Kit->ArmorPlate.Get(), {0, 0, 76}, {33, 5.4, 45}, {0, -5, 90}});
    }
    else if (ID == TEXT("FirstLightHelmetSupply"))
    {
        Parts.Add({Kit->CoveredCrate.Get(), {0, 0, 31}, {61, 54, 62}, {0, 90, 0}});
        Parts.Add({Kit->FieldHelmet.Get(), {0, 0, 75.5}, {23, 29, 29}, {0, -62, 0}});
    }
    else if (ID == TEXT("FirstLightMissionCache01"))
    {
        Parts.Add({Kit->CoveredCrate.Get(), {0, 0, 35}, {84, 74, 70}});
        Parts.Add({Kit->SupplyCase.Get(), {0, 0, 82}, {78, 82, 26}, {0, 90, 0}});
        Parts.Add({Kit->RustedCase.Get(), {9, 15, 102.5}, {35, 9, 17}, {0, 174, 0}});
        Parts.Add({Kit->FieldRadio.Get(), {-14, -10, 98}, {22, 24, 8}, {0, -77, 0}});
    }
    else { return false; }

    // Keep the stock presentation as a unit when any part is unavailable.
    for (const FPiece& Piece : Parts)
    {
        if (!IsValid(Piece.Mesh) || !Piece.Mesh->GetBoundingBox().IsValid ||
            Piece.Mesh->GetBoundingBox().GetSize().GetMin() < 0.1 ||
            !IsValid(Piece.Mesh->GetMaterial(0))) { return false; }
    }
    const FVector Base(Target.Bounds.Origin.X, Target.Bounds.Origin.Y, Floor);
    TArray<UStaticMeshComponent*, TInlineAllocator<6>> Models;
    for (const FPiece& Piece : Parts)
    {
        const FBox Bounds = Piece.Mesh->GetBoundingBox();
        const FVector Scale = Piece.Size / Bounds.GetSize();
        const FVector Pivot = Base + Piece.Offset - Piece.Rotation.RotateVector(Bounds.GetCenter() * Scale);
        auto* Model = NewObject<UStaticMeshComponent>(Target.GetOwner(), NAME_None, RF_Transient);
        Models.Add(Model);
        Model->SetupAttachment(&Target);
        Model->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
        Model->SetCanEverAffectNavigation(false);
        Model->SetGenerateOverlapEvents(false);
        Model->SetStaticMesh(Piece.Mesh);
        Model->SetRelativeTransform(FTransform(Piece.Rotation, Pivot, Scale).GetRelativeTransform(Target.GetComponentTransform()));
        Model->ComponentTags.Add(TEXT("BHCaseTrim"));
        Model->ComponentTags.Add(TEXT("BH_FL_StoreModel"));
        Model->RegisterComponent();
        if (!Model->IsRegistered())
        {
            for (auto* Created : Models) { Created->DestroyComponent(); }
            return false;
        }
    }
    // The interaction trace still hits the same component on every machine.
    Target.ComponentTags.Add(TEXT("BH_FL_StoreTarget"));
    Target.SetCastShadow(false);
    Target.SetHiddenInGame(true, false);
    return true;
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
    const auto* Kit = FindEquipment(*World);
    if (!IsValid(Kit)) { return; }
    UStaticMesh* Asset = bAmmo ? Kit->AmmunitionTin.Get() : Kit->MedicalPouch.Get();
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
