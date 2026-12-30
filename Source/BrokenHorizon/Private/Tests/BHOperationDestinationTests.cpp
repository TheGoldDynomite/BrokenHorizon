#if WITH_DEV_AUTOMATION_TESTS

#include "BHOperationDestination.h"
#include "BHOpenWorldOperationDirector.h"
#include "BHOperationSiteMarker.h"
#include "BHSectorAnchor.h"
#include "BHWarOperationRules.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "UObject/StrongObjectPtr.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBHStableAttackRoutesTest,
    "BrokenHorizon.Missions.OperationVariation.StableAttackRoutes",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBHStableAttackRoutesTest::RunTest(const FString& Parameters)
{
    // Fixed expectations catch changes that a repeat-call test in one process misses.
    const auto AttackRoute = [](const TCHAR* Sector)
    {
        return ABHOpenWorldOperationDirector::ResolveOperationVariationIndex(
            FName(Sector), EBHWarPriorityType::Attack);
    };
    TestEqual(TEXT("NorthPass uses Attack A"), AttackRoute(TEXT("NorthPass")), 0);
    TestEqual(TEXT("KoronaCrossroads uses Attack A"), AttackRoute(TEXT("KoronaCrossroads")), 0);
    TestEqual(TEXT("SouthBridge uses Attack B"), AttackRoute(TEXT("SouthBridge")), 1);
    TestEqual(TEXT("EasternDepot uses Attack B"), AttackRoute(TEXT("EasternDepot")), 1);
    TestEqual(TEXT("Sector casing does not change the route"), AttackRoute(TEXT("southbridge")), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBHOperationDestinationTest,
    "BrokenHorizon.Missions.OperationVariation.AuthoredDestination",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBHOperationDestinationTest::RunTest(const FString& Parameters)
{
    TStrongObjectPtr<UWorld> World(UWorld::CreateWorld(EWorldType::Game, false));
    if (!TestNotNull(TEXT("Transient operation world"), World.Get())) { return false; }
    ON_SCOPE_EXIT { World->DestroyWorld(false); };

    FActorSpawnParameters Spawn;
    Spawn.ObjectFlags |= RF_Transient;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    const FName Sector(TEXT("NorthPass"));
    const FVector Player(100, 200, 90);
    const auto ResolveAttack = [&](int32 Variation)
    {
        return BHOperationRoute::Resolve(World.Get(), Sector, EBHWarPriorityType::Attack,
            Variation, Player, FVector::ForwardVector);
    };
    const auto AddSite = [&](FName Family, FName Variation, const FVector& Location)
    {
        auto* Site = World->SpawnActor<ABHOperationSiteMarker>(Location, FRotator::ZeroRotator, Spawn);
        if (!TestNotNull(TEXT("Transient site marker spawned"), Site)) { return false; }
        Site->ConfigureOperationSite(Site->GetFName(), Family, Variation, NAME_None, FText::GetEmpty());
        return true;
    };

    // Neither the correct variation on another family nor B on the correct family satisfies A.
    const FName Attack(TEXT("Attack")), Baseline(TEXT("A_Baseline")), Offset(TEXT("B_Offset"));
    const FVector SiteA(300000, 400000, 9000), SiteB(-6000, 2500, 135);
    if (!AddSite(FName(TEXT("Defense")), Baseline, FVector::ZeroVector) ||
        !AddSite(Attack, Offset, SiteB)) { return false; }
    const auto Missing = ResolveAttack(0);
    TestFalse(TEXT("Wrong family or variation is not an authored match"), Missing.bAuthored);
    TestEqual(TEXT("Without a site or anchor the director starts at the player"), Missing.Center, Player);
    const auto AuthoredB = ResolveAttack(1);
    TestTrue(TEXT("Attack B resolves without a sector anchor"), AuthoredB.bAuthored && !AuthoredB.Anchor);
    TestEqual(TEXT("Authored B is not shifted by the fallback lane offset"), AuthoredB.Center, SiteB);
    TestEqual(TEXT("Attack B selects the offset marker key"), AuthoredB.Variation, Offset);

    if (!AddSite(Attack, Baseline, SiteA)) { return false; }
    const auto AuthoredA = ResolveAttack(0);
    TestTrue(TEXT("Attack A resolves without a sector anchor"), AuthoredA.bAuthored && !AuthoredA.Anchor);
    TestEqual(TEXT("Attack A family"), AuthoredA.Family, Attack);
    TestEqual(TEXT("Attack A variation"), AuthoredA.Variation, Baseline);
    TestEqual(TEXT("Attack A uses the baseline marker position"), AuthoredA.Center, SiteA);
    TestTrue(TEXT("Anchorless tactical sites activate even at long range"),
        AuthoredA.IsWithinActivationRange(500000.0f));

    const auto Preview = [&](EBHWarPriorityType Type, int32 Variation)
    {
        return BHOperationRoute::ResolveDeployment(World.Get(), Sector, Type,
            Variation, Player, FVector::ForwardVector);
    };
    TestEqual(TEXT("Attack preview matches the anchorless director destination"),
        Preview(EBHWarPriorityType::Attack, 1).Center, AuthoredB.Center);
    if (!AddSite(FName(TEXT("Resupply")), FName(TEXT("B_Water")), FVector(500, 50, 0))) { return false; }
    const auto UnanchoredSupply = Preview(EBHWarPriorityType::Resupply, 1);
    TestTrue(TEXT("A water marker alone cannot activate a resupply preview"),
        !UnanchoredSupply.Anchor && !UnanchoredSupply.bAuthored && UnanchoredSupply.Variation.IsNone());

    auto* Anchor = World->SpawnActor<ABHSectorAnchor>(FVector(4500, 800, 30), FRotator::ZeroRotator, Spawn);
    if (!TestNotNull(TEXT("Sector anchor spawned"), Anchor)) { return false; }
    Anchor->ConfigureSector(Sector, FText::GetEmpty());
    const auto Both = ResolveAttack(0);
    TestTrue(TEXT("Matching anchor remains available for insertion"), Both.Anchor == Anchor);
    TestEqual(TEXT("Authored site overrides the anchor center"), Both.Center, SiteA);
    const float Radius = Anchor->GetOperationActivationRadius();
    TestTrue(TEXT("Activation boundary is inclusive"), Both.IsWithinActivationRange(Radius));
    TestFalse(TEXT("A distant anchored objective requires travel"), Both.IsWithinActivationRange(Radius + 1.0f));

    for (const auto Type : {EBHWarPriorityType::Resupply, EBHWarPriorityType::EscortRescue,
                           EBHWarPriorityType::Rescue, EBHWarPriorityType::Recon})
    {
        const auto Destination = Preview(Type, 1);
        const FString Name = StaticEnum<EBHWarPriorityType>()->GetNameStringByValue(static_cast<int64>(Type));
        TestTrue(Name + TEXT(" preview uses only the sector anchor"),
            Destination.Anchor == Anchor && !Destination.bAuthored && Destination.Variation.IsNone());
        TestEqual(Name + TEXT(" ignores markers and lateral offsets"),
            Destination.Center, Anchor->GetOperationCenter());
    }

    const auto Defense = BHOperationRoute::Resolve(World.Get(), Sector, EBHWarPriorityType::Defend,
        0, Player, FVector::ForwardVector);
    TestFalse(TEXT("Defense does not accept the mismatched baseline marker"), Defense.bAuthored);
    TestEqual(TEXT("Defense A expects the hold marker"), Defense.Variation, FName(TEXT("A_Hold")));
    TestEqual(TEXT("Missing site uses the matching anchor"), Defense.Center, Anchor->GetOperationCenter());
    const auto DefenseB = BHOperationRoute::Resolve(World.Get(), Sector, EBHWarPriorityType::Defend,
        1, Player, FVector::ForwardVector);
    TestEqual(TEXT("Unmarked B applies its lateral offset once"),
        DefenseB.Center, Anchor->GetOperationCenter() + FVector(0, 1400, 0));
    TestEqual(TEXT("Defense preview preserves the tactical fallback offset"),
        Preview(EBHWarPriorityType::Defend, 1).Center, DefenseB.Center);
    const FVector RaidSite(15000, 8000, 0);
    if (!AddSite(FName(TEXT("Raid")), FName(TEXT("A_Clean")), RaidSite)) { return false; }
    TestEqual(TEXT("Raid preview retains its authored target over the anchor"),
        Preview(EBHWarPriorityType::Raid, 0).Center, RaidSite);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBHOperationDistanceTest,
    "BrokenHorizon.Missions.OperationVariation.Distance",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBHOperationDistanceTest::RunTest(const FString& Parameters)
{
    using BHOperationRoute::FormatDistance;
    TestEqual(TEXT("Negative distance clamps to zero"), FormatDistance(-100.0f), FString(TEXT("0 M")));
    TestEqual(TEXT("At the objective"), FormatDistance(0.0f), FString(TEXT("0 M")));
    TestEqual(TEXT("Submeter distance remains distinct from arrival"), FormatDistance(99.0f), FString(TEXT("<1 M")));
    TestEqual(TEXT("One meter boundary"), FormatDistance(100.0f), FString(TEXT("1 M")));
    TestEqual(TEXT("Nearby objective does not round to zero kilometers"), FormatDistance(4900.0f), FString(TEXT("49 M")));
    TestEqual(TEXT("Checkpoint distance in meters"), FormatDistance(6100.0f), FString(TEXT("61 M")));
    TestEqual(TEXT("Fractional meters round to the nearest meter"), FormatDistance(6160.0f), FString(TEXT("62 M")));
    TestEqual(TEXT("Below one kilometer"), FormatDistance(99900.0f), FString(TEXT("999 M")));
    TestEqual(TEXT("One kilometer boundary"), FormatDistance(100000.0f), FString(TEXT("1.0 KM")));
    TestEqual(TEXT("Distant objective uses one decimal place"), FormatDistance(154000.0f), FString(TEXT("1.5 KM")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBHOperationForceModifiersTest,
    "BrokenHorizon.Missions.OperationVariation.ForceModifiers",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBHOperationForceModifiersTest::RunTest(const FString& Parameters)
{
    FBHWarOperationForcePackage Baseline;
    Baseline.AttackEnemyCount = 1;
    Baseline.AttackReinforcementWaveCount = 0;
    Baseline.AttackReinforcementsPerWave = 1;
    Baseline.FriendlySupportCount = 0;
    Baseline.DefenseEnemiesPerWave = 5;
    auto Alternate = Baseline;
    BHOperationRoute::ApplyForceModifiers(Baseline, 0);
    TestEqual(TEXT("A minimum initial attackers"), Baseline.AttackEnemyCount, 3);
    TestEqual(TEXT("A minimum reinforcement waves"), Baseline.AttackReinforcementWaveCount, 1);
    TestEqual(TEXT("A minimum reinforcement size"), Baseline.AttackReinforcementsPerWave, 2);
    TestEqual(TEXT("A minimum friendly support"), Baseline.FriendlySupportCount, 1);
    TestEqual(TEXT("A preserves defense wave size"), Baseline.DefenseEnemiesPerWave, 5);

    BHOperationRoute::ApplyForceModifiers(Alternate, 1);
    TestEqual(TEXT("B adds one after enforcing the minimum"), Alternate.AttackEnemyCount, 4);
    TestEqual(TEXT("B requires at least two waves"), Alternate.AttackReinforcementWaveCount, 2);
    TestEqual(TEXT("B adds one defender per wave"), Alternate.DefenseEnemiesPerWave, 6);
    TestEqual(TEXT("B retains minimum reinforcement size"), Alternate.AttackReinforcementsPerWave, 2);
    TestEqual(TEXT("B retains minimum friendly support"), Alternate.FriendlySupportCount, 1);

    FBHWarOperationForcePackage Strong;
    Strong.AttackEnemyCount = 8;
    Strong.AttackReinforcementWaveCount = 4;
    BHOperationRoute::ApplyForceModifiers(Strong, 1);
    TestEqual(TEXT("B also increases larger initial forces"), Strong.AttackEnemyCount, 9);
    TestEqual(TEXT("B preserves larger wave counts"), Strong.AttackReinforcementWaveCount, 4);
    return true;
}

#endif
