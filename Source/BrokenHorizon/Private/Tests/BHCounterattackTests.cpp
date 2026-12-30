#if WITH_DEV_AUTOMATION_TESTS

#include "BHCounterattack.h"
#include "BHSaveGame.h"
#include "BHWarSubsystem.h"
#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBHCounterattackCasualtyTest,
    "BrokenHorizon.Missions.Counterattack.CasualtiesRecordedOnce",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBHCounterattackCasualtyTest::RunTest(const FString& Parameters)
{
    const FName Sector(TEXT("KoronaCrossroads"));
    const FName Friendly(TEXT("WesternFOB"));
    const FName Enemy(TEXT("SouthBridge"));
    auto* Live = NewObject<UBHWarSubsystem>(NewObject<UGameInstance>());
    auto* Direct = NewObject<UBHWarSubsystem>(NewObject<UGameInstance>());
    Live->ResetCampaign();
    Direct->ResetCampaign();
    const auto BeforeFriendly = Live->GetSectorState(Friendly);
    const auto BeforeEnemy = Live->GetSectorState(Enemy);
    if (!TestTrue(TEXT("Support casualty applied in combat"), Live->ApplyAmbientBattleResult(Friendly, 1, 0)) ||
        !TestTrue(TEXT("Hostile casualties applied in combat"), Live->ApplyAmbientBattleResult(Enemy, 0, 2)) ||
        !TestTrue(TEXT("Director summarizes live losses"), Live->RecordOperationCasualtySummary(Sector, Friendly, Enemy, 1, 2)) ||
        !TestTrue(TEXT("Non-director result applies losses"), Direct->ApplyOperationCasualtyResult(Sector, Friendly, Enemy, 1, 2)))
    {
        return false;
    }
    for (const auto* War : {Live, Direct})
    {
        const auto Staging = War->GetSectorState(Friendly);
        const auto Attacking = War->GetSectorState(Enemy);
        TestEqual(TEXT("One support loss"), Staging.FriendlyGarrison, BeforeFriendly.FriendlyGarrison - 1);
        TestEqual(TEXT("Two attackers lost"), Attacking.EnemyGarrison, BeforeEnemy.EnemyGarrison - 2);
        TestEqual(TEXT("Support charged once"), Staging.Supply, BeforeFriendly.Supply - 0.5f);
        TestEqual(TEXT("Attackers charged once"), Attacking.Supply, BeforeEnemy.Supply - 1.f);
        int32 Summaries = 0;
        for (const auto& Event : War->GetRecentWarEvents())
        {
            if (Event.EventType == TEXT("OperationCasualtiesApplied") && Event.SectorID == Sector) { ++Summaries; }
        }
        TestEqual(TEXT("One casualty report at the defended sector"), Summaries, 1);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBHCounterattackDuplicateReportTest,
    "BrokenHorizon.Missions.Counterattack.AfterActionRecordedOnce",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBHCounterattackDuplicateReportTest::RunTest(const FString& Parameters)
{
    auto* War = NewObject<UBHWarSubsystem>(NewObject<UGameInstance>());
    War->ResetCampaign();
    auto Report = UBHWarSubsystem::BuildAfterActionRecord(TEXT("Defense_01"), TEXT("KoronaCrossroads"),
        EBHWarPriorityType::Defend, true, 1, 6, 0, 3.5f, 8.5f);
    TestTrue(TEXT("First report accepted"), War->RecordOperationAfterAction(Report));
    const auto First = War->GetCampaignProgression();
    TestEqual(TEXT("Merit awarded"), First.CampaignMerit, Report.TotalScore);
    TestFalse(TEXT("Replayed result rejected"), War->RecordOperationAfterAction(Report));
    Report.bSucceeded = false;
    TestFalse(TEXT("Same identity cannot overwrite victory"), War->RecordOperationAfterAction(Report));
    const auto Replayed = War->GetCampaignProgression();
    TestTrue(TEXT("Original victory retained"), Replayed.LastAfterAction.bSucceeded);
    TestEqual(TEXT("One completion"), Replayed.CompletedOperations, 1);
    TestEqual(TEXT("One success"), Replayed.SuccessfulOperations, 1);
    TestEqual(TEXT("Merit unchanged"), Replayed.CampaignMerit, First.CampaignMerit);
    Report.OperationID = TEXT("Defense_02");
    TestTrue(TEXT("Another operation can resolve"), War->RecordOperationAfterAction(Report));
    TestEqual(TEXT("Distinct operation counted"), War->GetCampaignProgression().CompletedOperations, 2);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBHCounterattackGuidanceTest,
    "BrokenHorizon.Missions.Counterattack.WaveGuidance",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBHCounterattackGuidanceTest::RunTest(const FString& Parameters)
{
    FBHOpenWorldOperationState State;
    State.bOperationActivated = true;
    State.DefenseWaveCount = 3;
    State.CurrentWave = 1;
    State.LivingEnemyCount = 2;
    State.FriendlySupportCount = 2;
    State.LivingAllyCount = 1;
    const auto Describe = [&](bool bOverrun = false, bool bHolding = false)
    {
        return BHCounterattack::Describe(State, 8.f, 10.f, bOverrun, bHolding);
    };
    TestTrue(TEXT("Regular defense keeps its own status"), Describe().Status.IsEmpty());
    State.bDefendingCapturedCompound = true;
    TestTrue(TEXT("First wave announces both flanks"), Describe().Status.ToString().Contains(TEXT("BOTH FLANKS")));
    for (int32 Wave = 1; Wave <= 3; ++Wave)
    {
        const auto A = BHCounterattack::SpawnOffset(Wave, 0, 0);
        const auto B = BHCounterattack::SpawnOffset(Wave, 1, 0);
        const int32 Flanks = (FMath::Abs(A.Y) > 400.0 ? 1 : 0) + (FMath::Abs(B.Y) > 400.0 ? 1 : 0);
        TestEqual(TEXT("Flanks, corridor, then one of each"), Flanks, Wave == 1 ? 2 : Wave == 2 ? 0 : 1);
        TestTrue(TEXT("Attackers enter on opposite sides"), A.Y * B.Y < 0.0);
    }
    State.DefenseBreachProgress = 2.5f;
    const auto Warning = Describe(true);
    TestTrue(TEXT("Retake warning rounds remaining time up"), Warning.bOverrun &&
        Warning.Status.ToString().Contains(TEXT("8 s TO RETAKE")));
    TestEqual(TEXT("Breach progress"), Warning.TimedProgress, 0.25f);
    State.bWaitingForWave = true;
    State.LivingEnemyCount = 0;
    State.SecondsUntilNextWave = 4.2f;
    const auto Waiting = Describe();
    TestEqual(TEXT("One wave cleared"), Waiting.ClearedWaves, 1);
    TestTrue(TEXT("Predicts the next approach"), Waiting.Status.ToString().Contains(TEXT("5 s // COMMS CORRIDOR")));
    State.CurrentWave = 2;
    TestTrue(TEXT("Split approach follows the corridor"), Describe().Status.ToString().Contains(TEXT("COMMS + FLANK")));
    State.CurrentWave = 3;
    State.bWaitingForWave = false;
    State.bSecuringObjective = true;
    State.ObjectiveSecureProgress = 4.f;
    const auto Hold = Describe(false, true);
    TestTrue(TEXT("Hold while inside"), Hold.bSecuring && Hold.Status.ToString().Contains(TEXT("HOLD CENTER")));
    TestEqual(TEXT("All three waves cleared"), Hold.ClearedWaves, 3);
    TestEqual(TEXT("Hold progress"), Hold.TimedProgress, 0.5f);
    TestTrue(TEXT("Leaving directs the player back"), Describe().Status.ToString().Contains(TEXT("RETURN TO CENTER")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBHCounterattackSourceTest,
    "BrokenHorizon.Missions.Counterattack.RestoreEnemySource",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBHCounterattackSourceTest::RunTest(const FString& Parameters)
{
    auto* War = NewObject<UBHWarSubsystem>(NewObject<UGameInstance>());
    War->ResetCampaign();
    const FName Sector(TEXT("KoronaCrossroads"));
    const FName Staging(TEXT("WesternFOB"));
    const FName Operation(TEXT("Counterattack_01"));
    const FName Alternate(TEXT("EasternDepot"));
    const auto Type = EBHWarPriorityType::Defend;
    if (!TestTrue(TEXT("Capture the compound"), War->ApplyMissionResult(Sector, EBHWarPriorityType::Attack, true))) { return false; }
    const FName DefaultSource = War->GetOperationEnemySource(Sector, Type);
    TestEqual(TEXT("Default attack lane"), DefaultSource, FName(TEXT("SouthBridge")));
    TestTrue(TEXT("Restore alternate approach"), War->RestoreCommittedOperation(Sector, Type, Operation, NAME_None, Staging, Alternate));
    TestEqual(TEXT("Saved enemy source takes precedence"), War->GetCommittedOperationEnemySourceSectorID(), Alternate);
    TestEqual(TEXT("Friendly staging preserved"), War->GetCommittedOperationSupplySourceSectorID(), Staging);
    TestEqual(TEXT("Same commitment"), War->GetCommittedOperationID(), Operation);
    War->ClearCommittedOperation();
    TestTrue(TEXT("Restore missing source"), War->RestoreCommittedOperation(Sector, Type, Operation, NAME_None, Staging, TEXT("UnknownSource")));
    TestEqual(TEXT("Invalid source uses current route"), War->GetCommittedOperationEnemySourceSectorID(), DefaultSource);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBHSweepPriorityTest,
    "BrokenHorizon.Missions.Counterattack.SweepPriorityAfterVictory",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBHSweepPriorityTest::RunTest(const FString& Parameters)
{
    const FName Base(TEXT("WesternFOB")), Village(TEXT("DovrenVillage"));
    constexpr auto Defend = EBHWarPriorityType::Defend;
    const auto IsSweep = [](const UBHWarSubsystem* Campaign, FName Sector)
    {
        return Campaign->GetPrioritySectorID() == Sector && Campaign->GetPriorityType() == EBHWarPriorityType::Defend &&
            Campaign->GetPriorityReasonText().ToString().Contains(TEXT("ENEMY SWEEP"));
    };
    auto* War = NewObject<UBHWarSubsystem>(NewObject<UGameInstance>());
    War->ResetCampaign();
    auto Sectors = War->GetSectorStates();
    for (auto& Sector : Sectors)
    {
        if (Sector.SectorID == Base) { Sector.EnemyResponsePressure = 84.f; }
    }
    if (!TestTrue(TEXT("Restore high-pressure headquarters"), War->RestoreWarState(
            Sectors, {}, {}, 3, 0.f, BHSave::CurrentSchemaVersion))) { return false; }
    TestTrue(TEXT("Headquarters initially needs a sweep"), IsSweep(War, Base));
    if (!TestTrue(TEXT("Win the sweep"), War->ApplyMissionResult(Base, Defend, true))) { return false; }
    TestEqual(TEXT("Victory retains excess pressure"), War->GetSectorEnemyResponsePressure(Base), 49.f);
    TestTrue(TEXT("Quiet headquarters is no longer recommended"), War->GetPrioritySectorID() != Base);

    auto* Reloaded = NewObject<UBHWarSubsystem>(NewObject<UGameInstance>());
    const auto Restore = [&](const TArray<FBHWarSectorState>& Snapshot)
    {
        return Reloaded->RestoreWarState(Snapshot, War->GetSupplyConvoys(), War->GetRecentWarEvents(),
            War->GetTurnNumber(), 0.f, BHSave::CurrentSchemaVersion);
    };
    Sectors = War->GetSectorStates();
    if (!TestTrue(TEXT("Restore victory and event history"), Restore(Sectors))) { return false; }
    TestEqual(TEXT("Reload preserves priority"), Reloaded->GetPrioritySectorID(), War->GetPrioritySectorID());
    TestEqual(TEXT("Reload preserves order type"), Reloaded->GetPriorityType(), War->GetPriorityType());
    TestEqual(TEXT("Reload preserves outstanding pressure"), Reloaded->GetSectorEnemyResponsePressure(Base), 49.f);
    TestTrue(TEXT("Player can still order a defense"), Reloaded->SetCommittedOperation(Base, Defend));
    TestEqual(TEXT("Manual order takes priority"), Reloaded->GetPrioritySectorID(), Base);
    Reloaded->ClearCommittedOperation();
    Reloaded->AdvanceWarTurn();
    TestEqual(TEXT("Normal decay applies next turn"), Reloaded->GetSectorEnemyResponsePressure(Base), 41.f);
    TestTrue(TEXT("Old victory no longer suppresses a sweep"), IsSweep(Reloaded, Base));

    for (auto& Sector : Sectors)
    {
        if (Sector.SectorID == Village) { Sector.EnemyResponsePressure = 45.f; }
    }
    if (!TestTrue(TEXT("Restore concurrent threat"), Restore(Sectors))) { return false; }
    TestTrue(TEXT("Another sector's lower-pressure sweep remains eligible"), IsSweep(Reloaded, Village));
    for (auto& Sector : Sectors)
    {
        if (Sector.SectorID != Base) { continue; }
        Sector.FriendlyStrength = 5.f;
        Sector.EnemyStrength = 95.f;
    }
    if (!TestTrue(TEXT("Restore breakthrough at the cleared sector"), Restore(Sectors))) { return false; }
    TestEqual(TEXT("Breakthrough takes precedence over the other sweep"), Reloaded->GetPrioritySectorID(), Base);
    TestTrue(TEXT("Frontline defense remains eligible on the victory turn"), Reloaded->GetPriorityType() == Defend &&
        Reloaded->GetPriorityReasonText().ToString().Contains(TEXT("BREAKTHROUGH THREAT")));
    return true;
}

#endif
