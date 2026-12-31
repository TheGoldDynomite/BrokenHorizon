#if WITH_DEV_AUTOMATION_TESTS

#include "BHFirstLightSounds.h"
#include "BHFirstLightSoundTiming.h"
#include "BHWeaponComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerStart.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBHFirstLightReloadTimingTest,
    "BrokenHorizon.FirstLight.Audio.ReloadTiming",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBHFirstLightReloadTimingTest::RunTest(const FString& Parameters)
{
    using namespace BHFirstLight::Sound;
    const auto Assault = UBHWeaponComponent::BuildWeaponRoleProfile(EBHWeaponRole::Assault);
    const float Base = Assault.RifleConfig.ReloadDuration;
    constexpr float Onsets[] = {0.10f, 0.06f, 0.07f};
    constexpr float Poses[] = {0.14f, 0.35f, 0.62f};
    static_assert(ReloadCount == UE_ARRAY_COUNT(Onsets) && ReloadCount == UE_ARRAY_COUNT(Poses));

    for (EBHReloadType Mode : {EBHReloadType::Tactical, EBHReloadType::Emergency})
    {
        const float Duration = UBHWeaponComponent::CalculateReloadDuration(Base, Mode);
        float Last = -1.f;
        for (int32 Stage = 0; Stage < ReloadCount; ++Stage)
        {
            const float At = ReloadStart(Stage, Duration);
            TestTrue(TEXT("Triggers are ordered inside this reload"), At > Last && At >= 0.f && At < Duration);
            TestTrue(TEXT("The transient lands on the matching pose"),
                FMath::IsNearlyEqual((At + Onsets[Stage]) / Duration, Poses[Stage], 0.001f));
            TestEqual(TEXT("A tiny duration never creates a negative timer"), ReloadStart(Stage, 0.01f), 0.f);
            Last = At;
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBHFirstLightAudioReferencesTest,
    "BrokenHorizon.FirstLight.Audio.OptionalReferences",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBHFirstLightAudioReferencesTest::RunTest(const FString& Parameters)
{
    const FString Name = TEXT("/Temp/BH_Audio_") + FGuid::NewGuid().ToString(EGuidFormats::Digits) +
        TEXT("_L_FirstLight_Graybox");
    UPackage* Package = CreatePackage(*Name);
    Package->SetFlags(RF_Transient);
    TStrongObjectPtr<UWorld> World(UWorld::CreateWorld(EWorldType::Game, false, NAME_None, Package, false));
    if (!TestNotNull(TEXT("Transient world"), World.Get())) { return false; }
    ON_SCOPE_EXIT { World->DestroyWorld(false); };

    FActorSpawnParameters Spawn;
    Spawn.ObjectFlags |= RF_Transient;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    APlayerStart* Start = World->SpawnActor<APlayerStart>(Spawn);
    if (!TestNotNull(TEXT("Test start"), Start)) { return false; }
    TestNull(TEXT("An undressed level can use its original sounds"), UBHFirstLightSounds::Find(*Start));

    auto* Sounds = NewObject<UBHFirstLightSounds>(Start, NAME_None, RF_Transient);
    Start->AddInstanceComponent(Sounds);
    Sounds->RegisterComponent();
    TestNull(TEXT("Leave a custom start alone"), UBHFirstLightSounds::Find(*Start));
    Start->Tags.Add(TEXT("BH_Auto_FirstLight"));
    TestTrue(TEXT("Only the tagged start supplies the local references"), UBHFirstLightSounds::Find(*Start) == Sounds);
    TestFalse(TEXT("An empty set cannot replace a reload"), Sounds->HasReload());
    TestFalse(TEXT("Keep the original click when unset"), Sounds->PlayEmpty(*Start));
    TestNull(TEXT("No component for an invalid stage"), Sounds->PlayReload(*Start, -1));
    UBHFirstLightSounds::Fire(Sounds, *Start, FVector::ZeroVector, false, nullptr, nullptr);
    return true;
}

#endif
