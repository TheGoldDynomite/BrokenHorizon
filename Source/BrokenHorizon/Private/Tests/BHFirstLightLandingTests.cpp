#if WITH_DEV_AUTOMATION_TESTS

#include "BHFieldTransport.h"
#include "BHFirstLightLanding.h"
#include "Misc/AutomationTest.h"
#include "Net/UnrealNetwork.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBHFirstLightBoatPoseTest,
    "BrokenHorizon.FirstLight.Landing.LegacyPose",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBHFirstLightBoatPoseTest::RunTest(const FString& Parameters)
{
    using namespace BHFirstLight::Landing;
    for (double Z : {0.0, 110.0})
    {
        FTransform Pose(FRotator(90, 0, 0), FVector(5000, 300, Z));
        TestTrue(TEXT("Recognize vertical startup and legacy save"), RepairLegacyPose(Pose));
        TestTrue(TEXT("Launch points east at the bank"), Pose.GetLocation().Equals(Berth) &&
            Pose.GetRotation().GetForwardVector().Equals(FVector::ForwardVector));
        TestFalse(TEXT("Migration is idempotent"), RepairLegacyPose(Pose));
    }
    for (FTransform Saved : {
        FTransform(FRotator(0, 90, 0), FVector(5000, 300, 0)),
        FTransform(FRotator(0, -25, 0), FVector(11400, -210, 0)),
        FTransform(FRotator(90, 0, 0), FVector(11000, 300, 0))})
    {
        const FTransform Original = Saved;
        TestFalse(TEXT("Other transforms are preserved"), RepairLegacyPose(Saved));
        TestTrue(TEXT("No silent rotation or movement"), Saved.Equals(Original));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBHFirstLightChannelTest,
    "BrokenHorizon.FirstLight.Landing.DryApproach",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBHFirstLightChannelTest::RunTest(const FString& Parameters)
{
    using namespace BHFirstLight::Landing;
    TestTrue(TEXT("Legacy footprint"), IsRoute({8500, 300, 0}, {4200, 900, 120}));
    TestTrue(TEXT("Corrected footprint"), IsRoute(RouteCenter, RouteHalf));
    TestFalse(TEXT("Other volumes remain untouched"), IsRoute({8500, 300, 0}, {4100, 900, 120}));
    const FBox Water(RouteCenter - RouteHalf, RouteCenter + RouteHalf);
    for (FVector Dry : {FVector(5250, 1060, 90), FVector(6250, 420, 90), FVector(8000, 0, 97)})
    {
        TestFalse(TEXT("North lane, salvage and Rally stay dry"), Water.IsInsideOrOn(Dry));
    }

    const FVector Hull(220, 66, 52);
    TestTrue(TEXT("Berth stays afloat"), Water.IsInside(Berth) &&
        ConstrainToChannel(Berth, FQuat::Identity, Hull).Equals(Berth));
    for (double Heading : {0.0, 37.0, 90.0, -140.0})
    {
        const FQuat Turn = FRotator(0, Heading, 0).Quaternion();
        for (const FVector& Input : {FVector(8500, -710, 0), FVector(13000, 1350, 0)})
        {
            const FVector Center = ConstrainToChannel(Input, Turn, Hull);
            for (double X : {-Hull.X, Hull.X})
            {
                for (double Y : {-Hull.Y, Hull.Y})
                {
                    const FVector Corner = Center + Turn.RotateVector(FVector(X, Y, 0));
                    TestTrue(TEXT("Hull clears both quays even when turning"),
                        Water.ExpandBy(0.01).IsInside(Corner) && Corner.X <= 12290.01 &&
                        Corner.Y >= -200.01 && Corner.Y <= 800.01);
                }
            }
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBHTransportDriverReplicationTest,
    "BrokenHorizon.Multiplayer.FieldTransport.DriverMovement",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBHTransportDriverReplicationTest::RunTest(const FString& Parameters)
{
    UClass* Type = ABHFieldTransport::StaticClass();
    Type->SetUpRuntimeReplicationData();
    TArray<FLifetimeProperty> Props;
    GetDefault<ABHFieldTransport>()->GetLifetimeReplicatedProps(Props);
    const auto CheckCondition = [&](FName Name, ELifetimeCondition Condition)
    {
        const FProperty* Field = Type->FindPropertyByName(Name);
        const FLifetimeProperty* Entry = Field ? Props.FindByPredicate(
            [Field](const FLifetimeProperty& Item) { return Field->RepIndex == Item.RepIndex; }) : nullptr;
        TestTrue(*FString::Printf(TEXT("Replication condition for %s"), *Name.ToString()),
            Field && Field->HasAnyPropertyFlags(CPF_Net) && Entry && Entry->Condition == Condition);
    };
    CheckCondition(TEXT("ReplicatedMovement"), COND_None);
    CheckCondition(TEXT("CurrentSpeed"), COND_OwnerOnly);
    CheckCondition(TEXT("Occupant"), COND_None);
    CheckCondition(TEXT("CurrentCargoSupply"), COND_None);
    return true;
}

#endif
