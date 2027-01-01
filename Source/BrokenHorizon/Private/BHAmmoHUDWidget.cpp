#include "BHAmmoHUDWidget.h"

#include "BHUIStyle.h"
#include "BHUserSettingsSubsystem.h"
#include "BHWeaponComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/ContentWidget.h"
#include "Components/TextBlock.h"
#include "HAL/FileManager.h"
#include "HighResScreenshot.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

namespace
{
constexpr float AmmoHUDSafeInset = 32.0f;
}

void UBHAmmoHUDWidget::NativeConstruct()
{
    Super::NativeConstruct();
    ApplySafeAreaLayout();
    BHUIStyle::Apply(*this, EBHUIStyleContext::Gameplay);
}

void UBHAmmoHUDWidget::NativeDestruct()
{
    StopTrackingReload();
    ClearInterruption();
    Super::NativeDestruct();
}

bool UBHAmmoHUDWidget::CanShowReload() const
{
    return IsValid(AmmoText) && IsInViewport() && IsVisible();
}

bool UBHAmmoHUDWidget::ShowReloadInterrupted()
{
    UWorld* World = GetWorld();
    if (!World || !CanShowReload()) { return false; }
    StopTrackingReload();
    World->GetTimerManager().SetTimer(InterruptionTimer, this, &UBHAmmoHUDWidget::EndInterruption, 1.25f, false);
    RefreshAmmoText();
    return true;
}

void UBHAmmoHUDWidget::EndInterruption()
{
    InterruptionTimer.Invalidate();
    RefreshAmmoText();
}

void UBHAmmoHUDWidget::ClearInterruption()
{
    if (InterruptionTimer.IsValid())
    {
        if (UWorld* World = GetWorld()) { World->GetTimerManager().ClearTimer(InterruptionTimer); }
        InterruptionTimer.Invalidate();
    }
}

bool UBHAmmoHUDWidget::TrackReload(UBHWeaponComponent* Weapon, int32 StartingRounds)
{
    if (!IsValid(Weapon) || !CanShowReload())
    {
        return false;
    }
    ClearInterruption();
    if (ReloadSource.Get() != Weapon)
    {
        StopTrackingReload();
        ReloadSource = Weapon;
        Weapon->OnWeaponStateChanged.AddUniqueDynamic(this, &UBHAmmoHUDWidget::HandleReloadState);
    }
    ReloadStartingRounds = FMath::Max(0, StartingRounds);
    // Listen hosts may already be reloading. A double tap can change
    // type without changing the state. The ammo debit refreshes it too.
    RefreshAmmoText();
    return true;
}

void UBHAmmoHUDWidget::StopTrackingReload()
{
    if (auto* Weapon = ReloadSource.Get())
    {
        Weapon->OnWeaponStateChanged.RemoveDynamic(this, &UBHAmmoHUDWidget::HandleReloadState);
    }
    ReloadSource.Reset();
    ReloadStartingRounds = 0;
}

void UBHAmmoHUDWidget::HandleReloadState(EBHWeaponState State)
{
    if (State != EBHWeaponState::Reloading) { StopTrackingReload(); }
    RefreshAmmoText();
}

FText UBHAmmoHUDWidget::ReloadText(bool bEmergency, int32 Rounds, const FString& Key)
{
    if (bEmergency)
    {
        return Rounds > 0
            ? FText::Format(NSLOCTEXT("BrokenHorizon", "FastReloadAmmo", "FAST RELOAD  /  {0} DROPPED"),
                FText::AsNumber(Rounds))
            : NSLOCTEXT("BrokenHorizon", "EmptyReloadAmmo", "EMPTY RELOAD");
    }
    const FText Hint = Key.IsEmpty() || Key.Len() > 9
        ? NSLOCTEXT("BrokenHorizon", "DropMagTwice", "Reload twice to drop mag")
        : FText::Format(NSLOCTEXT("BrokenHorizon", "DropMagTwiceKey", "[{0}] twice drops mag"), FText::FromString(Key));
    return FText::Format(NSLOCTEXT("BrokenHorizon", "TacticalReloadAmmo", "RELOAD  /  {0} KEPT\n{1}"),
        FText::AsNumber(Rounds), Hint);
}

void UBHAmmoHUDWidget::ApplySafeAreaLayout()
{
    if (!IsValid(AmmoText) || !IsValid(WidgetTree)) { return; }
    if (!IsValid(AmmoBackdrop))
    {
        UCanvasPanel* CanvasParent = Cast<UCanvasPanel>(AmmoText->GetParent());
        UContentWidget* ContentParent = Cast<UContentWidget>(AmmoText->GetParent());
        const bool bRootText = WidgetTree->RootWidget == AmmoText;
        // The configured Blueprint uses a canvas. Preserve that parent and the bound text identity.
        if (!IsValid(CanvasParent) && !IsValid(ContentParent) && !bRootText) { return; }
        const UCanvasPanelSlot* OriginalSlot = Cast<UCanvasPanelSlot>(AmmoText->Slot);
        const int32 OriginalZOrder = OriginalSlot ? OriginalSlot->GetZOrder() : 0;
        AmmoBackdrop = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("NativeAmmoBackdrop"));
        AmmoText->RemoveFromParent();
        AmmoBackdrop->SetContent(AmmoText);
        AmmoBackdrop->SetPadding(FMargin(14.0f, 10.0f));
        if (IsValid(CanvasParent))
        {
            CanvasParent->AddChildToCanvas(AmmoBackdrop)->SetZOrder(OriginalZOrder);
        }
        else if (IsValid(ContentParent))
        {
            ContentParent->SetContent(AmmoBackdrop);
        }
        else
        {
            WidgetTree->RootWidget = AmmoBackdrop;
        }
    }
    // The outer container now owns the anchor and HUD scale; don't retain old text transforms.
    AmmoText->SetRenderTranslation(FVector2D::ZeroVector);
    AmmoText->SetRenderScale(FVector2D(1.0f, 1.0f));
    if (UCanvasPanelSlot* CanvasSlot = Cast<UCanvasPanelSlot>(AmmoBackdrop->Slot))
    {
        CanvasSlot->SetAnchors(FAnchors(1.0f, 1.0f));
        CanvasSlot->SetAlignment(FVector2D(1.0f, 1.0f));
        CanvasSlot->SetPosition(FVector2D(-AmmoHUDSafeInset, -AmmoHUDSafeInset));
        CanvasSlot->SetAutoSize(true);
        AmmoBackdrop->SetRenderTranslation(FVector2D::ZeroVector);
        return;
    }
    AmmoBackdrop->SetRenderTranslation(FVector2D(-AmmoHUDSafeInset, -AmmoHUDSafeInset));
}

void UBHAmmoHUDWidget::SetAmmo(
    int32 MagazineAmmo,
    int32 ReserveAmmo
)
{
    ApplySafeAreaLayout();
    BHUIStyle::Apply(*this, EBHUIStyleContext::Gameplay);

    CachedMagazineAmmo = MagazineAmmo;
    CachedReserveAmmo = ReserveAmmo;
    RefreshAmmoText();

#if !UE_BUILD_SHIPPING
    if (MagazineAmmo == 30 &&
        ReserveAmmo == 180 &&
        FParse::Param(
            FCommandLine::Get(),
            TEXT("BHTestBattlefieldLootHUD")))
    {
        UE_LOG(
            LogTemp,
            Display,
            TEXT(
                "BH_BATTLEFIELD_LOOT_HUD_UPDATED "
                "result=success magazine=%d reserve=%d text=\"%s\""
            ),
            MagazineAmmo,
            ReserveAmmo,
            IsValid(AmmoText) ? *AmmoText->GetText().ToString() : TEXT("")
        );

        FString ScreenshotPath;
        if (FParse::Value(
                FCommandLine::Get(),
                TEXT("BHTestBattlefieldLootHUDScreenshotPath="),
                ScreenshotPath) &&
            !ScreenshotPath.IsEmpty())
        {
            IFileManager::Get().MakeDirectory(
                *FPaths::GetPath(ScreenshotPath),
                true
            );
            FScreenshotRequest::RequestScreenshot(
                ScreenshotPath,
                true,
                false
            );
            UE_LOG(
                LogTemp,
                Display,
                TEXT(
                    "BH_BATTLEFIELD_LOOT_HUD_SCREENSHOT "
                    "result=requested path=%s"
                ),
                *ScreenshotPath
            );
        }
    }
#endif
}

void UBHAmmoHUDWidget::SetWeaponRole(
    const FText& WeaponRoleName
)
{
    CachedWeaponRoleName = WeaponRoleName;
    RefreshAmmoText();
}

void UBHAmmoHUDWidget::SetWeaponHeat(
    float HeatNormalized,
    bool bOverheated
)
{
    CachedWeaponHeat = FMath::Clamp(HeatNormalized, 0.0f, 1.0f);
    bCachedWeaponOverheated = bOverheated;
    RefreshAmmoText();
}

void UBHAmmoHUDWidget::SetFireMode(const FText& FireModeName)
{
    CachedFireModeName = FireModeName;
    RefreshAmmoText();
}

void UBHAmmoHUDWidget::SetWeaponBraced(bool bBraced)
{
    bCachedWeaponBraced = bBraced;
    RefreshAmmoText();
}

void UBHAmmoHUDWidget::RefreshAmmoText()
{

    if (!IsValid(AmmoText))
    {
        return;
    }

    FText Status;
    if (const UBHWeaponComponent* Weapon = ReloadSource.Get(); Weapon && Weapon->IsReloading())
    {
        const bool bFast = Weapon->GetReloadType() == EBHReloadType::Emergency;
        const auto* Settings = GetGameInstance() ? GetGameInstance()->GetSubsystem<UBHUserSettingsSubsystem>() : nullptr;
        const FString Key = !bFast && Settings ? Settings->GetInputBindingPrompt(TEXT("Reload")) : FString();
        Status = ReloadText(bFast, bFast ? ReloadStartingRounds : CachedMagazineAmmo, Key);
    }
    else if (InterruptionTimer.IsValid())
    {
        Status = NSLOCTEXT("BrokenHorizon", "ReloadStoppedOnHit", "RELOAD INTERRUPTED");
    }
    AmmoText->SetText(BuildReadout(Status));
}

FText UBHAmmoHUDWidget::BuildReadout(const FText& Status) const
{
    const FText Mode = CachedFireModeName.IsEmpty()
        ? NSLOCTEXT("BrokenHorizon", "WeaponFireModeUnknown", "--") : CachedFireModeName;
    const FText Brace = bCachedWeaponBraced
        ? NSLOCTEXT("BrokenHorizon", "WeaponBraced", "BRACED")
        : NSLOCTEXT("BrokenHorizon", "WeaponUnbraced", "FREE");
    const FText Magazine = FText::AsNumber(CachedMagazineAmmo);
    const FText Reserve = FText::AsNumber(CachedReserveAmmo);
    const FText Heat = FText::AsNumber(FMath::RoundToInt(CachedWeaponHeat * 100.0f));
    const FText Overheated = NSLOCTEXT("BrokenHorizon", "WeaponHeatOverheated", "OVERHEATED");

    // Keep the interaction prompt clear even at 150% with a gamepad binding.
    if (!Status.IsEmpty())
    {
        const FText Temperature = bCachedWeaponOverheated ? Overheated
            : FText::Format(NSLOCTEXT("BrokenHorizon", "ReloadHeat", "HEAT {0}%"), Heat);
        const FText Role = CachedWeaponRoleName.IsEmpty() ? Mode
            : FText::Format(NSLOCTEXT("BrokenHorizon", "ReloadRoleMode", "{0}  {1}"), CachedWeaponRoleName, Mode);
        return FText::Format(NSLOCTEXT("BrokenHorizon", "ReloadReadout", "{0}  {1}\n{2} / {3}   {4}\n{5}"),
            Role, Brace, Magazine, Reserve, Temperature, Status);
    }
    if (CachedWeaponRoleName.IsEmpty())
    {
        return FText::Format(NSLOCTEXT("BrokenHorizon", "AmmoDisplay", "{0} / {1}\nMODE {2}\n{3}"),
            Magazine, Reserve, Mode, Brace);
    }
    const FText Condition = bCachedWeaponOverheated ? Overheated
        : CachedWeaponHeat >= 0.70f ? NSLOCTEXT("BrokenHorizon", "WeaponHeatCritical", "CRITICAL")
        : CachedWeaponHeat >= 0.40f ? NSLOCTEXT("BrokenHorizon", "WeaponHeatHot", "HOT")
        : NSLOCTEXT("BrokenHorizon", "WeaponHeatStable", "STABLE");
    return FText::Format(NSLOCTEXT("BrokenHorizon", "AmmoRoleDisplay", "{0}\n{1} / {2}\nMODE {3}  HEAT {4}%  {5}\n{6}"),
        CachedWeaponRoleName, Magazine, Reserve, Mode, Heat, Condition, Brace);
}
