#pragma once

#include "Components/ActorComponent.h"
#include "BHSquadmateAppearanceComponent.generated.h"

class UAnimSequence;
class USkeletalMesh;
class USkeletalMeshComponent;
class UStaticMesh;

// Optional level-owned reference. The player class has no dependency on a
// particular outfit and a level without this component uses the stock body.
UCLASS(ClassGroup=(BrokenHorizon), meta=(BlueprintSpawnableComponent))
class UBHSquadmateAppearanceComponent final : public UActorComponent
{
    GENERATED_BODY()

public:
    UPROPERTY(EditInstanceOnly, Category = "Squadmate")
    TObjectPtr<USkeletalMesh> Uniform;

    UPROPERTY(EditInstanceOnly, Category = "Equipment")
    TObjectPtr<USkeletalMesh> Rifle;

    UPROPERTY(EditInstanceOnly, Category = "Equipment")
    TObjectPtr<UStaticMesh> Optic;

    UPROPERTY(EditInstanceOnly, Category = "Equipment")
    TObjectPtr<UStaticMesh> AmmunitionTin;

    UPROPERTY(EditInstanceOnly, Category = "Equipment")
    TObjectPtr<UStaticMesh> MedicalPouch;

    UPROPERTY(EditInstanceOnly, Category = "Equipment")
    TObjectPtr<UStaticMesh> SupplyCase;

    UPROPERTY(EditInstanceOnly, Category = "Equipment")
    TObjectPtr<UStaticMesh> CoveredCrate;

    UPROPERTY(EditInstanceOnly, Category = "Equipment")
    TObjectPtr<UStaticMesh> RustedCase;

    UPROPERTY(EditInstanceOnly, Category = "Equipment")
    TObjectPtr<UStaticMesh> FieldHelmet;

    UPROPERTY(EditInstanceOnly, Category = "Equipment")
    TObjectPtr<UStaticMesh> ArmorPlate;

    UPROPERTY(EditInstanceOnly, Category = "Equipment")
    TObjectPtr<UStaticMesh> FieldRadio;

    UPROPERTY(EditInstanceOnly, Category = "Equipment")
    TObjectPtr<UStaticMesh> CargoBoat;

    UPROPERTY(EditInstanceOnly, Category = "Equipment")
    TObjectPtr<UAnimSequence> FireMotion;

    UPROPERTY(EditInstanceOnly, Category = "Equipment")
    TObjectPtr<UAnimSequence> ReloadMotion;

    static bool FitReinforcement(USkeletalMeshComponent& Body, bool bFriendly);

private:
    virtual void BeginPlay() override;
    void CacheGuardEquipment();

    // The placed guard may be gone by the time the counterattack starts.
    UPROPERTY(Transient)
    TObjectPtr<USkeletalMesh> GuardBody;

    UPROPERTY(Transient)
    TObjectPtr<USkeletalMesh> GuardUniform;

    UPROPERTY(Transient)
    TObjectPtr<USkeletalMesh> GuardRifle;

    FName GripSocket;
    FTransform GripTransform = FTransform::Identity;
};
