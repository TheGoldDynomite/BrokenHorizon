#if WITH_DEV_AUTOMATION_TESTS

#include "BHAmmoHUDWidget.h"
#include "BHWeaponComponent.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBHFirstLightReloadHUDTest,
    "BrokenHorizon.FirstLight.HUD.ReloadReadout",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBHFirstLightReloadHUDTest::RunTest(const FString& Parameters)
{
    const FString Tactical = UBHAmmoHUDWidget::ReloadText(false, 27, TEXT("P")).ToString();
    TestTrue(TEXT("Remapped key and retained count"), Tactical.Contains(TEXT("[P]")) &&
        Tactical.Contains(TEXT("27 KEPT")) && !Tactical.Contains(TEXT("[R]")));
    TestTrue(TEXT("Gamepad prompt"), UBHAmmoHUDWidget::ReloadText(false, 3, TEXT("X"))
        .ToString().Contains(TEXT("[X]")));
    const FString Generic = UBHAmmoHUDWidget::ReloadText(false, 27, TEXT("")).ToString();
    TestFalse(TEXT("Never print an empty binding"), Generic.Contains(TEXT("[]")));
    TestEqual(TEXT("Long labels use a bounded action hint"),
        UBHAmmoHUDWidget::ReloadText(false, 27, TEXT("Unusually long key")).ToString(), Generic);
    const FString Fast = UBHAmmoHUDWidget::ReloadText(true, 24, TEXT("P")).ToString();
    TestTrue(TEXT("Faster reload shows the actual loss"),
        Fast.Contains(TEXT("24 DROPPED")) && !Fast.Contains(TEXT("[P]")));
    const FString Empty = UBHAmmoHUDWidget::ReloadText(true, 0, TEXT("P")).ToString();
    TestTrue(TEXT("An empty magazine costs nothing"),
        Empty.Contains(TEXT("EMPTY")) && !Empty.Contains(TEXT("DROPPED")));

    auto* Widget = NewObject<UBHAmmoHUDWidget>();
    Widget->CachedWeaponRoleName = FText::FromString(TEXT("ASSAULT"));
    Widget->CachedFireModeName = FText::FromString(TEXT("AUTO"));
    Widget->bCachedWeaponBraced = true;
    Widget->CachedMagazineAmmo = 29;
    Widget->CachedReserveAmmo = 56;
    Widget->CachedWeaponHeat = 0.73f;
    const FString Idle = Widget->BuildReadout(FText::GetEmpty()).ToString();
    TestTrue(TEXT("Idle layout still reports critical heat and brace"),
        Idle.Contains(TEXT("MODE AUTO  HEAT 73%  CRITICAL\nBRACED")));
    const FText Pad = UBHAmmoHUDWidget::ReloadText(false, 29, TEXT("FACE LEFT"));
    const FString InProgress = Widget->BuildReadout(Pad).ToString();
    TestTrue(TEXT("Show mode, brace, ammo, heat and pad without losing the binding"),
        InProgress.Contains(TEXT("ASSAULT  AUTO  BRACED")) && InProgress.Contains(TEXT("29 / 56")) &&
        InProgress.Contains(TEXT("HEAT 73%")) && InProgress.Contains(TEXT("[FACE LEFT]")));
    TArray<FString> Lines;
    InProgress.ParseIntoArrayLines(Lines, false);
    TestEqual(TEXT("Even a controller reload fits four lines"), Lines.Num(), 4);
    Widget->bCachedWeaponOverheated = true;
    const FString Stopped = Widget->BuildReadout(FText::FromString(TEXT("RELOAD INTERRUPTED"))).ToString();
    TestTrue(TEXT("Interruption retains overheating and removes drop hint"),
        Stopped.Contains(TEXT("OVERHEATED")) && Stopped.Contains(TEXT("INTERRUPTED")) &&
        !Stopped.Contains(TEXT("KEPT")) && !Stopped.Contains(TEXT("drops mag")));
    TestFalse(TEXT("Unbound widget falls back on hit"), Widget->ShowReloadInterrupted());
    auto* Weapon = NewObject<UBHWeaponComponent>();
    TestFalse(TEXT("A missing binding preserves the notification fallback"), Widget->TrackReload(Weapon, 27));
    Widget->ReloadSource = Weapon;
    Widget->ReloadStartingRounds = 27;
    Weapon->OnWeaponStateChanged.AddUniqueDynamic(Widget, &UBHAmmoHUDWidget::HandleReloadState);
    Weapon->OnWeaponStateChanged.Broadcast(EBHWeaponState::Reloading);
    TestTrue(TEXT("Changing into reload retains the source"), Widget->ReloadSource.Get() == Weapon);
    Weapon->OnWeaponStateChanged.Broadcast(EBHWeaponState::Firing);
    TestFalse(TEXT("Firing breaks the subscription"), Widget->ReloadSource.IsValid());
    TestFalse(TEXT("The weapon no longer calls the stopped widget"), Weapon->OnWeaponStateChanged.IsBound());
    TestEqual(TEXT("No count left for the next reload"), Widget->ReloadStartingRounds, 0);
    return true;
}

#endif
