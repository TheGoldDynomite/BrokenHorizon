#include "BHFirstLightRifleView.h"

#include "BHCharacter.h"
#include "BHSquadmateAppearanceComponent.h"
#include "BHWeaponComponent.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "ReferenceSkeleton.h"

namespace
{
FTransform RestPose(const FReferenceSkeleton& Rig, int32 Index)
{
    FTransform Result = Rig.GetRefBonePose()[Index];
    while ((Index = Rig.GetParentIndex(Index)) != INDEX_NONE)
    {
        Result *= Rig.GetRefBonePose()[Index];
    }
    return Result;
}

void ConfigurePart(UPrimitiveComponent& Part)
{
    Part.SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Part.SetGenerateOverlapEvents(false);
    Part.SetCanEverAffectNavigation(false);
    Part.SetCastShadow(false);
    Part.RegisterComponent();
}
}

UBHFirstLightRifleView::UBHFirstLightRifleView()
{
    // Only the brief fire/reload window needs animation sampling.
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UBHFirstLightRifleView::Fit(USkeletalMeshComponent& Source, bool bOwnerView)
{
    UWorld* World = Source.GetWorld();
    AActor* Weapon = Source.GetOwner();
    if (!IsValid(World) || !World->IsGameWorld() || !FApp::CanEverRender() ||
        World->GetNetMode() == NM_DedicatedServer || !IsValid(Weapon) || !IsValid(Source.GetSkeletalMeshAsset()))
    {
        return;
    }

    auto* View = Weapon->FindComponentByClass<UBHFirstLightRifleView>();
    if (!IsValid(View))
    {
        const UBHSquadmateAppearanceComponent* Kit = nullptr;
        for (TActorIterator<APlayerStart> It(World); It; ++It)
        {
            if (!It->ActorHasTag(TEXT("BH_Auto_FirstLight"))) { continue; }
            Kit = It->FindComponentByClass<UBHSquadmateAppearanceComponent>();
            if (IsValid(Kit)) { break; }
        }
        if (!IsValid(Kit) || !IsValid(Kit->Rifle) || !IsValid(Kit->Optic) ||
            !IsValid(Kit->Optic->GetMaterial(1))) { return; }

        const USkeleton* Skeleton = Source.GetSkeletalMeshAsset()->GetSkeleton();
        if (!IsValid(Skeleton) || !IsValid(Kit->FireMotion) || !IsValid(Kit->ReloadMotion) ||
            Kit->FireMotion->GetSkeleton() != Skeleton || Kit->ReloadMotion->GetSkeleton() != Skeleton ||
            Kit->FireMotion->IsValidAdditive() || Kit->ReloadMotion->IsValidAdditive()) { return; }
        const FReferenceSkeleton& From = Skeleton->GetReferenceSkeleton();
        const FReferenceSkeleton& To = Kit->Rifle->GetRefSkeleton();
        TArray<FPart, TInlineAllocator<3>> PartsToFit;
        for (const TCHAR* Name : {TEXT("Magazine"), TEXT("Bolt"), TEXT("Trigger")})
        {
            const FName Key(Name);
            const FName Target(*FString::Printf(TEXT("b_%s"), Name));
            const int32 A = From.FindBoneIndex(Key);
            const int32 B = To.FindBoneIndex(Target);
            if (A == INDEX_NONE || B == INDEX_NONE) { return; }
            if (From.GetParentIndex(A) == INDEX_NONE || From.GetBoneName(From.GetParentIndex(A)) != TEXT("Grip")) { return; }
            const FTransform Bind = From.GetRefBonePose()[A];
            PartsToFit.Add(FPart{A, Target, RestPose(To, B), Bind});
        }

        View = NewObject<UBHFirstLightRifleView>(Weapon, NAME_None, RF_Transient);
        View->Fire = Kit->FireMotion;
        View->Reload = Kit->ReloadMotion;
        View->Parts = MoveTemp(PartsToFit);
        View->Model = NewObject<UPoseableMeshComponent>(Weapon, NAME_None, RF_Transient);
        View->Model->SetupAttachment(&Source);
        View->Model->SetSkinnedAssetAndUpdate(Kit->Rifle);
        ConfigurePart(*View->Model);
        View->Sight = NewObject<UStaticMeshComponent>(Weapon, NAME_None, RF_Transient);
        View->Sight->SetupAttachment(View->Model);
        View->Sight->SetStaticMesh(Kit->Optic);
        View->Sight->SetRelativeTransform(FTransform(FRotator(0, 90, 0), FVector(0, 18.9, 12.24), FVector(.82)));
        ConfigurePart(*View->Sight);
        View->Reticle = View->Sight->CreateDynamicMaterialInstance(1);
        if (!View->Model->IsRegistered() || !View->Sight->IsRegistered() || !IsValid(View->Reticle))
        {
            View->Sight->DestroyComponent();
            View->Model->DestroyComponent();
            View->DestroyComponent();
            return;
        }

        View->RegisterComponent();
        Source.SetRenderInMainPass(false);
        Source.SetRenderInDepthPass(false);
        Source.SetVisibleInRayTracing(false);
        View->Model->AddTickPrerequisiteComponent(View);
    }

    // The remote mannequin grips higher and further forward than the
    // first-person arms. Adjust only the display mesh and its attached sight.
    // Re-evaluate on ownership changes, keeping the source muzzle untouched.
    const ABHCharacter* Wearer = Cast<ABHCharacter>(Weapon->GetOwner());
    const bool bPartner = !bOwnerView && IsValid(Wearer) && Wearer->UsesSquadmateBody() &&
        Source.GetSkeletalMeshAsset()->GetFName() == TEXT("SK_AssaultRifle");
    View->Model->SetRelativeTransform(bPartner
        ? FTransform(FRotator(0, 7.8, 11.4), FVector(.42, 2.76, 2.75), FVector(.94))
        : FTransform(FQuat::Identity, FVector(-.006, -4.15, -5.635), FVector(.94)));
    View->bFirstPerson = bOwnerView;
    View->Model->SetOnlyOwnerSee(bOwnerView);
    View->Sight->SetOnlyOwnerSee(bOwnerView);
    const auto* State = IsValid(Weapon->GetOwner()) ? Weapon->GetOwner()->FindComponentByClass<UBHWeaponComponent>() : nullptr;
    View->SetAiming(IsValid(State) && State->IsAiming());
}

void UBHFirstLightRifleView::SetAiming(bool bAiming)
{
    bWantsAim = bAiming;
    if (IsValid(Reticle))
    {
        Reticle->SetVectorParameterValue(TEXT("BaseColorFactor"),
            FLinearColor(.04f, .006f, .003f, bFirstPerson && bAiming && Motion != Reload ? 1.f : 0.f));
    }
}

void UBHFirstLightRifleView::PlayMotion(bool bReload, float Duration)
{
    if (Motion) { StopMotion(); }
    Motion = bReload ? Reload.Get() : Fire.Get();
    if (!IsValid(Motion)) { Motion = nullptr; return; }
    Elapsed = 0.f;
    MotionDuration = Duration > 0.f ? Duration : Motion->GetPlayLength();
    SetAiming(bWantsAim);
    SetComponentTickEnabled(true);
}

void UBHFirstLightRifleView::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
    Super::TickComponent(DeltaTime, TickType, TickFunction);
    Elapsed += DeltaTime;
    if (Elapsed >= MotionDuration || !IsValid(Motion) || !IsValid(Model) || !Model->IsRegistered())
    {
        StopMotion();
        return;
    }

    // The donor sequences move the whole rifle in their own animation graph.
    // Sample only the three local tracks under Grip. Never drive root, arms,
    // camera, sockets or authoritative weapon timing with a presentation clip.
    const FAnimExtractContext Sample(static_cast<double>(Motion->GetPlayLength()) * Elapsed / MotionDuration);
    for (const FPart& Part : Parts)
    {
        FTransform Pose = Part.Bind;
        Motion->GetBoneTransform(Pose, FSkeletonPoseBoneIndex(Part.BoneIndex), Sample, false);
        // The two meshes have different pivots. Apply translation and rotation
        // separately so the trigger rotates in place and the stock stays fixed.
        FTransform Target = Part.DisplayBind;
        Target.AddToTranslation(Pose.GetTranslation() - Part.Bind.GetTranslation());
        Target.SetRotation(Pose.GetRotation() * Part.Bind.GetRotation().Inverse() * Part.DisplayBind.GetRotation());
        Model->SetBoneTransformByName(Part.DisplayBone, Target, EBoneSpaces::ComponentSpace);
    }
}

void UBHFirstLightRifleView::StopMotion()
{
    SetComponentTickEnabled(false);
    Motion = nullptr;
    if (IsValid(Model))
    {
        for (const FPart& Part : Parts) { Model->ResetBoneTransformByName(Part.DisplayBone); }
    }
    SetAiming(bWantsAim);
}
