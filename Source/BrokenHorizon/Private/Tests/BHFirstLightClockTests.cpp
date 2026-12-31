#if WITH_DEV_AUTOMATION_TESTS

#include "BHReplicationTestGameInstance.h"
#include "BHSaveGame.h"
#include "BHWarSubsystem.h"
#include "BHWarTypes.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBHFirstLightStrategicClockTest,
    "BrokenHorizon.PersistentWar.FirstLight.StrategicClock",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter
)

bool FBHFirstLightStrategicClockTest::RunTest(const FString& Parameters)
{
    (void)Parameters;
    if (!TestNotNull(TEXT("Engine for the isolated game world"), GEngine)) { return false; }

    // Use the real First Light map name in a unique transient package without loading the map or user saves.
    const FName Map(TEXT("L_FirstLight_Graybox"));
    const FName PackageName(*FString::Printf(TEXT("/Temp/BHClock_%s/%s"),
        *FGuid::NewGuid().ToString(EGuidFormats::Digits), *Map.ToString()));
    TStrongObjectPtr<UBHReplicationTestGameInstance> Game(NewObject<UBHReplicationTestGameInstance>(GEngine));
    Game->InitializeStandalone(Map, NewObject<UPackage>(nullptr, PackageName, RF_Transient));
    UWorld* World = Game->GetWorld();
    TStrongObjectPtr<UBHWarSubsystem> War(NewObject<UBHWarSubsystem>(Game.Get()));
    War->ResetCampaign();
    FBHWarSupplyConvoyState Convoy;
    Convoy.ConvoyID = TEXT("FirstLightClockConvoy");
    Convoy.SourceSectorID = TEXT("WesternFOB");
    Convoy.DestinationSectorID = TEXT("DovrenVillage");
    Convoy.Owner = EBHWarFaction::Friendly;
    Convoy.CargoType = EBHWarConvoyCargoType::MilitarySupply;
    Convoy.SupplyPayload = 15.f;
    Convoy.TurnsRemaining = 2;
    Convoy.DispatchTurn = 1;
    BHRouteOperations::Initialize(Convoy);
    Convoy.RouteOperationProfile.Variation = EBHRouteOperationVariation::TimeCritical;
    Convoy.RouteOperationProfile.CompletionDeadlineSeconds = 150.f;
    Convoy.OperationDeadlineSecondsRemaining = 91.f;
    TestTrue(TEXT("Restore the timed convoy"), War->RestoreWarState(War->GetSectorStates(), {Convoy},
        War->GetRecentWarEvents(), 0, 0.f, BHSave::CurrentSchemaVersion));
    const auto Deadline = [&]() { return War->GetSupplyConvoyState(Convoy.ConvoyID).OperationDeadlineSecondsRemaining; };

    TestTrue(TEXT("The opening mission holds the clock"), War->IsStrategicClockHeld());
    War->Tick(War->GetCurrentSimulationIntervalSeconds() + 2.f);
    TestEqual(TEXT("Waiting for orders cannot advance the campaign"), War->GetTurnNumber(), 0);
    TestEqual(TEXT("No time banked while waiting"), War->GetSimulationAccumulator(), 0.f);
    TestEqual(TEXT("No escort time lost while waiting"), Deadline(), 91.f);

    TestTrue(TEXT("Commit the current priority"), War->SetCommittedOperation(War->GetPrioritySectorID(), War->GetPriorityType()));
    TestFalse(TEXT("The committed operation releases the clock"), War->IsStrategicClockHeld());
    War->Tick(5.f);
    TestEqual(TEXT("Committed time accrues"), War->GetSimulationAccumulator(), 5.f);
    TestEqual(TEXT("An unrelated order does not spend escort time"), Deadline(), 91.f);
    War->ClearCommittedOperation();
    TestTrue(TEXT("Commit the convoy escort"),
        War->SetCommittedOperation(Convoy.DestinationSectorID, EBHWarPriorityType::EscortRescue));
    TestTrue(TEXT("The exact convoy is assigned"), War->DoesConvoyMatchCommittedEscort(Convoy.ConvoyID));
    War->Tick(5.f);
    TestEqual(TEXT("The committed escort spends five seconds"), Deadline(), 86.f);
    War->ClearCommittedOperation();
    TestTrue(TEXT("Returning to orders holds the clock again"), War->IsStrategicClockHeld());
    War->Tick(War->GetCurrentSimulationIntervalSeconds() + 2.f);
    TestEqual(TEXT("Unassigned escort deadline stops again"), Deadline(), 86.f);
    TestEqual(TEXT("Existing progress stays banked"), War->GetSimulationAccumulator(), 10.f);
    TestEqual(TEXT("No automatic turn after clearing the order"), War->GetTurnNumber(), 0);

    World->DestroyWorld(false);
    World->SetGameInstance(nullptr);
    GEngine->DestroyWorldContext(World);
    Game->Shutdown();
    return true;
}

#endif
