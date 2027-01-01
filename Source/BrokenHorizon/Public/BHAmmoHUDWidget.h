#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "BHAmmoHUDWidget.generated.h"

class UTextBlock;
class UBorder;
class UBHWeaponComponent;
enum class EBHWeaponState : uint8;

UCLASS()
class BROKENHORIZON_API UBHAmmoHUDWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category = "Weapon")
    void SetAmmo(int32 MagazineAmmo, int32 ReserveAmmo);

    UFUNCTION(BlueprintCallable, Category = "Weapon")
    void SetWeaponRole(const FText& WeaponRoleName);

    UFUNCTION(BlueprintCallable, Category = "Weapon")
    void SetWeaponHeat(float HeatNormalized, bool bOverheated);

    UFUNCTION(BlueprintCallable, Category = "Weapon")
    void SetFireMode(const FText& FireModeName);

    UFUNCTION(BlueprintCallable, Category = "Weapon")
    void SetWeaponBraced(bool bBraced);

    // An accepted request on a client can precede the server state.
    bool TrackReload(UBHWeaponComponent* Weapon, int32 StartingRounds);
    bool ShowReloadInterrupted();

protected:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> AmmoText;

private:
    void ApplySafeAreaLayout();
    void RefreshAmmoText();
    FText BuildReadout(const FText& Status) const;
    bool CanShowReload() const;
    void ClearInterruption();
    void EndInterruption();

    UFUNCTION()
    void HandleReloadState(EBHWeaponState State);

    void StopTrackingReload();
    static FText ReloadText(bool bEmergency, int32 Rounds, const FString& Key);

    friend class FBHFirstLightReloadHUDTest;

    TWeakObjectPtr<UBHWeaponComponent> ReloadSource;
    int32 ReloadStartingRounds = 0;
    FTimerHandle InterruptionTimer;

    UPROPERTY(Transient)
    TObjectPtr<UBorder> AmmoBackdrop;

    int32 CachedMagazineAmmo = 0;
    int32 CachedReserveAmmo = 0;
    FText CachedWeaponRoleName;
    FText CachedFireModeName;
    float CachedWeaponHeat = 0.0f;
    bool bCachedWeaponOverheated = false;
    bool bCachedWeaponBraced = false;
};
