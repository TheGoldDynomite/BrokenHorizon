#if WITH_DEV_AUTOMATION_TESTS

#include "BHFirstLightPass.h"
#include "BHOperationSiteMarker.h"
#include "BHSaveGame.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "UObject/StrongObjectPtr.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBHNorthPassLayoutTest,
    "BrokenHorizon.Missions.NorthPass.PlacementAndApproaches",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBHNorthPassLayoutTest::RunTest(const FString& Parameters)
{
    TStrongObjectPtr<UWorld> World(UWorld::CreateWorld(EWorldType::Game, false));
    if (!TestNotNull(TEXT("Transient world"), World.Get())) { return false; }
    ON_SCOPE_EXIT { World->DestroyWorld(false); };

    FActorSpawnParameters Spawn;
    Spawn.ObjectFlags |= RF_Transient;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Marker = World->SpawnActor<ABHOperationSiteMarker>(FVector(-9500, -4500, 40), FRotator::ZeroRotator, Spawn);
    if (!TestNotNull(TEXT("Defense A reference marker"), Marker)) { return false; }
    Marker->ConfigureOperationSite(TEXT("FirstLightDefenseA"), TEXT("Defense"), TEXT("A_Hold"), NAME_None, FText::GetEmpty());
    TestFalse(TEXT("A matching marker in an unrelated world cannot start the pass"), ABHFirstLightPass::Supports(*Marker));
    const FVector Center = ABHFirstLightPass::ObjectiveFor(*Marker);
    TestEqual(TEXT("Radio post is west of the defense pad"), Center, FVector(-17500, -4500, 40));
    TestFalse(TEXT("The original defense pad is outside the pass"), ABHFirstLightPass::ContainsPosition(Marker->GetActorLocation(), Center));
    TestFalse(TEXT("A legacy compound assault is outside the pass"), ABHFirstLightPass::ContainsPosition(FVector(6100, 0, 40), Center));
    TestTrue(TEXT("The approach and radio are in the pass"),
        ABHFirstLightPass::ContainsPosition(Center + FVector(0, ABHFirstLightPass::ApproachDistance, 50), Center) &&
        ABHFirstLightPass::ContainsPosition(Center + FVector(0, -170, 82), Center));

    for (int32 Wave = 1; Wave <= 3; ++Wave)
    {
        TSet<FVector> Slots;
        const int32 Count = Wave == 1 ? 6 : 3;
        for (int32 Unit = 0; Unit < Count; ++Unit)
        {
            TSet<FVector> Attempts;
            for (int32 Retry = 0; Retry < 6; ++Retry)
            {
                const FVector Offset = ABHFirstLightPass::EnemyOffset(Wave, Unit, Retry);
                if (!Retry) { Slots.Add(Offset); }
                Attempts.Add(Offset);
                TestTrue(TEXT("Guards start near the radio and relief troops keep to their own lane"),
                    ABHFirstLightPass::ContainsPosition(Center + Offset, Center) && Offset.Z > 0 &&
                    (Wave == 1 ? Offset.Size2D() < 1300 : Offset.Y <= -1800 && Offset.X * (Unit % 2 ? 1 : -1) >= 900));
            }
            TestEqual(TEXT("Six distinct placement attempts"), Attempts.Num(), 6);
        }
        TestEqual(TEXT("Separate default spawn slots"), Slots.Num(), Count);
    }
    for (int32 Index = 0; Index < 6; ++Index)
    {
        TestTrue(TEXT("Patrol points remain on site"),
            ABHFirstLightPass::ContainsPosition(Center + ABHFirstLightPass::PatrolOffset(Index), Center));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBHNorthPassCheckpointTest,
    "BrokenHorizon.Missions.NorthPass.SignalCheckpoint",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBHNorthPassCheckpointTest::RunTest(const FString& Parameters)
{
    auto* Save = NewObject<UBHSaveGame>();
    auto& State = Save->OpenWorldOperationState;
    State.OperationID = Save->WarCommittedOperationID = TEXT("Operation_PassSignal");
    State.OperationCenter = FVector(-17500, -4500, 40);
    State.bHasSnapshot = State.bOperationActivated = State.bPassResupplied = State.bSecuringObjective = true;
    State.AttackEnemyCount = 3;
    State.AttackReinforcementWaveCount = 1;
    State.AttackReinforcementsPerWave = 2;
    State.CurrentWave = 2;
    State.EnemyCasualties = 4;
    State.EnemyRoutedCount = 1;
    State.ObjectiveSecureProgress = 8.f;
    TArray<uint8> Bytes;
    if (!TestTrue(TEXT("Save awaiting transmission"), UGameplayStatics::SaveGameToMemory(Save, Bytes))) { return false; }
    const auto* Reloaded = Cast<UBHSaveGame>(UGameplayStatics::LoadGameFromMemory(Bytes));
    if (!TestNotNull(TEXT("Restore awaiting transmission"), Reloaded)) { return false; }
    const auto& Restored = Reloaded->OpenWorldOperationState;
    TestTrue(TEXT("Radio readiness and resupply persist before victory"),
        Reloaded->SchemaVersion >= 66 && !Reloaded->bMissionComplete && !Reloaded->bCampaignEpilogueAcknowledged &&
        Restored.OperationID == Reloaded->WarCommittedOperationID && Restored.OperationID == State.OperationID &&
        Restored.OperationCenter == State.OperationCenter && Restored.bHasSnapshot && Restored.bOperationActivated &&
        Restored.bPassResupplied && !Restored.bDepotResupplied && !Restored.bBridgeResupplied &&
        Restored.bSecuringObjective && !Restored.bWaitingForWave && Restored.ObjectiveSecureProgress == 8.f &&
        Restored.CurrentWave == 1 + Restored.AttackReinforcementWaveCount && Restored.LivingEnemyCount == 0 &&
        Restored.EnemyCasualties + Restored.EnemyRoutedCount == Restored.AttackEnemyCount + Restored.AttackReinforcementsPerWave);
    return true;
}

#endif
