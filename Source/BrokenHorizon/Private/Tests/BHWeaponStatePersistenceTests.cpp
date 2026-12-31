#include "BHSaveGame.h"
#include "BHWeaponComponent.h"
#include "Math/UnrealMathUtility.h"
#include "Misc/AutomationTest.h"
#include "UObject/UnrealType.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBHWeaponAmmoPredictionTest,
    "BrokenHorizon.Gameplay.Weapon.AmmoPrediction",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBHWeaponAmmoPredictionTest::RunTest(const FString& Parameters)
{
    auto* Weapon = NewObject<UBHWeaponComponent>(GetTransientPackage());
    if (!TestNotNull(TEXT("Transient weapon"), Weapon)) { return false; }

    // The local automatic burst ran one shot ahead of the last server update.
    Weapon->MagazineAmmo = 7;
    Weapon->ReserveAmmo = 90;
    Weapon->LocalBurstAmmo = 6;
    TestEqual(TEXT("HUD accounts for the pending shot"), Weapon->GetMagazineAmmo(), 6);
    TestEqual(TEXT("Prediction leaves the replicated magazine intact"), Weapon->MagazineAmmo, 7);
    Weapon->ClearPredictedRounds();
    TestEqual(TEXT("Releasing fire restores the last confirmed count"), Weapon->GetMagazineAmmo(), 7);
    TestEqual(TEXT("Release clears the pending shot"), Weapon->LocalBurstAmmo, INDEX_NONE);
    TestEqual(TEXT("Release does not spend confirmed ammunition"), Weapon->MagazineAmmo, 7);
    TestEqual(TEXT("Release does not touch the reserve"), Weapon->GetReserveAmmo(), 90);

    Weapon->LocalBurstAmmo = 0;
    TestEqual(TEXT("Display cannot fall below zero"), Weapon->GetMagazineAmmo(), 0);
    TestEqual(TEXT("An empty prediction does not consume reserve"), Weapon->GetReserveAmmo(), 90);
    Weapon->MagazineAmmo = 4;
    Weapon->OnRep_Ammo();
    TestEqual(TEXT("Replication supersedes prediction"), Weapon->LocalBurstAmmo, INDEX_NONE);
    TestEqual(TEXT("Confirmed rounds are not subtracted twice"), Weapon->GetMagazineAmmo(), 4);
    Weapon->ClearPredictedRounds();
    TestEqual(TEXT("A later release preserves the new magazine"), Weapon->MagazineAmmo, 4);
    TestEqual(TEXT("Reserve is unchanged throughout reconciliation"), Weapon->GetReserveAmmo(), 90);

    // The previous implementation showed 0 at the penultimate shot when
    // replication won the race with the owner's refire timer.
    Weapon->bWantsToFire = true;
    Weapon->LocalBurstAmmo = 2;
    Weapon->MagazineAmmo = 1;
    Weapon->OnRep_Ammo();
    TestEqual(TEXT("An early update caps the HUD"), Weapon->GetMagazineAmmo(), 1);
    TestEqual(TEXT("The local timer has two cues left"), Weapon->LocalBurstAmmo, 2);
    --Weapon->LocalBurstAmmo;
    TestEqual(TEXT("One round still shows after that cue"), Weapon->GetMagazineAmmo(), 1);
    Weapon->MagazineAmmo = 0;
    Weapon->OnRep_Ammo();
    TestEqual(TEXT("The last update does not cancel its cue"), Weapon->LocalBurstAmmo, 1);
    --Weapon->LocalBurstAmmo;
    TestEqual(TEXT("No cue after the last"), Weapon->LocalBurstAmmo, 0);
    TestEqual(TEXT("The magazine really is empty"), Weapon->GetMagazineAmmo(), 0);

    // A held automatic burst reached zero locally with two updates still in flight.
    Weapon->MagazineAmmo = 2;
    Weapon->OnRep_Ammo();
    TestEqual(TEXT("A trailing two cannot refill a held empty HUD"), Weapon->GetMagazineAmmo(), 0);
    Weapon->MagazineAmmo = 1;
    Weapon->OnRep_Ammo();
    TestEqual(TEXT("A trailing one cannot refill a held empty HUD"), Weapon->GetMagazineAmmo(), 0);
    Weapon->ClearPredictedRounds();
    TestEqual(TEXT("Release can still correct a rejected last round"), Weapon->GetMagazineAmmo(), 1);

    Weapon->LocalBurstAmmo = 0;
    Weapon->MagazineAmmo = 0;
    Weapon->OnRep_Ammo();
    TestFalse(TEXT("Final confirmation ends prediction"), Weapon->bWantsToFire);
    TestEqual(TEXT("No predicted remainder after empty"), Weapon->LocalBurstAmmo, INDEX_NONE);

    Weapon->bWantsToFire = true;
    Weapon->LocalBurstAmmo = 8;
    Weapon->MagazineAmmo = 9;
    Weapon->OnRep_Ammo();
    TestEqual(TEXT("A late acknowledgement cannot raise a held burst"), Weapon->GetMagazineAmmo(), 8);
    Weapon->MagazineAmmo = 8;
    Weapon->OnRep_Ammo();
    TestEqual(TEXT("Acknowledging both retains eight rounds"), Weapon->GetMagazineAmmo(), 8);
    Weapon->MagazineAmmo = 3;
    Weapon->OnRep_Ammo();
    TestEqual(TEXT("Skip missed cues after a large server correction"), Weapon->LocalBurstAmmo, 3);
    Weapon->MagazineAmmo = 0;
    Weapon->WeaponState = EBHWeaponState::Reloading;
    Weapon->OnRep_Ammo();
    TestEqual(TEXT("A reload clears any presentation budget"), Weapon->LocalBurstAmmo, INDEX_NONE);
    TestEqual(TEXT("Reconciliation never consumes reserve"), Weapon->GetReserveAmmo(), 90);
    return true;
}
#endif

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBHWeaponStatePersistenceContractTest,
    "BrokenHorizon.PersistentWar.WeaponStatePersistence",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter
)

bool FBHWeaponStatePersistenceContractTest::RunTest(const FString& Parameters)
{
    const UClass* SaveClass = UBHSaveGame::StaticClass();
    const FProperty* SavedHeatProperty = FindFProperty<FProperty>(
        SaveClass,
        FName(TEXT("SavedWeaponHeatNormalized"))
    );
    const FProperty* SavedOverheatProperty = FindFProperty<FProperty>(
        SaveClass,
        FName(TEXT("bSavedWeaponOverheated"))
    );
    const FProperty* SavedHeatValidityProperty = FindFProperty<FProperty>(
        SaveClass,
        FName(TEXT("bSavedWeaponHeatStateValid"))
    );
    const FProperty* SavedFireModeProperty = FindFProperty<FProperty>(
        SaveClass,
        FName(TEXT("SavedFireMode"))
    );
    const FProperty* SavedFireModeValidityProperty = FindFProperty<FProperty>(
        SaveClass,
        FName(TEXT("bSavedFireModeStateValid"))
    );

    TestTrue(
        TEXT("Saved weapon heat is a SaveGame field"),
        SavedHeatProperty && SavedHeatProperty->HasAnyPropertyFlags(CPF_SaveGame)
    );
    TestTrue(
        TEXT("Saved overheat lockout is a SaveGame field"),
        SavedOverheatProperty && SavedOverheatProperty->HasAnyPropertyFlags(CPF_SaveGame)
    );
    TestTrue(
        TEXT("Saved heat validity is a SaveGame field"),
        SavedHeatValidityProperty && SavedHeatValidityProperty->HasAnyPropertyFlags(CPF_SaveGame)
    );
    TestTrue(
        TEXT("Saved fire mode is a SaveGame field"),
        SavedFireModeProperty && SavedFireModeProperty->HasAnyPropertyFlags(CPF_SaveGame)
    );
    TestTrue(
        TEXT("Saved fire mode validity is a SaveGame field"),
        SavedFireModeValidityProperty && SavedFireModeValidityProperty->HasAnyPropertyFlags(CPF_SaveGame)
    );

    const UClass* WeaponClass = UBHWeaponComponent::StaticClass();
    const FProperty* WeaponHeatProperty = FindFProperty<FProperty>(
        WeaponClass,
        FName(TEXT("WeaponHeatNormalized"))
    );
    const FProperty* WeaponOverheatProperty = FindFProperty<FProperty>(
        WeaponClass,
        FName(TEXT("bWeaponOverheated"))
    );
    const FProperty* FireModeProperty = FindFProperty<FProperty>(
        WeaponClass,
        FName(TEXT("FireMode"))
    );

    TestTrue(
        TEXT("Weapon heat replicates"),
        WeaponHeatProperty && WeaponHeatProperty->HasAnyPropertyFlags(CPF_Net)
    );
    TestTrue(
        TEXT("Overheat lockout replicates"),
        WeaponOverheatProperty && WeaponOverheatProperty->HasAnyPropertyFlags(CPF_Net)
    );
    TestTrue(
        TEXT("Fire mode replicates"),
        FireModeProperty && FireModeProperty->HasAnyPropertyFlags(CPF_Net)
    );

    const UEnum* FireModeEnum = StaticEnum<EBHFireMode>();
    TestTrue(
        TEXT("Semi-automatic fire mode remains a reflected option"),
        FireModeEnum &&
            FireModeEnum->GetValueByNameString(TEXT("SemiAutomatic")) != INDEX_NONE
    );
    TestTrue(
        TEXT("Automatic fire mode remains a reflected option"),
        FireModeEnum &&
            FireModeEnum->GetValueByNameString(TEXT("Automatic")) != INDEX_NONE
    );

    TestTrue(
        TEXT("Heat accumulation clamps at full heat"),
        FMath::IsNearlyEqual(
            UBHWeaponComponent::CalculateHeatAfterShot(0.98f, 0.10f),
            1.0f
        )
    );
    TestTrue(
        TEXT("Heat spread rises with accumulated heat"),
        UBHWeaponComponent::CalculateHeatSpreadMultiplier(0.90f) >
            UBHWeaponComponent::CalculateHeatSpreadMultiplier(0.20f)
    );

    UBHSaveGame* DefaultSave = NewObject<UBHSaveGame>();
    TestTrue(TEXT("Weapon persistence uses the current save schema"), DefaultSave != nullptr);
    if (DefaultSave)
    {
        TestEqual(
            TEXT("Current save schema includes weapon persistence"),
            DefaultSave->SchemaVersion,
            BHSave::CurrentSchemaVersion
        );
        TestFalse(
            TEXT("Legacy weapon heat is not treated as valid without its validity bit"),
            DefaultSave->bSavedWeaponHeatStateValid
        );
        TestFalse(
            TEXT("Legacy fire mode is not treated as valid without its validity bit"),
            DefaultSave->bSavedFireModeStateValid
        );
    }

    return true;
}
