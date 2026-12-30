#if WITH_DEV_AUTOMATION_TESTS

#include "BHCounterattack.h"
#include "BHFirstLightBridge.h"
#include "BHSaveGame.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBHBridgeDefenseTest,
    "BrokenHorizon.Missions.Counterattack.BridgeDefense",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBHBridgeDefenseTest::RunTest(const FString& Parameters)
{
    auto* Save = NewObject<UBHSaveGame>();
    auto& State = Save->OpenWorldOperationState;
    State.bHasSnapshot = State.bOperationActivated = State.bDefendingCapturedBridge = true;
    State.bWaitingForWave = true;
    State.CurrentWave = 0;
    State.DefenseWaveCount = State.DefenseEnemiesPerWave = 3;
    State.SecondsUntilNextWave = 12.25f;
    auto Describe = [&]() { return BHCounterattack::Describe(State, 8.f, 10.f, false, true); };
    const auto Preparing = Describe();
    TestEqual(TEXT("Preparation clears no waves"), Preparing.ClearedWaves, 0);
    TestTrue(TEXT("Unused case is offered"), Preparing.Status.ToString().Contains(TEXT("PREPARE WEST BANK")) &&
        Preparing.Status.ToString().Contains(TEXT("SQUAD SUPPLY")));
    State.bBridgeResupplied = true;
    TestTrue(TEXT("Used case is acknowledged"), Describe().Status.ToString().Contains(TEXT("SQUAD RESTOCKED")));
    TArray<uint8> Bytes;
    if (!TestTrue(TEXT("Serialize preparation"), UGameplayStatics::SaveGameToMemory(Save, Bytes))) { return false; }
    const auto* Loaded = Cast<UBHSaveGame>(UGameplayStatics::LoadGameFromMemory(Bytes));
    if (!TestNotNull(TEXT("Restore preparation"), Loaded)) { return false; }
    const auto& Restored = Loaded->OpenWorldOperationState;
    TestTrue(TEXT("Restore single-use flag, site and countdown"), Loaded->SchemaVersion >= 63 &&
        Restored.bDefendingCapturedBridge && Restored.bBridgeResupplied && Restored.bWaitingForWave &&
        Restored.CurrentWave == 0 && Restored.SecondsUntilNextWave == State.SecondsUntilNextWave);

    State.bWaitingForWave = false;
    for (int32 Wave = 1; Wave <= 3; ++Wave)
    {
        State.CurrentWave = Wave;
        const FString Cue = Describe().Status.ToString();
        TestTrue(TEXT("Wave guidance matches approach"), Wave == 1 ? Cue.Contains(TEXT("ROAD")) && !Cue.Contains(TEXT("WALKWAY")) :
            Wave == 2 ? Cue.Contains(TEXT("WALKWAY")) && !Cue.Contains(TEXT("ROAD")) : Cue.Contains(TEXT("ROAD + WALKWAY")));
        TSet<FVector> Formation;
        int32 Side = 0;
        for (int32 Index = 0; Index < 3; ++Index)
        {
            const auto Slot = ABHFirstLightBridge::CounterattackOffset(Wave, Index, 0);
            Formation.Add(Slot);
            Side += Slot.Y < -530;
            TestTrue(TEXT("Starts on east bank"), Slot.X > ABHFirstLightBridge::DeckEnd && Slot.X < 4250 && Slot.Z > 0);
            TSet<FVector> Attempts;
            for (int32 Retry = 0; Retry < 6; ++Retry)
            {
                Attempts.Add(ABHFirstLightBridge::CounterattackOffset(Wave, Index, Retry));
            }
            TestEqual(TEXT("Blocked approaches try all distinct positions"), Attempts.Num(), 6);
        }
        TestEqual(TEXT("Unique wave slots"), Formation.Num(), 3);
        TestTrue(TEXT("Road, covered, then split arrivals"), Wave == 1 ? Side == 0 : Wave == 2 ? Side == 3 : Side > 0 && Side < 3);
    }
    return true;
}

#endif
