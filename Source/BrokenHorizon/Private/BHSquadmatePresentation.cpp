#include "BHCharacter.h"

#include "Animation/AnimInstance.h"
#include "BHHealthComponent.h"
#include "BHObjectiveNotificationWidget.h"
#include "BHPlayerResolver.h"
#include "BHSquadmateAppearanceComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/PlayerState.h"
#include "Misc/App.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsEngine/BodySetup.h"
#include "ReferenceSkeleton.h"

namespace
{
void FitSquadmateUniform(USkeletalMeshComponent& Body)
{
    if (Body.GetSkeletalMeshAsset()->GetFName() != TEXT("SKM_Manny_Simple")) { return; }
    for (TActorIterator<APlayerStart> It(Body.GetWorld()); It; ++It)
    {
        if (!It->ActorHasTag(TEXT("BH_Auto_FirstLight"))) { continue; }
        const auto* Appearance = It->FindComponentByClass<UBHSquadmateAppearanceComponent>();
        USkeletalMesh* Uniform = IsValid(Appearance) ? Appearance->Uniform.Get() : nullptr;
        if (!IsValid(Uniform)) { continue; }

        const FReferenceSkeleton& Rig = Uniform->GetRefSkeleton();
        if (Rig.GetRawBoneNum() == 0) { return; }
        for (int32 Index = 0; Index < Rig.GetRawBoneNum(); ++Index)
        {
            if (Body.GetBoneIndex(Rig.GetBoneName(Index)) == INDEX_NONE)
            {
                UE_LOG(LogTemp, Warning, TEXT("BH_SQUADMATE_VIEW incompatible uniform %s, keeping default"), *Uniform->GetName());
                return;
            }
        }

        auto* Clothing = NewObject<USkeletalMeshComponent>(Body.GetOwner(), NAME_None, RF_Transient);
        Clothing->SetupAttachment(&Body);
        Clothing->SetOwnerNoSee(true);
        Clothing->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Clothing->SetGenerateOverlapEvents(false);
        Clothing->SetCanEverAffectNavigation(false);
        Clothing->SetSkeletalMesh(Uniform);
        Clothing->SetLeaderPoseComponent(&Body);
        Clothing->ComponentTags.Add(TEXT("BH_FL_Partner"));
        Clothing->RegisterComponent();
        if (!Clothing->IsRegistered()) { Clothing->DestroyComponent(); return; }

        // The original body still drives hand sockets, network smoothing,
        // casualty physics and the chest target used by teammate aid.
        Body.VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
        Body.SetCastShadow(false);
        Body.SetRenderInMainPass(false);
        Body.SetRenderInDepthPass(false);
        Body.SetVisibleInRayTracing(false);
        return;
    }
}
}

void ABHCharacter::PostInitializeComponents()
{
    Super::PostInitializeComponents();

    // Equip the world body before the weapon chooses its hand socket. The
    // first-person camera and arms stay on their existing owner-only path.
    USkeletalMeshComponent* Body = GetMesh();
    if (!IsValid(Body) || Body->GetSkeletalMeshAsset() || !IsValid(GetWorld()) || !GetWorld()->IsGameWorld() ||
        !FApp::CanEverRender() || GetNetMode() == NM_Standalone || GetNetMode() == NM_DedicatedServer)
    {
        return;
    }

    USkeletalMesh* MeshAsset = SquadmateMesh.LoadSynchronous();
    UClass* Locomotion = SquadmateLocomotion.LoadSynchronous();
    if (!IsValid(MeshAsset) || !IsValid(Locomotion))
    {
        UE_LOG(LogTemp, Warning, TEXT("BH_SQUADMATE_VIEW missing body or locomotion for %s"), *GetName());
        return;
    }

    Body->SetOwnerNoSee(true);
    Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Body->SetCollisionObjectType(ECC_PhysicsBody);
    Body->SetCollisionResponseToAllChannels(ECR_Ignore);
    Body->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
    Body->PhysicsTransformUpdateMode = EPhysicsTransformUpdateMode::ComponentTransformIsKinematic;
    Body->SetGenerateOverlapEvents(false);
    Body->SetCanEverAffectNavigation(false);
    Body->SetSkeletalMesh(MeshAsset);
    Body->SetRelativeLocationAndRotation(FVector(0, 0, -GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()),
        FRotator(0, -90, 0));
    CacheInitialMeshOffset(Body->GetRelativeLocation(), Body->GetRelativeRotation());
    Body->SetAnimInstanceClass(Locomotion);
    FitSquadmateUniform(*Body);
    bUsesSquadmateBody = true;
    RefreshSquadmatePose();
}

void ABHCharacter::RefreshSquadmatePose()
{
    USkeletalMeshComponent* Body = GetMesh();
    if (!bUsesSquadmateBody || !IsValid(Body)) { return; }

    // Simulate the visible bones against the ground only. No query collision,
    // root motion, detachment or movement of the authoritative player capsule.
    const bool bDown = bPlayerIncapacitated || (IsValid(HealthComponent) && HealthComponent->GetCurrentHealth() <= 0.f);
    if (bDown == bSquadmateDown || IsLocallyControlled()) { return; }
    static const FName Pelvis(TEXT("pelvis"));
    if (bDown)
    {
        if (!Body->GetPhysicsAsset()) { return; }
        // Network smoothing normally moves this mesh each frame. While the
        // bones simulate, only the capsule should receive position updates.
        PreCasualtySmoothing = GetCharacterMovement()->NetworkSmoothingMode;
        GetCharacterMovement()->NetworkSmoothingMode = ENetworkSmoothingMode::Disabled;
        Body->SetCollisionEnabled(ECollisionEnabled::PhysicsOnly);
        Body->SetAllBodiesBelowSimulatePhysics(Pelvis, true);
        // Let the hips fall and rotate but keep them over the player's
        // footprint. A free ragdoll can roll clear of the server's aid range.
        if (FBodyInstance* Hips = Body->GetBodyInstance(Pelvis))
        {
            Hips->bLockXTranslation = true;
            Hips->bLockYTranslation = true;
            Hips->SetDOFLock(EDOFMode::SixDOF);
        }
        Body->SetAllBodiesBelowPhysicsBlendWeight(Pelvis, 1.f);
        Body->WakeAllRigidBodies();
    }
    else
    {
        if (FBodyInstance* Hips = Body->GetBodyInstance(Pelvis))
        {
            const UBodySetup* Setup = Hips->GetBodySetup();
            Hips->bLockXTranslation = IsValid(Setup) && Setup->DefaultInstance.bLockXTranslation;
            Hips->bLockYTranslation = IsValid(Setup) && Setup->DefaultInstance.bLockYTranslation;
            Hips->SetDOFLock(IsValid(Setup) ? Setup->DefaultInstance.DOFMode.GetValue() : EDOFMode::Default);
        }
        Body->SetAllBodiesBelowPhysicsBlendWeight(Pelvis, 0.f);
        Body->SetAllBodiesBelowSimulatePhysics(Pelvis, false);
        Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Body->SetRelativeLocationAndRotation(GetBaseTranslationOffset(), GetBaseRotationOffset(),
            false, nullptr, ETeleportType::TeleportPhysics);
        GetCharacterMovement()->NetworkSmoothingMode = PreCasualtySmoothing;
    }
    bSquadmateDown = bDown;
}

void ABHCharacter::RefreshSquadmateAlert()
{
    // The authority handles its local view directly. Other views use the
    // replicated casualty state, including players who arrive during aid.
    if (IsLocallyControlled() || GetNetMode() == NM_DedicatedServer || GetNetMode() == NM_Standalone) { return; }
    ABHCharacter* Observer = BHPlayerResolver::Find(this);
    if (!IsValid(Observer) || Observer == this || !Observer->IsLocallyControlled()) { return; }

    // Key by patient so treating one member cannot dismiss another member's call.
    const FName Source = GetFName();
    if (!bPlayerIncapacitated)
    {
        if (IsValid(Observer->ObjectiveNotificationWidget))
        {
            Observer->ObjectiveNotificationWidget->CancelKeyedNotification(Source);
        }
        return;
    }

    const FText Message = bPlayerCasualtyStabilized
        ? NSLOCTEXT("BrokenHorizon", "SquadmateStable", "STABILIZED\n\nRevive with a medkit.")
        : NSLOCTEXT("BrokenHorizon", "SquadmateDown", "ALLY DOWN\n\nUse a field dressing.");
    Observer->DisplayStatusNotificationLocally(Message, EBHNotificationPriority::Critical,
        UBHObjectiveNotificationWidget::ResolveDefaultAudioCue(EBHNotificationPriority::Critical), Source);
}

FVector ABHCharacter::GetSquadmateAimPoint() const
{
    // The fallen torso is near the ground and its final bones can differ on
    // each machine. Use a shared point in the lower third of the capsule.
    FVector Point = GetActorLocation();
    if (bPlayerIncapacitated)
    {
        Point.Z -= GetCapsuleComponent()->GetScaledCapsuleHalfHeight() * (2.0 / 3.0);
    }
    return Point;
}

bool ABHCharacter::IsFacingNearbySquadmate() const
{
    if (GetNetMode() == NM_Standalone || !IsValid(FirstPersonCamera)) { return false; }
    const AGameStateBase* State = GetWorld()->GetGameState();
    if (!IsValid(State)) { return false; }
    for (const APlayerState* Member : State->PlayerArray)
    {
        const ABHCharacter* Other = IsValid(Member) ? Cast<ABHCharacter>(Member->GetPawn()) : nullptr;
        if (!IsValid(Other) || Other == this) { continue; }
        const FVector Eye = FirstPersonCamera->GetComponentLocation();
        if (FVector::DistSquared(Eye, Other->GetActorLocation()) <= FMath::Square(InteractionDistance) &&
            FVector::DotProduct(FirstPersonCamera->GetForwardVector(), (Other->GetSquadmateAimPoint() - Eye).GetSafeNormal()) >= 0.8)
        {
            return true;
        }
    }
    return false;
}
