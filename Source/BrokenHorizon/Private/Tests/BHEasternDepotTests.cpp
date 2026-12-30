#if WITH_DEV_AUTOMATION_TESTS

#include "BHCounterattack.h"
#include "BHFirstLightDepot.h"
#include "BHSaveGame.h"
#include "BHWarSubsystem.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBHEasternDepotPlacementTest,
    "BrokenHorizon.Missions.EasternDepot.PlacementAndCheckpoint",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBHEasternDepotPlacementTest::RunTest(const FString& Parameters)
{
    const FVector Center(9000, 5500, 40);
    const FVector Entry = Center + FVector::RightVector * ABHFirstLightDepot::ApproachDistance;
    TestTrue(TEXT("Protected entrance lies south of the objective"), Entry.Equals(FVector(9000, 8700, 40), 1.0) &&
        ABHFirstLightDepot::ContainsPosition(Entry, Center));
    TestFalse(TEXT("South Bridge saves are outside the yard"),
        ABHFirstLightDepot::ContainsPosition(FVector(-4700, -1800, 90), Center));

    for (int32 Wave = 1; Wave <= 3; ++Wave)
    {
        const int32 Count = Wave == 1 ? 4 : 2;
        TSet<FVector> Arrivals;
        for (int32 Index = 0; Index < Count; ++Index)
        {
            const FVector Offset = ABHFirstLightDepot::EnemyOffset(Wave, Index, 0);
            Arrivals.Add(Offset);
            TestTrue(TEXT("Guards defend the apron and reinforcements alternate behind the warehouse"),
                Wave == 1 ? FMath::Abs(Offset.Y) < 400 : Offset.Y < -1500 && (Wave == 2 ? Offset.X < -800 : Offset.X > 800));
            TSet<FVector> Alternatives;
            for (int32 Attempt = 0; Attempt < 6; ++Attempt)
            {
                const auto Candidate = ABHFirstLightDepot::EnemyOffset(Wave, Index, Attempt);
                Alternatives.Add(Candidate);
                TestTrue(TEXT("Every fallback is in the yard, above ground and away from insertion"),
                    ABHFirstLightDepot::ContainsPosition(Center + Candidate, Center) && Candidate.Z > 0 &&
                    FVector::Dist2D(Center + Candidate, Entry) > 2500);
            }
            TestEqual(TEXT("All six spawn retries are distinct"), Alternatives.Num(), 6);
        }
        TestEqual(TEXT("No duplicate initial slots"), Arrivals.Num(), Count);
    }

    auto* Save = NewObject<UBHSaveGame>();
    auto& State = Save->OpenWorldOperationState;
    State.bHasSnapshot = State.bOperationActivated = State.bDepotResupplied = true;
    State.OperationCenter = Center;
    State.CurrentWave = 1;
    State.LivingEnemyCount = 4;
    TArray<uint8> Bytes;
    if (!TestTrue(TEXT("Save serviced depot"), UGameplayStatics::SaveGameToMemory(Save, Bytes))) { return false; }
    const auto* Loaded = Cast<UBHSaveGame>(UGameplayStatics::LoadGameFromMemory(Bytes));
    if (!TestNotNull(TEXT("Restore refit"), Loaded)) { return false; }
    const auto& Restored = Loaded->OpenWorldOperationState;
    TestTrue(TEXT("Depot refit persists independently of bridge service"),
        Loaded->SchemaVersion >= 64 && Restored.bDepotResupplied && !Restored.bBridgeResupplied &&
        Restored.OperationCenter == Center && Restored.CurrentWave == 1 && Restored.LivingEnemyCount == 4);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBHDepotDefenseTest,
    "BrokenHorizon.Missions.EasternDepot.DefenseCheckpointAndApproaches",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBHDepotDefenseTest::RunTest(const FString& Parameters)
{
    auto* Save = NewObject<UBHSaveGame>();
    auto& State = Save->OpenWorldOperationState;
    State.bHasSnapshot = State.bOperationActivated = State.bWaitingForWave = State.bDefendingCapturedDepot = true;
    State.OperationCenter = FVector(9000, 5500, 40);
    State.DefenseWaveCount = 4;
    State.DefenseEnemiesPerWave = State.FriendlySupportCount = State.LivingAllyCount = 2;
    State.SecondsUntilNextWave = ABHFirstLightSite::PreparationSeconds;
    const auto ReadHUD = [](const FBHOpenWorldOperationState& Snapshot)
    {
        return BHCounterattack::Describe(Snapshot, 8.f, 10.f, false, true);
    };
    const auto Start = ReadHUD(State);
    TestTrue(TEXT("Prepare the receiving bays before the first wave"), Start.ClearedWaves == 0 &&
        Start.Status.ToString().Contains(TEXT("PREPARE BAYS // 20 s")) && Start.Status.ToString().Contains(TEXT("SQUAD SUPPLY ON LEFT")));

    State.bDepotResupplied = true;
    State.SecondsUntilNextWave = 14.25f;
    TArray<uint8> Bytes;
    if (!TestTrue(TEXT("Save the paid refit"), UGameplayStatics::SaveGameToMemory(Save, Bytes))) { return false; }
    const auto* Loaded = Cast<UBHSaveGame>(UGameplayStatics::LoadGameFromMemory(Bytes));
    if (!TestNotNull(TEXT("Restore depot preparation"), Loaded)) { return false; }
    const auto& Restored = Loaded->OpenWorldOperationState;
    const FString Ready = ReadHUD(Restored).Status.ToString();
    TestTrue(TEXT("Defense and service flags survive without resetting the clock"), Loaded->SchemaVersion >= 65 &&
        Restored.bDefendingCapturedDepot && Restored.bDepotResupplied && !Restored.bDefendingCapturedBridge &&
        !Restored.bBridgeResupplied && Restored.bWaitingForWave && Restored.CurrentWave == 0 &&
        Restored.SecondsUntilNextWave == 14.25f && Restored.DefenseWaveCount == 4 && Restored.DefenseEnemiesPerWave == 2 &&
        Ready.Contains(TEXT("SQUAD RESTOCKED // WATCH FREIGHT")) && !Ready.Contains(TEXT("SUPPLY ON LEFT")));

    const TCHAR* Lanes[] = {TEXT("FREIGHT LANE"), TEXT("RAIL SPUR"), TEXT("REAR ALLEYS"), TEXT("BOTH GATE LANES")};
    for (int32 Wave = 1; Wave <= State.DefenseWaveCount; ++Wave)
    {
        State.CurrentWave = Wave;
        State.bWaitingForWave = false;
        State.LivingEnemyCount = 2;
        const auto HUD = ReadHUD(State);
        TestTrue(TEXT("Live wave announces the spawn lane"), HUD.ClearedWaves == Wave - 1 && HUD.Status.ToString().Contains(Lanes[Wave - 1]));
        if (Wave < State.DefenseWaveCount)
        {
            State.bWaitingForWave = true;
            State.LivingEnemyCount = 0;
            const auto Next = ReadHUD(State);
            TestTrue(TEXT("Break announces the next lane"), Next.ClearedWaves == Wave && Next.Status.ToString().Contains(Lanes[Wave]));
        }
        TSet<FVector> Slots;
        for (int32 Unit = 0; Unit < 2; ++Unit)
        {
            const double Side = (Wave <= 2 ? Wave == 1 : Unit == 0) ? 1.0 : -1.0;
            TSet<FVector> Retries;
            for (int32 Attempt = 0; Attempt < 6; ++Attempt)
            {
                const FVector Offset = ABHFirstLightDepot::CounterattackOffset(Wave, Unit, Attempt);
                if (!Attempt) { Slots.Add(Offset); }
                Retries.Add(Offset);
                TestTrue(TEXT("Retries stay in the advertised depot approach"), Offset.X * Side > 500 && Offset.Z > 0 &&
                    (Wave == 3 ? Offset.Y < -1500 : Offset.Y > 2900) &&
                    ABHFirstLightDepot::ContainsPosition(State.OperationCenter + Offset, State.OperationCenter));
            }
            TestEqual(TEXT("Six distinct spawn attempts"), Retries.Num(), 6);
        }
        TestEqual(TEXT("Separate default arrivals"), Slots.Num(), 2);
    }
    State.DefenseWaveCount = State.CurrentWave = 3;
    State.LivingEnemyCount = 0;
    State.bSecuringObjective = true;
    TestTrue(TEXT("Short defense ends after the rear alleys"), ReadHUD(State).Status.ToString().Contains(TEXT("HOLD CENTER")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBHDepotCounteroffensiveTest,
    "BrokenHorizon.Missions.EasternDepot.CounteroffensiveOnce",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBHDepotCounteroffensiveTest::RunTest(const FString& Parameters)
{
    const FName Depot(TEXT("EasternDepot")), Pass(TEXT("NorthPass"));
    auto* War = NewObject<UBHWarSubsystem>(NewObject<UGameInstance>());
    War->ResetCampaign();
    auto Before = War->GetSectorStates();
    for (auto& S : Before)
    {
        if (S.SectorID == Depot) { S.Supply = 81.5f; continue; }
        if (S.SectorID == Pass) { continue; }
        S.Owner = EBHWarFaction::Friendly;
        S.FriendlyStrength = 95.f;
        S.EnemyStrength = 0.f;
        S.EnemyGarrison = 0;
    }
    const auto Capture = [&](UBHWarSubsystem& Campaign)
    {
        return Campaign.RestoreWarState(Before, {}, {}, 4, 0.f, BHSave::CurrentSchemaVersion) &&
            Campaign.SetCommittedOperation(Depot, EBHWarPriorityType::Attack) &&
            Campaign.ApplyMissionResult(Depot, EBHWarPriorityType::Attack, true);
    };
    if (!TestTrue(TEXT("Capture the final enemy sector with a neutral pass"), Capture(*War))) { return false; }
    const auto Saved = War->GetSectorState(Depot);
    const auto Events = War->GetRecentWarEvents();
    TestFalse(TEXT("The neutral pass keeps the campaign open"), War->IsCampaignResolved());
    TestEqual(TEXT("One mission charge and one counteroffensive"), Saved.Supply, 61.5f);
    TestTrue(TEXT("An enemy force returns at the captured depot"), Saved.Owner == EBHWarFaction::Friendly &&
        Saved.EnemyResponsePressure == 75.f && Saved.EnemyStrength == 55.f && Saved.EnemyGarrison == 4);
    TestEqual(TEXT("One counteroffensive in the war history"), Events.FilterByPredicate([Depot](const auto& Event)
    {
        return Event.EventType == TEXT("Counteroffensive") && Event.SectorID == Depot;
    }).Num(), 1);

    auto* Reloaded = NewObject<UBHWarSubsystem>(NewObject<UGameInstance>());
    if (!TestTrue(TEXT("Restore fifth victory on a fresh campaign"), Reloaded->RestoreWarState(War->GetSectorStates(),
        War->GetSupplyConvoys(), Events, War->GetTurnNumber(), 0.f, BHSave::CurrentSchemaVersion))) { return false; }
    const auto Unchanged = [&](float Spent)
    {
        const auto Current = Reloaded->GetSectorState(Depot);
        const auto History = Reloaded->GetRecentWarEvents();
        if (Current.Supply != Saved.Supply - Spent || Current.EnemyStrength != Saved.EnemyStrength ||
            Current.EnemyResponsePressure != Saved.EnemyResponsePressure || Current.EnemyGarrison != Saved.EnemyGarrison ||
            History.Num() != Events.Num()) { return false; }
        for (int32 Index = 0; Index < Events.Num(); ++Index)
        {
            if (!FBHWarEventRecord::StaticStruct()->CompareScriptStruct(&Events[Index], &History[Index], 0)) { return false; }
        }
        return true;
    };
    TestTrue(TEXT("Loading preserves the balance, enemy force and every event"), Unchanged(0.f));
    TestTrue(TEXT("Ordinary resupply spends only its quoted amount"), Reloaded->ConsumeSectorSupply(Depot, 2.f) && Unchanged(2.f));
    TestTrue(TEXT("Selecting a defense leaves the result intact"), Reloaded->SetCommittedOperation(Depot, EBHWarPriorityType::Defend) && Unchanged(2.f));
    Reloaded->ClearCommittedOperation();
    TestTrue(TEXT("Clearing the defense does not replay the attack"), Unchanged(2.f));

    for (auto& S : Before) { if (S.SectorID == Pass) { S.Owner = EBHWarFaction::Friendly; } }
    auto* Final = NewObject<UBHWarSubsystem>(NewObject<UGameInstance>());
    if (!TestTrue(TEXT("Capture with every other sector secured"), Capture(*Final))) { return false; }
    TestEqual(TEXT("Complete control resolves the campaign"), Final->GetCampaignOutcome(), EBHWarCampaignOutcome::FriendlyVictory);
    TestEqual(TEXT("No counteroffensive charge on victory"), Final->GetSectorState(Depot).Supply, 71.5f);
    TestFalse(TEXT("No counteroffensive on the secured map"), Final->GetRecentWarEvents().ContainsByPredicate(
        [](const auto& E) { return E.EventType == TEXT("Counteroffensive"); }));
    return true;
}

#endif
