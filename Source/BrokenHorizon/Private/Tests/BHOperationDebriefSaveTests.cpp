#if WITH_DEV_AUTOMATION_TESTS

#include "BHSaveGame.h"
#include "BHWarOperationRules.h"
#include "BHWarSubsystem.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBHOperationDebriefSaveTest,
    "BrokenHorizon.Save.OperationDebriefRoundTrip",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBHOperationDebriefSaveTest::RunTest(const FString& Parameters)
{
    auto* Save = NewObject<UBHSaveGame>();
    Save->OpenWorldOperationState.bReturningToStaging = true;
    Save->OperationDebrief = FText::FromString(
        TEXT("STAGING SHELTER // PLAYERS 2/2 // SUPPORT 0 HOME, 2 LOST\n\nATTACK // Korona Crossroads"));
    TArray<uint8> Bytes;
    if (!TestTrue(TEXT("Serialize operation to memory"), UGameplayStatics::SaveGameToMemory(Save, Bytes)))
    {
        return false;
    }
    const auto* Restored = Cast<UBHSaveGame>(UGameplayStatics::LoadGameFromMemory(Bytes));
    if (!TestNotNull(TEXT("Load operation from memory"), Restored)) { return false; }
    TestTrue(TEXT("Return to staging survives save/load"), Restored->OpenWorldOperationState.bReturningToStaging);
    TestEqual(TEXT("Full multiline debrief survives save/load"),
        Restored->OperationDebrief.ToString(), Save->OperationDebrief.ToString());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBHReturningSupportSaveTest,
    "BrokenHorizon.Save.ReturningSupportRoundTrip",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBHReturningSupportSaveTest::RunTest(const FString& Parameters)
{
    auto* Save = NewObject<UBHSaveGame>();
    auto& Survivor = Save->OperationSupportRoster.AddDefaulted_GetRef();
    Survivor.MemberID = TEXT("KoronaSupport_02");
    Survivor.Archetype = EBHCombatantArchetype::Gunner;
    Survivor.Health = 67.25f;
    Survivor.MagazineAmmo = 7;
    Survivor.ReserveAmmo = 41;
    Survivor.FragGrenades = 0;
    Save->FieldSquadMemberStates.AddDefaulted_GetRef().MemberID = TEXT("FieldRecruit");
    TArray<uint8> Bytes;
    if (!TestTrue(TEXT("Serialize returning support"), UGameplayStatics::SaveGameToMemory(Save, Bytes))) { return false; }
    const auto* Loaded = Cast<UBHSaveGame>(UGameplayStatics::LoadGameFromMemory(Bytes));
    if (!TestNotNull(TEXT("Load support"), Loaded) ||
        !TestEqual(TEXT("Exactly one support soldier"), Loaded->OperationSupportRoster.Num(), 1) ||
        !TestEqual(TEXT("Exactly one field recruit"), Loaded->FieldSquadMemberStates.Num(), 1)) { return false; }
    const auto& Member = Loaded->OperationSupportRoster[0];
    TestEqual(TEXT("Independent recruit"), Loaded->FieldSquadMemberStates[0].MemberID, FName(TEXT("FieldRecruit")));
    TestEqual(TEXT("Support ID"), Member.MemberID, Survivor.MemberID);
    TestEqual(TEXT("Archetype"), Member.Archetype, Survivor.Archetype);
    TestEqual(TEXT("Health"), Member.Health, Survivor.Health);
    TestEqual(TEXT("Magazine"), Member.MagazineAmmo, Survivor.MagazineAmmo);
    TestEqual(TEXT("Reserve"), Member.ReserveAmmo, Survivor.ReserveAmmo);
    TestEqual(TEXT("Spent grenades stay spent"), Member.FragGrenades, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBHOperationTurnProgressTest,
    "BrokenHorizon.Save.OperationTurnProgress",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBHOperationTurnProgressTest::RunTest(const FString& Parameters)
{
    auto* War = NewObject<UBHWarSubsystem>(NewObject<UGameInstance>());
    War->ResetCampaign();
    const FName Sector(TEXT("KoronaCrossroads"));
    const auto Type = EBHWarPriorityType::Attack;
    auto* Save = NewObject<UBHSaveGame>();
    if (!TestTrue(TEXT("Restore elapsed operation time"), War->RestoreWarState(
            War->GetSectorStates(), War->GetSupplyConvoys(), War->GetRecentWarEvents(), 0, 130.f, Save->SchemaVersion)) ||
        !TestTrue(TEXT("Commit attack"), War->SetCommittedOperation(Sector, Type))) { return false; }
    TestEqual(TEXT("Long operation interval"), War->GetCurrentSimulationIntervalSeconds(), 180.f);
    TestEqual(TEXT("130 seconds banked"), War->GetSimulationAccumulator(), 130.f);
    if (!TestTrue(TEXT("Resolve attack"), War->ApplyMissionResult(Sector, Type, true))) { return false; }
    TestFalse(TEXT("Operation closed"), War->HasCommittedOperation());
    TestEqual(TEXT("Only the result advances the turn"), War->GetTurnNumber(), 1);
    TestEqual(TEXT("Normal interval restored"), War->GetCurrentSimulationIntervalSeconds(), 120.f);
    const float Expected = 130.f / 180.f * 120.f;
    TestTrue(TEXT("Same fraction of turn elapsed"), FMath::IsNearlyEqual(War->GetSimulationAccumulator(), Expected, 0.001f));
    Save->WarSectorStates = War->GetSectorStates();
    Save->WarSupplyConvoys = War->GetSupplyConvoys();
    Save->WarEventHistory = War->GetRecentWarEvents();
    Save->WarTurnNumber = War->GetTurnNumber();
    Save->WarSimulationAccumulator = War->GetSimulationAccumulator();
    TArray<uint8> Bytes;
    if (!TestTrue(TEXT("Save post-operation clock"), UGameplayStatics::SaveGameToMemory(Save, Bytes))) { return false; }
    const auto* Loaded = Cast<UBHSaveGame>(UGameplayStatics::LoadGameFromMemory(Bytes));
    auto* Restored = NewObject<UBHWarSubsystem>(NewObject<UGameInstance>());
    if (!TestNotNull(TEXT("Load post-operation clock"), Loaded) ||
        !TestTrue(TEXT("Restore war state"), Restored->RestoreWarState(Loaded->WarSectorStates, Loaded->WarSupplyConvoys,
            Loaded->WarEventHistory, Loaded->WarTurnNumber, Loaded->WarSimulationAccumulator, Loaded->SchemaVersion))) { return false; }
    TestEqual(TEXT("No extra turn"), Restored->GetTurnNumber(), 1);
    TestTrue(TEXT("Next turn still in the future"), FMath::IsNearlyEqual(Restored->GetSecondsUntilNextWarTurn(), 120.f - Expected, 0.001f));
    const auto Captured = War->GetSectorState(Sector);
    const auto Reloaded = Restored->GetSectorState(Sector);
    TestEqual(TEXT("Korona still friendly"), Reloaded.Owner, EBHWarFaction::Friendly);
    TestTrue(TEXT("Capture triggered a response"), Captured.EnemyResponsePressure > 0.f &&
        Captured.AnticipatedOperationType == Type && Captured.RepeatedOperationCount > 0);
    TestEqual(TEXT("Enemy response pressure"), Reloaded.EnemyResponsePressure, Captured.EnemyResponsePressure);
    TestEqual(TEXT("Anticipated operation"), Reloaded.AnticipatedOperationType, Captured.AnticipatedOperationType);
    TestEqual(TEXT("Repeated operation count"), Reloaded.RepeatedOperationCount, Captured.RepeatedOperationCount);
    TestEqual(TEXT("Priority sector"), Restored->GetPrioritySectorID(), War->GetPrioritySectorID());
    TestEqual(TEXT("Priority type"), Restored->GetPriorityType(), War->GetPriorityType());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBHReturningSupportForceTest,
    "BrokenHorizon.Missions.ReturningSupportLimits",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBHReturningSupportForceTest::RunTest(const FString& Parameters)
{
    auto* War = NewObject<UBHWarSubsystem>(NewObject<UGameInstance>());
    War->ResetCampaign();
    const FName Sector(TEXT("KoronaCrossroads"));
    if (!TestTrue(TEXT("Capture Korona"), War->ApplyMissionResult(Sector, EBHWarPriorityType::Attack, true))) { return false; }
    auto Sectors = War->GetSectorStates();
    for (auto& Entry : Sectors)
    {
        if (Entry.SectorID == Sector) { Entry.FriendlyGarrison = 1; }
    }
    if (!TestTrue(TEXT("Restore a thin occupation force"), War->RestoreWarState(Sectors, War->GetSupplyConvoys(),
        War->GetRecentWarEvents(), War->GetTurnNumber(), 0.f, BHSave::CurrentSchemaVersion))) { return false; }
    FBHWarOperationForceTuning Tuning;
    const auto Defend = [&]() { return BHWarOperationRules::BuildForcePackage(
        War, Sector, EBHWarPriorityType::Defend, Sector, Tuning); };
    TestEqual(TEXT("One local defender"), Defend().FriendlyGarrisonCount, 1);
    TestTrue(TEXT("Ordinary support cannot exceed garrison"), Defend().FriendlySupportCount <= 1);
    Tuning.ReturningSupportCount = 2;
    TestEqual(TEXT("Both returned operatives can defend"), Defend().FriendlySupportCount, 2);
    TestEqual(TEXT("Raid stays limited to one operative"), BHWarOperationRules::BuildForcePackage(
        War, TEXT("EasternDepot"), EBHWarPriorityType::Raid, Sector, Tuning).FriendlySupportCount, 1);
    Tuning.ReturningSupportCount = 4;
    TestEqual(TEXT("Returning support respects the cap"), Defend().FriendlySupportCount, Tuning.MaximumFriendlySupport);
    Tuning.MaximumFriendlySupport = 1;
    TestEqual(TEXT("Lower support cap respected"), Defend().FriendlySupportCount, 1);
    TestEqual(TEXT("No new garrison troops"), War->GetSectorState(Sector).FriendlyGarrison, 1);
    return true;
}

#endif
