#if WITH_DEV_AUTOMATION_TESTS

#include "BHDoor.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "UObject/StrongObjectPtr.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBHDoorPassageTest,
    "BrokenHorizon.Gameplay.Interaction.DoorPassage",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBHDoorPassageTest::RunTest(const FString& Parameters)
{
    TStrongObjectPtr<UWorld> World(UWorld::CreateWorld(EWorldType::Game, false));
    if (!TestNotNull(TEXT("Transient passage world"), World.Get())) { return false; }
    ON_SCOPE_EXIT { World->DestroyWorld(false); };

    FActorSpawnParameters Spawn;
    Spawn.ObjectFlags |= RF_Transient;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Door = World->SpawnActor<ABHDoor>(FVector(4200, -50, 0), FRotator::ZeroRotator, Spawn);
    auto* First = World->SpawnActor<APawn>(Spawn);
    auto* Second = World->SpawnActor<APawn>(Spawn);
    if (!TestNotNull(TEXT("Door"), Door) || !TestNotNull(TEXT("First follower"), First) ||
        !TestNotNull(TEXT("Second follower"), Second)) { return false; }

    auto* Leaf = Door->FindComponentByClass<UStaticMeshComponent>();
    if (!TestNotNull(TEXT("Door leaf"), Leaf)) { return false; }
    Leaf->SetRelativeLocation(FVector(0, 100, 100));
    FTransform Passage;
    Door->RestoreUnlockedState(true);
    TestFalse(TEXT("An unlocked but closed door has no passage"), Door->GetOpenPassage(Passage));
    TestFalse(TEXT("A closed door cannot be reserved"), Door->TryReservePassage(First));
    Door->RestoreUnlockedState(false);
    TestTrue(TEXT("Breach starts the swing"), Door->BreachDoor(nullptr));
    Door->Tick(0.1f);
    TestFalse(TEXT("The moving leaf still blocks passage"), Door->GetOpenPassage(Passage));
    TestFalse(TEXT("No reservation during the swing"), Door->TryReservePassage(First));

    Door->Tick(0.25f);
    if (!TestTrue(TEXT("Fully swung door exposes a passage"), Door->GetOpenPassage(Passage))) { return false; }
    TestTrue(TEXT("The passage stays at the closed leaf centre"),
        Passage.GetLocation().Equals(FVector(4200, 50, 0)));
    TestTrue(TEXT("The passage faces across the original opening"),
        Passage.GetUnitAxis(EAxis::X).Equals(FVector::ForwardVector));
    TestFalse(TEXT("A null follower cannot reserve"), Door->TryReservePassage(nullptr));
    TestTrue(TEXT("First follower reserves the opening"), Door->TryReservePassage(First));
    TestFalse(TEXT("Second follower waits"), Door->TryReservePassage(Second));

    // Advance only this transient world's clock around the 0.35 second lease.
    World->TimeSeconds += 0.2;
    TestTrue(TEXT("First follower renews in transit"), Door->TryReservePassage(First));
    World->TimeSeconds += 0.2;
    TestFalse(TEXT("Renewal outlasts the original expiry"), Door->TryReservePassage(Second));
    World->TimeSeconds += 0.2;
    TestTrue(TEXT("Interrupted renewal releases the opening"), Door->TryReservePassage(Second));
    TestFalse(TEXT("The returning follower must queue"), Door->TryReservePassage(First));
    return true;
}

#endif
