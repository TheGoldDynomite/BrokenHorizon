#include "BHSquadmateAppearanceComponent.h"

#include "BHEnemySoldier.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "Misc/App.h"
#include "ReferenceSkeleton.h"

namespace
{
bool RendersFirstLight(const UWorld* World)
{
    return IsValid(World) && World->IsGameWorld() && !World->bIsTearingDown &&
        World->GetNetMode() != NM_DedicatedServer && FApp::CanEverRender() &&
        World->GetMapName().EndsWith(TEXT("L_FirstLight_Graybox"));
}

bool FollowsBody(const USkeletalMeshComponent& Body, const USkeletalMesh* Outfit)
{
    if (!IsValid(Outfit)) { return false; }
    const FReferenceSkeleton& Rig = Outfit->GetRefSkeleton();
    for (int32 Index = 0; Index < Rig.GetRawBoneNum(); ++Index)
    {
        if (Body.GetBoneIndex(Rig.GetBoneName(Index)) == INDEX_NONE) { return false; }
    }
    return Rig.GetRawBoneNum() > 0;
}

USkeletalMeshComponent* AttachPart(USkeletalMeshComponent& Body, USkeletalMesh* Asset,
    FName Tag, FName Socket = NAME_None, const FTransform& Placement = FTransform::Identity)
{
    auto* Part = NewObject<USkeletalMeshComponent>(Body.GetOwner(), NAME_None, RF_Transient);
    Part->SetupAttachment(&Body, Socket);
    Part->SetRelativeTransform(Placement);
    Part->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
    Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Part->SetGenerateOverlapEvents(false);
    Part->SetCanEverAffectNavigation(false);
    Part->ComponentTags.Add(Tag);
    Part->SetSkeletalMesh(Asset);
    if (Socket.IsNone()) { Part->SetLeaderPoseComponent(&Body); }
    Part->RegisterComponent();
    if (!Part->IsRegistered())
    {
        Part->DestroyComponent();
        return nullptr;
    }
    return Part;
}
}

void UBHSquadmateAppearanceComponent::BeginPlay()
{
    Super::BeginPlay();
    CacheGuardEquipment();
}

void UBHSquadmateAppearanceComponent::CacheGuardEquipment()
{
    UWorld* World = GetWorld();
    if (GuardBody || !RendersFirstLight(World) || !IsValid(Uniform)) { return; }

    // Read the level's fitted pair once. Never load a package by name or
    // keep a live reference to a soldier that can die or be removed.
    for (TActorIterator<ABHEnemySoldier> It(World); It; ++It)
    {
        const auto* Body = It->GetMesh();
        const auto* Coat = It->FindComponentByTag<USkeletalMeshComponent>(TEXT("BH_FL_Uniform"));
        const auto* Weapon = It->FindComponentByTag<USkeletalMeshComponent>(TEXT("BH_FL_Rifle"));
        if (!IsValid(Body) || !IsValid(Body->GetSkeletalMeshAsset()) ||
            !IsValid(Coat) || Coat->GetAttachParent() != Body ||
            !IsValid(Weapon) || Weapon->GetAttachParent() != Body ||
            !IsValid(Weapon->GetSkeletalMeshAsset()) || Weapon->GetAttachSocketName().IsNone() ||
            !Body->DoesSocketExist(Weapon->GetAttachSocketName()) ||
            !FollowsBody(*Body, Uniform) || !FollowsBody(*Body, Coat->GetSkeletalMeshAsset()))
        {
            continue;
        }
        GuardBody = Body->GetSkeletalMeshAsset();
        GuardUniform = Coat->GetSkeletalMeshAsset();
        GuardRifle = Weapon->GetSkeletalMeshAsset();
        GripSocket = Weapon->GetAttachSocketName();
        GripTransform = Weapon->GetRelativeTransform();
        break;
    }
}

bool UBHSquadmateAppearanceComponent::FitReinforcement(USkeletalMeshComponent& Body, bool bFriendly)
{
    UWorld* World = Body.GetWorld();
    AActor* Owner = Body.GetOwner();
    if (!RendersFirstLight(World) || !IsValid(Owner) || !IsValid(Body.GetSkeletalMeshAsset()) ||
        Owner->FindComponentByTag<USkeletalMeshComponent>(TEXT("BH_FL_Uniform")))
    {
        return false;
    }

    for (TActorIterator<APlayerStart> It(World); It; ++It)
    {
        if (!It->ActorHasTag(TEXT("BH_Auto_FirstLight"))) { continue; }
        auto* Kit = It->FindComponentByClass<UBHSquadmateAppearanceComponent>();
        if (!IsValid(Kit)) { continue; }
        // A restored operation can spawn before PlayerStart receives BeginPlay.
        if (!Kit->HasBegunPlay()) { Kit->CacheGuardEquipment(); }
        USkeletalMesh* Outfit = bFriendly ? Kit->Uniform.Get() : Kit->GuardUniform.Get();
        if (Body.GetSkeletalMeshAsset() != Kit->GuardBody || !IsValid(Outfit) ||
            !IsValid(Kit->GuardRifle) || !Body.DoesSocketExist(Kit->GripSocket)) { return false; }

        const FName UniformTag(TEXT("BH_FL_FieldUniform"));
        if (auto* Worn = Owner->FindComponentByTag<USkeletalMeshComponent>(UniformTag))
        {
            // The replicated faction can arrive after the pawn's first frame.
            if (Worn->GetSkeletalMeshAsset() != Outfit)
            {
                Worn->SetSkeletalMesh(Outfit);
                Worn->SetLeaderPoseComponent(&Body, true);
            }
            return true;
        }

        auto* Coat = AttachPart(Body, Outfit, UniformTag);
        if (!Coat) { return false; }
        if (!AttachPart(Body, Kit->GuardRifle, TEXT("BH_FL_FieldRifle"), Kit->GripSocket, Kit->GripTransform))
        {
            Coat->DestroyComponent();
            return false;
        }

        // Preserve the original rig, hand sockets, physics and hit tests.
        Body.VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
        Body.SetHiddenInGame(true, false);
        return true;
    }
    return false;
}
