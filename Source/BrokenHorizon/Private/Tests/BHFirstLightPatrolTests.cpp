#if WITH_DEV_AUTOMATION_TESTS

#include "BHArmoredThreat.h"
#include "BHCharacter.h"
#include "BHFieldTransport.h"
#include "BHFirstLightPatrol.h"
#include "BHHealthComponent.h"
#include "BHPlayerResolver.h"
#include "BHTacticalSupportZone.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/DefaultPawn.h"
#include "GameFramework/PlayerController.h"
#include "Misc/AutomationTest.h"
#include "Misc/Guid.h"
#include "Misc/ScopeExit.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBHFirstLightMountTest,
    "BrokenHorizon.FirstLight.Patrol.TraverseAndSight",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBHFirstLightMountTest::RunTest(const FString& Parameters)
{
    using namespace BHFirstLight::Patrol;
    const FString Map = TEXT("UEDPIE_2_L_FirstLight_Graybox");
    const FName ID = TEXT("FirstLightArmoredThreat01");
    TestTrue(TEXT("Only the recorded marker and new parking space"),
        Matches(Map, ID, true, FVector(7600, 300, 120)) && Matches(Map, ID, true, Center) &&
        !Matches(Map, ID, false, Center) && !Matches(Map, ID, true, FVector(2100, 0, 0)) &&
        !Matches(Map, TEXT("Deputy"), true, Center) && !Matches(TEXT("EasternDepot"), ID, true, Center));

    FRotator Aim;
    TestFalse(TEXT("No point blank shot through the mount"), SolveShot(Hinge, Aim));
    TestFalse(TEXT("Rear deck hides close targets"), SolveShot(Center + FVector(220, 0, 60), Aim));
    TestFalse(TEXT("Cannot point straight up"), SolveShot(Hinge + FVector(0, 0, 700), Aim));
    for (const FVector Target : {FVector(8925, 300, 60), FVector(7100, -210, 150),
        FVector(8125, 1110, 157), FVector(8125, -1110, 157), FVector(8720, 410, 410)})
    {
        TestTrue(TEXT("Target within elevation arc"), SolveShot(Target, Aim));
        const auto Transform = HeadTransform(Aim);
        TestTrue(TEXT("Fixed physical pivot"),
            Transform.TransformPosition(HeadOffset / MountScale).Equals(Hinge, 0.01));
        TestTrue(TEXT("Source barrels face the ray"),
            Transform.TransformVectorNoScale(FVector::RightVector).Equals(Aim.Vector(), 0.0001));
        TestTrue(TEXT("Compensates for offset to the bore"),
            (Target - Muzzle(Aim)).GetSafeNormal().Equals(Aim.Vector(), 0.0001));
    }
    FRotator Current = FRotator::ZeroRotator;
    TestFalse(TEXT("Hold fire during the turn"), Traverse(Current, FRotator(0, 90, 0), 0.25f));
    TestTrue(TEXT("Slew at 120 degrees per second"), Current.Equals(FRotator(0, 30, 0), 0.01));
    TestTrue(TEXT("Can fire at alignment"), Traverse(Current, FRotator(0, 90, 0), 0.5f));
    Current = FRotator(0, 178, 0);
    TestTrue(TEXT("Cross the yaw seam on the short arc"), Traverse(Current, FRotator(0, -178, 0), 0.25f));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBHFirstLightPatrolTest,
    "BrokenHorizon.FirstLight.Patrol.CoverAndContact",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBHFirstLightPatrolTest::RunTest(const FString& Parameters)
{
    using namespace BHFirstLight::Patrol;
    const FString Name = TEXT("BHPatrol_") + FGuid::NewGuid().ToString(EGuidFormats::Digits) +
        TEXT("_L_FirstLight_Graybox");
    UPackage* Package = NewObject<UPackage>(nullptr, FName(*(TEXT("/Temp/") + Name)), RF_Transient);
    TStrongObjectPtr<UGameInstance> Instance(NewObject<UGameInstance>());
    TStrongObjectPtr<UWorld> World(UWorld::CreateWorld(EWorldType::Game, false, FName(*Name), Package));
    if (!TestNotNull(TEXT("Patrol fixture"), World.Get())) { return false; }
    if (GEngine) { GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World.Get()); }
    World->SetGameInstance(Instance.Get());
    ON_SCOPE_EXIT
    {
        World->SetGameInstance(nullptr);
        World->DestroyWorld(false);
        if (GEngine) { GEngine->DestroyWorldContext(World.Get()); }
    };
    const FURL URL(nullptr, TEXT("/Temp/BHPatrol?game=/Script/Engine.GameModeBase"), TRAVEL_Absolute);
    if (!TestTrue(TEXT("Game mode"), World->SetGameMode(URL))) { return false; }
    World->InitializeActorsForPlay(URL);
    auto* Threat = World->SpawnActor<ABHArmoredThreat>(FVector(7600, 300, 120), FRotator(0, 180, 180));
    if (!TestNotNull(TEXT("Authored threat"), Threat)) { return false; }
    auto* Key = FindFProperty<FNameProperty>(ABHArmoredThreat::StaticClass(), TEXT("PersistenceID"));
    if (!TestNotNull(TEXT("Authored key"), Key)) { return false; }
    Key->SetPropertyValue_InContainer(Threat, TEXT("FirstLightArmoredThreat01"));
    Threat->Tags.Add(TEXT("BH_Auto_FirstLight_ArmoredThreat"));
    // Editor placement supplies an absolute root pose. SpawnActor composes
    // the requested pose with the constructor's 35 cm relative root offset.
    Threat->SetActorLocationAndRotation(FVector(7600, 300, 120), FRotator(0, 180, 180));
    if (!TestTrue(TEXT("Exact map marker"), Matches(World->GetMapName(), Threat->GetPersistenceID(),
        Threat->ActorHasTag(TEXT("BH_Auto_FirstLight_ArmoredThreat")), Threat->GetActorLocation())))
    {
        return false;
    }
    Threat->DispatchBeginPlay();
    TestTrue(TEXT("Upright, west facing, clear of stockpile"),
        Threat->GetActorLocation().Equals(Center, 0.1) &&
        Threat->GetActorRotation().Equals(FRotator(0, 180, 0), 0.1));
    TInlineComponentArray<UStaticMeshComponent*> Parts(Threat);
    TestEqual(TEXT("Seven collision meshes and one moving head in graybox"), Parts.Num(), 8);

    const auto CrossPad = [&World](double Y)
    {
        FHitResult Hit;
        World->SweepSingleByChannel(Hit, FVector(7800, Y, 99), FVector(8500, Y, 99),
            FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(42.f, 90.f));
        return Hit.GetActor();
    };
    TestTrue(TEXT("Vehicle blocks movement"), CrossPad(410) == Threat);
    for (double Y : {-1110., 0., 240., 560., 1110.})
    {
        TestNull(TEXT("Clear passing lane"), CrossPad(Y));
    }
    for (const FVector Part : {Center, Cabin.GetCenter(), Mount.GetCenter(), Center + FVector(143, 80, -65)})
    {
        FHitResult Hit;
        World->LineTraceSingleByChannel(Hit, Part + FVector(0, 300, 0), Part, ECC_Visibility);
        TestTrue(TEXT("Wheel, body, cabin and roof mount are real sight blockers"), Hit.GetActor() == Threat);
    }

    auto* PC = World->SpawnActor<APlayerController>();
    auto* Pawn = World->SpawnActor<ADefaultPawn>(FVector(8650, 100, 100), FRotator::ZeroRotator);
    if (!TestTrue(TEXT("Observer"), PC && Pawn)) { return false; }
    PC->Possess(Pawn);
    AActor* Actor = Threat;
    Actor->Tick(0.25f);
    TestTrue(TEXT("Real server contact"), Threat->HasPlayerContact() && Threat->GetCurrentTarget() == Pawn);
    auto* Smoke = World->SpawnActor<ABHTacticalSupportZone>(FVector(8420, 300, 125), FRotator::ZeroRotator);
    if (!TestNotNull(TEXT("Existing smoke screen"), Smoke)) { return false; }
    Smoke->InitializeSupport(EBHTacticalSupportType::SmokeScreen, nullptr);
    Actor->Tick(0.25f);
    TestTrue(TEXT("Smoke breaks tracking"), !Threat->HasPlayerContact() && !Threat->GetCurrentTarget());
    Smoke->SetActorLocation(FVector(2000, 0, 0));
    Actor->Tick(0.25f);
    TestTrue(TEXT("Sight restored outside the cloud"), Threat->GetCurrentTarget() == Pawn);

    auto* PartnerPC = World->SpawnActor<APlayerController>();
    auto* Partner = World->SpawnActor<ABHCharacter>(FVector(8500, 540, 97), FRotator::ZeroRotator);
    auto* Down = FindFProperty<FBoolProperty>(ABHCharacter::StaticClass(), TEXT("bPlayerIncapacitated"));
    if (!TestTrue(TEXT("Partner and casualty state"), PartnerPC && Partner && Down)) { return false; }
    PartnerPC->Possess(Partner);
    Partner->GetHealthComponent()->ReviveAtHealth(1.0f);
    Actor->Tick(0.25f);
    TestTrue(TEXT("A standing fighter at one HP can still be targeted"), Threat->GetCurrentTarget() == Partner);
    Down->SetPropertyValue_InContainer(Partner, true);
    Actor->Tick(0.25f);
    TestTrue(TEXT("Pass over the nearer casualty"), !BHPlayerResolver::CanBeTargeted(Partner) &&
        Threat->GetCurrentTarget() == Pawn);
    Down->SetPropertyValue_InContainer(Partner, false);
    Partner->GetHealthComponent()->ReviveAtHealth(35.0f);
    Actor->Tick(0.25f);
    TestTrue(TEXT("Reacquire after revival"), Threat->GetCurrentTarget() == Partner);
    auto* Transport = World->SpawnActor<ABHFieldTransport>(FVector(8900, 900, 0), FRotator::ZeroRotator);
    if (!TestNotNull(TEXT("Transport"), Transport)) { return false; }
    TestFalse(TEXT("No unattended vehicle target"), BHPlayerResolver::CanBeTargeted(Transport));
    Transport->Interact_Implementation(Partner);
    TestTrue(TEXT("Driver aboard"), PartnerPC->GetPawn() == Transport &&
        Transport->GetOccupant() == Partner && BHPlayerResolver::CanBeTargeted(Transport));
    Down->SetPropertyValue_InContainer(Partner, true);
    TestFalse(TEXT("Do not follow a downed driver"), BHPlayerResolver::CanBeTargeted(Transport));
    Actor->Tick(0.25f);
    TestTrue(TEXT("Keep the active fighter"), Threat->GetCurrentTarget() == Pawn);

    TestTrue(TEXT("Armor orientation survives the correction"),
        FMath::IsNearlyEqual(Threat->ApplyAntiVehicleDamage(100, Center - FVector(80, 0, 0), Pawn), 15.f, 0.01f));
    Threat->ApplyAntiVehicleDamage(500, Center + FVector(80, 0, 0), Pawn);
    TestTrue(TEXT("Destroyed threat releases target immediately"),
        Threat->GetArmorIntegrityFraction() == 0 && !Threat->HasPlayerContact() && !Threat->GetCurrentTarget());
    Actor->Tick(3.f);
    TestTrue(TEXT("Cannot reacquire but still provides cover"),
        !Threat->HasPlayerContact() && !Threat->GetCurrentTarget() && CrossPad(410) == Threat);
    return true;
}

#endif
