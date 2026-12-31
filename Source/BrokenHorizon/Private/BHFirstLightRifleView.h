#pragma once

#include "Components/ActorComponent.h"
#include "BHFirstLightRifleView.generated.h"

class UAnimSequence;
class UMaterialInstanceDynamic;
class UPoseableMeshComponent;
class USkeletalMeshComponent;
class UStaticMeshComponent;

// Optional rendering only. No collision, replicated fields or action timing.
UCLASS(Transient)
class UBHFirstLightRifleView final : public UActorComponent
{
    GENERATED_BODY()

public:
    UBHFirstLightRifleView();
    static void Fit(USkeletalMeshComponent& Source, bool bOwnerView);
    void SetAiming(bool bAiming);
    void PlayMotion(bool bReload, float Duration = 0.f);
    void StopMotion();

private:
    struct FPart
    {
        int32 BoneIndex;
        FName DisplayBone;
        FTransform DisplayBind;
        FTransform Bind;
    };

    void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;

    UPROPERTY(Transient)
    TObjectPtr<UAnimSequence> Fire;

    UPROPERTY(Transient)
    TObjectPtr<UAnimSequence> Reload;

    UPROPERTY(Transient)
    TObjectPtr<UAnimSequence> Motion;

    UPROPERTY(Transient)
    TObjectPtr<UPoseableMeshComponent> Model;

    UPROPERTY(Transient)
    TObjectPtr<UStaticMeshComponent> Sight;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> Reticle;

    TArray<FPart, TInlineAllocator<3>> Parts;
    float Elapsed = 0.f;
    float MotionDuration = 0.f;
    bool bFirstPerson = false;
    bool bWantsAim = false;
};
