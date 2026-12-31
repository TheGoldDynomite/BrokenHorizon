#if WITH_DEV_AUTOMATION_TESTS

#include "BHAmmoSupply.h"
#include "BHArmorSupply.h"
#include "BHFirstLightSite.h"
#include "BHMedicalSupply.h"
#include "BHSupplyBase.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/Guid.h"
#include "Misc/ScopeExit.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBHFirstLightSupplyTest,
    "BrokenHorizon.FirstLight.Supplies.CorridorDrops",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBHFirstLightSupplyTest::RunTest(const FString& Parameters)
{
    // A transient physics world with the same map suffix as a local PIE copy.
    const FString Name = TEXT("BHDrop_") + FGuid::NewGuid().ToString(EGuidFormats::Digits) +
        TEXT("_L_FirstLight_Graybox");
    UPackage* Package = NewObject<UPackage>(nullptr, FName(*(TEXT("/Temp/") + Name)), RF_Transient);
    TStrongObjectPtr<UWorld> World(UWorld::CreateWorld(EWorldType::Game, false, FName(*Name), Package));
    if (!TestNotNull(TEXT("Drop fixture"), World.Get())) { return false; }
    if (GEngine) { GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World.Get()); }
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        if (GEngine) { GEngine->DestroyWorldContext(World.Get()); }
    };

    auto* Ground = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Ground actor"), Ground)) { return false; }
    auto* Surface = NewObject<UBoxComponent>(Ground);
    Ground->SetRootComponent(Surface);
    Surface->InitBoxExtent(FVector(200, 200, 10));
    Surface->SetWorldLocation(FVector(6100, 0, -3));
    Surface->SetCollisionObjectType(ECC_WorldStatic);
    Surface->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Surface->SetCollisionResponseToAllChannels(ECR_Block);
    Surface->SetGenerateOverlapEvents(false);
    Surface->RegisterComponent();

    // A placed actor supplies the origin without a soldier AI or game instance.
    auto* Origin = World->SpawnActor<ABHMedicalSupply>(FVector(6100, 0, 97), FRotator::ZeroRotator);
    if (!TestNotNull(TEXT("Source"), Origin)) { return false; }
    auto* Placed = Origin->FindComponentByClass<UStaticMeshComponent>();
    if (!TestNotNull(TEXT("Original mesh"), Placed)) { return false; }
    const auto Original = Placed->GetStaticMesh();
    ABHFirstLightSite::FitCorridorDrop(*Origin, *Placed);
    TestTrue(TEXT("Keep authored pickup"), Placed->GetStaticMesh() == Original &&
        !Origin->ActorHasTag(TEXT("BH_FL_DropTarget")));

    const FVector Ammo = ABHFirstLightSite::SupplyDropLocation(*Origin, true);
    const FVector Aid = ABHFirstLightSite::SupplyDropLocation(*Origin, false);
    TestTrue(TEXT("Separate items on raised compound floor"),
        Ammo.Equals(FVector(6100, -21, 7), 0.1) && Aid.Equals(FVector(6100, 21, 7), 0.1));
    auto* Tin = World->SpawnActor<ABHAmmoSupply>(Ammo, FRotator::ZeroRotator);
    auto* Pouch = World->SpawnActor<ABHMedicalSupply>(Aid, FRotator::ZeroRotator);
    if (!TestNotNull(TEXT("Ammo actor"), Tin) || !TestNotNull(TEXT("Aid actor"), Pouch)) { return false; }
    Tin->ConfigureRuntimePickup(17);
    Pouch->ConfigureRuntimePickup();

    const auto LookAt = [&World](const FVector& Location)
    {
        FHitResult Hit;
        World->LineTraceSingleByChannel(Hit, Location + FVector(0, 0, 160), Location, ECC_Visibility);
        return Hit.GetActor();
    };
    for (ABHSupplyBase* Item : TArray<ABHSupplyBase*>{Tin, Pouch})
    {
        auto* Target = Item->FindComponentByClass<UStaticMeshComponent>();
        if (!TestNotNull(TEXT("Visibility target"), Target)) { return false; }
        ABHFirstLightSite::FitCorridorDrop(*Item, *Target);
        ABHFirstLightSite::FitCorridorDrop(*Item, *Target);
        TInlineComponentArray<UStaticMeshComponent*> Parts(Item);
        TestEqual(TEXT("No duplicate parts without art"), Parts.Num(), 1);
        TestTrue(TEXT("Visible fallback meets the floor"), Target->GetStaticMesh() &&
            !Target->bHiddenInGame && FMath::IsNearlyEqual(Target->Bounds.GetBox().Min.Z, 7.0, 0.1));
        TestTrue(TEXT("No navigation, physics or overlap"),
            !Target->CanEverAffectNavigation() && !Target->IsPhysicsCollisionEnabled() &&
            !Target->GetGenerateOverlapEvents() && !Target->GetIsReplicated());
        TestTrue(TEXT("Can pick out each drop"), LookAt(Item->GetActorLocation()) == Item);
    }
    TestEqual(TEXT("Keep the configured transfer"), Tin->GetReserveAmmoAmount(), 17);
    Tin->RestoreConsumedState(true);
    TestTrue(TEXT("Only the remaining pouch responds"), Tin->IsHidden() && LookAt(Ammo) != Tin && LookAt(Aid) == Pouch);

    // A new viewer already has the map's store, but no copy of an old
    // runtime drop. Only the former needs a hidden actor channel nearby.
    const FVector Nearby(6100, 120, 160);
    const FVector Distant(1000000, 0, 0);
    Origin->RestoreConsumedState(true);
    TestTrue(TEXT("Nearby late join learns a placed store was spent"),
        Origin->IsNetRelevantFor(Ground, Ground, Nearby) && Origin->IsHidden() &&
        Placed->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
    TestFalse(TEXT("A spent store still respects its cull distance"),
        Origin->IsNetRelevantFor(Ground, Ground, Distant));
    TestFalse(TEXT("A spent runtime drop needs no late-join channel"),
        Tin->IsNetRelevantFor(Ground, Ground, Nearby));
    Origin->RestoreConsumedState(false);
    TestTrue(TEXT("An available store returns to its normal query state"),
        !Origin->IsHidden() && !Origin->IsConsumed() &&
        Placed->GetCollisionEnabled() == ECollisionEnabled::QueryOnly);

    Origin->SetActorLocation(FVector(15000, 29000, 260));
    TestTrue(TEXT("A remote site keeps its existing offsets"),
        ABHFirstLightSite::SupplyDropLocation(*Origin, true).Equals(FVector(15000, 29000, 272)) &&
        ABHFirstLightSite::SupplyDropLocation(*Origin, false).Equals(FVector(15018, 29000, 272)));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBHFirstLightPlacedStoreTest,
    "BrokenHorizon.FirstLight.Supplies.PlacedDefaults",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBHFirstLightPlacedStoreTest::RunTest(const FString& Parameters)
{
    TStrongObjectPtr<UWorld> World(UWorld::CreateWorld(EWorldType::Game, false));
    if (!TestNotNull(TEXT("Placed store fixture"), World.Get())) { return false; }
    if (GEngine) { GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World.Get()); }
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        if (GEngine) { GEngine->DestroyWorldContext(World.Get()); }
    };

    // Reproduce the stale serialized values without editing the map or CDO.
    auto* HelmetClass = LoadClass<ABHArmorSupply>(nullptr, TEXT("/Game/BrokenHorizon/Core/BP_HelmetSupply.BP_HelmetSupply_C"));
    auto* MedicalClass = LoadClass<ABHMedicalSupply>(nullptr, TEXT("/Game/BrokenHorizon/Core/BP_MedicalSupply.BP_MedicalSupply_C"));
    if (!TestNotNull(TEXT("Project helmet"), HelmetClass) || !TestNotNull(TEXT("Project medicine"), MedicalClass))
    {
        return false;
    }

    const auto* ID = FindFProperty<FNameProperty>(ABHSupplyBase::StaticClass(), TEXT("PersistenceID"));
    const auto* Text = FindFProperty<FTextProperty>(ABHSupplyBase::StaticClass(), TEXT("InteractionText"));
    const auto* Helmet = FindFProperty<FFloatProperty>(ABHArmorSupply::StaticClass(), TEXT("HelmetDurabilityAmount"));
    const auto* Vest = FindFProperty<FFloatProperty>(ABHArmorSupply::StaticClass(), TEXT("BodyArmorDurabilityAmount"));
    if (!TestTrue(TEXT("Expected placed fields"), ID && Text && Helmet && Vest)) { return false; }
    const auto Check = [&](FName Key, float Body, bool bFix)
    {
        auto* Item = World->SpawnActor<ABHArmorSupply>(HelmetClass);
        if (!TestNotNull(TEXT("Armor fixture"), Item)) { return; }
        ID->SetPropertyValue_InContainer(Item, Key);
        Text->SetPropertyValue_InContainer(Item, FText::FromString(TEXT("Install Armor Plate")));
        Helmet->SetPropertyValue_InContainer(Item, 0.0f);
        Vest->SetPropertyValue_InContainer(Item, Body);
        Item->DispatchBeginPlay();
        TestEqual(TEXT("Only the obsolete helmet restores helmet durability"),
            Helmet->GetPropertyValue_InContainer(Item), bFix ? 45.0f : 0.0f);
        TestEqual(TEXT("The helmet never grants a plate"),
            Vest->GetPropertyValue_InContainer(Item), bFix ? 0.0f : Body);
        TestEqual(TEXT("Prompt agrees with equipment"), Item->GetInteractionText_Implementation().BuildSourceString(),
            bFix ? FString(TEXT("Replace Helmet")) : FString(TEXT("Install Armor Plate")));
    };
    Check(TEXT("FirstLightHelmetSupply"), 50.0f, true);
    Check(TEXT("FirstLightArmorPlateSupply"), 50.0f, false);
    Check(TEXT("FirstLightHelmetSupply"), 25.0f, false);

    auto* Aid = World->SpawnActor<ABHMedicalSupply>(MedicalClass);
    if (!TestNotNull(TEXT("Medical fixture"), Aid)) { return false; }
    ID->SetPropertyValue_InContainer(Aid, FName(TEXT("FirstLightMedicalSupply")));
    Text->SetPropertyValue_InContainer(Aid, FText::FromString(TEXT("Apply Field Dressing")));
    Aid->DispatchBeginPlay();
    TestEqual(TEXT("Medical prompt describes restocking"),
        Aid->GetInteractionText_Implementation().BuildSourceString(), FString(TEXT("Restock Medical Supplies")));
    return true;
}
#endif
