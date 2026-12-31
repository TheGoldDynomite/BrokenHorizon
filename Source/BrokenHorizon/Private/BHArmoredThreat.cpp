#include "BHArmoredThreat.h"

#include "BHCharacter.h"
#include "BHFieldTransport.h"
#include "BHFirstLightPatrol.h"
#include "BHFirstLightSounds.h"
#include "BHPlayerResolver.h"
#include "BHTacticalSupportZone.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

#if !UE_BUILD_SHIPPING
namespace
{
static FAutoConsoleCommandWithWorldAndArgs GSpawnArmoredThreatCommand(
    TEXT("BHTestSpawnArmoredThreat"),
    TEXT("Spawns a deterministic armored threat in front of the local player."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda(
        [](const TArray<FString>& Args, UWorld* World)
        {
            APlayerController* PC = IsValid(World)
                ? World->GetFirstPlayerController()
                : nullptr;
            APawn* Pawn = IsValid(PC) ? PC->GetPawn() : nullptr;
            if (!IsValid(World) || !IsValid(Pawn))
            {
                return;
            }
            const FVector Location = Pawn->GetActorLocation() +
                Pawn->GetActorForwardVector() * 700.0f + FVector(0.0f, 0.0f, 90.0f);
            ABHArmoredThreat* Threat = World->SpawnActor<ABHArmoredThreat>(
                ABHArmoredThreat::StaticClass(), Location, FRotator::ZeroRotator);
            if (IsValid(Threat))
            {
                UE_LOG(LogTemp, Display,
                    TEXT("BH_TEST_ARMORED_SPAWNED id=%s"),
                    *Threat->GetPersistenceID().ToString());
            }
        }
    )
);

static FAutoConsoleCommandWithWorldAndArgs GDamageArmoredThreatCommand(
    TEXT("BHTestDamageArmoredThreat"),
    TEXT("Applies a frontal and rear anti-vehicle test hit to the first armored threat."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda(
        [](const TArray<FString>& Args, UWorld* World)
        {
            if (!IsValid(World))
            {
                return;
            }
            for (TActorIterator<ABHArmoredThreat> It(World); It; ++It)
            {
                ABHArmoredThreat* Threat = *It;
                if (!IsValid(Threat))
                {
                    continue;
                }
                const FVector Front = Threat->GetActorLocation() +
                    Threat->GetActorForwardVector() * 100.0f;
                const FVector Rear = Threat->GetActorLocation() -
                    Threat->GetActorForwardVector() * 100.0f;
                Threat->ApplyAntiVehicleDamage(100.0f, Front, nullptr);
                Threat->ApplyAntiVehicleDamage(100.0f, Rear, nullptr);
                int32 RepeatedRearHits = 0;
                while (!Threat->IsMobilityDisabled() && RepeatedRearHits < 10)
                {
                    Threat->ApplyAntiVehicleDamage(100.0f, Rear, nullptr);
                    ++RepeatedRearHits;
                }
                UE_LOG(LogTemp, Display,
                    TEXT("BH_TEST_ARMORED_DAMAGE_COMPLETE id=%s armor=%.3f disabled=%d rear_hits=%d"),
                    *Threat->GetPersistenceID().ToString(),
                    Threat->GetArmorIntegrityFraction(),
                    Threat->IsMobilityDisabled() ? 1 : 0,
                    RepeatedRearHits);
                return;
            }
            UE_LOG(LogTemp, Warning, TEXT("BH_TEST_ARMORED_DAMAGE no_target"));
        }
    )
);
}
#endif

ABHArmoredThreat::ABHArmoredThreat()
{
    bReplicates = true;
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickInterval = 0.25f;
    SetCanBeDamaged(true);

    ThreatMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ThreatMesh"));
    SetRootComponent(ThreatMesh);
    ThreatMesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));

    static ConstructorHelpers::FObjectFinder<UStaticMesh> MeshAsset(
        TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (MeshAsset.Succeeded())
    {
        ThreatMesh->SetStaticMesh(MeshAsset.Object);
        ThreatMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 35.0f));
        ThreatMesh->SetRelativeScale3D(FVector(2.2f, 1.2f, 0.65f));

        TurretMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TurretMesh"));
        TurretMesh->SetupAttachment(ThreatMesh);
        TurretMesh->SetStaticMesh(MeshAsset.Object);
        TurretMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        TurretMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 0.8f));
        TurretMesh->SetRelativeScale3D(FVector(0.85f, 0.65f, 0.38f));

        BarrelMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BarrelMesh"));
        BarrelMesh->SetupAttachment(TurretMesh);
        BarrelMesh->SetStaticMesh(MeshAsset.Object);
        BarrelMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        BarrelMesh->SetRelativeLocation(FVector(1.05f, 0.0f, 0.0f));
        BarrelMesh->SetRelativeScale3D(FVector(1.35f, 0.12f, 0.12f));

        static ConstructorHelpers::FObjectFinder<UMaterialInterface> MilitaryMaterial(
            TEXT("/Game/BrokenHorizon/Environment/WorldKit/Materials/M_BH_Military.M_BH_Military"));
        if (MilitaryMaterial.Succeeded())
        {
            ThreatMesh->SetMaterial(0, MilitaryMaterial.Object);
            TurretMesh->SetMaterial(0, MilitaryMaterial.Object);
            BarrelMesh->SetMaterial(0, MilitaryMaterial.Object);
        }
    }
}

void ABHArmoredThreat::ConfigureFirstLightPatrol()
{
    using namespace BHFirstLight::Patrol;
    if (bPatrol || !Matches(GetWorld()->GetMapName(), PersistenceID,
            ActorHasTag(TEXT("BH_Auto_FirstLight_ArmoredThreat")), GetActorLocation()) ||
        !IsValid(ThreatMesh) || !IsValid(TurretMesh) || !IsValid(BarrelMesh) ||
        !ThreatMesh->GetStaticMesh())
    {
        return;
    }

    bPatrol = true;
    bFitted = GetNetMode() != NM_DedicatedServer && FApp::CanEverRender() &&
        IsValid(PatrolVehicle) && IsValid(PatrolBase) && IsValid(PatrolHead);
    ThreatMesh->SetGenerateOverlapEvents(false);
    SetActorTransform(FTransform(FRotator(0, 180, 0), Center, Chassis.GetSize() / 100.0));
    ThreatMesh->SetVisibility(!bFitted, false);

    // The serialized placeholder was upside down and shared a supply pile's
    // footprint. Only the tagged encounter uses this fixed parking space.
    TurretMesh->SetAbsolute(false, true, true);
    TurretMesh->SetWorldTransform(FTransform(FQuat::Identity, Cabin.GetCenter(), Cabin.GetSize() / 100.0));
    TurretMesh->SetGenerateOverlapEvents(false);
    TurretMesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    TurretMesh->SetVisibility(!bFitted, false);
    BarrelMesh->SetAbsolute(false, true, true);
    BarrelMesh->SetCanEverAffectNavigation(false);

    // Reuse the existing graybox mesh for the hit volumes. Fitting a model
    // never changes which component receives a shot or blocks a character.
    const auto Attach = [this](UStaticMesh* Model, const FTransform& Pose, bool bSolid)
    {
        auto* Piece = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
        Piece->SetupAttachment(ThreatMesh);
        Piece->SetAbsolute(false, true, true);
        Piece->SetStaticMesh(Model);
        Piece->SetGenerateOverlapEvents(false);
        Piece->SetCanEverAffectNavigation(false);
        Piece->SetRelativeLocation(ThreatMesh->GetComponentTransform().InverseTransformPosition(Pose.GetLocation()));
        Piece->SetRelativeRotation(Pose.GetRotation());
        Piece->SetRelativeScale3D(Pose.GetScale3D());
        if (bSolid)
        {
            Piece->SetMaterial(0, ThreatMesh->GetMaterial(0));
            Piece->SetCollisionProfileName(TEXT("BlockAllDynamic"));
            Piece->SetVisibility(!bFitted);
        }
        else
        {
            Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        }
        Piece->RegisterComponent();
    };
    for (const int32 X : {-143, 143})
    {
        for (const int32 Y : {-80, 80})
        {
            const FVector Pos = Center + FVector(X, Y, -45);
            Attach(ThreatMesh->GetStaticMesh(), FTransform(FQuat::Identity, Pos, WheelExtent / 50.0), true);
        }
    }
    Attach(ThreatMesh->GetStaticMesh(), FTransform(FQuat::Identity, Mount.GetCenter(), Mount.GetSize() / 100.0), true);
    if (bFitted)
    {
        Attach(PatrolVehicle, FTransform(FRotator(0, 90, 0), BodyPivot, FVector(TruckScale)), false);
        Attach(PatrolBase, FTransform(FRotator(0, -90, 0), StandPivot, FVector(MountScale)), false);
        BarrelMesh->EmptyOverrideMaterials();
        BarrelMesh->SetStaticMesh(PatrolHead);
    }
    PoseHead(PatrolAim);
}

void ABHArmoredThreat::PoseHead(const FRotator& Aim)
{
    using namespace BHFirstLight::Patrol;
    if (!bPatrol || !IsValid(BarrelMesh))
    {
        return;
    }
    VisibleAim = Aim;
    BarrelMesh->SetWorldTransform(bFitted ? HeadTransform(Aim) :
        FTransform(Aim, Breech(Aim) + Aim.Vector() * 23.0, FVector(0.8, 0.14, 0.14)));
}

void ABHArmoredThreat::OnRep_PatrolAim()
{
    if (bPatrol && !TraverseTimer.IsValid())
    {
        AdvanceHead();
    }
}

void ABHArmoredThreat::AdvanceHead()
{
    TraverseTimer.Invalidate();
    if (!bPatrol || !IsValid(BarrelMesh))
    {
        return;
    }
    if (GetNetMode() != NM_DedicatedServer && FApp::CanEverRender())
    {
        // Smooth only the displayed motion between the four sensing updates
        // per second. A firing event always places the barrel on the actual ray.
        FRotator NextAim = VisibleAim;
        if (!BHFirstLight::Patrol::Traverse(NextAim, PatrolAim, GetWorld()->GetDeltaSeconds()))
        {
            PoseHead(NextAim);
            TraverseTimer = GetWorldTimerManager().SetTimerForNextTick(this, &ABHArmoredThreat::AdvanceHead);
            return;
        }
    }
    PoseHead(PatrolAim);
}

void ABHArmoredThreat::MulticastPatrolShot_Implementation(FRotator Direction)
{
    if (!bPatrol || GetNetMode() == NM_DedicatedServer || !FApp::CanEverRender() || ArmorIntegrity <= 0)
    {
        return;
    }
    PoseHead(Direction);
    if (!IsValid(ShotLight))
    {
        ShotLight = NewObject<UPointLightComponent>(this, NAME_None, RF_Transient);
        ShotLight->SetupAttachment(ThreatMesh);
        ShotLight->SetMobility(EComponentMobility::Movable);
        ShotLight->SetCastShadows(false);
        ShotLight->SetLightColor(FLinearColor(1.f, 0.57f, 0.26f));
        ShotLight->SetIntensity(4600.f);
        ShotLight->SetAttenuationRadius(360.f);
        ShotLight->RegisterComponent();
    }
    const FVector Origin = BHFirstLight::Patrol::Muzzle(Direction);
    UBHFirstLightSounds::Fire(UBHFirstLightSounds::Find(*this), *this, Origin,
        false, nullptr, nullptr, true);
    ShotLight->SetWorldLocation(Origin);
    ShotLight->SetVisibility(true);
    GetWorldTimerManager().SetTimer(FlashTimer, this, &ABHArmoredThreat::FinishFlash, 0.085f, false);
}

void ABHArmoredThreat::FinishFlash()
{
    if (IsValid(ShotLight))
    {
        ShotLight->SetVisibility(false);
    }
}

void ABHArmoredThreat::BeginPlay()
{
    Super::BeginPlay();
    ConfigureFirstLightPatrol();
    ArmorIntegrity = FMath::Clamp(ArmorIntegrity, 0.0f, MaximumArmorIntegrity);
    UE_LOG(
        LogTemp,
        Display,
        TEXT(
            "BH_ARMORED_THREAT_PRESENTATION id=%s hull=%d turret=%d barrel=%d"
        ),
        *PersistenceID.ToString(),
        IsValid(ThreatMesh) ? 1 : 0,
        IsValid(TurretMesh) ? 1 : 0,
        IsValid(BarrelMesh) ? 1 : 0
    );
    if (!HasAuthority())
    {
        UE_LOG(
            LogTemp,
            Display,
            TEXT(
                "BH_ARMORED_THREAT_STATE id=%s reason=replicated_begin_play "
                "armor=%.3f mobility=%.3f disabled=%d"
            ),
            *PersistenceID.ToString(),
            GetArmorIntegrityFraction(),
            GetMobilityFraction(),
            IsMobilityDisabled() ? 1 : 0
        );
    }
}

void ABHArmoredThreat::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    GetWorldTimerManager().ClearTimer(TraverseTimer);
    GetWorldTimerManager().ClearTimer(FlashTimer);
    FinishFlash();
    if (ABHCharacter* PresentedTarget =
            Cast<ABHCharacter>(LastPresentedTarget.Get()))
    {
        PresentedTarget->NotifyArmoredThreatContact(
            this,
            GetActorLocation(),
            false
        );
    }
    LastPresentedTarget.Reset();
    Super::EndPlay(EndPlayReason);
}

void ABHArmoredThreat::GetLifetimeReplicatedProps(
    TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ABHArmoredThreat, PersistenceID);
    DOREPLIFETIME(ABHArmoredThreat, MaximumArmorIntegrity);
    DOREPLIFETIME(ABHArmoredThreat, ArmorIntegrity);
    DOREPLIFETIME(ABHArmoredThreat, bHasPlayerContact);
    DOREPLIFETIME(ABHArmoredThreat, CurrentTarget);
    DOREPLIFETIME(ABHArmoredThreat, PatrolAim);
}

void ABHArmoredThreat::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    // The transport's occupant and possession may arrive on a later actor
    // channel than the threat's target. Retry on the existing sensing tick.
    if (bHasPlayerContact || LastPresentedTarget.IsValid())
    {
        UpdateLocalContactPresentation();
    }
    if (!HasAuthority() || ArmorIntegrity <= 0.0f)
    {
        return;
    }

    WeaponCooldownRemaining = FMath::Max(0.0f, WeaponCooldownRemaining - DeltaSeconds);

    APawn* PlayerPawn = nullptr;
    FRotator DesiredAim = PatrolAim;
    float ClosestPlayerDistanceSquared = TNumericLimits<float>::Max();
    const float MaximumContactDistanceSquared = FMath::Square(
        FMath::Max(100.0f, ContactRange)
    );

    for (FConstPlayerControllerIterator Iterator =
             GetWorld()->GetPlayerControllerIterator();
         Iterator;
         ++Iterator)
    {
        APlayerController* PlayerController = Iterator->Get();
        APawn* CandidatePawn = IsValid(PlayerController)
            ? PlayerController->GetPawn()
            : nullptr;
        if (!BHPlayerResolver::CanBeTargeted(CandidatePawn))
        {
            continue;
        }

        const float CandidateDistanceSquared = FVector::DistSquared(
            GetActorLocation(), CandidatePawn->GetActorLocation()
        );
        if (CandidateDistanceSquared > MaximumContactDistanceSquared)
        {
            continue;
        }

        const FVector Target = CandidatePawn->GetActorLocation() + FVector(0, 0, 60);
        FRotator Aim = FRotator::ZeroRotator;
        if (bPatrol && !BHFirstLight::Patrol::SolveShot(Target, Aim))
        {
            continue;
        }
        const FVector SightOrigin = bPatrol ? BHFirstLight::Patrol::Breech(Aim) :
            GetActorLocation() + FVector(0, 0, 80);
        if (bPatrol && ABHTacticalSupportZone::IsLineObscuredBySmoke(GetWorld(), SightOrigin, Target))
        {
            continue;
        }
        FHitResult Hit;
        FCollisionQueryParams Params(
            SCENE_QUERY_STAT(ArmoredThreatContact), true, this
        );
        Params.AddIgnoredActor(CandidatePawn);
        const bool bBlocked = GetWorld()->LineTraceSingleByChannel(
            Hit,
            SightOrigin,
            Target,
            ECC_Visibility,
            Params
        );
        if (bBlocked && Hit.GetActor() != CandidatePawn)
        {
            continue;
        }

        if (CandidateDistanceSquared < ClosestPlayerDistanceSquared)
        {
            PlayerPawn = CandidatePawn;
            DesiredAim = Aim;
            ClosestPlayerDistanceSquared = CandidateDistanceSquared;
        }
    }

    const bool bVisible = IsValid(PlayerPawn);

    if (bVisible != bHasPlayerContact || (bVisible && CurrentTarget != PlayerPawn))
    {
        bHasPlayerContact = bVisible;
        CurrentTarget = bVisible ? PlayerPawn : nullptr;
        UpdateLocalContactPresentation();
        BroadcastThreatState(bVisible ? TEXT("player_contact") : TEXT("contact_lost"));
        ForceNetUpdate();
    }

    if (bPatrol && bVisible && !PatrolAim.Equals(DesiredAim, 0.001))
    {
        const bool bAligned = BHFirstLight::Patrol::Traverse(PatrolAim, DesiredAim, DeltaSeconds);
        OnRep_PatrolAim();
        if (!bAligned)
        {
            return;
        }
    }

    if (bHasPlayerContact && IsValid(CurrentTarget) && WeaponCooldownRemaining <= 0.0f)
    {
        const FVector MuzzleLocation = bPatrol ? BHFirstLight::Patrol::Muzzle(PatrolAim) :
            GetActorLocation() + FVector(0.0f, 0.0f, 80.0f);
        const FVector TargetLocation = CurrentTarget->GetActorLocation() + FVector(0.0f, 0.0f, 60.0f);
        FHitResult ShotHit;
        FCollisionQueryParams ShotParams(SCENE_QUERY_STAT(ArmoredThreatFire), true, this);
        const bool bBlocked = GetWorld()->LineTraceSingleByChannel(
            ShotHit, MuzzleLocation, TargetLocation, ECC_Visibility, ShotParams);
        if (!bBlocked || ShotHit.GetActor() == CurrentTarget)
        {
            if (bPatrol)
            {
                MulticastPatrolShot(PatrolAim);
            }
            // Damage can dismount a driver or replace a pawn synchronously.
            const FString FiredAt = CurrentTarget->GetName();
            const float AppliedDamage = UGameplayStatics::ApplyDamage(
                CurrentTarget, FMath::Max(0.0f, WeaponDamage),
                GetInstigatorController(), this, UDamageType::StaticClass());
            UE_LOG(LogTemp, Display,
                TEXT("BH_ARMORED_THREAT_FIRE id=%s target=%s damage=%.1f"),
                *PersistenceID.ToString(), *FiredAt, AppliedDamage);
            WeaponCooldownRemaining = FMath::Max(0.1f, WeaponCooldown);
        }
    }
}

float ABHArmoredThreat::TakeDamage(
    float DamageAmount,
    FDamageEvent const& DamageEvent,
    AController* EventInstigator,
    AActor* DamageCauser)
{
    return ApplyAntiVehicleDamage(DamageAmount, GetActorLocation(), DamageCauser);
}

float ABHArmoredThreat::ApplyAntiVehicleDamage(
    float DamageAmount,
    FVector ImpactLocation,
    AActor* DamageCauser)
{
    if (!HasAuthority() || DamageAmount <= 0.0f || ArmorIntegrity <= 0.0f)
    {
        return 0.0f;
    }

    const FVector LocalImpact = GetActorTransform().InverseTransformPosition(ImpactLocation);
    const bool bRearImpact = LocalImpact.X < 0.0f;
    const float AppliedDamage = DamageAmount *
        (bRearImpact ? FMath::Clamp(RearDamageMultiplier, 0.0f, 1.0f)
                     : FMath::Clamp(FrontalDamageMultiplier, 0.0f, 1.0f));
    ArmorIntegrity = FMath::Max(0.0f, ArmorIntegrity - AppliedDamage);
    if (ArmorIntegrity <= 0.0f)
    {
        bHasPlayerContact = false;
        CurrentTarget = nullptr;
        if (bPatrol)
        {
            // Rest below the operating arc. Keep the wreck as physical cover.
            PatrolAim.Pitch = -34.0;
            OnRep_PatrolAim();
        }
        UpdateLocalContactPresentation();
        FinishFlash();
        ForceNetUpdate();
    }
    BroadcastThreatState(bRearImpact ? TEXT("rear_hit") : TEXT("frontal_hit"));
    return AppliedDamage;
}

float ABHArmoredThreat::GetArmorIntegrityFraction() const
{
    return MaximumArmorIntegrity > KINDA_SMALL_NUMBER
        ? FMath::Clamp(ArmorIntegrity / MaximumArmorIntegrity, 0.0f, 1.0f)
        : 0.0f;
}

float ABHArmoredThreat::GetMobilityFraction() const
{
    return FMath::Clamp(GetArmorIntegrityFraction() /
        FMath::Max(KINDA_SMALL_NUMBER, MobilityDisableFraction), 0.0f, 1.0f);
}

bool ABHArmoredThreat::IsMobilityDisabled() const
{
    return GetArmorIntegrityFraction() <= FMath::Clamp(MobilityDisableFraction, 0.0f, 1.0f);
}

bool ABHArmoredThreat::HasPlayerContact() const
{
    return bHasPlayerContact;
}

AActor* ABHArmoredThreat::GetCurrentTarget() const
{
    return CurrentTarget;
}

float ABHArmoredThreat::GetContactRange() const
{
    return FMath::Max(100.0f, ContactRange);
}

FName ABHArmoredThreat::GetPersistenceID() const
{
    return PersistenceID;
}

void ABHArmoredThreat::OnRep_ArmorIntegrity()
{
    if (ArmorIntegrity <= 0.0f)
    {
        UpdateLocalContactPresentation();
        FinishFlash();
    }
    BroadcastThreatState(TEXT("replicated_damage"));
}

void ABHArmoredThreat::OnRep_ContactState()
{
    UpdateLocalContactPresentation();
    BroadcastThreatState(bHasPlayerContact ? TEXT("replicated_contact") : TEXT("replicated_contact_lost"));
}

void ABHArmoredThreat::OnRep_CurrentTarget()
{
    UpdateLocalContactPresentation();
    if (bHasPlayerContact)
    {
        BroadcastThreatState(TEXT("replicated_target"));
    }
}

void ABHArmoredThreat::UpdateLocalContactPresentation()
{
    const bool bTracking = bHasPlayerContact && ArmorIntegrity > 0 && IsValid(CurrentTarget);
    const auto* Transport = bTracking ? Cast<ABHFieldTransport>(CurrentTarget) : nullptr;
    ABHCharacter* NewTarget = IsValid(Transport)
        ? Transport->GetOccupant()
        : (bTracking ? Cast<ABHCharacter>(CurrentTarget) : nullptr);
    if (!IsValid(NewTarget) || !(IsValid(Transport) ? Transport->IsLocallyControlled() : NewTarget->IsLocallyControlled()))
    {
        NewTarget = nullptr;
    }
    const bool bTargetChanged =
        LastPresentedTarget.Get() != NewTarget;

    if (bTargetChanged)
    {
        if (ABHCharacter* PreviousTarget =
                Cast<ABHCharacter>(LastPresentedTarget.Get()))
        {
            PreviousTarget->NotifyArmoredThreatContact(
                this,
                GetActorLocation(),
                false
            );
        }
        LastPresentedTarget.Reset();
    }

    if (!NewTarget || !bTargetChanged)
    {
        return;
    }

    NewTarget->NotifyArmoredThreatContact(
        this,
        GetActorLocation(),
        true
    );
    LastPresentedTarget = NewTarget;
}

void ABHArmoredThreat::BroadcastThreatState(const TCHAR* Reason) const
{
    UE_LOG(LogTemp, Display,
        TEXT("BH_ARMORED_THREAT_STATE id=%s reason=%s target=%s armor=%.3f mobility=%.3f disabled=%d"),
        *PersistenceID.ToString(),
        Reason,
        IsValid(CurrentTarget) ? *CurrentTarget->GetName() : TEXT("None"),
        GetArmorIntegrityFraction(),
        GetMobilityFraction(),
        IsMobilityDisabled() ? 1 : 0);
}
