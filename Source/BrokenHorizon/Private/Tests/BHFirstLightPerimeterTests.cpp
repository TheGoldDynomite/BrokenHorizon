#if WITH_DEV_AUTOMATION_TESTS

#include "BHFirstLightPerimeter.h"
#include "Components/BoxComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "UObject/StrongObjectPtr.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBHFirstLightPerimeterTest,
    "BrokenHorizon.FirstLight.Perimeter.OutsideLanes",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBHFirstLightPerimeterTest::RunTest(const FString& Parameters)
{
    TStrongObjectPtr<UWorld> World(UWorld::CreateWorld(EWorldType::Game, false));
    if (!TestNotNull(TEXT("Physics fixture"), World.Get())) { return false; }
    if (GEngine) { GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World.Get()); }
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        if (GEngine) { GEngine->DestroyWorldContext(World.Get()); }
    };

    AActor* Floor = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Floor"), Floor)) { return false; }
    auto* Surface = NewObject<UBoxComponent>(Floor);
    Surface->SetMobility(EComponentMobility::Static);
    Floor->SetRootComponent(Surface);
    Surface->InitBoxExtent(FVector(50));
    Surface->SetWorldTransform(FTransform(FRotator::ZeroRotator, FVector(4200, 0, -25), FVector(90, 30, 0.5)));
    Surface->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Surface->RegisterComponent();

    UBoxComponent* Pad = NewObject<UBoxComponent>(Floor);
    Pad->InitBoxExtent(FVector(900, 700, 25));
    Pad->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Pad->RegisterComponent();
    BHFirstLight::ProtectWalkableEdges(*Pad);
    TestNull(TEXT("No edge on a separate facility pad"),
        Floor->FindComponentByTag<UBoxComponent>(TEXT("FirstLightFootBoundary")));

    BHFirstLight::ProtectWalkableEdges(*Surface);
    BHFirstLight::ProtectWalkableEdges(*Surface);
    TInlineComponentArray<UBoxComponent*> Boxes(Floor);
    TestEqual(TEXT("Two inputs and four edges after repeated setup"), Boxes.Num(), 6);
    for (UBoxComponent* Edge : Boxes)
    {
        if (Edge == Surface || Edge == Pad) { continue; }
        TestTrue(TEXT("Runtime edge"), Edge->HasAnyFlags(RF_Transient) && Edge->IsRegistered());
        TestFalse(TEXT("No navigation change"), Edge->CanEverAffectNavigation());
        TestFalse(TEXT("No interaction overlap"), Edge->GetGenerateOverlapEvents());
        TestFalse(TEXT("No rigid-body collision"), Edge->IsPhysicsCollisionEnabled());
        TestFalse(TEXT("No component replication"), Edge->GetIsReplicated());
    }

    auto Blocked = [&](FVector From, FVector To, ECollisionChannel Channel = ECC_Pawn)
    {
        FHitResult Hit;
        return World->SweepSingleByChannel(Hit, From, To, FQuat::Identity, Channel,
            FCollisionShape::MakeCapsule(42.0f, 90.0f));
    };
    for (const double Side : {-1.0, 1.0})
    {
        const FVector Inside(5000, Side * 1370, 97);
        const FVector Outside(5000, Side * 1680, 97);
        TestTrue(TEXT("Fleeing fighter cannot run off the rim"), Blocked(Inside, Outside));
        TestTrue(TEXT("Jump cannot clear the rim"),
            Blocked(Inside + FVector(0, 0, 210), Outside + FVector(0, 0, 210)));
        TestFalse(TEXT("Outer lane still reaches Rally"),
            Blocked({4585, Side * 1110, 97}, {8595, Side * 1110, 97}));
        TestFalse(TEXT("Visibility stays clear"), Blocked(Inside, Outside, ECC_Visibility));
        TestFalse(TEXT("Camera stays clear"), Blocked(Inside, Outside, ECC_Camera));
    }
    TestTrue(TEXT("Shelter end"), Blocked({0, 800, 97}, {-460, 800, 97}));
    TestTrue(TEXT("Landing end on foot"), Blocked({8500, 300, 97}, {8900, 300, 97}));
    TestFalse(TEXT("Ferry can leave for the far bank"),
        Blocked({8500, 300, 97}, {8900, 300, 97}, ECC_WorldDynamic));
    return true;
}

#endif
