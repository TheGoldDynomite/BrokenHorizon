#if WITH_DEV_AUTOMATION_TESTS

#include "BHDoor.h"
#include "BHDoorEvasion.h"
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBHDoorEvasionTest,
    "BrokenHorizon.Gameplay.Interaction.DoorEvasion",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBHDoorEvasionTest::RunTest(const FString& Parameters)
{
    using namespace BHDoorEvasion;
    const FVector Lane(-100, 25, 88);
    const FVector Grenade(30, 100, 88);
    const auto Clipped = PlanExit(Lane, Grenade, 500);
    TestTrue(TEXT("Clipped retreat stays centred and requests a turn at the Admin wall"),
        Clipped.Goal.Equals(FVector(-400, 0, 88)) && Clipped.WallRun == 500);
    const auto Exact = PlanExit(Lane, Grenade, 300);
    TestTrue(TEXT("Reaching the wall without clipping needs no turn"),
        Exact.Goal.Equals(Clipped.Goal) && Exact.WallRun == 0);
    const auto Outbound = PlanExit(Lane, FVector(-200, 100, 88), 600);
    TestTrue(TEXT("Compound exit stays centred through the leaf and continues straight"),
        Outbound.Goal.Equals(FVector(500, 0, 88)) && Outbound.WallRun == 0);

    const FVector Clear(-289, 0, 88);
    const FVector Safe = WallGoal(Clear, Grenade, Clipped.WallRun, false);
    const FVector Opposite = WallGoal(Clear, Grenade, Clipped.WallRun, true);
    TestTrue(TEXT("Clear of the leaf the preferred route runs away along the wall"),
        Safe.Equals(FVector(-320, -500, 88)) && CanRunAlongWall(Clear, Grenade, Safe));
    const FVector Mirrored(30, -100, 88);
    TestTrue(TEXT("A grenade on the other side reverses the preferred route"),
        Opposite.Equals(FVector(-320, 500, 88)) && WallGoal(Clear, Mirrored, 500, false).Equals(Opposite) &&
        CanRunAlongWall(Clear, Mirrored, Opposite));
    TestFalse(TEXT("Do not turn until the follower has cleared the leaf"),
        CanRunAlongWall(FVector(-200, 0, 88), Grenade, Safe));
    TestFalse(TEXT("Projection cannot take the follower back into the doorway"),
        CanRunAlongWall(Clear, Grenade, FVector(-200, -500, 88)));
    TestFalse(TEXT("Projection cannot take the follower through the Admin wall"),
        CanRunAlongWall(Clear, Grenade, FVector(-401, -500, 88)));
    TestFalse(TEXT("A collapsed lateral projection is not a wall run"),
        CanRunAlongWall(Clear, Grenade, FVector(-320, -50, 88)));
    TestTrue(TEXT("The alternate endpoint is farther from the grenade"),
        FVector::DistSquared(Opposite, Grenade) > FVector::DistSquared(Clear, Grenade));
    TestFalse(TEXT("Reject a farther endpoint if the route initially approaches the grenade"),
        CanRunAlongWall(Clear, Grenade, Opposite));
    return true;
}

#endif
