#if WITH_DEV_AUTOMATION_TESTS

#include "BHCharacter.h"
#include "BHFieldTransport.h"
#include "BHEnemySoldier.h"
#include "BHHealthComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/AutomationTest.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
struct FTransportDeathWorld
{
    TStrongObjectPtr<UGameInstance> GameInstance{NewObject<UGameInstance>()};
    TStrongObjectPtr<UWorld> World{UWorld::CreateWorld(EWorldType::Game, false)};
    ABHCharacter* Driver = nullptr;
    ABHCharacter* OtherPlayer = nullptr;
    APlayerController* DriverController = nullptr;
    APlayerController* OtherController = nullptr;
    ABHFieldTransport* Transport = nullptr;
    UBHHealthComponent* Health = nullptr;
    TArray<UBHHealthComponent*> StartedHealth;

    ~FTransportDeathWorld()
    {
        for (UBHHealthComponent* Component : StartedHealth)
        {
            if (IsValid(Component) && Component->HasBegunPlay())
            {
                static_cast<UActorComponent*>(Component)->EndPlay(EEndPlayReason::Quit);
                Component->RegisterAllComponentTickFunctions(false);
            }
        }
        World->SetGameInstance(nullptr);
        World->DestroyWorld(false);
    }

    bool Initialize(FAutomationTestBase& Test, bool bBoard)
    {
        World->SetGameInstance(GameInstance.Get());
        const FURL URL(nullptr, TEXT("/Temp/BHTransportDeath?game=/Script/Engine.GameModeBase"), TRAVEL_Absolute);
        if (!Test.TestTrue(TEXT("Engine game mode enables real pawn damage"), World->SetGameMode(URL))) { return false; }
        World->InitializeActorsForPlay(URL);
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        // Register another controller first so an erroneous player-zero fallback
        // cannot satisfy the exact-driver assertions.
        OtherController = World->SpawnActor<APlayerController>(Params);
        OtherPlayer = World->SpawnActor<ABHCharacter>(Params);
        DriverController = World->SpawnActor<APlayerController>(Params);
        Driver = World->SpawnActor<ABHCharacter>(Params);
        Transport = World->SpawnActor<ABHFieldTransport>(Params);
        if (!Test.TestTrue(TEXT("Real fixture actors spawned"),
            OtherController && OtherPlayer && DriverController && Driver && Transport))
        {
            return false;
        }
        OtherPlayer->SetActorLocation(FVector(-10000.0f, 0.0f, 0.0f));
        OtherController->Possess(OtherPlayer);
        DriverController->Possess(Driver);
        Health = Driver->GetHealthComponent();
        if (!Test.TestNotNull(TEXT("Real driver health component"), Health)) { return false; }
        Health->RegisterAllComponentTickFunctions(true);
        static_cast<UActorComponent*>(Health)->BeginPlay();
        StartedHealth.Add(Health);
        FScriptDelegate DeathHandler;
        DeathHandler.BindUFunction(Driver, TEXT("HandleDeath"));
        Health->OnDeath.Add(DeathHandler);
        if (bBoard)
        {
            Transport->Interact_Implementation(Driver);
            return Test.TestTrue(TEXT("Real interaction transfers possession to transport"),
                DriverController->GetPawn() == Transport && Transport->GetOccupant() == Driver &&
                Driver->GetController() == nullptr && Driver->GetAttachParentActor() == Transport);
        }
        return true;
    }

    void CheckHandoff(FAutomationTestBase& Test)
    {
        Test.TestTrue(TEXT("Exact driver controller possesses character"),
            DriverController->GetPawn() == Driver && Driver->GetController() == DriverController);
        Test.TestTrue(TEXT("Character owning-client route restored"), Driver->GetOwner() == DriverController);
        Test.TestNull(TEXT("Transport occupancy cleared"), Transport->GetOccupant());
        Test.TestNull(TEXT("Transport controller cleared"), Transport->GetController());
        Test.TestNull(TEXT("Transport owner cleared"), Transport->GetOwner());
        Test.TestNull(TEXT("Character detached"), Driver->GetAttachParentActor());
        Test.TestFalse(TEXT("Character visible"), Driver->IsHidden());
        Test.TestTrue(TEXT("Character collision restored"), Driver->GetActorEnableCollision());
        Test.TestTrue(TEXT("Other player keeps its controller and pawn"),
            OtherController->GetPawn() == OtherPlayer && OtherPlayer->GetController() == OtherController);
        Test.TestFalse(TEXT("Other player movement remains enabled"), OtherController->IsMoveInputIgnored());
        Test.TestEqual(TEXT("Transport stopped"), Transport->GetSpeedKPH(), 0.0f);
    }
};

bool RunDriverDeath(FAutomationTestBase& Test, bool bThroughTransport)
{
    FTransportDeathWorld Fixture;
    if (!Fixture.Initialize(Test, true)) { return false; }
    if (bThroughTransport)
    {
        FDamageEvent DamageEvent;
        Fixture.Transport->TakeDamage(1000.0f, DamageEvent, nullptr, nullptr);
    }
    else
    {
        Fixture.Health->ApplyDamage(1000.0f, nullptr);
    }
    Test.TestTrue(TEXT("Real fatal damage reached death handler"), Fixture.Health->IsDead());
    Fixture.CheckHandoff(Test);
    Test.TestFalse(TEXT("Dead character pawn input disabled"), Fixture.Driver->InputEnabled());
    Test.TestTrue(TEXT("Dead driver controller movement ignored"), Fixture.DriverController->IsMoveInputIgnored());
    Test.TestEqual(TEXT("Dead character cannot walk"),
        Fixture.Driver->GetCharacterMovement()->MovementMode.GetValue(), MOVE_None);
    Fixture.Transport->ForceExitOccupantForRespawn(Fixture.Driver);
    Fixture.CheckHandoff(Test);
    return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBHDriverDirectDeathTest,
    "BrokenHorizon.Player.TransportDeath.DirectDriverDamage",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBHDriverDirectDeathTest::RunTest(const FString& Parameters)
{ return RunDriverDeath(*this, false); }

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBHDriverTransportDamageTest,
    "BrokenHorizon.Player.TransportDeath.TransportDamageCallback",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBHDriverTransportDamageTest::RunTest(const FString& Parameters)
{ return RunDriverDeath(*this, true); }

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBHDriverBlockedExitTest,
    "BrokenHorizon.Player.TransportDeath.BlockedEmergencyExit",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBHDriverBlockedExitTest::RunTest(const FString& Parameters)
{
    FTransportDeathWorld Fixture;
    if (!Fixture.Initialize(*this, true)) { return false; }
    // Opposing slabs leave no capsule clearance at the normal exit height.
    // A single box is insufficient: FindTeleportSpot can depenetrate outside it.
    for (float Direction : {-1.0f, 1.0f})
    {
        AActor* Obstruction = Fixture.World->SpawnActor<AActor>();
        UBoxComponent* Box = NewObject<UBoxComponent>(Obstruction);
        Obstruction->SetRootComponent(Box);
        Obstruction->AddInstanceComponent(Box);
        Box->SetBoxExtent(FVector(100000.0f, 100000.0f, 10000.0f));
        Box->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
        Box->SetCollisionObjectType(ECC_WorldStatic);
        Box->SetCollisionResponseToAllChannels(ECR_Block);
        Box->RegisterComponent();
        Obstruction->SetActorLocation(Fixture.Transport->GetActorLocation() +
            FVector(0.0f, 0.0f, 80.0f + Direction * 10000.0f));
    }
    const FVector Fallback = Fixture.Transport->GetActorLocation() + FVector(0.0f, 0.0f, 150.0f);
    Fixture.Transport->ForceExitOccupantForRespawn(Fixture.Driver);
    Fixture.CheckHandoff(*this);
    TestEqual(TEXT("Obstructed normal exits use emergency fallback"),
        Fixture.Driver->GetActorLocation(), Fallback);
    Fixture.Transport->ForceExitOccupantForRespawn(Fixture.Driver);
    Fixture.CheckHandoff(*this);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBHOnFootDeathInputTest,
    "BrokenHorizon.Player.TransportDeath.OnFootDeathUnchanged",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBHOnFootDeathInputTest::RunTest(const FString& Parameters)
{
    FTransportDeathWorld Fixture;
    if (!Fixture.Initialize(*this, false)) { return false; }
    Fixture.Health->ApplyDamage(1000.0f, nullptr);
    TestTrue(TEXT("On-foot death keeps the correct controller"), Fixture.DriverController->GetPawn() == Fixture.Driver);
    TestTrue(TEXT("On-foot health reaches death"), Fixture.Health->IsDead());
    TestFalse(TEXT("On-foot death disables pawn input"), Fixture.Driver->InputEnabled());
    TestTrue(TEXT("On-foot death ignores movement"), Fixture.DriverController->IsMoveInputIgnored());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBHDriverPassengerDamageTest,
    "BrokenHorizon.Player.TransportDeath.PassengerDamageBeforeDriverDeath",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBHDriverPassengerDamageTest::RunTest(const FString& Parameters)
{
    FTransportDeathWorld Fixture;
    if (!Fixture.Initialize(*this, false)) { return false; }
    if (!TestTrue(TEXT("Restore a real squad member"), Fixture.Driver->RestoreFieldSquadState(1, false))) { return false; }
    ABHEnemySoldier* Passenger = nullptr;
    int32 PassengerCount = 0;
    for (TActorIterator<ABHEnemySoldier> It(Fixture.World.Get()); It; ++It)
    {
        Passenger = *It;
        ++PassengerCount;
    }
    if (!TestEqual(TEXT("Fixture contains exactly the restored squad member"), PassengerCount, 1)) { return false; }
    if (!TestNotNull(TEXT("Real passenger found"), Passenger)) { return false; }
    UBHHealthComponent* PassengerHealth = Passenger->GetHealthComponent();
    PassengerHealth->RegisterAllComponentTickFunctions(true);
    static_cast<UActorComponent*>(PassengerHealth)->BeginPlay();
    Fixture.StartedHealth.Add(PassengerHealth);
    Fixture.Health->ConfigureMaximumHealth(10.0f, true);
    const float InitialPassengerHealth = PassengerHealth->GetCurrentHealth();
    Fixture.Transport->Interact_Implementation(Fixture.Driver);
    if (!TestTrue(TEXT("Passenger really boarded"),
        Passenger->GetAttachParentActor() == Fixture.Transport && Fixture.Driver->IsFieldSquadEmbarked())) { return false; }
    FDamageEvent DamageEvent;
    Fixture.Transport->TakeDamage(100.0f, DamageEvent, nullptr, nullptr);
    TestTrue(TEXT("Same hit kills driver"), Fixture.Health->IsDead());
    TestTrue(TEXT("Same hit damages surviving passenger"),
        PassengerHealth->GetCurrentHealth() > 0.0f && PassengerHealth->GetCurrentHealth() < InitialPassengerHealth);
    TestFalse(TEXT("Squad disembarked after damage"), Fixture.Driver->IsFieldSquadEmbarked());
    TestNull(TEXT("Surviving passenger detached"), Passenger->GetAttachParentActor());
    TestEqual(TEXT("Surviving passenger remains in roster"), Fixture.Driver->GetFieldSquadMemberStates().Num(), 1);
    Fixture.CheckHandoff(*this);
    return true;
}

#endif
