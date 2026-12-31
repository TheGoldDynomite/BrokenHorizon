#include "BHFirstLightShelter.h"

#include "BHFirstLightLayout.h"
#include "BHCheckpoint.h"
#include "BHCharacter.h"
#include "BHFieldTransport.h"
#include "BHKeycard.h"
#include "BHMissionItemContainer.h"
#include "BHOperationSiteMarker.h"
#include "BHSupplyBase.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "Materials/Material.h"

void ABHFirstLightShelter::FinishGraybox()
{
    using namespace BHFirstLight;
    // Only replace the generated floor, road, barriers and walls still
    // using the engine grid. Respect any finish assigned by a level artist.
    UMaterialInterface* Cloth = nullptr;
    UMaterialInterface* Coating = nullptr;
    for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
    {
        if (!It->ActorHasTag(TEXT("BH_Auto_FirstLight"))) { continue; }
        UStaticMeshComponent* Mesh = It->GetStaticMeshComponent();
        if (!IsValid(Mesh)) { continue; }
        // The level carries the optional finishes. A clean checkout needs
        // no soft paths, startup loads or hard references to acquired art.
        if (Mesh->ComponentHasTag(TEXT("BH_FL_Metal"))) { Coating = Mesh->GetMaterial(0); }
        if (Mesh->ComponentHasTag(TEXT("BH_FL_Cloth"))) { Cloth = Mesh->GetMaterial(0); }
        if (Mesh->GetMaterial(0) != UMaterial::GetDefaultMaterial(MD_Surface)) { continue; }
        const FVector Location = It->GetActorLocation();
        const FVector Size = It->GetActorScale3D().GetAbs() * 100;
        ESurface Finish = Concrete;
        if (Size.Z < 20) { Finish = Size.Y <= 705 ? Road : Steel; }
        else if (Size.Z > 300) { Finish = Location.X < 800 ? Olive : Concrete; }
        else if (Size.Z >= 195) { Finish = Olive; }
        else if (Size.Z >= 160) { Finish = Location.Y < 0 ? Blue : Rust; }
        if (UMaterialInterface* Material = GetSurfaceMaterial(Finish)) { Mesh->SetMaterial(0, Material); }
    }

    if (IsValid(Coating) && Coating != UMaterial::GetDefaultMaterial(MD_Surface))
    {
        for (const ESurface Surface : {Steel, Rust, Olive}) { SetSurfaceMaterial(Surface, Coating); }
    }
    ABHCharacter* Player = Cast<ABHCharacter>(GetOwner());
    auto* Arms = IsValid(Player) && Player->IsLocallyControlled() ? Player->GetFirstPersonArmsMesh() : nullptr;
    if (!IsValid(Cloth) || !Cloth->GetUsageByFlag(MATUSAGE_SkeletalMesh) || !IsValid(Arms) ||
        !IsValid(Arms->GetSkeletalMeshAsset()) || Arms->GetSkeletalMeshAsset()->GetFName() != TEXT("SK_FP_Manny_Simple"))
    {
        return;
    }
    for (int32 Slot = 0; Slot < Arms->GetNumMaterials(); ++Slot)
    {
        auto* Existing = Arms->GetMaterial(Slot);
        if (IsValid(Existing) &&
            (Existing->GetFName() == TEXT("MI_Manny_01") || Existing->GetFName() == TEXT("MI_Manny_02")))
        {
            Arms->SetMaterial(Slot, Cloth);
        }
    }
}

void ABHFirstLightShelter::AddCaseTrim(USceneComponent* Parent, int32 Finish, FVector Center, FVector Size)
{
    auto* Part = NewObject<UStaticMeshComponent>(Parent->GetOwner());
    Part->SetupAttachment(Parent);
    Part->SetStaticMesh(GetBlockMesh());
    Part->SetForceDisableNanite(true);
    Part->SetMaterial(0, GetSurfaceMaterial(Finish));
    Part->SetRelativeLocation(Center);
    Part->SetRelativeScale3D(Size / 100.0);
    Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Part->SetCanEverAffectNavigation(false);
    Part->ComponentTags.Add(TEXT("BHCaseTrim"));
    Part->RegisterComponent();
}

void ABHFirstLightShelter::FinishAccessCard()
{
    using namespace BHFirstLight;
    // Reuse the office's scanned crate only when that mesh is already in
    // this map. The crate belongs to the room and stays after collection.
    bool bOnCrate = false;
    for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
    {
        UStaticMeshComponent* Source = It->GetStaticMeshComponent();
        UStaticMesh* Mesh = IsValid(Source) ? Source->GetStaticMesh() : nullptr;
        if (!IsValid(Mesh) || Mesh->GetFName() != TEXT("SM_ucooedgfa_tier_2")) { continue; }
        auto* Crate = NewObject<UStaticMeshComponent>(this);
        Crate->SetupAttachment(GetRootComponent());
        Crate->SetStaticMesh(Mesh);
        Crate->SetRelativeLocationAndRotation({2482, -6, 7.4}, FRotator(0, -4, 0));
        Crate->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Crate->SetCanEverAffectNavigation(false);
        Crate->ComponentTags.Add(TEXT("BHAccessCrate"));
        Crate->RegisterComponent();
        bOnCrate = true;
        break;
    }

    for (TActorIterator<ABHKeycard> It(GetWorld()); It; ++It)
    {
        if (It->GetPersistenceID() != TEXT("FirstLightRedKeycard")) { continue; }
        auto* Body = Cast<UStaticMeshComponent>(It->GetDefaultSubobjectByName(TEXT("KeycardMesh")));
        auto* Root = It->GetRootComponent();
        if (!IsValid(Body) || !IsValid(Root) || !IsValid(Body->GetStaticMesh()) ||
            Body->GetStaticMesh()->GetFName() != TEXT("SM_Cube") ||
            Body->ComponentHasTag(TEXT("BHAccessCardStyled"))) { continue; }
        // Keep the original two query shapes identical on server and clients.
        // Fit the existing card and its trim as one 10.5 x 6.5 cm presentation.
        // The scan's flat lid lies 21.6 cm above its pivot, between raised rails.
        const FVector Center = bOnCrate ? FVector(27, -4, 9.28) : FVector(0, 0, -12.70);
        const FRotator Yaw(0, -19, 0);
        const FVector Scale(.13, .105, .022);
        auto* Face = NewObject<USceneComponent>(*It);
        Face->SetupAttachment(Root);
        Face->SetRelativeLocationAndRotation(Center - Yaw.RotateVector(Scale * FVector(25, 50, 0)), Yaw);
        Face->SetRelativeScale3D(Scale);
        Face->RegisterComponent();

        auto* Card = NewObject<UStaticMeshComponent>(*It);
        Card->SetupAttachment(Face);
        Card->SetStaticMesh(Body->GetStaticMesh());
        Card->SetForceDisableNanite(true);
        Card->SetMaterial(0, Body->GetMaterial(0));
        Card->SetRelativeScale3D(Body->GetRelativeScale3D());
        Card->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Card->SetCanEverAffectNavigation(false);
        Card->ComponentTags.Add(TEXT("BHAccessCardFace"));
        Card->RegisterComponent();
        Body->SetHiddenInGame(true);
        Body->ComponentTags.Add(TEXT("BHAccessCardStyled"));
        const auto Trim = [this, Face](ESurface Finish, FVector PartCenter, FVector Size)
        {
            AddCaseTrim(Face, Finish, PartCenter, Size);
        };
        Trim(Steel, {25, 50, -6.5}, {48, 98, 13});
        Trim(Steel, {40, 50, 5.25}, {8, 100, 0.5});
        Trim(Plaster, {34, 50, 5.25}, {1, 97, 0.5});
        Trim(Steel, {20, 16, 5.4}, {15, 18, 0.8});
        for (double X : {16.7, 23.3})
        {
            for (double Y : {11.0, 16.0, 21.0})
            {
                Trim(Yellow, {X, Y, 6.0}, {5.4, 4, 0.5});
            }
        }
        Trim(Plaster, {9, 54, 5.25}, {1.5, 43, 0.5});
        Trim(Plaster, {6, 46, 5.25}, {1.5, 27, 0.5});
        auto* Label = NewObject<UTextRenderComponent>(*It);
        Label->SetupAttachment(Face);
        Label->SetRelativeLocation({21, 62, 5.8});
        Label->SetRelativeRotation(FRotator(90, 180, 0));
        Label->SetHorizontalAlignment(EHTA_Center);
        Label->SetVerticalAlignment(EVRTA_TextCenter);
        Label->SetWorldSize(8.5f);
        Label->SetText(NSLOCTEXT("BrokenHorizon", "SecurityAccessCard", "SECURITY  /  02"));
        Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Label->SetCanEverAffectNavigation(false);
        Label->RegisterComponent();
    }
}

void ABHFirstLightShelter::FinishSupplyCases()
{
    using namespace BHFirstLight;
    // Keep the placed pickup, its transform and its visibility trace intact.
    // Attaching the trim to the supply makes it disappear with the pickup.
    for (TActorIterator<ABHSupplyBase> It(GetWorld()); It; ++It)
    {
        if (It->IsRuntimeSupply()) { continue; }
        const FName ID = It->GetPersistenceID();
        const bool bAmmo = ID == TEXT("FirstLightAmmoSupply");
        const bool bMedical = ID == TEXT("FirstLightMedicalSupply");
        const bool bVest = ID == TEXT("FirstLightArmorPlateSupply");
        if (!bAmmo && !bMedical && !bVest && ID != TEXT("FirstLightHelmetSupply")) { continue; }

        auto* Body = Cast<UStaticMeshComponent>(It->GetDefaultSubobjectByName(TEXT("SupplyMesh")));
        if (!IsValid(Body) || Body->GetStaticMesh() != GetBlockMesh() ||
            (Body->GetMaterial(0) != GetBlockMesh()->GetMaterial(0) &&
                Body->GetMaterial(0) != UMaterial::GetDefaultMaterial(MD_Surface))) { continue; }

        Body->SetForceDisableNanite(true);
        Body->SetMaterial(0, GetSurfaceMaterial(bAmmo ? Blue : bMedical ? Olive : bVest ? Rust : Steel));
        if (FitStore(*Body, ID)) { continue; }
        const auto Trim = [this, Body](ESurface Finish, FVector Center, FVector Size)
        {
            AddCaseTrim(Body, Finish, Center, Size);
        };
        // Some original cases were scaled by the map. Fit their plinths
        // in local space to the top of the compound floor at Z = 7 cm.
        const double Floor = Body->GetComponentTransform().InverseTransformPosition(
            FVector(Body->GetComponentLocation().X, Body->GetComponentLocation().Y, 7)).Z;
        if (Floor < -50) { Trim(Steel, {0, 0, (Floor - 50) / 2}, {96, 96, -50 - Floor}); }
        Trim(Steel, {0, 0, -46}, {104, 104, 10});
        Trim(bVest ? Blue : Steel, {0, 0, 44}, {104, 104, 13});
        if (bMedical)
        {
            Trim(Plaster, {0, 0, 0}, {103, 14, 58});
            Trim(Plaster, {0, 0, 0}, {14, 103, 58});
            Trim(Plaster, {0, 0, 0}, {104, 58, 14});
            Trim(Plaster, {0, 0, 0}, {58, 104, 14});
        }
        else
        {
            const ESurface Band = bAmmo ? Yellow : Plaster;
            for (double Offset : {-30.0, 30.0})
            {
                Trim(Band, {0, Offset, 0}, {103, 9, 105});
            }
            if (bAmmo) { Trim(Yellow, {0, 0, 0}, {103, 9, 105}); }
            else { Trim(bVest ? Steel : Olive, {0, 0, 4}, {104, 37, 21}); }
        }
    }
}

void ABHFirstLightShelter::FinishFieldEquipment(BHFirstLight::FLayout& Detail)
{
    using namespace BHFirstLight;
    const FRotator Front(0, 180, 0);
    // The authored checkpoint uses a prototype cylinder. Fit the sign to
    // its existing face instead of changing the actual interaction target.
    for (TActorIterator<ABHCheckpoint> It(GetWorld()); It; ++It)
    {
        auto* Body = It->FindComponentByClass<UStaticMeshComponent>();
        if (!It->ActorHasTag(TEXT("BH_Auto_FirstLight")) || !IsValid(Body) ||
            !IsValid(Body->GetMaterial(0)) || Body->GetMaterial(0)->GetFName() != TEXT("MI_PrototypeGrid_Gray")) { continue; }
        Body->SetForceDisableNanite(true);
        Body->SetMaterial(0, GetSurfaceMaterial(Olive));
        const auto& Bounds = Body->Bounds;
        const FVector Face = Bounds.Origin - FVector(Bounds.BoxExtent.X + 1, 0, 0);
        Detail.Box(Blue, Face, {7, 88, 37}, false);
        Detail.Box(Yellow, Face - FVector(1, 0, 18), {9, 88, 4}, false);
        AddSign(Face - FVector(5, 0, 0), Front, 19, NSLOCTEXT("BrokenHorizon", "CheckpointFace", "SAVE"));
        const double Bottom = Bounds.Origin.Z - Bounds.BoxExtent.Z;
        if (Bottom > 0) { Detail.Box(Steel, {Face.X + Bounds.BoxExtent.X, Face.Y, Bottom / 2}, {72, 72, Bottom}, false); }
    }

    for (TActorIterator<ABHMissionItemContainer> It(GetWorld()); It; ++It)
    {
        if (It->GetPersistenceID() != TEXT("FirstLightMissionCache01")) { continue; }
        auto* Body = Cast<UStaticMeshComponent>(It->GetRootComponent());
        if (!IsValid(Body)) { continue; }
        const bool bCard = It->GetMissionItemID() == TEXT("RedKeycard");
        if (Body->GetStaticMesh() == GetBlockMesh() &&
            Body->GetMaterial(0) == UMaterial::GetDefaultMaterial(MD_Surface))
        {
            Body->SetForceDisableNanite(true);
            Body->SetMaterial(0, GetSurfaceMaterial(Blue));
            if (!bCard || !FitStore(*Body, It->GetPersistenceID()))
            {
                const FVector Center = Body->Bounds.Origin;
                const FVector Half = Body->Bounds.BoxExtent;
                const double Base = Center.Z - Half.Z - 7;
                if (Base > 0)
                {
                    Detail.Box(Steel, {Center.X, Center.Y, 7 + Base / 2}, {Half.X * 1.92, Half.Y * 1.92, Base}, false);
                }
                Detail.Box(Yellow, {Center.X, Center.Y, Center.Z + Half.Z - 4}, {Half.X * 2 + 2, Half.Y * 2 + 2, 6}, false);
            }
        }
        if (auto* Label = It->FindComponentByClass<UTextRenderComponent>())
        {
            Label->SetWorldRotation(Front);
            Label->SetWorldSize(bCard ? 7 : 12);
            Label->SetCullDistance(bCard ? 350 : 600);
            if (bCard)
            {
                const double Depth = Body->ComponentHasTag(TEXT("BH_FL_StoreTarget")) ? 42.0 : Body->Bounds.BoxExtent.X + 1.0;
                Label->SetWorldLocation(Body->Bounds.Origin - FVector(Depth, 0, 0));
                Label->SetWorldScale3D(FVector::OneVector);
            }
        }
    }

    // Keep route data and live cargo text. The field HUD already shows
    // distant targets, so the labels at the berth are for nearby players.
    for (TActorIterator<ABHOperationSiteMarker> It(GetWorld()); It; ++It)
    {
        auto* Label = It->FindComponentByClass<UTextRenderComponent>();
        if (!IsValid(Label)) { continue; }
        const FName ID = It->GetOperationSitePersistenceID();
        if (ID == TEXT("FirstLightAttackA")) { Label->SetHiddenInGame(true); }
        if (ID == TEXT("FirstLightResupplyA") || ID == TEXT("FirstLightResupplyB"))
        {
            Label->SetWorldRotation(Front);
            Label->SetWorldSize(15);
            Label->SetCullDistance(680);
        }
    }
    for (TActorIterator<ABHFieldTransport> It(GetWorld()); It; ++It)
    {
        if (It->GetPersistenceID() != TEXT("FirstLightWatercraft01")) { continue; }
        TInlineComponentArray<UStaticMeshComponent*> Parts(*It);
        for (auto* Part : Parts)
        {
            if (Part->GetStaticMesh() != GetBlockMesh() || Part->GetMaterial(0) != UMaterial::GetDefaultMaterial(MD_Surface)) { continue; }
            Part->SetForceDisableNanite(true);
            Part->SetMaterial(0, GetSurfaceMaterial(Part->GetFName() == TEXT("CabMesh") ? Olive : Steel));
        }
        if (auto* Label = It->FindComponentByClass<UTextRenderComponent>())
        {
            Label->SetWorldRotation(Front);
            Label->SetWorldSize(12);
            Label->SetCullDistance(620);
        }
    }
}

void ABHFirstLightShelter::AddLamp(FVector Location, FLinearColor Color)
{
    auto* Lamp = NewObject<UPointLightComponent>(this);
    Lamp->SetupAttachment(GetRootComponent());
    Lamp->SetMobility(EComponentMobility::Movable);
    Lamp->SetRelativeLocation(Location);
    Lamp->SetIntensityUnits(ELightUnits::Candelas);
    Lamp->SetIntensity(6.5f);
    Lamp->SetLightColor(Color);
    Lamp->SetSourceRadius(23);
    Lamp->SetAttenuationRadius(460);
    Lamp->SetSpecularScale(0.3f);
    Lamp->SetCastShadows(false);
    Lamp->RegisterComponent();
}

void ABHFirstLightShelter::DressCheckpoint(BHFirstLight::FLayout& Detail)
{
    using namespace BHFirstLight;
    const FRotator Front(0, 180, 0);
    const auto Panel = [&Detail](ESurface Surface, FVector Center, FVector Size)
    {
        Detail.Box(Surface, Center, Size, false);
    };

    // Admin. Keep the actual pickup and the routes around the desk clear.
    Panel(Olive, {2120, 0, 306}, {26, 370, 64});
    AddSign({2103, 0, 308}, Front, 27, NSLOCTEXT("BrokenHorizon", "AdminEntry", "01  /  ADMIN"));
    Panel(Steel, {2360, 0, 331}, {46, 187, 24});
    Panel(Plaster, {2360, 0, 315}, {29, 154, 8});
    AddLamp({2375, 0, 264}, FLinearColor(1, 0.81f, 0.57f));
    Panel(Steel, {2524, 0, 164}, {7, 26, 316});
    for (double Side : {-1.0, 1.0})
    {
        Panel(Olive, {3629, Side * 298, 106}, {8, 582, 200});
        Panel(Olive, {3621, Side * 298, 229}, {8, 582, 46});
        Panel(Plaster, {3030, Side * 280, 332}, {128, 26, 27});
        AddLamp({3030, Side * 278, 270}, FLinearColor(1, 0.88f, 0.74f));
    }

    // The original door swings under the gantry. Neither the moving leaf
    // nor the full-height gap used by the squad receives a new blocker.
    Panel(Steel, {4200, 0, 292}, {44, 568, 103});
    Panel(Olive, {4173, 0, 288}, {12, 430, 79});
    AddSign({4163, 0, 289}, Front, 31, NSLOCTEXT("BrokenHorizon", "SecurityEntry", "02  /  SECURITY"));
    AddSign({4226, 0, 284}, FRotator::ZeroRotator, 38, NSLOCTEXT("BrokenHorizon", "SecurityExit", "ADMIN"));
    for (double Side : {-1.0, 1.0})
    {
        Panel(Steel, {4200, Side * 253, 265}, {46, 45, 170});
        Panel(Steel, {4200, Side * 260, 182}, {222, 122, 7});
    }

    // Reverse signs keep the route legible from the solid east wall.
    Panel(Steel, {5570, 0, 343}, {39, 610, 61});
    Panel(Olive, {5546, 0, 343}, {12, 412, 56});
    AddSign({5536, 0, 343}, Front, 27, NSLOCTEXT("BrokenHorizon", "CommsEntry", "03  /  COMMS"));
    AddSign({5594, 0, 343}, FRotator::ZeroRotator, 35, NSLOCTEXT("BrokenHorizon", "CommsExit", "SECURITY"));
    for (double Side : {-1.0, 1.0})
    {
        Panel(Plaster, {6000, Side * 215, 7.6}, {2310, 8, 0.6});
        Panel(Steel, {6000, Side * 280, 343}, {921, 51, 19});
        Panel(Olive, {6000, Side * 267, 208}, {909, 8, 62});
        Panel(Steel, {6000, Side * 268, 37}, {907, 10, 62});
        for (double X : {5550.0, 5850.0, 6150.0, 6450.0})
        {
            Panel(Steel, {X, Side * 280, 175}, {25, 43, 350});
        }
        Detail.Beam(Steel, {5570, Side * 269, 240}, {5570, Side * 177, 332}, 15);
        Panel(Steel, {7382, Side * 314, 175}, {30, 32, 350});
        Panel(Rust, {7380, Side * 604, 208}, {22, 536, 62});
    }
    Panel(Steel, {7381, 0, 334}, {29, 1808, 33});
    Panel(Olive, {7374, 0, 213}, {33, 600, 154});
    AddSign({7353, 0, 226}, Front, 36, NSLOCTEXT("BrokenHorizon", "CommsWall", "KORONA"));
    // The wall across the end of Comms is solid. Point players back to
    // the two lanes around its outside, then mark the actual rally floor.
    AddSign({7353, 0, 169}, Front, 26, NSLOCTEXT("BrokenHorizon", "RallyDetour",
        "RALLY 04  /  RETURN VIA OUTER LANES"));
    Panel(Olive, {7424, 0, 222}, {10, 590, 142});
    AddSign({7432, 0, 233}, FRotator::ZeroRotator, 37, NSLOCTEXT("BrokenHorizon", "RallySign", "04  /  RALLY"));
    AddSign({7432, 0, 177}, FRotator::ZeroRotator, 24, NSLOCTEXT("BrokenHorizon", "RallyFloor", "EXTRACTION ZONE"));
    AddLamp({7550, 0, 282}, FLinearColor(1, 0.84f, 0.67f));
    for (double Side : {-1.0, 1.0})
    {
        Panel(Steel, {7430, Side * 308, 159}, {36, 30, 315});
        Panel(Steel, {4792, Side * 866, 247}, {64, 142, 91});
        AddSign({4757, Side * 866, 247}, Front, 32, NSLOCTEXT("BrokenHorizon", "RallyTurn", "04"));
    }

    // Aerials rise directly from the existing compound wall.
    for (double Y : {-246.0, -163.0, 260.0})
    {
        const double Height = Y == -163 ? 540 : 344;
        Panel(Steel, {7400, Y, 340 + Height / 2}, {13, 13, Height});
        Panel(Plaster, {7400, Y, 313 + Height}, {21, 21, 124});
        Panel(Rust, {7400, Y, 384 + Height}, {24, 24, 18});
    }
}
