#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "BHFirstLightSounds.generated.h"

class UAudioComponent;
class USoundAttenuation;
class USoundBase;
class USoundConcurrency;
enum class EBHSecurityLatch : uint8;

// Optional per-level sound references on FL_PlayerStart. The public base
// level can use its original audio without loading any private packages.
UCLASS(ClassGroup = (Audio), meta = (BlueprintSpawnableComponent))
class UBHFirstLightSounds final : public UActorComponent
{
    GENERATED_BODY()

public:
    static UBHFirstLightSounds* Find(const AActor& Source);
    static void Fire(UBHFirstLightSounds* Sounds, AActor& Source, FVector Origin, bool bEnclosed,
        USoundBase* OriginalShot, USoundBase* OriginalTail, bool bMounted = false);
    bool HasReload() const;
    UAudioComponent* PlayReload(AActor& Rifle, int32 Stage);
    bool PlayEmpty(AActor& Rifle);
    void PlayLatch(AActor& Door, FVector Origin, EBHSecurityLatch Cue);

private:
    void BeginPlay() override;

    UPROPERTY(EditInstanceOnly, Category = "First Light|Sound")
    TArray<TObjectPtr<USoundBase>> Shots;

    UPROPERTY(EditInstanceOnly, Category = "First Light|Sound")
    TObjectPtr<USoundBase> IndoorTail;

    UPROPERTY(EditInstanceOnly, Category = "First Light|Sound")
    TObjectPtr<USoundBase> OutdoorTail;

    UPROPERTY(EditInstanceOnly, Category = "First Light|Sound", meta = (ToolTip = "Magazine out, draw, magazine in"))
    TArray<TObjectPtr<USoundBase>> ReloadSteps;

    UPROPERTY(EditInstanceOnly, Category = "First Light|Sound")
    TObjectPtr<USoundBase> EmptyClick;

    UPROPERTY(EditInstanceOnly, Category = "First Light|Sound")
    TObjectPtr<USoundBase> Denied;

    UPROPERTY(EditInstanceOnly, Category = "First Light|Sound")
    TObjectPtr<USoundBase> Release;

    UPROPERTY(EditInstanceOnly, Category = "First Light|Sound")
    TObjectPtr<USoundBase> OpenLatch;

    UPROPERTY(EditInstanceOnly, Category = "First Light|Sound")
    TObjectPtr<USoundBase> CloseLatch;

    UPROPERTY(Transient)
    TObjectPtr<USoundAttenuation> GunRange;

    UPROPERTY(Transient)
    TObjectPtr<USoundAttenuation> HandlingRange;

    UPROPERTY(Transient)
    TObjectPtr<USoundConcurrency> ShotsPerWeapon;

    UPROPERTY(Transient)
    TObjectPtr<USoundConcurrency> TailsPerWeapon;

    UPROPERTY(Transient)
    TObjectPtr<USoundConcurrency> LatchLimit;

    int32 NextShot = 0;
};
