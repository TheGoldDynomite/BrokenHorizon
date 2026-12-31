#include "BHOpenWorldOperationDirector.h"

#include "BHCharacter.h"
#include "BHCounterattack.h"
#include "BHFirstLightBridge.h"
#include "BHFirstLightDepot.h"
#include "BHFirstLightPass.h"
#include "BHDoor.h"
#include "BHOperationDestination.h"
#include "Misc/Crc.h"
#include "BHOperationPlacement.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerStart.h"
#include "BHEnemyAIController.h"
#include "BHEnemySoldier.h"
#include "BHHealthComponent.h"
#include "BHMissionData.h"
#include "BHPatrolPoint.h"
#include "BHRaidSabotageTarget.h"
#include "BHSaveSubsystem.h"
#include "BHSectorAnchor.h"
#include "BHSectorResupplyStation.h"
#include "BHWarGameState.h"
#include "BHWarSubsystem.h"
#include "BHWarOperationRules.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "NavigationSystem.h"
#include "TimerManager.h"

namespace
{
constexpr int32 MaximumOperationSpawnAttempts = 6;
constexpr float AlternateSpawnAngleStep = 22.5f;
constexpr float AlternateSpawnRadiusStep = 250.0f;
constexpr double StagingPlayerRadius = 450.0;
constexpr double StagingSupportRadius = 750.0;

bool IsAtStaging(const ACharacter& Character, const APlayerStart& Shelter, double Radius)
{
    const FVector Delta = Character.GetActorLocation() - Shelter.GetActorLocation();
    const UCharacterMovementComponent* Movement = Character.GetCharacterMovement();
    return FMath::Abs(Delta.Z) < 180.0 && Delta.SizeSquared2D() <= FMath::Square(Radius) &&
        IsValid(Movement) && Movement->IsMovingOnGround();
}
}

ABHOpenWorldOperationDirector::ABHOpenWorldOperationDirector()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickInterval = 0.25f;
    SetReplicates(true);
    bAlwaysRelevant = true;
}

int32 ABHOpenWorldOperationDirector::ResolveOperationVariationIndex(
    FName InSectorID,
    EBHWarPriorityType InOperationType
)
{
    // FName indices depend on load order. The map, host and clients must agree.
    return static_cast<int32>(FCrc::StrCrc32(
        *InSectorID.ToString().ToUpper(), static_cast<uint32>(InOperationType)) & 1u);
}

bool ABHOpenWorldOperationDirector::IsOperationSnapshotCompatible(
    FName SavedOperationID,
    FName CurrentOperationID
)
{
    return SavedOperationID.IsNone() ||
        (!CurrentOperationID.IsNone() &&
         SavedOperationID == CurrentOperationID);
}

bool ABHOpenWorldOperationDirector::StartOperation(
    ABHCharacter* InPlayerCharacter,
    FName InSectorID,
    EBHWarPriorityType InOperationType,
    FName InSupplySourceSectorID,
    bool bSuppressInitialCheckpoint
)
{
    if (!HasAuthority() ||
        !IsValid(InPlayerCharacter) ||
        InSectorID.IsNone() ||
        InOperationType == EBHWarPriorityType::None)
    {
        return false;
    }

    PlayerCharacter = InPlayerCharacter;
    StagedSupport = InPlayerCharacter->GetOperationSupportRoster();
    SectorID = InSectorID;
    SupplySourceSectorID = InSupplySourceSectorID;
    OperationType = InOperationType;
    OperationVariationIndex = ResolveOperationVariationIndex(
        InSectorID,
        InOperationType
    );
#if !UE_BUILD_SHIPPING
    if (InOperationType == EBHWarPriorityType::Defend &&
        FParse::Param(
            FCommandLine::Get(),
            TEXT("BHTestDefenseAGarrisonPersistence")
        ))
    {
        // The authored Defense A fixture must exercise variation 0. Keep the
        // override development-only so normal operation selection remains
        // deterministic and data-driven.
        OperationVariationIndex = 0;
    }
#endif
    if (InOperationType == EBHWarPriorityType::Attack &&
        FParse::Param(
            FCommandLine::Get(),
            TEXT("BHTestBeginCommittedOperation")
        ))
    {
        // The Windows active-operation fixture targets the authored Attack A
        // checkpoint so its spawn and navigation evidence is deterministic.
        OperationVariationIndex = 0;
    }
    EffectiveObjectivePatrolRadius = ObjectivePatrolRadius;
    EffectiveSpawnRadius = SpawnRadius;
    if (OperationVariationIndex == 1)
    {
        EffectiveObjectivePatrolRadius *= 1.35f;
        EffectiveSpawnRadius *= 0.82f;
    }
    bSuppressProgressCheckpoint =
        bSuppressInitialCheckpoint;
    ResolveEnemyClass();
    ConfigureForcePackage();

    if (!EnemyClass)
    {
        return false;
    }

    bool bRapidInsertionApplied = false;

    const FBHOperationDestination Destination = BHOperationRoute::Resolve(
        GetWorld(), SectorID, OperationType, OperationVariationIndex,
        PlayerCharacter->GetActorLocation(), PlayerCharacter->GetActorForwardVector());
    SectorAnchor = Destination.Anchor;
    OperationCenter = Destination.Center;
    bDefendingCapturedCompound = Destination.bDefendingCapturedCompound;
    bBridgeAssault = Destination.bBridgeAssault;
    bDefendingCapturedBridge = Destination.bDefendingCapturedBridge;
    bDepotAssault = Destination.bDepotAssault;
    bDefendingCapturedDepot = Destination.bDefendingCapturedDepot;
    if (Destination.bPassAssault && !bSuppressInitialCheckpoint)
    {
        PassSite = ABHFirstLightPass::PrepareForDeployment(GetWorld(), OperationCenter);
        if (!PassSite.IsValid()) { return false; }
    }
    if ((IsBridgeOperation() && !ABHFirstLightBridge::PrepareForDeployment(GetWorld(), OperationCenter)) ||
        (IsDepotOperation() && !ABHFirstLightDepot::PrepareForDeployment(GetWorld(), OperationCenter)))
    {
        return false;
    }
    if (Destination.bAuthored)
    {
        UE_LOG(LogTemp, Display,
            TEXT("BH_OPERATION_AUTHORED_SITE family=%s variation=%s center=%s"),
            *Destination.Family.ToString(), *Destination.Variation.ToString(),
            *OperationCenter.ToCompactString());
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("BH_OPERATION_AUTHORED_SITE_MISSING family=%s variation=%s sector=%s"),
            *Destination.Family.ToString(), *Destination.Variation.ToString(),
            *SectorID.ToString());
    }

    // Fresh operations use a bounded tactical insertion; the final approach
    // remains physical while avoiding an unnecessary quarter-hour drive.
    const bool bSquadApproach = bDefendingCapturedCompound && GetNetMode() != NM_Standalone;
    const bool bSiteInsertion = bDefendingCapturedCompound || UsesFirstLightSite();
    // Older paid South Bridge orders left the player on the disconnected
    // compound floor. A valid saved position on either bank or deck wins.
    const bool bRecoverStrandedOrder = bSuppressInitialCheckpoint && bBridgeAssault &&
        !ABHFirstLightBridge::ContainsPosition(PlayerCharacter->GetActorLocation(), OperationCenter);
    if ((!bSuppressInitialCheckpoint && (IsValid(SectorAnchor) || bSiteInsertion)) || bRecoverStrandedOrder)
    {
        FVector InsertionLocation;
        FRotator InsertionRotation;
        const FVector Approach = GetFirstLightInsertionOffset();
        const float Distance = UsesFirstLightSite() ? static_cast<float>(Approach.Size()) :
            (bDefendingCapturedCompound ? BHOperationRoute::SquadInsertionDistance : 40000.0f);
        if (BHOperationPlacement::TryFindGroundedInsertion(*PlayerCharacter,
                OperationCenter, Distance, InsertionLocation, InsertionRotation, Approach) &&
            (!bSquadApproach || FVector::Dist2D(OperationCenter, InsertionLocation) > BHOperationRoute::SquadDefenseRadius) &&
            PlayerCharacter->SetActorLocationAndRotation(InsertionLocation, InsertionRotation,
                false, nullptr, ETeleportType::TeleportPhysics))
        {
            PlayerCharacter->GetCharacterMovement()->StopMovementImmediately();
            if (bSiteInsertion && IsValid(PlayerCharacter->GetController()))
            {
                PlayerCharacter->GetController()->SetControlRotation(InsertionRotation);
            }
            bRapidInsertionApplied = true;
            const float DistanceMeters = FVector::Dist2D(PlayerCharacter->GetActorLocation(), OperationCenter) / 100.0f;
            UE_LOG(LogTemp, Display,
                TEXT("BH_OPERATION_RAPID_INSERTION result=success distance_m=%.1f location=%s center=%s"),
                DistanceMeters, *PlayerCharacter->GetActorLocation().ToCompactString(), *OperationCenter.ToCompactString());
            if (!bSiteInsertion)
            {
                PlayerCharacter->ShowStatusNotification(NSLOCTEXT("BrokenHorizon", "RapidInsertionAccepted", "RAPID INSERTION // Final approach remains on foot or by vehicle."));
            }
        }
        else
        {
            UE_LOG(LogTemp, Warning, TEXT("BH_OPERATION_RAPID_INSERTION result=failure center=%s"),
                *OperationCenter.ToCompactString());
            if (bSiteInsertion) { return false; }
        }
    }
    SetActorLocation(OperationCenter);

    // RestoreOperationState will build the saved wave and roster exactly once.
    if (bSuppressInitialCheckpoint)
    {
        return true;
    }

    // In co-op each operator arrives outside the defense ring. The first
    // player to enter starts the counterattack, even after server travel.
    if (bRapidInsertionApplied && !bSquadApproach)
    {
        ActivateOperation();
        return true;
    }

    const float PlayerDistance = FVector::Dist2D(
        PlayerCharacter->GetActorLocation(),
        OperationCenter
    );

    if (!bSquadApproach && Destination.IsWithinActivationRange(PlayerDistance))
    {
        ActivateOperation();
        return true;
    }

    const UWorld* World = GetWorld();
    const float ApproachWindowSeconds =
        CalculateApproachWindowSeconds(PlayerDistance);
    ApproachDeadlineTime = IsValid(World)
        ? World->GetTimeSeconds() + ApproachWindowSeconds
        : ApproachWindowSeconds;

    PlayerCharacter->ShowStatusNotification(
        bSquadApproach
        ? NSLOCTEXT("BrokenHorizon", "KoronaDefenseAssigned",
            "DEFEND KORONA\n\nRegroup at the compound. Enter the 6 m perimeter to start the defense.")
        : FText::Format(
            NSLOCTEXT(
                "BrokenHorizon",
                "OpenWorldOperationAssigned",
                "OPERATION ASSIGNED // {0}\n\n"
                "Travel to the marked sector. Distance: {1}.\n"
                "Mobilization window: {2} minutes."
            ),
            GetSectorDisplayName(),
            FText::FromString(BHOperationRoute::FormatDistance(PlayerDistance)),
            FText::AsNumber(
                FMath::Max(
                    1,
                    FMath::CeilToInt(
                        ApproachWindowSeconds / 60.0f
                    )
                )
            )
        )
    );

    UE_LOG(
        LogTemp,
        Display,
        TEXT(
            "BH_OPERATION_APPROACH_STARTED sector=%s "
            "distance=%.1f deadline=%.1f"
        ),
        *SectorID.ToString(),
        PlayerDistance,
        ApproachWindowSeconds
    );
    PublishCurrentOperationSnapshot();
    return true;
}

bool ABHOpenWorldOperationDirector::IsOperationInProgress() const
{
    return !bOperationComplete;
}

bool ABHOpenWorldOperationDirector::IsOperationActivated() const
{
    return bOperationActivated;
}

bool ABHOpenWorldOperationDirector::UsesCompoundAttack() const
{
    return OperationType == EBHWarPriorityType::Attack && OperationVariationIndex == 0 && !IsPassAssault();
}

bool ABHOpenWorldOperationDirector::IsAwaitingPassSignal() const
{
    return IsPassAssault() && PassRadio.IsValid() && bOperationActivated && !bOperationComplete &&
        bSecuringObjective && !bWaitingForWave && CurrentWave == 1 + EffectiveAttackReinforcementWaveCount &&
        ObjectiveSecureProgress >= FMath::Max(0.1f, ObjectiveSecureDuration) && !HasLivingEnemies();
}

void ABHOpenWorldOperationDirector::ArmPassRadio(bool bCheckpoint)
{
    if (!HasAuthority() || !PassSite.IsValid() || PassRadio.IsValid()) { return; }
    PassRadio = PassSite->CreateRadio(*this);
    if (!PassRadio.IsValid()) { return; }
    if (bCheckpoint)
    {
        ShowOperationNotification(NSLOCTEXT("BrokenHorizon", "PassArmed",
            "NORTH PASS HELD\nUse the blue radio below the mast to report in."));
        PublishCurrentOperationSnapshot();
        RequestOperationCheckpoint();
    }
    UE_LOG(LogTemp, Display, TEXT("BH_PASS_RADIO_READY restored=%d wave=%d progress=%.2f"),
        bCheckpoint ? 0 : 1, CurrentWave, ObjectiveSecureProgress);
}

void ABHOpenWorldOperationDirector::TransmitPassSignal(ABHPassRadio& Radio, AActor* Operator)
{
    if (!HasAuthority() || !IsAwaitingPassSignal() || PassRadio.Get() != &Radio ||
        !IsValid(Operator) || Operator != PlayerCharacter || IsSecureAreaContested() ||
        FVector::DistSquared(Operator->GetActorLocation(), Radio.GetActorLocation()) > FMath::Square(400.0))
    {
        return;
    }
    // Use the standard completion path for casualties, merit and territory.
    // If command rejects completion, leave the same radio available.
    CompleteOperation();
    if (bOperationComplete)
    {
        UE_LOG(LogTemp, Display, TEXT("BH_PASS_TRANSMITTED wave=%d"), CurrentWave);
        if (PassRadio.IsValid()) { PassRadio->Destroy(); }
        PassRadio.Reset();
    }
}

FVector ABHOpenWorldOperationDirector::GetOperationCenter() const
{
    return OperationCenter;
}

FText ABHOpenWorldOperationDirector::GetSectorDisplayName() const
{
    return IsValid(SectorAnchor)
        ? SectorAnchor->GetSectorDisplayName()
        : BHOperationRoute::SectorLabel(GetWorld(), SectorID);
}

FText ABHOpenWorldOperationDirector::GetOperationStatusText() const
{
    if (bOperationComplete)
    {
        return FText::GetEmpty();
    }

    const int32 TotalWaveCount =
        OperationType == EBHWarPriorityType::Defend
            ? EffectiveDefenseWaveCount
            : 1 + EffectiveAttackReinforcementWaveCount;
    const int32 ExpectedHostileCount =
        OperationType == EBHWarPriorityType::Defend
            ? EffectiveDefenseWaveCount *
                EffectiveDefenseEnemiesPerWave
            : EffectiveAttackEnemyCount +
                (
                    EffectiveAttackReinforcementWaveCount *
                    EffectiveAttackReinforcementsPerWave
                );
    const FText OperationLabel =
        OperationType == EBHWarPriorityType::Resupply
            ? NSLOCTEXT(
                "BrokenHorizon",
                "OpenWorldOperationResupplyLabel",
                "RESUPPLY"
            )
        : OperationType == EBHWarPriorityType::Defend
            ? NSLOCTEXT(
                "BrokenHorizon",
                "OpenWorldOperationDefendLabel",
                "DEFEND"
            )
            : OperationType == EBHWarPriorityType::Raid
            ? NSLOCTEXT(
                "BrokenHorizon",
                "OpenWorldOperationRaidLabel",
                "RAID"
            )
            : NSLOCTEXT(
                "BrokenHorizon",
                "OpenWorldOperationAttackLabel",
                "ATTACK"
            );
    const FText ThreatLabel =
        ExpectedHostileCount >= 9
            ? NSLOCTEXT(
                "BrokenHorizon",
                "OpenWorldOperationHeavyThreatLabel",
                "HEAVY"
            )
            : ExpectedHostileCount >= 5
                ? NSLOCTEXT(
                    "BrokenHorizon",
                    "OpenWorldOperationModerateThreatLabel",
                    "MODERATE"
                )
                : NSLOCTEXT(
                    "BrokenHorizon",
                    "OpenWorldOperationLightThreatLabel",
                    "LIGHT"
                );
    const FText VariationLabel = BHOperationRoute::Label(OperationType, OperationVariationIndex);
    const EBHRaidOperationalSignature RaidSignature =
        BHWarOperationRules::ClassifyRaidOperationalSignature(
            EnemyCasualties,
            FriendlySupportCasualties,
            bRaidDetectedBeforeSabotage
        );
    const FText RaidSignatureLabel =
        RaidSignature == EBHRaidOperationalSignature::Clean
            ? NSLOCTEXT(
                "BrokenHorizon",
                "OpenWorldRaidCleanSignatureLabel",
                "CLEAN"
            )
            : RaidSignature ==
                EBHRaidOperationalSignature::Loud
                ? NSLOCTEXT(
                    "BrokenHorizon",
                    "OpenWorldRaidLoudSignatureLabel",
                    "LOUD"
                )
                : NSLOCTEXT(
                    "BrokenHorizon",
                    "OpenWorldRaidContestedSignatureLabel",
                    "CONTESTED"
                );

    if (!bOperationActivated)
    {
        const int32 RemainingSeconds = FMath::Max(
            0,
            FMath::CeilToInt(
                GetApproachSecondsRemaining()
            )
        );
        const int32 RemainingMinutes = RemainingSeconds / 60;
        const int32 RemainingMinuteSeconds =
            RemainingSeconds % 60;
        const FText ApproachTime = FText::FromString(
            FString::Printf(
                TEXT("%02d:%02d"),
                RemainingMinutes,
                RemainingMinuteSeconds
            )
        );

        if (OperationType == EBHWarPriorityType::Defend)
        {
            return FText::Format(
                NSLOCTEXT(
                    "BrokenHorizon",
                    "OpenWorldDefenseApproachHUDStatus",
                    "{0} // MOBILIZE {5} // {1} THREAT\n"
                    "FORCE {2} WAVES x {3} // SUPPORT {4}\n{6}"
                ),
                OperationLabel,
                ThreatLabel,
                FText::AsNumber(EffectiveDefenseWaveCount),
                FText::AsNumber(EffectiveDefenseEnemiesPerWave),
                FText::AsNumber(EffectiveFriendlySupportCount),
                ApproachTime,
                VariationLabel
            );
        }

        return FText::Format(
            NSLOCTEXT(
                "BrokenHorizon",
                    "OpenWorldAttackApproachHUDStatus",
                    "{0} // MOBILIZE {6} // {1} THREAT\n"
                    "FORCE {2} + {3}x{4} REACTION // SUPPORT {5}\n{7}"
            ),
            OperationLabel,
            ThreatLabel,
            FText::AsNumber(EffectiveAttackEnemyCount),
            FText::AsNumber(
                EffectiveAttackReinforcementWaveCount
            ),
            FText::AsNumber(
                EffectiveAttackReinforcementsPerWave
            ),
            FText::AsNumber(EffectiveFriendlySupportCount),
            ApproachTime,
            VariationLabel
        );
    }

    FText TacticalStatus;

    if (OperationType == EBHWarPriorityType::Raid &&
        bRaidTargetSabotaged)
    {
        const float DistanceFromTarget =
            GetClosestParticipantDistanceToOperation();
        const int32 RemainingMeters = FMath::Max(
            0,
            FMath::CeilToInt(
                (RaidExfiltrationRadius - DistanceFromTarget) /
                100.0f
            )
        );
        TacticalStatus = FText::Format(
            NSLOCTEXT(
                "BrokenHorizon",
                "OpenWorldRaidExfilHUDStatus",
                "{0} // CHARGES ARMED // BREAK CONTACT\n"
                "SIGNATURE {1} // EXFIL {2} M // "
                "HOSTILES {3} // SUPPORT {4}/{5}"
            ),
            OperationLabel,
            RaidSignatureLabel,
            FText::AsNumber(RemainingMeters),
            FText::AsNumber(GetLivingEnemyCount()),
            FText::AsNumber(GetLivingAllyCount()),
            FText::AsNumber(EffectiveFriendlySupportCount)
        );
    }
    else if (OperationType == EBHWarPriorityType::Raid)
    {
        TacticalStatus = FText::Format(
            NSLOCTEXT(
                "BrokenHorizon",
                "OpenWorldRaidSabotageHUDStatus",
                "{0} // SABOTAGE LOGISTICS CACHE\n"
                "SIGNATURE {1} // HOSTILES {2} // SUPPORT {3}/{4}"
            ),
            OperationLabel,
            RaidSignatureLabel,
            FText::AsNumber(GetLivingEnemyCount()),
            FText::AsNumber(GetLivingAllyCount()),
            FText::AsNumber(EffectiveFriendlySupportCount)
        );
    }
    else if (OperationType == EBHWarPriorityType::Defend &&
        DefenseBreachProgress > KINDA_SMALL_NUMBER)
    {
        const int32 SecondsRemaining = FMath::Max(
            0,
            FMath::CeilToInt(
                FMath::Max(1.0f, DefenseBreachDuration) -
                DefenseBreachProgress
            )
        );
        const bool bObjectiveCurrentlyOverrun =
            IsSecureAreaContested() &&
            !HasLivingDefenderInSecureArea();
        TacticalStatus = FText::Format(
            bObjectiveCurrentlyOverrun
                ? NSLOCTEXT(
                    "BrokenHorizon",
                    "OpenWorldDefenseBreachHUDStatus",
                    "{0} // OBJECTIVE OVERRUN // {1}s\n"
                    "RETAKE DEFENSIVE LINE // SUPPORT {2}/{3}"
                )
                : NSLOCTEXT(
                    "BrokenHorizon",
                    "OpenWorldDefenseBreachRecoveringHUDStatus",
                    "{0} // LINE STABILIZING // {1}s\n"
                    "HOLD DEFENSIVE LINE // SUPPORT {2}/{3}"
                ),
            OperationLabel,
            FText::AsNumber(SecondsRemaining),
            FText::AsNumber(GetLivingAllyCount()),
            FText::AsNumber(EffectiveFriendlySupportCount)
        );
    }
    else if (bSecuringObjective &&
        OperationType == EBHWarPriorityType::Defend)
    {
        const float SafeSecureDuration = FMath::Max(
            0.1f,
            ObjectiveSecureDuration
        );
        const int32 SecurePercentage = FMath::Clamp(
            FMath::RoundToInt(
                (ObjectiveSecureProgress / SafeSecureDuration) *
                    100.0f
            ),
            0,
            100
        );
        const bool bSecureAreaContested =
            IsSecureAreaContested();
        TacticalStatus = FText::Format(
            NSLOCTEXT(
                "BrokenHorizon",
                "OpenWorldDefenseHoldHUDStatus",
                "{0} // CONFIRM HOLD // {1}%\n"
                "{2} // RADIUS {3} M // SUPPORT {4}/{5}"
            ),
            OperationLabel,
            FText::AsNumber(SecurePercentage),
            bSecureAreaContested
                ? NSLOCTEXT(
                    "BrokenHorizon",
                    "OpenWorldDefenseHoldAreaContested",
                    "CONTESTED // CLEAR HOSTILES"
                )
                : (
                    HasPlayerOrFieldOperativeInSecureArea()
                        ? NSLOCTEXT(
                            "BrokenHorizon",
                            "OpenWorldDefenseInsideHoldArea",
                            "HOLDING DEFENSIVE LINE"
                        )
                        : NSLOCTEXT(
                            "BrokenHorizon",
                            "OpenWorldDefenseOutsideHoldArea",
                            "RETURN TO DEFENSIVE LINE"
                        )
                ),
            FText::AsNumber(
                FMath::RoundToInt(
                    FMath::Max(0.0f, ObjectiveSecureRadius) /
                        100.0f
                )
            ),
            FText::AsNumber(GetLivingAllyCount()),
            FText::AsNumber(EffectiveFriendlySupportCount)
        );
    }
    else if (bSecuringObjective &&
        OperationType != EBHWarPriorityType::Defend)
    {
        const float SafeSecureDuration = FMath::Max(
            0.1f,
            ObjectiveSecureDuration
        );
        const int32 SecurePercentage = FMath::Clamp(
            FMath::RoundToInt(
                (ObjectiveSecureProgress / SafeSecureDuration) *
                    100.0f
            ),
            0,
            100
        );
        const bool bSecureAreaContested =
            IsSecureAreaContested();
        TacticalStatus = FText::Format(
            OperationType == EBHWarPriorityType::Raid
                ? NSLOCTEXT(
                    "BrokenHorizon",
                    "OpenWorldRaidDisruptHUDStatus",
                    "{0} // DISRUPT LOGISTICS // {1}%\n"
                    "{2} // RADIUS {3} M // SUPPORT {4}/{5}"
                )
                : NSLOCTEXT(
                    "BrokenHorizon",
                    "OpenWorldAttackSecureHUDStatus",
                    "{0} // SECURE OBJECTIVE // {1}%\n"
                    "{2} // RADIUS {3} M // SUPPORT {4}/{5}"
                ),
            OperationLabel,
            FText::AsNumber(SecurePercentage),
            bSecureAreaContested
                ? NSLOCTEXT(
                    "BrokenHorizon",
                    "OpenWorldAttackSecureAreaContested",
                    "CONTESTED // CLEAR HOSTILES"
                )
                : (
                    HasPlayerOrFieldOperativeInSecureArea()
                        ? NSLOCTEXT(
                            "BrokenHorizon",
                            "OpenWorldAttackInsideSecureArea",
                            "SECURING"
                        )
                        : NSLOCTEXT(
                            "BrokenHorizon",
                            "OpenWorldAttackOutsideSecureArea",
                            "ENTER OBJECTIVE AREA"
                        )
                ),
            FText::AsNumber(
                FMath::RoundToInt(
                    FMath::Max(0.0f, ObjectiveSecureRadius) /
                        100.0f
                )
            ),
            FText::AsNumber(GetLivingAllyCount()),
            FText::AsNumber(EffectiveFriendlySupportCount)
        );
    }
    else if (bWaitingForWave)
    {
        TacticalStatus = FText::Format(
            NSLOCTEXT(
                "BrokenHorizon",
                "OpenWorldOperationWaveCountdownHUDStatus",
                "{0} // {1} THREAT // WAVE {2}/{3} CLEAR\n"
                "REINFORCEMENTS {4}s // SUPPORT {5}/{6}"
            ),
            OperationLabel,
            ThreatLabel,
            FText::AsNumber(CurrentWave),
            FText::AsNumber(TotalWaveCount),
            FText::AsNumber(GetSecondsUntilNextWave()),
            FText::AsNumber(GetLivingAllyCount()),
            FText::AsNumber(EffectiveFriendlySupportCount)
        );
    }
    else
    {
        TacticalStatus = FText::Format(
            OperationType == EBHWarPriorityType::Attack
                ? NSLOCTEXT("BrokenHorizon", "OpenWorldAttackCombat",
                    "{0} // {1} THREAT // WAVE {2}/{3}\n"
                    "CLEAR HOSTILES FROM THE OBJECTIVE\n"
                    "HOSTILES {4} // ROUTED {5} // SUPPORT {6}/{7}")
                : NSLOCTEXT("BrokenHorizon", "OpenWorldOperationHUDStatus",
                    "{0} // {1} THREAT // WAVE {2}/{3}\n"
                    "HOSTILES {4} // ROUTED {5} // SUPPORT {6}/{7}"),
            OperationLabel,
            ThreatLabel,
            FText::AsNumber(CurrentWave),
            FText::AsNumber(TotalWaveCount),
            FText::AsNumber(GetLivingEnemyCount()),
            FText::AsNumber(EnemyRoutedCount),
            FText::AsNumber(GetLivingAllyCount()),
            FText::AsNumber(EffectiveFriendlySupportCount)
        );
    }

    const UGameInstance* GameInstance = GetGameInstance();
    const UBHWarSubsystem* WarSubsystem = IsValid(GameInstance)
        ? GameInstance->GetSubsystem<UBHWarSubsystem>()
        : nullptr;
    const FBHWarSectorState StagingSector =
        IsValid(WarSubsystem)
            ? WarSubsystem->GetSectorState(SupplySourceSectorID)
            : FBHWarSectorState();

    if (StagingSector.SectorID.IsNone())
    {
        return FText::Format(
            NSLOCTEXT(
                "BrokenHorizon",
                "OpenWorldOperationVariationTacticalStatus",
                "{0}\n{1}"
            ),
            VariationLabel,
            TacticalStatus
        );
    }

    return FText::Format(
        NSLOCTEXT(
            "BrokenHorizon",
            "OpenWorldOperationLogisticsHUDStatus",
            "{0}\nSTAGING {1} // SUPPLY {2}%\n"
            "LOSSES // SUPPORT {3} // HOSTILES {4}"
        ),
            FText::Format(
                NSLOCTEXT(
                    "BrokenHorizon",
                    "OpenWorldOperationVariationTacticalStatus",
                    "{0}\n{1}"
                ),
                VariationLabel,
                TacticalStatus
            ),
        StagingSector.DisplayName,
        FText::AsNumber(
            FMath::RoundToInt(StagingSector.Supply)
        ),
        FText::AsNumber(FriendlySupportCasualties),
        FText::AsNumber(EnemyCasualties)
    );
}

int32 ABHOpenWorldOperationDirector::
    GetFriendlySupportCasualties() const
{
    return FriendlySupportCasualties;
}

int32 ABHOpenWorldOperationDirector::GetEnemyCasualties() const
{
    return EnemyCasualties;
}

int32 ABHOpenWorldOperationDirector::GetEnemyRoutedCount() const
{
    return EnemyRoutedCount;
}

bool ABHOpenWorldOperationDirector::
    WasRaidDetectedBeforeSabotage() const
{
    return bRaidDetectedBeforeSabotage;
}

bool ABHOpenWorldOperationDirector::
    ToggleFriendlySupportHoldOrder()
{
    if (!HasAuthority() ||
        !bOperationActivated ||
        bOperationComplete ||
        GetLivingAllyCount() <= 0)
    {
        return false;
    }

    bFriendlySupportHolding = !bFriendlySupportHolding;
    bFriendlySupportHasCommandLocation = false;
    FriendlySupportCommandLocation = FVector::ZeroVector;
    FriendlySupportCommandYaw = 0.0f;
    ApplyFriendlySupportOrder();
    RequestOperationCheckpoint();

    UE_LOG(
        LogTemp,
        Display,
        TEXT("BH_SQUAD_ORDER sector=%s order=%s allies=%d"),
        *SectorID.ToString(),
        bFriendlySupportHolding ? TEXT("hold") : TEXT("follow"),
        GetLivingAllyCount()
    );

    return true;
}

bool ABHOpenWorldOperationDirector::
    SetFriendlySupportMoveAndHoldOrder(
        const FVector& CommandLocation,
        float CommandYaw
    )
{
    if (!HasAuthority() ||
        !bOperationActivated ||
        bOperationComplete ||
        GetLivingAllyCount() <= 0 ||
        CommandLocation.ContainsNaN())
    {
        return false;
    }

    bFriendlySupportHolding = true;
    bFriendlySupportHasCommandLocation = true;
    FriendlySupportCommandLocation = CommandLocation;
    FriendlySupportCommandYaw =
        FRotator::NormalizeAxis(CommandYaw);
    ApplyFriendlySupportOrder();
    RequestOperationCheckpoint();

    UE_LOG(
        LogTemp,
        Display,
        TEXT(
            "BH_SQUAD_ORDER sector=%s order=hold "
            "mode=designated location=%s yaw=%.1f allies=%d"
        ),
        *SectorID.ToString(),
        *FriendlySupportCommandLocation.ToCompactString(),
        FriendlySupportCommandYaw,
        GetLivingAllyCount()
    );

    return true;
}

bool ABHOpenWorldOperationDirector::
    SetFriendlySupportFollowOrder()
{
    if (!HasAuthority() ||
        !bOperationActivated ||
        bOperationComplete ||
        GetLivingAllyCount() <= 0)
    {
        return false;
    }

    bFriendlySupportHolding = false;
    bFriendlySupportHasCommandLocation = false;
    FriendlySupportCommandLocation = FVector::ZeroVector;
    FriendlySupportCommandYaw = 0.0f;
    ApplyFriendlySupportOrder();
    RequestOperationCheckpoint();

    UE_LOG(
        LogTemp,
        Display,
        TEXT(
            "BH_SQUAD_ORDER sector=%s order=follow allies=%d"
        ),
        *SectorID.ToString(),
        GetLivingAllyCount()
    );

    return true;
}

bool ABHOpenWorldOperationDirector::
    IsFriendlySupportHolding() const
{
    return bFriendlySupportHolding;
}

bool ABHOpenWorldOperationDirector::
    HasFriendlySupportCommandLocation() const
{
    return
        bOperationActivated &&
        !bOperationComplete &&
        bFriendlySupportHolding &&
        bFriendlySupportHasCommandLocation &&
        GetLivingAllyCount() > 0;
}

FVector ABHOpenWorldOperationDirector::
    GetFriendlySupportCommandLocation() const
{
    return HasFriendlySupportCommandLocation()
        ? FriendlySupportCommandLocation
        : FVector::ZeroVector;
}

int32 ABHOpenWorldOperationDirector::
    GetLivingFriendlySupportCount() const
{
    return GetLivingAllyCount();
}

TArray<FBHFieldSquadMemberState> ABHOpenWorldOperationDirector::CaptureSupportRoster() const
{
    TArray<FBHFieldSquadMemberState> Roster;
    for (const ABHEnemySoldier* Soldier : TrackedAllies)
    {
        if (!IsValid(Soldier) || (Soldier->IsDead() && !Soldier->IsIncapacitated()) ||
            !IsValid(Soldier->GetHealthComponent()))
        {
            continue;
        }
        FBHFieldSquadMemberState& Member = Roster.AddDefaulted_GetRef();
        Member.MemberID = Soldier->GetFieldOperativeID();
        Member.Archetype = Soldier->GetCombatantArchetype();
        Member.Health = Soldier->GetHealthComponent()->GetCurrentHealth();
        Member.MagazineAmmo = Soldier->GetCurrentMagazineAmmo();
        Member.ReserveAmmo = Soldier->GetCurrentReserveAmmo();
        Member.FragGrenades = Soldier->GetCurrentFragGrenades();
        Member.CombatReadiness = Soldier->GetCombatReadiness();
        Member.bIncapacitated = Soldier->IsIncapacitated();
        Member.bRequiresMedicalEvacuation = Soldier->RequiresMedicalEvacuation();
        Member.IncapacitationSecondsRemaining = Soldier->GetIncapacitationSecondsRemaining();
    }
    Roster.Append(StagedSupport);
    return Roster;
}

FBHOpenWorldOperationState
ABHOpenWorldOperationDirector::CaptureSaveState() const
{
    FBHOpenWorldOperationState State;

    if (bOperationComplete)
    {
        return State;
    }

    State.bHasSnapshot = true;
    const UWorld* World = GetWorld();
    const UGameInstance* GameInstance = IsValid(World)
        ? World->GetGameInstance()
        : nullptr;
    const UBHWarSubsystem* WarSubsystem = IsValid(GameInstance)
        ? GameInstance->GetSubsystem<UBHWarSubsystem>()
        : nullptr;
    State.OperationID = IsValid(WarSubsystem)
        ? WarSubsystem->GetCommittedOperationID()
        : NAME_None;
    State.bOperationActivated = bOperationActivated;
    State.bWaitingForWave = bWaitingForWave;
    State.bSecuringObjective = bSecuringObjective;
    State.bReturningToStaging = bReturningToStaging;
    State.bDefendingCapturedCompound = bDefendingCapturedCompound;
    State.bDefendingCapturedBridge = bDefendingCapturedBridge;
    State.bBridgeResupplied = bDefendingCapturedBridge && bPreparationSupplied;
    State.bDefendingCapturedDepot = bDefendingCapturedDepot;
    State.bDepotResupplied = IsDepotOperation() && bPreparationSupplied;
    State.bPassResupplied = IsPassAssault() && bPreparationSupplied;
    State.bRaidTargetSabotaged = bRaidTargetSabotaged;
    State.bRaidDetectedBeforeSabotage =
        bRaidDetectedBeforeSabotage;
    State.bFriendlySupportHolding =
        bFriendlySupportHolding;
    State.bFriendlySupportHasCommandLocation =
        bFriendlySupportHasCommandLocation;
    State.FriendlySupportCommandLocation =
        FriendlySupportCommandLocation;
    State.FriendlySupportCommandYaw =
        FriendlySupportCommandYaw;
    State.ObjectiveSecureProgress =
        ObjectiveSecureProgress;
    State.DefenseBreachProgress =
        DefenseBreachProgress;
    State.CurrentWave = CurrentWave;
    State.LivingEnemyCount = GetLivingEnemyCount();
    State.LivingAllyCount = GetLivingAllyCount();
    State.DeployedSupportCount = 0;
    for (const ABHEnemySoldier* Soldier : TrackedAllies)
    {
        if (IsValid(Soldier) && (!Soldier->IsDead() || Soldier->IsIncapacitated()))
        {
            ++State.DeployedSupportCount;
        }
    }
    State.FriendlySupportCasualties =
        FriendlySupportCasualties;
    State.EnemyCasualties = EnemyCasualties;
    State.EnemyRoutedCount = EnemyRoutedCount;
    State.AttackEnemyCount = EffectiveAttackEnemyCount;
    State.AttackReinforcementWaveCount =
        EffectiveAttackReinforcementWaveCount;
    State.AttackReinforcementsPerWave =
        EffectiveAttackReinforcementsPerWave;
    State.DefenseWaveCount = EffectiveDefenseWaveCount;
    State.DefenseEnemiesPerWave =
        EffectiveDefenseEnemiesPerWave;
    State.FriendlySupportCount =
        EffectiveFriendlySupportCount;
    State.EnemySourceSectorID = EnemySourceSectorID;
    State.OperationVariationIndex = OperationVariationIndex;
    State.OperationCenter = OperationCenter;

    if (bWaitingForWave && IsValid(World))
    {
        State.SecondsUntilNextWave = FMath::Max(
            0.0f,
            NextWaveTime - World->GetTimeSeconds()
        );
    }

    if (!bOperationActivated && IsValid(World))
    {
        State.SecondsUntilApproachDeadline =
            GetApproachSecondsRemaining();
    }

    return State;
}

EBHActiveOperationPhase
ABHOpenWorldOperationDirector::ResolveOperationPhase() const
{
    if (bOperationComplete)
    {
        return EBHActiveOperationPhase::None;
    }

    if (!bOperationActivated)
    {
        return EBHActiveOperationPhase::Approach;
    }

    if (OperationType == EBHWarPriorityType::Raid &&
        bRaidTargetSabotaged)
    {
        return EBHActiveOperationPhase::RaidExfiltration;
    }

    if (bWaitingForWave)
    {
        return EBHActiveOperationPhase::AwaitingWave;
    }

    if (bSecuringObjective)
    {
        return EBHActiveOperationPhase::Securing;
    }

    return EBHActiveOperationPhase::Combat;
}

void ABHOpenWorldOperationDirector::PublishOperationSnapshot(
    EBHActiveOperationPhase PhaseOverride
)
{
    PublishOperationSnapshot(PhaseOverride, CaptureSaveState());
}

void ABHOpenWorldOperationDirector::PublishOperationSnapshot(
    EBHActiveOperationPhase PhaseOverride,
    const FBHOpenWorldOperationState& OperationState
)
{
    if (!HasAuthority())
    {
        return;
    }

    UWorld* World = GetWorld();
    ABHWarGameState* WarGameState = IsValid(World)
        ? World->GetGameState<ABHWarGameState>()
        : nullptr;

    if (!IsValid(WarGameState))
    {
        return;
    }

    FBHActiveOperationSnapshot Snapshot;
    Snapshot.Phase = PhaseOverride;
    Snapshot.SectorID = SectorID;
    const UGameInstance* GameInstance = World
        ? World->GetGameInstance()
        : nullptr;
    const UBHWarSubsystem* WarSubsystem = GameInstance
        ? GameInstance->GetSubsystem<UBHWarSubsystem>()
        : nullptr;
    Snapshot.OperationID = IsValid(WarSubsystem)
        ? WarSubsystem->GetCommittedOperationID()
        : NAME_None;
    Snapshot.SupplySourceSectorID = SupplySourceSectorID;
    Snapshot.EnemySourceSectorID = EnemySourceSectorID;
    Snapshot.OperationType = OperationType;
    Snapshot.OperationCenter = OperationCenter;
    Snapshot.OperationState = OperationState;
    if (OperationState.bSecuringObjective)
    {
        Snapshot.SecureSecondsRequired = FMath::Max(0.1f, ObjectiveSecureDuration);
        if (OperationState.bReturningToStaging && StagingShelter.IsValid())
        {
            Snapshot.StagingLocation = StagingShelter->GetActorLocation();
            Snapshot.SupportAtStaging = CountSupportAtStaging();
            Snapshot.PlayersAtStaging = CountPlayersAtStaging(Snapshot.PlayersReturning);
        }
    }

    if (IsValid(World))
    {
        if (PhaseOverride == EBHActiveOperationPhase::Approach)
        {
            Snapshot.PhaseEndServerWorldTimeSeconds =
                ApproachDeadlineTime;
        }
        else if (
            PhaseOverride ==
            EBHActiveOperationPhase::AwaitingWave)
        {
            Snapshot.PhaseEndServerWorldTimeSeconds =
                NextWaveTime;
        }
    }

    WarGameState->PublishActiveOperationSnapshot(Snapshot);
}

void ABHOpenWorldOperationDirector::
    PublishCurrentOperationSnapshot()
{
    PublishOperationSnapshot(ResolveOperationPhase());
}

bool ABHOpenWorldOperationDirector::RestoreOperationState(
    const FBHOpenWorldOperationState& SavedState
)
{
    if (!HasAuthority())
    {
        return false;
    }

    if (!SavedState.bHasSnapshot)
    {
        bSuppressProgressCheckpoint = false;
        return true;
    }

    UWorld* World = GetWorld();

    if (!IsValid(World) ||
        !IsValid(PlayerCharacter) ||
        bOperationComplete)
    {
        return false;
    }

    const UGameInstance* GameInstance = World->GetGameInstance();
    const UBHWarSubsystem* WarSubsystem = IsValid(GameInstance)
        ? GameInstance->GetSubsystem<UBHWarSubsystem>()
        : nullptr;
    const FName CurrentOperationID = IsValid(WarSubsystem)
        ? WarSubsystem->GetCommittedOperationID()
        : NAME_None;
    if (!IsOperationSnapshotCompatible(
            SavedState.OperationID,
            CurrentOperationID
        ))
    {
        UE_LOG(
            LogTemp,
            Warning,
            TEXT(
                "BH_OPERATION_RESTORE_ID_MISMATCH saved=%s current=%s"
            ),
            *SavedState.OperationID.ToString(),
            *CurrentOperationID.ToString()
        );
        return false;
    }

    RestoreRouteGuards();
    DestroyTrackedUnits();
    DestroyOperationPatrolPoints();
    DestroyRaidSabotageTarget();

    EffectiveAttackEnemyCount = FMath::Max(
        1,
        SavedState.AttackEnemyCount
    );
    EffectiveAttackReinforcementWaveCount = FMath::Max(
        0,
        SavedState.AttackReinforcementWaveCount
    );
    EffectiveAttackReinforcementsPerWave = FMath::Max(
        1,
        SavedState.AttackReinforcementsPerWave
    );
    EffectiveDefenseWaveCount = FMath::Max(
        1,
        SavedState.DefenseWaveCount
    );
    EffectiveDefenseEnemiesPerWave = FMath::Max(
        1,
        SavedState.DefenseEnemiesPerWave
    );
    OperationVariationIndex = FMath::Clamp(
        SavedState.OperationVariationIndex,
        0,
        1
    );
    EffectiveObjectivePatrolRadius = ObjectivePatrolRadius *
        (OperationVariationIndex == 1 ? 1.35f : 1.0f);
    EffectiveSpawnRadius = SpawnRadius *
        (OperationVariationIndex == 1 ? 0.82f : 1.0f);
    // The map marker, order and variation identify the crossing on a reload.
    bBridgeAssault = bBridgeAssault && OperationVariationIndex == 1 &&
        OperationCenter.Equals(SavedState.OperationCenter, 1.0);
    // A save from the old, separate Defense B pad keeps its saved site.
    bDefendingCapturedBridge = bDefendingCapturedBridge && SavedState.bDefendingCapturedBridge &&
        OperationVariationIndex == 1 && OperationCenter.Equals(SavedState.OperationCenter, 1.0);
    bDepotAssault = bDepotAssault && OperationVariationIndex == 1 &&
        OperationCenter.Equals(SavedState.OperationCenter, 1.0);
    bDefendingCapturedDepot = bDefendingCapturedDepot && SavedState.bDefendingCapturedDepot &&
        OperationVariationIndex == 1 && OperationCenter.Equals(SavedState.OperationCenter, 1.0);
    // A saved order owns its location even if another sector has fallen.
    // Old North Pass saves at the compound never match this site's center.
    PassSite.Reset();
    if (OperationType == EBHWarPriorityType::Attack && SectorID == TEXT("NorthPass") &&
        OperationVariationIndex == 0 && !IsValid(SectorAnchor))
    {
        PassSite = ABHFirstLightPass::PrepareForDeployment(World, SavedState.OperationCenter);
    }
    bPreparationSupplied = (bDefendingCapturedBridge && SavedState.bBridgeResupplied) ||
        (IsDepotOperation() && SavedState.bDepotResupplied) ||
        (IsPassAssault() && SavedState.bPassResupplied);
    OperationCenter = SavedState.OperationCenter;
    if (UsesFirstLightSite() && IsValid(PlayerCharacter) && IsValid(PlayerCharacter->GetController()))
    {
        // First-person movement reads controller yaw on the first frame.
        // Keep the saved facing on the deck and in the freight lanes.
        FRotator View = PlayerCharacter->GetController()->GetControlRotation();
        View.Yaw = PlayerCharacter->GetActorRotation().Yaw;
        PlayerCharacter->GetController()->SetControlRotation(View);
    }
    bDefendingCapturedCompound = SavedState.bDefendingCapturedCompound &&
        OperationType == EBHWarPriorityType::Defend;
    if (OperationCenter.IsNearlyZero() && IsValid(SectorAnchor))
    {
        OperationCenter = SectorAnchor->GetOperationCenter();
        if (OperationVariationIndex == 1)
        {
            const FVector FallbackLane =
                PlayerCharacter->GetActorForwardVector().GetSafeNormal2D();
            OperationCenter += FallbackLane.IsNearlyZero()
                ? FVector(1200.0f, -800.0f, 0.0f)
                : FVector(-FallbackLane.Y, FallbackLane.X, 0.0f) * 1400.0f;
        }
    }
    SetActorLocation(OperationCenter);
    EffectiveFriendlySupportCount = FMath::Max(
        0,
        SavedState.FriendlySupportCount
    );
    FriendlySupportCasualties = FMath::Max(
        0,
        SavedState.FriendlySupportCasualties
    );
    EnemyCasualties = FMath::Max(
        0,
        SavedState.EnemyCasualties
    );
    EnemyRoutedCount = FMath::Max(
        0,
        SavedState.EnemyRoutedCount
    );
    if (IsValid(WarSubsystem) && WarSubsystem->HasSector(SavedState.EnemySourceSectorID))
    {
        EnemySourceSectorID =
            SavedState.EnemySourceSectorID;
    }
    bOperationActivated = SavedState.bOperationActivated;
    bWaitingForWave = false;
    bSecuringObjective = false;
    bRaidTargetSabotaged = false;
    bRaidDetectedBeforeSabotage = false;
    ObjectiveSecureProgress = 0.0f;
    DefenseBreachProgress = 0.0f;
    LastCheckpointedDefenseBreachProgress = 0.0f;
    NextWaveTime = 0.0f;
    ApproachDeadlineTime = -1.0f;
    CurrentWave = 0;
    bDefenseLineOverrun = false;
    bHoldingDefenseCenter = false;

    if (!bOperationActivated)
    {
        const float PlayerDistance = FVector::Dist2D(
            PlayerCharacter->GetActorLocation(),
            OperationCenter
        );
        const float RestoredApproachSeconds =
            SavedState.SecondsUntilApproachDeadline > 0.0f
                ? SavedState.SecondsUntilApproachDeadline
                : CalculateApproachWindowSeconds(
                    PlayerDistance
                );
        ApproachDeadlineTime =
            World->GetTimeSeconds() +
            RestoredApproachSeconds;
        bSuppressProgressCheckpoint = false;
        UE_LOG(
            LogTemp,
            Display,
            TEXT(
                "BH_OPERATION_RESTORED sector=%s "
                "phase=approach deadline=%.1f"
            ),
            *SectorID.ToString(),
            RestoredApproachSeconds
        );
        PublishCurrentOperationSnapshot();
        return true;
    }

    const int32 TotalWaveCount =
        OperationType == EBHWarPriorityType::Defend
            ? EffectiveDefenseWaveCount
            : 1 + EffectiveAttackReinforcementWaveCount;
    CurrentWave = FMath::Clamp(
        SavedState.CurrentWave,
        HasDefensePreparation() && SavedState.bWaitingForWave ? 0 : 1,
        TotalWaveCount
    );
    bWaitingForWave =
        SavedState.bWaitingForWave &&
        CurrentWave < TotalWaveCount;
    bSecuringObjective =
        SavedState.bSecuringObjective &&
        CurrentWave >= TotalWaveCount;
    bRaidTargetSabotaged =
        OperationType == EBHWarPriorityType::Raid &&
        SavedState.bRaidTargetSabotaged;
    bRaidDetectedBeforeSabotage =
        OperationType == EBHWarPriorityType::Raid &&
        SavedState.bRaidDetectedBeforeSabotage;
    bFriendlySupportHolding =
        SavedState.bFriendlySupportHolding;
    bFriendlySupportHasCommandLocation =
        bFriendlySupportHolding &&
        SavedState.bFriendlySupportHasCommandLocation;
    FriendlySupportCommandLocation =
        bFriendlySupportHasCommandLocation
            ? SavedState.FriendlySupportCommandLocation
            : FVector::ZeroVector;
    FriendlySupportCommandYaw =
        bFriendlySupportHasCommandLocation
            ? FRotator::NormalizeAxis(
                SavedState.FriendlySupportCommandYaw
            )
            : 0.0f;
    ObjectiveSecureProgress = bSecuringObjective
        ? FMath::Clamp(
            SavedState.ObjectiveSecureProgress,
            0.0f,
            FMath::Max(0.1f, ObjectiveSecureDuration)
        )
        : 0.0f;
    DefenseBreachProgress =
        OperationType == EBHWarPriorityType::Defend
            ? FMath::Clamp(
                SavedState.DefenseBreachProgress,
                0.0f,
                FMath::Max(1.0f, DefenseBreachDuration)
            )
            : 0.0f;
    LastCheckpointedDefenseBreachProgress =
        DefenseBreachProgress;

    BuildOperationPatrolPoints();
    if (OperationType == EBHWarPriorityType::Raid &&
        !bRaidTargetSabotaged)
    {
        SpawnRaidSabotageTarget();
    }

    const int32 LivingAllyCount = FMath::Clamp(
        SavedState.LivingAllyCount,
        0,
        EffectiveFriendlySupportCount
    );
    PrepareAttackEntry(/*bRestoringWave=*/true);
    bReturningToStaging = StagingShelter.IsValid() && SavedState.bReturningToStaging &&
        bSecuringObjective && SavedState.LivingEnemyCount == 0 &&
        ObjectiveSecureProgress >= FMath::Max(0.1f, ObjectiveSecureDuration);
    const int32 RestoreCount = SavedState.DeployedSupportCount >= 0
        ? FMath::Min3(SavedState.DeployedSupportCount, EffectiveFriendlySupportCount, StagedSupport.Num())
        : LivingAllyCount;
    SpawnFriendlySupport(RestoreCount);
    ApplyFriendlySupportOrder();

    const int32 MaximumWaveEnemyCount =
        OperationType == EBHWarPriorityType::Raid &&
            bRaidTargetSabotaged
            ? EffectiveAttackEnemyCount +
                (
                    EffectiveAttackReinforcementWaveCount *
                    EffectiveAttackReinforcementsPerWave
                )
            : OperationType == EBHWarPriorityType::Defend
            ? EffectiveDefenseEnemiesPerWave
            : CurrentWave <= 1
                ? EffectiveAttackEnemyCount
                : EffectiveAttackReinforcementsPerWave;
    const int32 LivingEnemyCount = FMath::Clamp(
        SavedState.LivingEnemyCount,
        0,
        MaximumWaveEnemyCount
    );

    const bool bUsingAuthoredDefenseAGarrison =
        OperationType == EBHWarPriorityType::Defend &&
        OperationVariationIndex == 0 &&
        CurrentWave == 1 &&
        ConfigureAuthoredDefenseAGarrison(!bWaitingForWave);
    const int32 RestoredLivingEnemyCount = bWaitingForWave
        ? 0
        : (bUsingAuthoredDefenseAGarrison
            ? GetLivingEnemyCount()
            : LivingEnemyCount);

    if (!bWaitingForWave)
    {
        if (!bUsingAuthoredDefenseAGarrison)
        {
            SpawnEnemies(LivingEnemyCount);
        }
        if (HasAssaultSupply() && CurrentWave == 1 && LivingEnemyCount > 0) { PrepareSupplyStation(); }
        if (bRaidTargetSabotaged)
        {
            AlertRaidReactionForce();
        }
    }
    else
    {
        const bool bPreparing = HasDefensePreparation() && CurrentWave == 0;
        const float Remaining = bPreparing
            ? FMath::Clamp(SavedState.SecondsUntilNextWave, 0.0f, ABHFirstLightSite::PreparationSeconds)
            : FMath::Max(0.0f, SavedState.SecondsUntilNextWave);
        NextWaveTime = World->GetTimeSeconds() + Remaining;
        if (bPreparing && Remaining > 0.0f) { PrepareSupplyStation(); }
    }

    bSuppressProgressCheckpoint = false;
    SetActorTickEnabled(true);
    const bool bRestoreSignal = IsPassAssault() && bSecuringObjective && !bWaitingForWave &&
        LivingEnemyCount == 0 && ObjectiveSecureProgress >= FMath::Max(0.1f, ObjectiveSecureDuration);
    if (bRestoreSignal) { ArmPassRadio(false); }
    PlayerCharacter->ShowOperationPhaseNotification(
        bRestoreSignal ? NSLOCTEXT("BrokenHorizon", "PassRestored", "NORTH PASS HELD\nTransmit at the blue radio below the mast.")
        : bDefendingCapturedDepot && CurrentWave == 0
        ? (bPreparationSupplied
            ? NSLOCTEXT("BrokenHorizon", "DepotRestoredReady", "BAYS // SQUAD RESTOCKED\nWatch the freight lane.")
            : NSLOCTEXT("BrokenHorizon", "DepotRestoredPreparing", "BAYS // PREPARATION RESUMED\nSquad supply is on the left."))
        : bDefendingCapturedBridge && CurrentWave == 0
        ? (bPreparationSupplied
            ? NSLOCTEXT("BrokenHorizon", "BridgeRestoredReady", "WEST BANK // SQUAD RESTOCKED\nWatch the road for the first assault.")
            : NSLOCTEXT("BrokenHorizon", "BridgeRestoredPreparing", "WEST BANK // PREPARATION RESUMED\nSquad supply is available until the attack."))
        : FText::Format(
            NSLOCTEXT(
                "BrokenHorizon",
                "OpenWorldOperationResumed",
                "OPERATION RESUMED // {0}\n\n"
                "Wave {1}/{2} // Hostiles {3} // Support {4}."
            ),
            GetSectorDisplayName(),
            FText::AsNumber(CurrentWave),
            FText::AsNumber(TotalWaveCount),
            FText::AsNumber(RestoredLivingEnemyCount),
            FText::AsNumber(LivingAllyCount)
        )
    );

    UE_LOG(
        LogTemp,
        Display,
        TEXT(
            "BH_OPERATION_RESTORED sector=%s phase=active "
            "wave=%d/%d waiting=%d securing=%d raid_exfil=%d "
            "raid_detected=%d "
            "secure_progress=%.1f breach_progress=%.1f "
            "hostiles=%d support=%d "
            "enemy_losses=%d enemy_routed=%d support_losses=%d"
        ),
        *SectorID.ToString(),
        CurrentWave,
        TotalWaveCount,
        bWaitingForWave ? 1 : 0,
        bSecuringObjective ? 1 : 0,
        bRaidTargetSabotaged ? 1 : 0,
        bRaidDetectedBeforeSabotage ? 1 : 0,
        ObjectiveSecureProgress,
        DefenseBreachProgress,
        RestoredLivingEnemyCount,
        LivingAllyCount,
        EnemyCasualties,
        EnemyRoutedCount,
        FriendlySupportCasualties
    );
    PublishCurrentOperationSnapshot();
    return true;
}

void ABHOpenWorldOperationDirector::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    if (!HasAuthority())
    {
        SetActorTickEnabled(false);
        return;
    }

    if (bOperationComplete)
    {
        return;
    }

    if (!IsValid(PlayerCharacter))
    {
        PlayerCharacter = FindLivingPlayerParticipant();

        if (!IsValid(PlayerCharacter))
        {
            return;
        }

        UE_LOG(
            LogTemp,
            Display,
            TEXT(
                "BH_OPERATION_COMMAND_PLAYER_REASSIGNED "
                "sector=%s player=%s"
            ),
            *SectorID.ToString(),
            *PlayerCharacter->GetName()
        );

        if (!PlayerCharacter->AdoptSharedWarOperationAuthority(
                this,
                SectorID,
                SupplySourceSectorID,
                OperationType
            ))
        {
            UE_LOG(
                LogTemp,
                Error,
                TEXT(
                    "BH_OPERATION_COMMAND_HANDOFF_REJECTED "
                    "sector=%s player=%s"
                ),
                *SectorID.ToString(),
                *PlayerCharacter->GetName()
            );
            PlayerCharacter = nullptr;
            return;
        }
    }

    for (ABHCharacter* Participant : GetLivingPlayerParticipants())
    {
        if (IsValid(Participant))
        {
            Participant->AdoptSharedWarOperationAuthority(
                this,
                SectorID,
                SupplySourceSectorID,
                OperationType
            );
        }
    }

    PublishCurrentOperationSnapshot();

    if (!bOperationActivated)
    {
        const bool bSquadApproach = bDefendingCapturedCompound && GetNetMode() != NM_Standalone;
        const bool bAtObjective = bSquadApproach
            ? GetClosestParticipantDistanceToOperation() <= BHOperationRoute::SquadDefenseRadius
            : !IsValid(SectorAnchor) ||
                GetClosestParticipantDistanceToOperation() <= SectorAnchor->GetOperationActivationRadius();
        if (bAtObjective)
        {
            ActivateOperation();
        }
        else if (GetApproachSecondsRemaining() <= 0.0f)
        {
            UE_LOG(
                LogTemp,
                Warning,
                TEXT(
                    "BH_OPERATION_APPROACH_EXPIRED sector=%s "
                    "type=%d"
                ),
                *SectorID.ToString(),
                static_cast<int32>(OperationType)
            );
            FailOperation(
                OperationType == EBHWarPriorityType::Defend
                    ? NSLOCTEXT(
                        "BrokenHorizon",
                        "OpenWorldDefenseApproachExpired",
                        "Friendly defenses collapsed before "
                        "you reached the sector."
                    )
                    : NSLOCTEXT(
                        "BrokenHorizon",
                        "OpenWorldOffensiveApproachExpired",
                        "The operation was abandoned after the "
                        "mobilization window expired."
                    )
            );
        }

        return;
    }

    if (bDefendingCapturedCompound && bReturningToStaging)
    {
        UpdateReturnToStaging();
        return;
    }

    UpdateEnemyRouts();

    if (OperationType == EBHWarPriorityType::Defend)
    {
        UpdateDefenseBreach(DeltaSeconds);

        if (bOperationComplete)
        {
            return;
        }
    }

    if (OperationType == EBHWarPriorityType::Raid)
    {
        if (!bRaidTargetSabotaged)
        {
            UpdateRaidDetectionState();
        }

        if (bRaidTargetSabotaged)
        {
            const float ClosestParticipantDistance =
                GetClosestParticipantDistanceToOperation();
            if (AreAllLivingParticipantsOutsideRadius(
                    RaidExfiltrationRadius
                ))
            {
                UE_LOG(
                    LogTemp,
                    Display,
                    TEXT(
                        "BH_RAID_EXFILTRATION_COMPLETE sector=%s "
                        "distance=%.1f"
                    ),
                    *SectorID.ToString(),
                    ClosestParticipantDistance
                );
                CompleteOperation();
            }

            return;
        }

        if (!IsValid(RaidSabotageTarget))
        {
            SpawnRaidSabotageTarget();
        }

        return;
    }

    if (HasLivingEnemies())
    {
        return;
    }

    const int32 TotalWaveCount =
        OperationType == EBHWarPriorityType::Defend
            ? EffectiveDefenseWaveCount
            : 1 + EffectiveAttackReinforcementWaveCount;

    if (CurrentWave >= TotalWaveCount)
    {
        if (OperationType != EBHWarPriorityType::Defend)
        {
            UpdateAttackObjectiveSecuring(DeltaSeconds);
        }
        else
        {
            UpdateDefenseObjectiveHolding(DeltaSeconds);
        }
        return;
    }

    UWorld* World = GetWorld();

    if (!IsValid(World))
    {
        return;
    }

    if (!bWaitingForWave)
    {
        if (HasAssaultSupply()) { CloseSupplyStation(); }
        bWaitingForWave = true;
        const float InterWaveDelay =
            OperationType == EBHWarPriorityType::Defend
                ? DefenseInterWaveDelay
                : UsesFirstLightSite() ? FMath::Max(12.0f, AttackInterWaveDelay) : AttackInterWaveDelay;
        NextWaveTime =
            World->GetTimeSeconds() + InterWaveDelay;
        if (UsesFirstLightSite()) { PublishCurrentOperationSnapshot(); }
        ShowOperationNotification(
            FText::Format(
                OperationType == EBHWarPriorityType::Defend
                    ? NSLOCTEXT(
                        "BrokenHorizon",
                        "OpenWorldDefenseWaveCleared",
                        "DEFENSE LINE HOLDING\n\n"
                        "Wave {0}/{1} defeated. Watch for the next assault."
                    )
                    : IsPassAssault()
                    ? NSLOCTEXT("BrokenHorizon", "PassNextWave",
                        "WAVE {0}/{1} CLEAR\nRearm and cover both sides of the mast.")
                    : bDepotAssault
                    ? NSLOCTEXT("BrokenHorizon", "DepotNextWave",
                        "WAVE {0}/{1} CLEAR\nRecover supplies. Watch the rear lanes.")
                    : bBridgeAssault
                    ? NSLOCTEXT("BrokenHorizon", "BridgeAwaitingReaction",
                        "WAVE {0}/{1} CLEAR\nRecover supplies and watch the freight gate.")
                    : NSLOCTEXT(
                        "BrokenHorizon",
                        "OpenWorldAttackReactionDetected",
                        "REACTION FORCE DETECTED\n\n"
                        "Wave {0}/{1} defeated. Enemy reinforcements inbound."
                    ),
                FText::AsNumber(CurrentWave),
                FText::AsNumber(TotalWaveCount)
            )
        );
        RequestOperationCheckpoint();
        return;
    }

    if (World->GetTimeSeconds() >= NextWaveTime)
    {
        if (HasDefensePreparation()) { CloseSupplyStation(); }
        bWaitingForWave = false;
        ++CurrentWave;
        const int32 IncomingEnemyCount =
            OperationType == EBHWarPriorityType::Defend
                ? EffectiveDefenseEnemiesPerWave
                : EffectiveAttackReinforcementsPerWave;
        SpawnEnemies(IncomingEnemyCount);
        if (UsesFirstLightSite()) { PublishCurrentOperationSnapshot(); }
        ShowOperationNotification(
            FText::Format(
                bDefendingCapturedDepot
                    ? NSLOCTEXT("BrokenHorizon", "DepotDefenseWaveArrived",
                        "RECEIVING BAYS // WAVE {0}/{1}\n{2} contacts approaching the depot.")
                    : bDefendingCapturedBridge
                    ? NSLOCTEXT("BrokenHorizon", "BridgeDefenseWaveArrived",
                        "WEST BANK // WAVE {0}/{1}\n{2} hostiles approaching from the east.")
                    : OperationType == EBHWarPriorityType::Defend
                    ? NSLOCTEXT(
                        "BrokenHorizon",
                        "OpenWorldDefenseWaveArrived",
                        "ENEMY ASSAULT // WAVE {0}/{1}\n\n"
                        "{2} hostile contacts entering the sector."
                    )
                    : IsPassAssault()
                    ? NSLOCTEXT("BrokenHorizon", "PassRelief",
                        "NORTH CUT // WAVE {0}/{1}\n{2} contacts from beyond the mast.")
                    : bDepotAssault
                    ? (CurrentWave % 2 == 0
                        ? NSLOCTEXT("BrokenHorizon", "DepotRailReaction", "RAIL SPUR // WAVE {0}/{1}\n{2} contacts behind the warehouse.")
                        : NSLOCTEXT("BrokenHorizon", "DepotFreightReaction", "FREIGHT LANE // WAVE {0}/{1}\n{2} contacts behind the warehouse."))
                    : bBridgeAssault
                    ? NSLOCTEXT("BrokenHorizon", "BridgeReactionArrived",
                        "FREIGHT GATE // WAVE {0}/{1}\n{2} contacts at the rear entrance.")
                    : NSLOCTEXT(
                        "BrokenHorizon",
                        "OpenWorldAttackReactionArrived",
                        "REACTION FORCE // WAVE {0}/{1}\n\n"
                        "{2} hostile contacts entering the objective."
                    ),
                FText::AsNumber(CurrentWave),
                FText::AsNumber(TotalWaveCount),
                FText::AsNumber(IncomingEnemyCount)
            )
        );
        RequestOperationCheckpoint();
    }
}

void ABHOpenWorldOperationDirector::ResolveEnemyClass()
{
    EnemyClass = nullptr;

    for (TActorIterator<ABHEnemySoldier> It(GetWorld()); It; ++It)
    {
        if (IsValid(*It))
        {
            EnemyClass = It->GetClass();
            break;
        }
    }

    if (!EnemyClass)
    {
        UClass* ProductionEnemyClass = LoadClass<ABHEnemySoldier>(
            nullptr,
            TEXT("/Game/Characters/BP_EnemySoldier.BP_EnemySoldier_C")
        );
        EnemyClass = ProductionEnemyClass
            ? TSubclassOf<ABHEnemySoldier>(ProductionEnemyClass)
            : TSubclassOf<ABHEnemySoldier>(ABHEnemySoldier::StaticClass());
    }
}

void ABHOpenWorldOperationDirector::ConfigureForcePackage()
{
    UWorld* World = GetWorld();
    UGameInstance* GameInstance = IsValid(World)
        ? World->GetGameInstance()
        : nullptr;
    UBHWarSubsystem* WarSubsystem = IsValid(GameInstance)
        ? GameInstance->GetSubsystem<UBHWarSubsystem>()
        : nullptr;
    FBHWarOperationForceTuning Tuning;
    Tuning.AttackEnemyCount = AttackEnemyCount;
    Tuning.AttackReinforcementWaveCount =
        AttackReinforcementWaveCount;
    Tuning.AttackReinforcementsPerWave =
        AttackReinforcementsPerWave;
    Tuning.DefenseWaveCount = DefenseWaveCount;
    Tuning.DefenseEnemiesPerWave = DefenseEnemiesPerWave;
    Tuning.MaximumFriendlySupport = MaximumFriendlySupport;
    Tuning.ReturningSupportCount = StagedSupport.Num();
    FBHWarOperationForcePackage ForcePackage =
        BHWarOperationRules::BuildForcePackage(
            WarSubsystem,
            SectorID,
            OperationType,
            SupplySourceSectorID,
            Tuning
        );
    BHOperationRoute::ApplyForceModifiers(ForcePackage, OperationVariationIndex);
    EffectiveAttackEnemyCount = ForcePackage.AttackEnemyCount;
    EffectiveAttackReinforcementWaveCount = ForcePackage.AttackReinforcementWaveCount;
    EffectiveAttackReinforcementsPerWave = ForcePackage.AttackReinforcementsPerWave;
    EffectiveDefenseWaveCount = ForcePackage.DefenseWaveCount;
    EffectiveDefenseEnemiesPerWave = ForcePackage.DefenseEnemiesPerWave;
    EffectiveFriendlySupportCount = ForcePackage.FriendlySupportCount;
    SupplySourceSectorID =
        ForcePackage.SupplySourceSectorID;
    EnemySourceSectorID =
        ForcePackage.EnemySourceSectorID;

    UE_LOG(
        LogTemp,
        Display,
        TEXT(
            "BH_OPERATION_FORCE_PACKAGE sector=%s type=%d "
            "attack_count=%d attack_reinforcement_waves=%d "
            "attack_reinforcement_size=%d defense_waves=%d "
            "defense_per_wave=%d friendly_support=%d "
            "staging=%s enemy_source=%s staging_strength=%.1f "
            "staging_supply=%.1f enemy_strength=%.1f "
            "target_supply=%.1f intel=%.1f enemy_garrison=%d "
            "friendly_garrison=%d"
        ),
        *SectorID.ToString(),
        static_cast<int32>(OperationType),
        EffectiveAttackEnemyCount,
        EffectiveAttackReinforcementWaveCount,
        EffectiveAttackReinforcementsPerWave,
        EffectiveDefenseWaveCount,
        EffectiveDefenseEnemiesPerWave,
        EffectiveFriendlySupportCount,
        *SupplySourceSectorID.ToString(),
        *EnemySourceSectorID.ToString(),
        ForcePackage.StagingFriendlyStrength,
        ForcePackage.StagingSupply,
        ForcePackage.EnemyStrength,
        ForcePackage.TargetSupply,
        ForcePackage.IntelConfidence,
        ForcePackage.EnemyGarrisonCount,
        ForcePackage.FriendlyGarrisonCount
    );
}

float ABHOpenWorldOperationDirector::
    CalculateApproachWindowSeconds(float PlayerDistance) const
{
    return CalculateApproachWindowSecondsForOperation(
        OperationType,
        PlayerDistance
    );
}

float ABHOpenWorldOperationDirector::
    CalculateApproachWindowSecondsForOperation(
        EBHWarPriorityType InOperationType,
        float PlayerDistance
    ) const
{
    const float BaseSeconds =
        InOperationType == EBHWarPriorityType::Defend
            ? DefenseApproachBaseSeconds
            : OffensiveApproachBaseSeconds;
    const float SafeTravelSpeed = FMath::Max(
        100.0f,
        ExpectedApproachTravelSpeed
    );
    const float EstimatedTravelSeconds =
        FMath::Max(0.0f, PlayerDistance) / SafeTravelSpeed;
    const float RequestedWindow =
        FMath::Max(30.0f, BaseSeconds) +
        (
            EstimatedTravelSeconds *
            FMath::Max(1.0f, ApproachTravelTimeMultiplier)
        );

    return FMath::Clamp(
        RequestedWindow,
        FMath::Max(30.0f, BaseSeconds),
        FMath::Max(
            FMath::Max(30.0f, BaseSeconds),
            MaximumApproachSeconds
        )
    );
}

float ABHOpenWorldOperationDirector::
    GetApproachSecondsRemaining() const
{
    const UWorld* World = GetWorld();

    if (bOperationActivated ||
        bOperationComplete ||
        !IsValid(World) ||
        ApproachDeadlineTime < 0.0f)
    {
        return 0.0f;
    }

    return FMath::Max(
        0.0f,
        ApproachDeadlineTime - World->GetTimeSeconds()
    );
}

void ABHOpenWorldOperationDirector::ActivateOperation()
{
    if (!HasAuthority() || bOperationActivated || bOperationComplete)
    {
        return;
    }

    // BeginOperationInWorld pays once at commitment. Arrival and reload are already funded.
    bOperationActivated = true;
    ApproachDeadlineTime = -1.0f;
    CurrentWave = 1;
    bSecuringObjective = false;
    bRaidTargetSabotaged = false;
    bRaidDetectedBeforeSabotage = false;
    bFriendlySupportHolding = false;
    bFriendlySupportHasCommandLocation = false;
    FriendlySupportCommandLocation = FVector::ZeroVector;
    FriendlySupportCommandYaw = 0.0f;
    ObjectiveSecureProgress = 0.0f;
    DefenseBreachProgress = 0.0f;
    LastCheckpointedDefenseBreachProgress = 0.0f;
    FriendlySupportCasualties = 0;
    EnemyCasualties = 0;
    EnemyRoutedCount = 0;
    BuildOperationPatrolPoints();
    if (OperationType == EBHWarPriorityType::Raid)
    {
        SpawnRaidSabotageTarget();
    }
    PrepareAttackEntry(/*bRestoringWave=*/false);
    SpawnFriendlySupport(EffectiveFriendlySupportCount);
    if (HasDefensePreparation())
    {
        // Wave zero is the paid preparation window. Reuse the saved wave
        // timer, so loading cannot replenish time or charge another order.
        CurrentWave = 0;
        bWaitingForWave = true;
        NextWaveTime = GetWorld()->GetTimeSeconds() + ABHFirstLightSite::PreparationSeconds;
        PrepareSupplyStation();
        ShowOperationNotification(bDefendingCapturedDepot
            ? NSLOCTEXT("BrokenHorizon", "DepotDefensePreparation",
                "HOLD THE RECEIVING BAYS\nWatch the freight lane first. Squad supply is on the left.")
            : NSLOCTEXT("BrokenHorizon", "BridgeDefensePreparation",
                "HOLD THE WEST BANK\nWatch the road and covered walkway. Squad supply is on the left."));
        PublishCurrentOperationSnapshot();
        RequestOperationCheckpoint();
        return;
    }
    bool bUsingAuthoredAttackAGarrison = false;
    bool bUsingAuthoredDefenseAGarrison = false;
    if (HasAssaultSupply()) { PrepareSupplyStation(); }
    if (UsesCompoundAttack())
    {
        for (ABHEnemySoldier* AuthoredEnemy : BHOperationRoute::FindAssaultGarrison(GetWorld()))
        {
            if (!IsValid(AuthoredEnemy)) { continue; }
            AuthoredEnemy->SetCombatFaction(EBHCombatFaction::Hostile);
            AuthoredEnemy->ConfigureOperationCombatPacing();
            if (!AuthoredEnemy->IsOperationGarrisonActive())
            {
                AuthoredEnemy->SetOperationGarrisonActive(true);
            }
            AuthoredEnemy->SetActorHiddenInGame(false);
            AuthoredEnemy->SetActorEnableCollision(true);
            AuthoredEnemy->SetObjectiveIdToCompleteOnDeath(
                FName(TEXT("FirstLight_AttackA_Checkpoint"))
            );
            if (UBHHealthComponent* Health = AuthoredEnemy->GetHealthComponent())
            {
                Health->OnDeath.AddUniqueDynamic(
                    this,
                    &ABHOpenWorldOperationDirector::HandleEnemyDeath
                );
            }
            TrackedEnemies.AddUnique(AuthoredEnemy);
            bUsingAuthoredAttackAGarrison = true;
        }
        if (bUsingAuthoredAttackAGarrison)
        {
            EffectiveAttackEnemyCount = TrackedEnemies.Num();
            UE_LOG(
                LogTemp,
                Display,
                TEXT("BH_OPERATION_AUTHORED_GARRISON_TRACKED members=%d"),
                TrackedEnemies.Num()
            );
        }
    }
    bUsingAuthoredDefenseAGarrison =
        ConfigureAuthoredDefenseAGarrison(true);
    if (!bUsingAuthoredAttackAGarrison &&
        !bUsingAuthoredDefenseAGarrison)
    {
        SpawnEnemies(
            OperationType == EBHWarPriorityType::Defend
                ? EffectiveDefenseEnemiesPerWave
                : EffectiveAttackEnemyCount
        );
    }

    ShowOperationNotification(
        FText::Format(
            OperationType == EBHWarPriorityType::Defend
                ? NSLOCTEXT(
                    "BrokenHorizon",
                    "OpenWorldDefenseStarted",
                    "OPEN-WORLD OPERATION ACTIVE\n\n"
                    "Hold sector {0}. Expected enemy waves: {2}.\n"
                    "Initial friendly support: {1}."
                )
                : OperationType == EBHWarPriorityType::Raid
                ? NSLOCTEXT(
                    "BrokenHorizon",
                    "OpenWorldRaidStarted",
                    "OPEN-WORLD RAID ACTIVE\n\n"
                    "Disrupt enemy logistics in sector {0}.\n"
                    "Avoid detection and unnecessary casualties "
                    "to preserve a clean signature.\n"
                    "Expected enemy waves: {2}.\n"
                    "Friendly support: {1}."
                )
                : IsPassAssault()
                ? NSLOCTEXT("BrokenHorizon", "PassStarted",
                    "{0} // CUSTOMS POST\nFlank the booths and hold the radio mast.\nSupport {1} // Waves {2}")
                : bDepotAssault
                ? NSLOCTEXT("BrokenHorizon", "DepotAttackStarted",
                    "{0} // SOUTH GATE\nSquad supply on left. Clear the receiving bays.\nSupport {1} // Waves {2}")
                : bBridgeAssault
                ? NSLOCTEXT("BrokenHorizon", "BridgeAssaultStarted",
                    "{0} // EAST BANK\nCross by road or take the covered walkway on your right.\n"
                    "Clear the west checkpoint. Support {1} // Waves {2}")
                : NSLOCTEXT(
                    "BrokenHorizon",
                    "OpenWorldAttackStarted",
                    "OPEN-WORLD OPERATION ACTIVE\n\n"
                    "Clear hostile forces from sector {0}.\n"
                    "Expected enemy waves: {2}.\n"
                    "Friendly support: {1}."
            ),
            GetSectorDisplayName(),
            FText::AsNumber(EffectiveFriendlySupportCount),
            FText::AsNumber(
                OperationType == EBHWarPriorityType::Defend
                    ? EffectiveDefenseWaveCount
                    : 1 + EffectiveAttackReinforcementWaveCount
            )
        )
    );
    RequestOperationCheckpoint();
    PublishCurrentOperationSnapshot();
}

void ABHOpenWorldOperationDirector::BuildOperationPatrolPoints()
{
    DestroyOperationPatrolPoints();

    UWorld* World = GetWorld();
    UNavigationSystemV1* NavigationSystem =
        FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);

    if (!IsValid(World) || !IsValid(NavigationSystem))
    {
        UE_LOG(
            LogTemp,
            Warning,
            TEXT(
                "BH_OPERATION_PATROL_UNAVAILABLE sector=%s "
                "reason=navigation"
            ),
            *SectorID.ToString()
        );
        return;
    }

    const int32 SafePointCount =
        FMath::Max(1, ObjectivePatrolPointCount);
    const float SectorAngleOffset =
        static_cast<float>(GetTypeHash(SectorID) % 360);

    for (int32 Index = 0; Index < SafePointCount; ++Index)
    {
        FVector Candidate = OperationCenter;

        if (PassSite.IsValid())
        {
            Candidate += ABHFirstLightPass::PatrolOffset(Index);
        }
        else if (IsDepotOperation())
        {
            Candidate += ABHFirstLightDepot::PatrolOffset(Index);
        }
        else if (IsBridgeOperation())
        {
            Candidate += ABHFirstLightBridge::PatrolOffset(Index);
        }
        else if (Index > 0)
        {
            const int32 OuterPointCount =
                FMath::Max(1, SafePointCount - 1);
            const float Angle =
                SectorAngleOffset +
                ((360.0f / OuterPointCount) * (Index - 1));
            const FVector Direction(
                FMath::Cos(FMath::DegreesToRadians(Angle)),
                FMath::Sin(FMath::DegreesToRadians(Angle)),
                0.0f
            );
            Candidate += Direction * EffectiveObjectivePatrolRadius;
        }

        FNavLocation PatrolLocation;

        if (!NavigationSystem->ProjectPointToNavigation(
                Candidate,
                PatrolLocation,
                FVector(2500.0f, 2500.0f, 12000.0f)))
        {
            continue;
        }

        FActorSpawnParameters SpawnParameters;
        SpawnParameters.SpawnCollisionHandlingOverride =
            ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        SpawnParameters.ObjectFlags |= RF_Transient;
        SpawnParameters.Owner = this;

        ABHPatrolPoint* PatrolPoint =
            World->SpawnActor<ABHPatrolPoint>(
                ABHPatrolPoint::StaticClass(),
                PatrolLocation.Location,
                FRotator::ZeroRotator,
                SpawnParameters
            );

        if (IsValid(PatrolPoint))
        {
            OperationPatrolPoints.Add(PatrolPoint);
        }
    }

    UE_LOG(
        LogTemp,
        Display,
        TEXT(
            "BH_OPERATION_PATROL_READY sector=%s "
            "points=%d center=%s"
        ),
        *SectorID.ToString(),
        OperationPatrolPoints.Num(),
        *OperationCenter.ToCompactString()
    );
}

void ABHOpenWorldOperationDirector::DestroyOperationPatrolPoints()
{
    for (ABHPatrolPoint* PatrolPoint : OperationPatrolPoints)
    {
        if (IsValid(PatrolPoint))
        {
            PatrolPoint->Destroy();
        }
    }

    OperationPatrolPoints.Reset();
}

FVector ABHOpenWorldOperationDirector::GetFirstLightInsertionOffset() const
{
    if (IsPassAssault()) { return FVector::RightVector * ABHFirstLightPass::ApproachDistance; }
    if (bDepotAssault) { return FVector::RightVector * ABHFirstLightDepot::ApproachDistance; }
    if (bDefendingCapturedDepot) { return -FVector::RightVector * ABHFirstLightDepot::DefenseDistance; }
    if (bBridgeAssault) { return FVector::ForwardVector * ABHFirstLightBridge::ApproachDistance; }
    if (bDefendingCapturedBridge) { return -FVector::ForwardVector * ABHFirstLightBridge::DefenseDistance; }
    return FVector::ZeroVector;
}

bool ABHOpenWorldOperationDirector::ContainsSitePosition(const FVector& Location) const
{
    if (IsPassAssault()) { return ABHFirstLightPass::ContainsPosition(Location, OperationCenter); }
    if (IsDepotOperation()) { return ABHFirstLightDepot::ContainsPosition(Location, OperationCenter); }
    return !IsBridgeOperation() || ABHFirstLightBridge::ContainsPosition(Location, OperationCenter);
}

void ABHOpenWorldOperationDirector::PrepareSupplyStation()
{
    if (bPreparationSupplied || PreparationStation.IsValid()) { return; }
    if (PassSite.IsValid())
    {
        PreparationStation = PassSite->CreateStagingStation(*this, SupplySourceSectorID);
    }
    else if (IsDepotOperation())
    {
        if (auto* Site = ABHFirstLightDepot::PrepareForDeployment(GetWorld(), OperationCenter))
        {
            PreparationStation = Site->CreateStagingStation(*this, SupplySourceSectorID);
        }
    }
    else if (auto* Site = ABHFirstLightBridge::PrepareForDeployment(GetWorld(), OperationCenter))
    {
        PreparationStation = Site->CreateDefenseStation(*this);
    }
}

void ABHOpenWorldOperationDirector::CloseSupplyStation()
{
    if (PreparationStation.IsValid()) { PreparationStation->Destroy(); }
    PreparationStation.Reset();
}

bool ABHOpenWorldOperationDirector::CanUsePreparationStation(const ABHSectorResupplyStation& Station) const
{
    if (!IsValid(GetWorld()) || !HasAuthority() || !IsOperationInProgress() || bPreparationSupplied ||
        PreparationStation.Get() != &Station) { return false; }
    if (HasAssaultSupply())
    {
        return !bWaitingForWave && CurrentWave == 1 && GetLivingEnemyCount() > 0 &&
            Station.GetSectorID() == SupplySourceSectorID;
    }
    return HasDefensePreparation() && Station.GetSectorID() == SectorID && bWaitingForWave && CurrentWave == 0 &&
        NextWaveTime > GetWorld()->GetTimeSeconds();
}

TArray<ABHEnemySoldier*> ABHOpenWorldOperationDirector::GetSupportForResupply(
    const ABHSectorResupplyStation& Station, float Radius) const
{
    TArray<ABHEnemySoldier*> Support;
    if (!CanUsePreparationStation(Station)) { return Support; }
    for (ABHEnemySoldier* Soldier : TrackedAllies)
    {
        if (IsValid(Soldier) && !Soldier->IsDead() && !Soldier->IsIncapacitated() &&
            Soldier->NeedsCombatService() && FVector::DistSquared(Soldier->GetActorLocation(),
                Station.GetActorLocation()) <= FMath::Square(Radius))
        {
            Support.Add(Soldier);
        }
    }
    return Support;
}

void ABHOpenWorldOperationDirector::FinishPreparationResupply(const ABHSectorResupplyStation& Station)
{
    if (!CanUsePreparationStation(Station)) { return; }
    bPreparationSupplied = true;
    PreparationStation->SetActorHiddenInGame(true);
    PreparationStation->SetActorEnableCollision(false);
    PublishCurrentOperationSnapshot();
}

void ABHOpenWorldOperationDirector::DestroyTrackedUnits()
{
    CloseSupplyStation();
    if (PassRadio.IsValid()) { PassRadio->Destroy(); }
    PassRadio.Reset();
    for (ABHEnemySoldier* Enemy : TrackedEnemies)
    {
        if (!IsValid(Enemy))
        {
            continue;
        }

        if (Enemy->ActorHasTag(FName(TEXT("BH_Auto_DefenseA_Garrison"))))
        {
            if (UBHHealthComponent* HealthComponent =
                Enemy->GetHealthComponent())
            {
                HealthComponent->OnDeath.RemoveDynamic(
                    this,
                    &ABHOpenWorldOperationDirector::HandleEnemyDeath
                );
            }

            Enemy->SetOperationGarrisonActive(false);
            continue;
        }

        if (!Enemy->IsDead())
        {
            Enemy->Destroy();
        }
    }

    for (ABHEnemySoldier* Ally : TrackedAllies)
    {
        if (IsValid(Ally) && !Ally->IsDead())
        {
            Ally->Destroy();
        }
    }

    TrackedEnemies.Reset();
    TrackedAllies.Reset();
}

bool ABHOpenWorldOperationDirector::ConfigureAuthoredDefenseAGarrison(
    bool bActivateGarrison
)
{
    if (!HasAuthority() || bDefendingCapturedCompound ||
        OperationType != EBHWarPriorityType::Defend ||
        OperationVariationIndex != 0)
    {
        return false;
    }

    UWorld* World = GetWorld();
    if (!IsValid(World))
    {
        return false;
    }

    UGameInstance* GameInstance = GetGameInstance();
    UBHSaveSubsystem* SaveSubsystem = IsValid(GameInstance)
        ? GameInstance->GetSubsystem<UBHSaveSubsystem>()
        : nullptr;
    bool bFoundAuthoredGarrison = false;

    for (TActorIterator<ABHEnemySoldier> It(World); It; ++It)
    {
        ABHEnemySoldier* AuthoredEnemy = *It;
        if (!IsValid(AuthoredEnemy) ||
            !AuthoredEnemy->ActorHasTag(
                FName(TEXT("BH_Auto_DefenseA_Garrison"))))
        {
            continue;
        }

        bFoundAuthoredGarrison = true;
        if (AuthoredEnemy->GetFieldOperativeID().IsNone())
        {
            const FString GarrisonIdentitySource =
                AuthoredEnemy->GetFName().ToString();

            AuthoredEnemy->SetFieldOperativeID(FName(*FString::Printf(
                TEXT("DefenseA_%s"),
                *GarrisonIdentitySource
            )));
        }

        if (IsValid(SaveSubsystem))
        {
            SaveSubsystem->ApplyPendingSurrenderState(AuthoredEnemy);
        }

        if (!bActivateGarrison || AuthoredEnemy->IsDead())
        {
            AuthoredEnemy->SetOperationGarrisonActive(false);
            continue;
        }

        AuthoredEnemy->SetCombatFaction(EBHCombatFaction::Hostile);
        AuthoredEnemy->ConfigureOperationCombatPacing();
        AuthoredEnemy->SetOperationGarrisonActive(true);

        ABHEnemyAIController* EnemyController =
            Cast<ABHEnemyAIController>(AuthoredEnemy->GetController());
        if (!BHWarOperationRules::IsOperationCombatantReady(
                true,
                IsValid(EnemyController)))
        {
            AuthoredEnemy->SpawnDefaultController();
            EnemyController = Cast<ABHEnemyAIController>(
                AuthoredEnemy->GetController()
            );
        }

        if (IsValid(EnemyController))
        {
            EnemyController->NotifyAllyAlert(PlayerCharacter);
        }

        if (UBHHealthComponent* HealthComponent =
            AuthoredEnemy->GetHealthComponent())
        {
            HealthComponent->OnDeath.AddUniqueDynamic(
                this,
                &ABHOpenWorldOperationDirector::HandleEnemyDeath
            );
        }

        TrackedEnemies.AddUnique(AuthoredEnemy);
    }

    if (bFoundAuthoredGarrison && bActivateGarrison)
    {
        UE_LOG(
            LogTemp,
            Display,
            TEXT("BH_OPERATION_AUTHORED_DEFENSE_GARRISON_TRACKED members=%d"),
            TrackedEnemies.Num()
        );
    }

    return bFoundAuthoredGarrison;
}

void ABHOpenWorldOperationDirector::RequestOperationCheckpoint(
    float DelaySeconds
)
{
    UWorld* World = GetWorld();

    if (bSuppressProgressCheckpoint ||
        !IsValid(World))
    {
        return;
    }

    const float SafeDelay = FMath::Max(0.0f, DelaySeconds);

    if (bCheckpointPending)
    {
        return;
    }

    bCheckpointPending = true;
    FTimerDelegate CheckpointDelegate;
    CheckpointDelegate.BindUObject(
        this,
        &ABHOpenWorldOperationDirector::
            SaveOperationProgressNow
    );

    if (SafeDelay <= 0.0f)
    {
        World->GetTimerManager().SetTimerForNextTick(
            CheckpointDelegate
        );
    }
    else
    {
        World->GetTimerManager().SetTimer(
            OperationCheckpointTimerHandle,
            CheckpointDelegate,
            SafeDelay,
            false
        );
    }
}

void ABHOpenWorldOperationDirector::SaveOperationProgressNow()
{
    bCheckpointPending = false;

    if (bSuppressProgressCheckpoint ||
        bOperationComplete)
    {
        return;
    }

    UGameInstance* GameInstance = GetGameInstance();
    UBHSaveSubsystem* SaveSubsystem = IsValid(GameInstance)
        ? GameInstance->GetSubsystem<UBHSaveSubsystem>()
        : nullptr;

    if (IsValid(SaveSubsystem) &&
        SaveSubsystem->SaveProgress())
    {
        UE_LOG(
            LogTemp,
            Display,
            TEXT(
                "BH_OPERATION_CHECKPOINT sector=%s wave=%d "
                "waiting=%d hostiles=%d support=%d returning=%d"
            ),
            *SectorID.ToString(),
            CurrentWave,
            bWaitingForWave ? 1 : 0,
            GetLivingEnemyCount(),
            GetLivingAllyCount(),
            bReturningToStaging ? 1 : 0
        );
    }
}

void ABHOpenWorldOperationDirector::SpawnEnemies(
    int32 EnemyCount
)
{
    UWorld* World = GetWorld();

    if (!IsValid(World) || !EnemyClass)
    {
        return;
    }

    TrackedEnemies.RemoveAll(
        [](const TObjectPtr<ABHEnemySoldier>& Enemy)
        {
            return !IsValid(Enemy) || Enemy->IsDead();
        }
    );

    int32 SpawnedCount = 0;
    const bool bUseAuthoredAttackAFormation =
        UsesCompoundAttack() && CurrentWave <= 1;

    if (bUseAuthoredAttackAFormation)
    {
        UE_LOG(
            LogTemp,
            Display,
            TEXT(
                "BH_OPERATION_AUTHORED_ATTACK_FORMATION site=FirstLightAttackA "
                "members=%d objective=FirstLight_AttackA_Checkpoint"
            ),
            EnemyCount
        );
    }

    for (int32 Index = 0; Index < EnemyCount; ++Index)
    {
        bool bSpawned = false;

        for (int32 AttemptIndex = 0;
             AttemptIndex < MaximumOperationSpawnAttempts;
             ++AttemptIndex)
        {
            const FTransform SpawnTransform =
                BuildSpawnTransform(Index, AttemptIndex);
            ABHEnemySoldier* Enemy =
                World->SpawnActorDeferred<ABHEnemySoldier>(
                    EnemyClass,
                    SpawnTransform,
                    this,
                    nullptr,
                    ESpawnActorCollisionHandlingMethod::
                        AdjustIfPossibleButDontSpawnIfColliding
                );

            if (!IsValid(Enemy))
            {
                continue;
            }

            Enemy->SetFlags(RF_Transient);
            Enemy->SetActorHiddenInGame(false);
            if (IsValid(Enemy->GetMesh()))
            {
                Enemy->GetMesh()->SetVisibility(true, true);
                Enemy->GetMesh()->SetHiddenInGame(false);
            }
            Enemy->SetActorEnableCollision(true);
        Enemy->SetCombatFaction(EBHCombatFaction::Hostile);
        Enemy->ConfigureOperationCombatPacing();
            Enemy->SetCombatantArchetype(
                ABHEnemySoldier::ChooseFormationArchetype(
                    Index,
                    EnemyCount
                )
            );
            Enemy->SetObjectiveIdToCompleteOnDeath(
                bUseAuthoredAttackAFormation
                    ? FName(TEXT("FirstLight_AttackA_Checkpoint"))
                    : NAME_None
            );
            if (!bUseAuthoredAttackAFormation)
            {
                Enemy->SetPatrolPoints(
                    BuildPatrolPointAssignment(Index + CurrentWave)
                );
            }
            UGameplayStatics::FinishSpawningActor(
                Enemy,
                SpawnTransform
            );

            if (!IsValid(Enemy))
            {
                UE_LOG(
                    LogTemp,
                    Warning,
                    TEXT(
                        "BH_OPERATION_UNIT_REJECTED sector=%s "
                        "side=hostile reason=blocked_spawn"
                    ),
                    *SectorID.ToString()
                );
                continue;
            }

            ABHEnemyAIController* EnemyController =
                Cast<ABHEnemyAIController>(
                    Enemy->GetController()
                );

            if (!BHWarOperationRules::
                    IsOperationCombatantReady(
                        !Enemy->IsDead(),
                        IsValid(EnemyController)
                    ))
            {
                Enemy->SpawnDefaultController();
                EnemyController = Cast<ABHEnemyAIController>(
                    Enemy->GetController()
                );
            }

            const bool bPostGarrison = (bDepotAssault || IsPassAssault()) && CurrentWave == 1;
            if ((bUseAuthoredAttackAFormation || bPostGarrison || (bBridgeAssault && CurrentWave == 1)) &&
                IsValid(EnemyController))
            {
                // Leave the outer sentries in place while the inner pair
                // can investigate noise and smoke on either approach.
                const bool bGuardPost = bPostGarrison && Index >= 2;
                EnemyController->SetHoldPosition(Enemy->GetActorLocation(), bGuardPost);
            }
            else if (IsValid(EnemyController))
            {
                // Reinforcements must enter the active fight, not remain in
                // a distant sector patrol loop after they spawn.
                EnemyController->NotifyAllyAlert(PlayerCharacter);
            }

            if (!BHWarOperationRules::
                    IsOperationCombatantReady(
                        !Enemy->IsDead(),
                        IsValid(EnemyController)
                    ))
            {
                UE_LOG(
                    LogTemp,
                    Error,
                    TEXT(
                        "BH_OPERATION_UNIT_REJECTED sector=%s "
                        "side=hostile reason=no_controller"
                    ),
                    *SectorID.ToString()
                );
                Enemy->Destroy();
                break;
            }

            if (UBHHealthComponent* HealthComponent =
                Enemy->GetHealthComponent())
            {
                HealthComponent->OnDeath.AddDynamic(
                    this,
                    &ABHOpenWorldOperationDirector::HandleEnemyDeath
                );
            }

            TrackedEnemies.Add(Enemy);
            ++SpawnedCount;
            bSpawned = true;

            if (AttemptIndex > 0)
            {
                UE_LOG(
                    LogTemp,
                    Display,
                    TEXT(
                        "BH_OPERATION_UNIT_REPOSITIONED sector=%s "
                        "side=hostile unit=%d attempt=%d"
                    ),
                    *SectorID.ToString(),
                    Index,
                    AttemptIndex + 1
                );
            }

            break;
        }

        if (!bSpawned)
        {
            UE_LOG(
                LogTemp,
                Error,
                TEXT(
                    "BH_OPERATION_UNIT_SPAWN_EXHAUSTED sector=%s "
                    "side=hostile unit=%d attempts=%d"
                ),
                *SectorID.ToString(),
                Index,
                MaximumOperationSpawnAttempts
            );
        }
    }

    if (SpawnedCount < EnemyCount)
    {
        UE_LOG(
            LogTemp,
            Warning,
            TEXT(
                "BH_OPERATION_FORCE_SHORTFALL sector=%s "
                "side=hostile requested=%d spawned=%d"
            ),
            *SectorID.ToString(),
            EnemyCount,
            SpawnedCount
        );
    }

    UE_LOG(
        LogTemp,
        Display,
        TEXT(
            "BH_OPERATION_HOSTILE_SPAWN_RESULT sector=%s "
            "requested=%d spawned=%d living=%d"
        ),
        *SectorID.ToString(),
        EnemyCount,
        SpawnedCount,
        GetLivingEnemyCount()
    );
}

void ABHOpenWorldOperationDirector::PrepareAttackEntry(bool bRestoringWave)
{
    UWorld* World = GetWorld();
    if (HasAuthority() && IsValid(World) && bDefendingCapturedCompound)
    {
        // Use the same Security passage for the return and a reloaded return.
        if (GetNetMode() != NM_Standalone)
        {
            ABHDoor* Door = nullptr;
            StagingShelter = BHOperationRoute::FindStagingShelter(World, OperationCenter, Door);
            EntryDoor = Door;
        }
        // Level travel recreates the original assault defenders. Only the
        // counterattack waves can fight and contest this defense.
        for (TActorIterator<ABHEnemySoldier> It(World); It; ++It)
        {
            if (It->IsFirstLightCompoundGuard() &&
                !It->IsDead() && It->IsOperationGarrisonActive())
            {
                PausedRouteGuards.Add(*It);
                It->SetOperationGarrisonActive(false);
            }
        }
        return;
    }
    if (!HasAuthority() || !IsValid(World) || !UsesCompoundAttack())
    {
        return;
    }

    ABHDoor* Door = nullptr;
    StagingShelter = BHOperationRoute::FindStagingShelter(World, OperationCenter, Door);
    EntryDoor = Door;
    if (!EntryDoor.IsValid())
    {
        return;
    }

    // Fresh assaults take over the placed garrison. Restores spawn only the saved
    // survivors, so the original garrison must sit out alongside the tutorial guards.
    for (TActorIterator<ABHEnemySoldier> It(World); It; ++It)
    {
        const bool bPauseGuard = bRestoringWave ? It->IsFirstLightCompoundGuard() : It->IsFirstLightRouteGuard();
        if (bPauseGuard && !It->IsDead() && It->IsOperationGarrisonActive())
        {
            PausedRouteGuards.Add(*It);
            It->SetOperationGarrisonActive(false);
        }
    }
}

void ABHOpenWorldOperationDirector::RestoreRouteGuards()
{
    const bool bKeepSecured = BHOperationRoute::IsKoronaCompoundHeld(GetWorld());
    for (const TWeakObjectPtr<ABHEnemySoldier>& Guard : PausedRouteGuards)
    {
        if (!bKeepSecured && Guard.IsValid() && !Guard->IsDead())
        {
            Guard->SetOperationGarrisonActive(true);
        }
    }
    PausedRouteGuards.Reset();
    EntryDoor.Reset();
    StagingShelter.Reset();
    bReturningToStaging = false;
}

void ABHOpenWorldOperationDirector::SpawnFriendlySupport(
    int32 FriendlyCount
)
{
    UWorld* World = GetWorld();

    if (!IsValid(World) ||
        !EnemyClass ||
        FriendlyCount <= 0)
    {
        return;
    }

    int32 SpawnedCount = 0;

    for (int32 Index = 0;
        Index < FriendlyCount;
        ++Index)
    {
        bool bSpawned = false;

        for (int32 AttemptIndex = 0;
             AttemptIndex < MaximumOperationSpawnAttempts;
             ++AttemptIndex)
        {
            const FTransform SpawnTransform =
                BuildFriendlySpawnTransform(
                    Index,
                    AttemptIndex
                );
            ABHEnemySoldier* FriendlySoldier =
                World->SpawnActorDeferred<ABHEnemySoldier>(
                    EnemyClass,
                    SpawnTransform,
                    this,
                    nullptr,
                    ESpawnActorCollisionHandlingMethod::
                        AdjustIfPossibleButDontSpawnIfColliding
                );

            if (!IsValid(FriendlySoldier))
            {
                continue;
            }

            FriendlySoldier->SetFlags(RF_Transient);
            FriendlySoldier->SetActorHiddenInGame(false);
            if (IsValid(FriendlySoldier->GetMesh()))
            {
                FriendlySoldier->GetMesh()->SetVisibility(true, true);
                FriendlySoldier->GetMesh()->SetHiddenInGame(false);
            }
            FriendlySoldier->SetActorEnableCollision(true);
            FriendlySoldier->SetCombatFaction(
                EBHCombatFaction::Friendly
            );
            const FBHFieldSquadMemberState* Returning = StagedSupport.IsValidIndex(SpawnedCount)
                ? &StagedSupport[SpawnedCount] : nullptr;
            FriendlySoldier->SetFieldOperativeID(Returning ? Returning->MemberID : NAME_None);
            FriendlySoldier->SetCombatantArchetype(Returning ? Returning->Archetype
                : ABHEnemySoldier::ChooseFormationArchetype(Index, FriendlyCount));
            FriendlySoldier->SetObjectiveIdToCompleteOnDeath(
                NAME_None
            );
            const bool bUseAuthoredAttackAFormation =
                UsesCompoundAttack() &&
                FParse::Param(
                    FCommandLine::Get(),
                    TEXT("BHTestBeginCommittedOperation")
                );
            if (!bUseAuthoredAttackAFormation)
            {
                FriendlySoldier->SetPatrolPoints(
                    BuildPatrolPointAssignment(Index)
                );
            }
            UGameplayStatics::FinishSpawningActor(
                FriendlySoldier,
                SpawnTransform
            );

            if (!IsValid(FriendlySoldier))
            {
                UE_LOG(
                    LogTemp,
                    Warning,
                    TEXT(
                        "BH_OPERATION_UNIT_REJECTED sector=%s "
                        "side=friendly reason=blocked_spawn"
                    ),
                    *SectorID.ToString()
                );
                continue;
            }

            ABHEnemyAIController* FriendlyController =
                Cast<ABHEnemyAIController>(
                    FriendlySoldier->GetController()
                );

            if (!BHWarOperationRules::
                    IsOperationCombatantReady(
                        !FriendlySoldier->IsDead(),
                        IsValid(FriendlyController)
                    ))
            {
                FriendlySoldier->SpawnDefaultController();
                FriendlyController = Cast<ABHEnemyAIController>(
                    FriendlySoldier->GetController()
                );
            }

            if (bUseAuthoredAttackAFormation &&
                IsValid(FriendlyController))
            {
                FriendlyController->SetHoldPosition(
                    FriendlySoldier->GetActorLocation()
                );
            }

            if (!BHWarOperationRules::
                    IsOperationCombatantReady(
                        !FriendlySoldier->IsDead(),
                        IsValid(FriendlyController)
                    ))
            {
                UE_LOG(
                    LogTemp,
                    Error,
                    TEXT(
                        "BH_OPERATION_UNIT_REJECTED sector=%s "
                        "side=friendly reason=no_controller"
                    ),
                    *SectorID.ToString()
                );
                FriendlySoldier->Destroy();
                break;
            }

            FriendlyController->SetFollowPassage(EntryDoor.Get(), bReturningToStaging ? StagingShelter.Get() : nullptr);
            FriendlyController->SetFollowTarget(
                PlayerCharacter,
                BHWarOperationRules::
                    CalculateFriendlyFormationOffset(Index)
            );

            if (UBHHealthComponent* HealthComponent =
                FriendlySoldier->GetHealthComponent())
            {
                if (GetClass()->FindFunctionByName(
                        GET_FUNCTION_NAME_CHECKED(
                            ABHOpenWorldOperationDirector,
                            HandleFriendlySupportDeath
                        )))
                {
                    HealthComponent->OnDeath.AddDynamic(
                        this,
                        &ABHOpenWorldOperationDirector::HandleFriendlySupportDeath
                    );
                }
            }

            if (Returning)
            {
                FriendlySoldier->RestorePersistentCombatState(Returning->Health, Returning->MagazineAmmo,
                    Returning->ReserveAmmo, Returning->FragGrenades, Returning->CombatReadiness);
                if (Returning->bIncapacitated)
                {
                    FriendlySoldier->RestoreIncapacitatedStateWithRemainingTime(
                        Returning->IncapacitationSecondsRemaining);
                }
                FriendlySoldier->RestoreMedicalEvacuationState(Returning->bRequiresMedicalEvacuation);
            }
            TrackedAllies.Add(FriendlySoldier);
            ++SpawnedCount;
            bSpawned = true;

            if (AttemptIndex > 0)
            {
                UE_LOG(
                    LogTemp,
                    Display,
                    TEXT(
                        "BH_OPERATION_UNIT_REPOSITIONED sector=%s "
                        "side=friendly unit=%d attempt=%d"
                    ),
                    *SectorID.ToString(),
                    Index,
                    AttemptIndex + 1
                );
            }

            break;
        }

        if (!bSpawned)
        {
            UE_LOG(
                LogTemp,
                Error,
                TEXT(
                    "BH_OPERATION_UNIT_SPAWN_EXHAUSTED sector=%s "
                    "side=friendly unit=%d attempts=%d"
                ),
                *SectorID.ToString(),
                Index,
                MaximumOperationSpawnAttempts
            );
        }
    }

    StagedSupport.RemoveAt(0, FMath::Min(SpawnedCount, StagedSupport.Num()));
    if (SpawnedCount < FriendlyCount)
    {
        UE_LOG(
            LogTemp,
            Warning,
            TEXT(
                "BH_OPERATION_FORCE_SHORTFALL sector=%s "
                "side=friendly requested=%d spawned=%d"
            ),
            *SectorID.ToString(),
            FriendlyCount,
            SpawnedCount
        );
    }
}

void ABHOpenWorldOperationDirector::ApplyFriendlySupportOrder()
{
    int32 FormationIndex = 0;

    for (ABHEnemySoldier* Ally : TrackedAllies)
    {
        if (!IsValid(Ally) || Ally->IsDead())
        {
            continue;
        }

        ABHEnemyAIController* Controller =
            Cast<ABHEnemyAIController>(Ally->GetController());

        if (!IsValid(Controller))
        {
            continue;
        }

        if (IsValid(PlayerCharacter))
        {
            Controller->OnHoldMoveFailed.RemoveAll(PlayerCharacter);
            Controller->OnHoldMoveFailed.AddUObject(
                PlayerCharacter,
                &ABHCharacter::NotifySquadMoveAndHoldFailure
            );
        }

        if (bFriendlySupportHolding)
        {
            FVector HoldLocation = Ally->GetActorLocation();

            if (bFriendlySupportHasCommandLocation)
            {
                const FVector FormationOffset =
                    BHWarOperationRules::
                        CalculateFriendlyFormationOffset(
                            FormationIndex
                        );
                const FRotator CommandRotation(
                    0.0f,
                    FriendlySupportCommandYaw,
                    0.0f
                );
                HoldLocation =
                    FriendlySupportCommandLocation +
                    (CommandRotation.Vector() *
                     FormationOffset.X) +
                    (
                        FRotationMatrix(CommandRotation)
                            .GetUnitAxis(EAxis::Y) *
                        FormationOffset.Y
                    );
            }

            if (bFriendlySupportHasCommandLocation)
            {
                Controller->SetMoveAndHoldPosition(
                    HoldLocation,
                    FriendlySupportCommandYaw
                );
            }
            else
            {
                Controller->SetHoldPosition(HoldLocation);
            }
        }
        else
        {
            Controller->SetFollowPassage(EntryDoor.Get(), bReturningToStaging ? StagingShelter.Get() : nullptr);
            Controller->SetFollowTarget(
                PlayerCharacter,
                BHWarOperationRules::
                    CalculateFriendlyFormationOffset(
                        FormationIndex
                    )
            );
        }

        ++FormationIndex;
    }
}

void ABHOpenWorldOperationDirector::
    HandleFriendlySupportDeath(AActor* DamageCauser)
{
    ++FriendlySupportCasualties;

    const FName AttritionSectorID =
        SupplySourceSectorID.IsNone()
            ? SectorID
            : SupplySourceSectorID;
    UGameInstance* GameInstance = GetGameInstance();
    UBHWarSubsystem* WarSubsystem = IsValid(GameInstance)
        ? GameInstance->GetSubsystem<UBHWarSubsystem>()
        : nullptr;
    const bool bAttritionApplied =
        IsValid(WarSubsystem) &&
        WarSubsystem->ApplyAmbientBattleResult(
            AttritionSectorID,
            1,
            0
        );

    UE_LOG(
        LogTemp,
        Display,
        TEXT(
            "BH_OPERATION_SUPPORT_CASUALTY target=%s "
            "staging=%s casualties=%d applied=%d causer=%s"
        ),
        *SectorID.ToString(),
        *AttritionSectorID.ToString(),
        FriendlySupportCasualties,
        bAttritionApplied ? 1 : 0,
        *GetNameSafe(DamageCauser)
    );
    RequestOperationCheckpoint(CasualtyCheckpointDelay);
}

void ABHOpenWorldOperationDirector::HandleEnemyDeath(
    AActor* DamageCauser
)
{
    ++EnemyCasualties;

    // The compound HUD already shows live losses. Avoid stale totals between waves.
    if (bDefendingCapturedCompound || UsesFirstLightSite() || (OperationType == EBHWarPriorityType::Attack && OperationVariationIndex == 0))
    {
        if (OperationType == EBHWarPriorityType::Attack && EnemyCasualties == 1)
        {
            ShowOperationNotification(
                NSLOCTEXT("BrokenHorizon", "AttackFirstContactDown", "HOSTILE CONTACT DOWN"));
        }
    }
    else
    {
        ShowOperationNotification(
            FText::Format(
                NSLOCTEXT(
                    "BrokenHorizon",
                    "OpenWorldHostileCasualty",
                    "HOSTILE CONTACT DOWN\n\n"
                    "Confirmed losses: {0}."
                ),
                FText::AsNumber(EnemyCasualties)
            )
        );
    }

    UGameInstance* GameInstance = GetGameInstance();
    UBHWarSubsystem* WarSubsystem = IsValid(GameInstance)
        ? GameInstance->GetSubsystem<UBHWarSubsystem>()
        : nullptr;
    const bool bAttritionApplied =
        IsValid(WarSubsystem) &&
        WarSubsystem->ApplyAmbientBattleResult(
            EnemySourceSectorID.IsNone()
                ? SectorID
                : EnemySourceSectorID,
            0,
            1
        );

    UE_LOG(
        LogTemp,
        Display,
        TEXT(
            "BH_OPERATION_HOSTILE_CASUALTY target=%s source=%s "
            "casualties=%d applied=%d causer=%s"
        ),
        *SectorID.ToString(),
        *(EnemySourceSectorID.IsNone()
            ? SectorID
            : EnemySourceSectorID).ToString(),
        EnemyCasualties,
        bAttritionApplied ? 1 : 0,
        *GetNameSafe(DamageCauser)
    );
    RequestOperationCheckpoint(CasualtyCheckpointDelay);
}

void ABHOpenWorldOperationDirector::
    ReportFriendlySupportCasualties()
{
    if (FriendlySupportCasualties <= 0)
    {
        return;
    }

    UE_LOG(
        LogTemp,
        Display,
        TEXT(
            "BH_OPERATION_SUPPORT_SUMMARY target=%s "
            "staging=%s casualties=%d"
        ),
        *SectorID.ToString(),
        *SupplySourceSectorID.ToString(),
        FriendlySupportCasualties
    );
}

void ABHOpenWorldOperationDirector::CompleteOperation()
{
    if (!HasAuthority() || bOperationComplete)
    {
        return;
    }

    if (!IsValid(PlayerCharacter))
    {
        PlayerCharacter = FindLivingPlayerParticipant();
    }

    if (!IsValid(PlayerCharacter) ||
        !PlayerCharacter->AdoptSharedWarOperationAuthority(
            this,
            SectorID,
            SupplySourceSectorID,
            OperationType
        ))
    {
        UE_LOG(
            LogTemp,
            Error,
            TEXT(
                "BH_OPERATION_COMPLETION_REJECTED_NO_COMMAND_PLAYER "
                "sector=%s"
            ),
            *SectorID.ToString()
        );
        return;
    }

    ReportFriendlySupportCasualties();
    const FBHOpenWorldOperationState TerminalOperationState =
        CaptureSaveState();
    bOperationComplete = true;
    SetActorTickEnabled(false);
    PublishOperationSnapshot(
        EBHActiveOperationPhase::DebriefSuccess,
        TerminalOperationState
    );

    if (OperationType == EBHWarPriorityType::Raid)
    {
        DestroyTrackedUnits();
    }

    if (!PlayerCharacter->CompleteSharedObjective(
            BHObjectiveIds::EliminateGuard
        ))
    {
        bOperationComplete = false;
        SetActorTickEnabled(true);
        PublishCurrentOperationSnapshot();
        UE_LOG(
            LogTemp,
            Error,
            TEXT(
                "BH_OPERATION_COMPLETION_OBJECTIVE_REJECTED "
                "sector=%s player=%s"
            ),
            *SectorID.ToString(),
            *PlayerCharacter->GetName()
        );
        return;
    }

    const FText DebriefMessage =
        PlayerCharacter->GetMissionCompleteMessage();

    for (ABHCharacter* Participant : GetPlayerParticipants())
    {
        if (IsValid(Participant))
        {
            Participant->PresentSharedOperationDebrief(
                DebriefMessage
            );
        }
    }
}

#if !UE_BUILD_SHIPPING
void ABHOpenWorldOperationDirector::CompleteOperationForTesting()
{
    CompleteOperation();
}

void ABHOpenWorldOperationDirector::FailOperationForTesting()
{
    FailOperation(
        NSLOCTEXT(
            "BrokenHorizon",
            "MultiplayerFailureFixtureReason",
            "The development failure fixture forced an operation loss."
        )
    );
}
#endif

void ABHOpenWorldOperationDirector::FailOperation(
    const FText& FailureReason
)
{
    if (!HasAuthority() || bOperationComplete)
    {
        return;
    }

    if (!IsValid(PlayerCharacter))
    {
        PlayerCharacter = FindLivingPlayerParticipant();
    }

    if (!IsValid(PlayerCharacter) ||
        !PlayerCharacter->AdoptSharedWarOperationAuthority(
            this,
            SectorID,
            SupplySourceSectorID,
            OperationType
        ))
    {
        UE_LOG(
            LogTemp,
            Error,
            TEXT(
                "BH_OPERATION_FAILURE_REJECTED_NO_COMMAND_PLAYER "
                "sector=%s"
            ),
            *SectorID.ToString()
        );
        return;
    }

    ReportFriendlySupportCasualties();
    const FBHOpenWorldOperationState TerminalOperationState =
        CaptureSaveState();
    bOperationComplete = true;
    SetActorTickEnabled(false);
    PublishOperationSnapshot(
        EBHActiveOperationPhase::DebriefFailure,
        TerminalOperationState
    );

    if (!PlayerCharacter->FailCurrentWarOperation(FailureReason))
    {
        bOperationComplete = false;
        SetActorTickEnabled(true);
        PublishCurrentOperationSnapshot();

        UE_LOG(
            LogTemp,
            Error,
            TEXT(
                "BH_OPERATION_FAILURE_REJECTED sector=%s type=%d"
            ),
            *SectorID.ToString(),
            static_cast<int32>(OperationType)
        );
        return;
    }

    PlayerCharacter->PropagateSharedOperationFailure();

    DestroyTrackedUnits();
    DestroyRaidSabotageTarget();
}

void ABHOpenWorldOperationDirector::HandleRaidTargetSabotaged(
    ABHRaidSabotageTarget* SabotagedTarget
)
{
    if (!HasAuthority() ||
        bOperationComplete ||
        !bOperationActivated ||
        OperationType != EBHWarPriorityType::Raid ||
        !IsValid(SabotagedTarget) ||
        SabotagedTarget != RaidSabotageTarget ||
        !SabotagedTarget->IsSabotaged())
    {
        return;
    }

    UpdateRaidDetectionState();
    bRaidTargetSabotaged = true;
    const int32 ReactionForceCount =
        BHWarOperationRules::CalculateRaidReactionForceCount(
            EffectiveAttackReinforcementWaveCount,
            EffectiveAttackReinforcementsPerWave,
            bRaidDetectedBeforeSabotage
        );
    CurrentWave =
        1 + EffectiveAttackReinforcementWaveCount;

    if (ReactionForceCount > 0)
    {
        SpawnEnemies(ReactionForceCount);
    }

    AlertRaidReactionForce();
    RequestOperationCheckpoint();

    if (IsValid(PlayerCharacter))
    {
        PlayerCharacter->ShowStatusNotification(
            FText::Format(
                NSLOCTEXT(
                    "BrokenHorizon",
                    "OpenWorldRaidExfiltrationStarted",
                    "CHARGES ARMED // {0}\n\n"
                    "Enemy reaction force: {2}. Break contact and "
                    "move {1} meters away from the cache."
                ),
                GetSectorDisplayName(),
                FText::AsNumber(
                    FMath::RoundToInt(
                        RaidExfiltrationRadius / 100.0f
                    )
                ),
                FText::AsNumber(ReactionForceCount)
            )
        );
    }

    UE_LOG(
        LogTemp,
        Display,
        TEXT(
            "BH_RAID_EXFILTRATION_STARTED sector=%s "
            "reaction_force=%d detected_before_sabotage=%d "
            "hostiles_remaining=%d"
        ),
        *SectorID.ToString(),
        ReactionForceCount,
        bRaidDetectedBeforeSabotage ? 1 : 0,
        GetLivingEnemyCount()
    );

}

void ABHOpenWorldOperationDirector::SpawnRaidSabotageTarget()
{
    if (OperationType != EBHWarPriorityType::Raid ||
        !bOperationActivated ||
        bOperationComplete ||
        IsValid(RaidSabotageTarget))
    {
        return;
    }

    UWorld* World = GetWorld();
    if (!IsValid(World))
    {
        return;
    }

    FActorSpawnParameters SpawnParameters;
    SpawnParameters.SpawnCollisionHandlingOverride =
        ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

    RaidSabotageTarget =
        World->SpawnActor<ABHRaidSabotageTarget>(
            ABHRaidSabotageTarget::StaticClass(),
            FTransform(
                FRotator::ZeroRotator,
                OperationCenter + FVector(0.0f, 0.0f, 10.0f)
            ),
            SpawnParameters
        );

    if (!IsValid(RaidSabotageTarget))
    {
        UE_LOG(
            LogTemp,
            Error,
            TEXT("BH_RAID_TARGET_SPAWN_FAILED sector=%s"),
            *SectorID.ToString()
        );
        return;
    }

    RaidSabotageTarget->ConfigureTarget(this, SectorID);
    UE_LOG(
        LogTemp,
        Display,
        TEXT("BH_RAID_TARGET_SPAWNED sector=%s location=%s"),
        *SectorID.ToString(),
        *RaidSabotageTarget->GetActorLocation().ToCompactString()
    );
}

void ABHOpenWorldOperationDirector::DestroyRaidSabotageTarget()
{
    if (IsValid(RaidSabotageTarget))
    {
        RaidSabotageTarget->Destroy();
    }

    RaidSabotageTarget = nullptr;
}

void ABHOpenWorldOperationDirector::UpdateRaidDetectionState()
{
    if (bRaidDetectedBeforeSabotage ||
        bRaidTargetSabotaged ||
        OperationType != EBHWarPriorityType::Raid)
    {
        return;
    }

    for (ABHEnemySoldier* Enemy : TrackedEnemies)
    {
        if (!IsValid(Enemy) || Enemy->IsDead())
        {
            continue;
        }

        const ABHEnemyAIController* EnemyController =
            Cast<ABHEnemyAIController>(Enemy->GetController());
        if (!IsValid(EnemyController))
        {
            continue;
        }

        const EBHEnemyAIState EnemyState =
            EnemyController->GetCurrentState();
        const bool bEnemyAlerted =
            EnemyState != EBHEnemyAIState::Patrol &&
            EnemyState != EBHEnemyAIState::Dead;
        if (!bEnemyAlerted)
        {
            continue;
        }

        bRaidDetectedBeforeSabotage = true;
        RequestOperationCheckpoint();

        if (IsValid(PlayerCharacter))
        {
            PlayerCharacter->ShowStatusNotification(
                NSLOCTEXT(
                    "BrokenHorizon",
                    "OpenWorldRaidCompromised",
                    "RAID COMPROMISED // ENEMY ALERTED\n\n"
                    "Clean signature lost. Complete sabotage "
                    "and exfiltrate."
                )
            );
        }

        UE_LOG(
            LogTemp,
            Display,
            TEXT(
                "BH_RAID_DETECTED_BEFORE_SABOTAGE "
                "sector=%s enemy=%s state=%d"
            ),
            *SectorID.ToString(),
            *Enemy->GetName(),
            static_cast<int32>(EnemyState)
        );
        return;
    }
}

void ABHOpenWorldOperationDirector::UpdateEnemyRouts()
{
    if (OperationType == EBHWarPriorityType::Raid ||
        bOperationComplete)
    {
        return;
    }

    int32 NewlyRoutedCount = 0;

    for (int32 Index = TrackedEnemies.Num() - 1;
         Index >= 0;
         --Index)
    {
        ABHEnemySoldier* Enemy = TrackedEnemies[Index];
        if (!IsValid(Enemy) || Enemy->IsDead())
        {
            continue;
        }

        ABHEnemyAIController* EnemyController =
            Cast<ABHEnemyAIController>(Enemy->GetController());
        bool bControllerRecoveryFailed = false;

        if (!BHWarOperationRules::IsOperationCombatantReady(
                true,
                IsValid(EnemyController)))
        {
            Enemy->SpawnDefaultController();
            EnemyController = Cast<ABHEnemyAIController>(
                Enemy->GetController()
            );

            if (BHWarOperationRules::IsOperationCombatantReady(
                    true,
                    IsValid(EnemyController)))
            {
                EnemyController->NotifyAllyAlert(PlayerCharacter);
                UE_LOG(
                    LogTemp,
                    Warning,
                    TEXT(
                        "BH_OPERATION_UNIT_CONTROLLER_RECOVERED "
                        "sector=%s enemy=%s"
                    ),
                    *SectorID.ToString(),
                    *Enemy->GetName()
                );
            }
            else
            {
                bControllerRecoveryFailed = true;
            }
        }

        const bool bIsRetreating =
            IsValid(EnemyController) &&
            EnemyController->GetCurrentState() ==
                EBHEnemyAIState::Retreat;
        const float DistanceFromObjective = FVector::Dist2D(
            Enemy->GetActorLocation(),
            OperationCenter
        );

        if (!bControllerRecoveryFailed &&
            !BHWarOperationRules::IsEnemyRoutedFromOperation(
                bIsRetreating,
                DistanceFromObjective,
                EnemyRoutWithdrawalDistance
            ))
        {
            continue;
        }

        if (UBHHealthComponent* HealthComponent =
                Enemy->GetHealthComponent())
        {
            HealthComponent->OnDeath.RemoveDynamic(
                this,
                &ABHOpenWorldOperationDirector::HandleEnemyDeath
            );
        }

        UE_LOG(
            LogTemp,
            Display,
            TEXT(
                "BH_OPERATION_ENEMY_ROUTED sector=%s enemy=%s "
                "distance=%.1f reason=%s"
            ),
            *SectorID.ToString(),
            *Enemy->GetName(),
            DistanceFromObjective,
            bControllerRecoveryFailed
                ? TEXT("controller_unavailable")
                : TEXT("withdrawn")
        );

        TrackedEnemies.RemoveAtSwap(Index, 1, EAllowShrinking::No);
        ++EnemyRoutedCount;
        ++NewlyRoutedCount;

        if (IsValid(EnemyController))
        {
            EnemyController->UnPossess();
        }

        Enemy->Destroy();

        if (IsValid(EnemyController))
        {
            EnemyController->Destroy();
        }
    }

    if (NewlyRoutedCount <= 0)
    {
        return;
    }

    RequestOperationCheckpoint();

    if (IsValid(PlayerCharacter))
    {
        PlayerCharacter->ShowOperationPhaseNotification(
            FText::Format(
                NSLOCTEXT(
                    "BrokenHorizon",
                    "OpenWorldEnemyRouted",
                    "ENEMY WITHDRAWAL // {0} ROUTED\n\n"
                    "Broken hostiles have abandoned the engagement."
                ),
                FText::AsNumber(NewlyRoutedCount)
            )
        );
    }
}

void ABHOpenWorldOperationDirector::AlertRaidReactionForce()
{
    if (!IsValid(PlayerCharacter))
    {
        return;
    }

    int32 AlertedEnemyCount = 0;

    for (ABHEnemySoldier* Enemy : TrackedEnemies)
    {
        if (!IsValid(Enemy) || Enemy->IsDead())
        {
            continue;
        }

        ABHEnemyAIController* EnemyController =
            Cast<ABHEnemyAIController>(Enemy->GetController());
        if (!IsValid(EnemyController))
        {
            continue;
        }

        EnemyController->NotifyAllyAlert(PlayerCharacter);
        ++AlertedEnemyCount;
    }

    UE_LOG(
        LogTemp,
        Display,
        TEXT(
            "BH_RAID_REACTION_FORCE_ALERTED sector=%s count=%d"
        ),
        *SectorID.ToString(),
        AlertedEnemyCount
    );
}

int32 ABHOpenWorldOperationDirector::CountSupportAtStaging() const
{
    if (!StagingShelter.IsValid())
    {
        return 0;
    }
    int32 Returned = 0;
    for (const ABHEnemySoldier* Ally : TrackedAllies)
    {
        if (IsValid(Ally) && !Ally->IsDead() && !Ally->IsIncapacitated() &&
            IsAtStaging(*Ally, *StagingShelter, StagingSupportRadius))
        {
            ++Returned;
        }
    }
    return Returned;
}

int32 ABHOpenWorldOperationDirector::CountPlayersAtStaging(int32& OutRequired) const
{
    const TArray<ABHCharacter*> Participants = GetLivingPlayerParticipants();
    OutRequired = Participants.Num();
    int32 Present = 0;
    for (const ABHCharacter* Participant : Participants)
    {
        if (StagingShelter.IsValid() && !Participant->IsPlayerIncapacitated() &&
            IsAtStaging(*Participant, *StagingShelter, StagingPlayerRadius))
        {
            ++Present;
        }
    }
    return Present;
}

void ABHOpenWorldOperationDirector::BeginReturnToStaging()
{
    bReturningToStaging = true;
    // Regroup survivors even if the last combat order was to hold the site.
    SetFriendlySupportFollowOrder();
    ShowOperationNotification(NSLOCTEXT("BrokenHorizon", "AttackReturnToStaging",
        "COMPOUND SECURED\n\nBring the squad back through security to the staging shelter for debrief."));
    PublishCurrentOperationSnapshot();
    RequestOperationCheckpoint();
    UE_LOG(LogTemp, Display, TEXT("BH_OPERATION_RETURN_STARTED sector=%s support=%d staging=%s"),
        *SectorID.ToString(), GetLivingAllyCount(), *StagingShelter->GetActorLocation().ToCompactString());
}

void ABHOpenWorldOperationDirector::UpdateReturnToStaging()
{
    if (!StagingShelter.IsValid() || CountSupportAtStaging() != GetLivingAllyCount())
    {
        return;
    }
    int32 Required = 0;
    const int32 Present = CountPlayersAtStaging(Required);
    if (Present == 0 || Present != Required) { return; }
    UE_LOG(LogTemp, Display, TEXT("BH_OPERATION_RETURN_COMPLETE sector=%s players=%d support=%d"),
        *SectorID.ToString(), Present, GetLivingAllyCount());
    CompleteOperation();
}

void ABHOpenWorldOperationDirector::
    UpdateAttackObjectiveSecuring(float DeltaSeconds)
{
    if (OperationType == EBHWarPriorityType::Defend ||
        !IsValid(PlayerCharacter))
    {
        return;
    }

    if (bReturningToStaging)
    {
        UpdateReturnToStaging();
        return;
    }
    // Once the pass is held the player can step away and return to the
    // radio without losing progress or awarding a result automatically.
    if (PassRadio.IsValid()) { return; }

    if (!bSecuringObjective)
    {
        bSecuringObjective = true;
        ObjectiveSecureProgress = 0.0f;

        PlayerCharacter->ShowOperationPhaseNotification(
            FText::Format(
                OperationType == EBHWarPriorityType::Raid
                    ? NSLOCTEXT(
                        "BrokenHorizon",
                        "OpenWorldRaidDisruptObjective",
                        "REACTION FORCE DEFEATED\n\n"
                        "Enter the objective and finish disrupting "
                        "enemy logistics at {0}."
                    )
                    : IsPassAssault()
                    ? NSLOCTEXT("BrokenHorizon", "PassHold", "{0} // CHECKPOINT CLEAR\nHold the radio mast.")
                    : bDepotAssault
                    ? NSLOCTEXT("BrokenHorizon", "DepotCapture", "{0} // FREIGHT YARD CLEAR\nHold the receiving bays.")
                    : bBridgeAssault
                    ? NSLOCTEXT("BrokenHorizon", "BridgeHoldWestBank",
                        "{0} // CROSSING CLEAR\nHold the west bank checkpoint to secure the route.")
                    : NSLOCTEXT(
                        "BrokenHorizon",
                        "OpenWorldAttackSecureObjective",
                        "HOSTILE FORCE BROKEN\n\n"
                        "{1} hostiles routed. Enter and secure "
                        "the objective at {0}."
                    ),
                GetSectorDisplayName(),
                FText::AsNumber(EnemyRoutedCount)
            )
        );
        RequestOperationCheckpoint();

        UE_LOG(
            LogTemp,
            Display,
            TEXT(
                "BH_OPERATION_SECURING_STARTED sector=%s "
                "radius=%.0f duration=%.1f"
            ),
            *SectorID.ToString(),
            ObjectiveSecureRadius,
            ObjectiveSecureDuration
        );
    }

    const float SafeDeltaSeconds =
        FMath::Max(0.0f, DeltaSeconds);
    const float SafeSecureDuration =
        FMath::Max(0.1f, ObjectiveSecureDuration);

    const bool bPlayerInsideSecureArea =
        HasPlayerOrFieldOperativeInSecureArea();
    const bool bSecureAreaContested =
        IsSecureAreaContested();

    if (bPlayerInsideSecureArea && !bSecureAreaContested)
    {
        ObjectiveSecureProgress = FMath::Min(
            SafeSecureDuration,
            ObjectiveSecureProgress + SafeDeltaSeconds
        );
    }
    else if (!bPlayerInsideSecureArea)
    {
        ObjectiveSecureProgress = FMath::Max(
            0.0f,
            ObjectiveSecureProgress -
                (
                    SafeDeltaSeconds *
                    FMath::Max(
                        0.0f,
                        ObjectiveSecureDecayMultiplier
                    )
                )
        );
    }

    if (ObjectiveSecureProgress < SafeSecureDuration)
    {
        return;
    }

    UE_LOG(
        LogTemp,
        Display,
        TEXT(
            "BH_OPERATION_OBJECTIVE_SECURED sector=%s "
            "duration=%.1f"
        ),
        *SectorID.ToString(),
        ObjectiveSecureProgress
    );
    if (IsPassAssault())
    {
        ArmPassRadio(true);
        return;
    }
    if (StagingShelter.IsValid())
    {
        BeginReturnToStaging();
        return;
    }
    CompleteOperation();
}

void ABHOpenWorldOperationDirector::
    UpdateDefenseObjectiveHolding(float DeltaSeconds)
{
    if (OperationType != EBHWarPriorityType::Defend ||
        !IsValid(PlayerCharacter))
    {
        return;
    }

    if (!bSecuringObjective)
    {
        bSecuringObjective = true;
        ObjectiveSecureProgress = 0.0f;

        PlayerCharacter->ShowOperationPhaseNotification(
            FText::Format(
                NSLOCTEXT(
                    "BrokenHorizon",
                    "OpenWorldDefenseConfirmHold",
                    "FINAL ASSAULT REPELLED\n\n"
                    "Return to the defensive line at {0} and "
                    "hold the sector."
                ),
                GetSectorDisplayName()
            )
        );
        RequestOperationCheckpoint();

        UE_LOG(
            LogTemp,
            Display,
            TEXT(
                "BH_OPERATION_DEFENSE_HOLD_STARTED sector=%s "
                "radius=%.0f duration=%.1f"
            ),
            *SectorID.ToString(),
            ObjectiveSecureRadius,
            ObjectiveSecureDuration
        );
    }

    const float SafeDeltaSeconds =
        FMath::Max(0.0f, DeltaSeconds);
    const float SafeSecureDuration =
        FMath::Max(0.1f, ObjectiveSecureDuration);
    const bool bPlayerInsideSecureArea =
        HasPlayerOrFieldOperativeInSecureArea();
    const bool bSecureAreaContested =
        IsSecureAreaContested();

    bHoldingDefenseCenter = bPlayerInsideSecureArea && !bSecureAreaContested;
    if (bHoldingDefenseCenter)
    {
        ObjectiveSecureProgress = FMath::Min(
            SafeSecureDuration,
            ObjectiveSecureProgress + SafeDeltaSeconds
        );
    }
    else if (!bPlayerInsideSecureArea)
    {
        ObjectiveSecureProgress = FMath::Max(
            0.0f,
            ObjectiveSecureProgress -
                (
                    SafeDeltaSeconds *
                    FMath::Max(
                        0.0f,
                        ObjectiveSecureDecayMultiplier
                    )
                )
        );
    }

    if (ObjectiveSecureProgress < SafeSecureDuration)
    {
        return;
    }

    UE_LOG(
        LogTemp,
        Display,
        TEXT(
            "BH_OPERATION_DEFENSE_HOLD_CONFIRMED sector=%s "
            "duration=%.1f"
        ),
        *SectorID.ToString(),
        ObjectiveSecureProgress
    );
    if (bDefendingCapturedCompound && StagingShelter.IsValid())
    {
        BeginReturnToStaging();
        return;
    }
    CompleteOperation();
}

void ABHOpenWorldOperationDirector::UpdateDefenseBreach(
    float DeltaSeconds
)
{
    if (OperationType != EBHWarPriorityType::Defend ||
        !bOperationActivated ||
        bOperationComplete)
    {
        return;
    }

    const float PreviousProgress = DefenseBreachProgress;
    const float SafeDeltaSeconds =
        FMath::Max(0.0f, DeltaSeconds);
    const float SafeBreachDuration =
        FMath::Max(1.0f, DefenseBreachDuration);
    const bool bContested = IsSecureAreaContested();
    bDefenseLineOverrun = bContested && !HasLivingDefenderInSecureArea();

    if (bDefenseLineOverrun)
    {
        DefenseBreachProgress = FMath::Min(
            SafeBreachDuration,
            DefenseBreachProgress + SafeDeltaSeconds
        );
    }
    else
    {
        DefenseBreachProgress = FMath::Max(
            0.0f,
            DefenseBreachProgress -
                (
                    SafeDeltaSeconds *
                    FMath::Max(
                        0.0f,
                        DefenseBreachRecoveryMultiplier
                    )
                )
        );
    }

    const float CheckpointInterval = FMath::Max(
        1.0f,
        DefenseBreachCheckpointInterval
    );

    if (FMath::Abs(
            DefenseBreachProgress -
            LastCheckpointedDefenseBreachProgress
        ) >= CheckpointInterval)
    {
        LastCheckpointedDefenseBreachProgress =
            DefenseBreachProgress;
        RequestOperationCheckpoint();
    }

    if (PreviousProgress <= KINDA_SMALL_NUMBER &&
        DefenseBreachProgress > KINDA_SMALL_NUMBER)
    {
        PlayerCharacter->ShowOperationPhaseNotification(
            FText::Format(
                NSLOCTEXT(
                    "BrokenHorizon",
                    "OpenWorldDefenseBreachWarning",
                    "DEFENSIVE LINE BREACHED // {0}\n\n"
                    "Hostiles control the objective. Retake it "
                    "within {1} seconds or the sector will fall."
                ),
                GetSectorDisplayName(),
                FText::AsNumber(
                    FMath::CeilToInt(SafeBreachDuration)
                )
            ), true
        );
        LastCheckpointedDefenseBreachProgress =
            DefenseBreachProgress;
        RequestOperationCheckpoint();

        UE_LOG(
            LogTemp,
            Warning,
            TEXT(
                "BH_OPERATION_DEFENSE_BREACH_STARTED "
                "sector=%s duration=%.1f"
            ),
            *SectorID.ToString(),
            SafeBreachDuration
        );
    }
    else if (PreviousProgress > KINDA_SMALL_NUMBER &&
        DefenseBreachProgress <= KINDA_SMALL_NUMBER)
    {
        PlayerCharacter->ShowOperationPhaseNotification(
            FText::Format(
                NSLOCTEXT(
                    "BrokenHorizon",
                    "OpenWorldDefenseBreachRecovered",
                    "DEFENSIVE LINE STABILIZED // {0}\n\n"
                    "Friendly forces have regained the objective."
                ),
                GetSectorDisplayName()
            )
        );
        LastCheckpointedDefenseBreachProgress = 0.0f;
        RequestOperationCheckpoint();

        UE_LOG(
            LogTemp,
            Display,
            TEXT(
                "BH_OPERATION_DEFENSE_BREACH_RECOVERED "
                "sector=%s"
            ),
            *SectorID.ToString()
        );
    }

    if (DefenseBreachProgress < SafeBreachDuration)
    {
        return;
    }

    FailOperation(
        NSLOCTEXT(
            "BrokenHorizon",
            "OpenWorldDefenseBreachFailureReason",
            "Hostile forces overran the defensive objective."
        )
    );
}

bool ABHOpenWorldOperationDirector::
    IsPlayerInsideSecureArea() const
{
    const float SecureRadiusSquared = FMath::Square(
        FMath::Max(100.0f, ObjectiveSecureRadius)
    );

    for (const ABHCharacter* Participant :
        GetLivingPlayerParticipants())
    {
        if (IsValid(Participant) &&
            FVector::DistSquared2D(
                Participant->GetActorLocation(),
                OperationCenter
            ) <= SecureRadiusSquared)
        {
            return true;
        }
    }

    return false;
}

TArray<ABHCharacter*>
ABHOpenWorldOperationDirector::
    GetPlayerParticipants() const
{
    TArray<ABHCharacter*> Participants;
    UWorld* World = GetWorld();

    if (!IsValid(World))
    {
        return Participants;
    }

    for (TActorIterator<ABHCharacter> It(World); It; ++It)
    {
        ABHCharacter* Candidate = *It;

        if (!IsValid(Candidate) ||
            (
                Candidate != PlayerCharacter &&
                !Candidate->IsPlayerControlled() &&
                Candidate->GetPlayerState() == nullptr
            ))
        {
            continue;
        }

        Participants.Add(Candidate);
    }

    return Participants;
}

void ABHOpenWorldOperationDirector::ShowOperationNotification(
    const FText& Message
) const
{
    if (Message.IsEmpty())
    {
        return;
    }

    for (ABHCharacter* Participant : GetPlayerParticipants())
    {
        if (IsValid(Participant))
        {
            Participant->ShowOperationPhaseNotification(Message);
        }
    }
}

TArray<ABHCharacter*>
ABHOpenWorldOperationDirector::
    GetLivingPlayerParticipants() const
{
    TArray<ABHCharacter*> LivingParticipants;

    for (ABHCharacter* Candidate : GetPlayerParticipants())
    {
        const UBHHealthComponent* Health =
            IsValid(Candidate)
                ? Candidate->GetHealthComponent()
                : nullptr;

        if (IsValid(Candidate) &&
            (!IsValid(Health) || !Health->IsDead()))
        {
            LivingParticipants.Add(Candidate);
        }
    }

    return LivingParticipants;
}

ABHCharacter*
ABHOpenWorldOperationDirector::
    FindLivingPlayerParticipant() const
{
    const TArray<ABHCharacter*> Participants =
        GetLivingPlayerParticipants();
    return Participants.IsEmpty() ? nullptr : Participants[0];
}

float ABHOpenWorldOperationDirector::
    GetClosestParticipantDistanceToOperation() const
{
    float ClosestDistance = TNumericLimits<float>::Max();

    for (const ABHCharacter* Participant :
        GetLivingPlayerParticipants())
    {
        if (IsValid(Participant))
        {
            ClosestDistance = FMath::Min(
                ClosestDistance,
                FVector::Dist2D(
                    Participant->GetActorLocation(),
                    OperationCenter
                )
            );
        }
    }

    return ClosestDistance;
}

bool ABHOpenWorldOperationDirector::
    AreAllLivingParticipantsOutsideRadius(float Radius) const
{
    const TArray<ABHCharacter*> Participants =
        GetLivingPlayerParticipants();

    if (Participants.IsEmpty())
    {
        return false;
    }

    const float RadiusSquared = FMath::Square(
        FMath::Max(0.0f, Radius)
    );

    for (const ABHCharacter* Participant : Participants)
    {
        if (IsValid(Participant) &&
            FVector::DistSquared2D(
                Participant->GetActorLocation(),
                OperationCenter
            ) < RadiusSquared)
        {
            return false;
        }
    }

    return true;
}

bool ABHOpenWorldOperationDirector::
    IsSecureAreaContested() const
{
    UWorld* World = GetWorld();

    if (!IsValid(World))
    {
        return false;
    }

    const float SecureRadiusSquared = FMath::Square(
        FMath::Max(100.0f, ObjectiveSecureRadius)
    );

    for (TActorIterator<ABHEnemySoldier> It(World); It; ++It)
    {
        const ABHEnemySoldier* Soldier = *It;

        if (!IsValid(Soldier) ||
            !Soldier->IsOperationGarrisonActive() ||
            Soldier->IsDead() ||
            Soldier->IsIncapacitated() ||
            Soldier->IsSurrendered() ||
            Soldier->IsOutOfAmmunition() ||
            Soldier->GetCombatFaction() !=
                EBHCombatFaction::Hostile)
        {
            continue;
        }

        if (FVector::DistSquared2D(
                Soldier->GetActorLocation(),
                OperationCenter
            ) <= SecureRadiusSquared)
        {
            return true;
        }
    }

    return false;
}

bool ABHOpenWorldOperationDirector::
    HasPlayerOrFieldOperativeInSecureArea() const
{
    return IsPlayerInsideSecureArea() ||
        HasLivingFieldOperativeInSecureArea();
}

bool ABHOpenWorldOperationDirector::
    HasLivingFieldOperativeInSecureArea() const
{
    UWorld* World = GetWorld();

    if (!IsValid(World))
    {
        return false;
    }

    const float SecureRadiusSquared = FMath::Square(
        FMath::Max(100.0f, ObjectiveSecureRadius)
    );

    for (TActorIterator<ABHEnemySoldier> It(World); It; ++It)
    {
        const ABHEnemySoldier* Soldier = *It;
        const ABHCharacter* FieldCommander =
            IsValid(Soldier)
                ? Cast<ABHCharacter>(Soldier->GetOwner())
                : nullptr;

        if (!IsValid(Soldier) ||
            !IsValid(FieldCommander) ||
            Soldier->IsDead() ||
            Soldier->IsIncapacitated() ||
            Soldier->GetCombatFaction() !=
                EBHCombatFaction::Friendly)
        {
            continue;
        }

        if (FVector::DistSquared2D(
                Soldier->GetActorLocation(),
                OperationCenter
            ) <= SecureRadiusSquared)
        {
            return true;
        }
    }

    return false;
}

bool ABHOpenWorldOperationDirector::
    HasLivingDefenderInSecureArea() const
{
    if (IsPlayerInsideSecureArea())
    {
        return true;
    }

    UWorld* World = GetWorld();

    if (!IsValid(World))
    {
        return false;
    }

    const float SecureRadiusSquared = FMath::Square(
        FMath::Max(100.0f, ObjectiveSecureRadius)
    );

    for (TActorIterator<ABHEnemySoldier> It(World); It; ++It)
    {
        const ABHEnemySoldier* Soldier = *It;

        if (!IsValid(Soldier) ||
            !Soldier->IsOperationGarrisonActive() ||
            Soldier->IsDead() ||
            Soldier->IsIncapacitated() ||
            Soldier->IsOutOfAmmunition() ||
            Soldier->GetCombatFaction() !=
                EBHCombatFaction::Friendly)
        {
            continue;
        }

        if (FVector::DistSquared2D(
                Soldier->GetActorLocation(),
                OperationCenter
            ) <= SecureRadiusSquared)
        {
            return true;
        }
    }

    return false;
}

void ABHOpenWorldOperationDirector::EndPlay(
    const EEndPlayReason::Type EndPlayReason
)
{
    if (HasAuthority())
    {
        if (EndPlayReason == EEndPlayReason::Destroyed)
        {
            RestoreRouteGuards();
        }
        DestroyTrackedUnits();
        DestroyOperationPatrolPoints();
        DestroyRaidSabotageTarget();
    }
    Super::EndPlay(EndPlayReason);
}

bool ABHOpenWorldOperationDirector::HasLivingEnemies() const
{
    return GetLivingEnemyCount() > 0;
}

int32 ABHOpenWorldOperationDirector::GetLivingEnemyCount() const
{
    int32 LivingEnemyCount = 0;

    for (const ABHEnemySoldier* Enemy : TrackedEnemies)
    {
        if (IsValid(Enemy) &&
            !Enemy->IsDead())
        {
            ++LivingEnemyCount;
        }
    }

    return LivingEnemyCount;
}

int32 ABHOpenWorldOperationDirector::GetLivingAllyCount() const
{
    int32 LivingAllyCount = 0;

    for (const ABHEnemySoldier* Ally : TrackedAllies)
    {
        if (IsValid(Ally) &&
            !Ally->IsDead() &&
            !Ally->IsIncapacitated() &&
            (bReturningToStaging || Ally->HasCombatAmmunition()))
        {
            ++LivingAllyCount;
        }
    }

    return LivingAllyCount;
}

int32 ABHOpenWorldOperationDirector::
    GetSecondsUntilNextWave() const
{
    const UWorld* World = GetWorld();

    if (!bWaitingForWave || !IsValid(World))
    {
        return 0;
    }

    return FMath::Max(
        0,
        FMath::CeilToInt(
            NextWaveTime - World->GetTimeSeconds()
        )
    );
}

TArray<ABHPatrolPoint*>
ABHOpenWorldOperationDirector::BuildPatrolPointAssignment(
    int32 UnitIndex
) const
{
    TArray<ABHPatrolPoint*> Assignment;
    const int32 PointCount = OperationPatrolPoints.Num();

    if (PointCount <= 0)
    {
        return Assignment;
    }

    Assignment.Reserve(PointCount);
    const int32 StartIndex =
        FMath::Abs(UnitIndex) % PointCount;

    for (int32 Offset = 0; Offset < PointCount; ++Offset)
    {
        ABHPatrolPoint* PatrolPoint =
            OperationPatrolPoints[
                (StartIndex + Offset) % PointCount
            ];

        if (IsValid(PatrolPoint))
        {
            Assignment.Add(PatrolPoint);
        }
    }

    return Assignment;
}

FTransform ABHOpenWorldOperationDirector::BuildSpawnTransform(
    int32 EnemyIndex,
    int32 AttemptIndex
) const
{
    if (IsPassAssault())
    {
        const FVector Offset = ABHFirstLightPass::EnemyOffset(CurrentWave, EnemyIndex, AttemptIndex);
        return FTransform(FRotator(0, 90, 0), OperationCenter + Offset);
    }
    if (bDepotAssault)
    {
        const FVector Offset = ABHFirstLightDepot::EnemyOffset(CurrentWave, EnemyIndex, AttemptIndex);
        return FTransform(FRotator(0, 90, 0), OperationCenter + Offset);
    }
    if (bDefendingCapturedDepot)
    {
        const FVector Offset = ABHFirstLightDepot::CounterattackOffset(CurrentWave, EnemyIndex, AttemptIndex);
        return FTransform(FRotator(0, Offset.Y > 0 ? -90 : 90, 0), OperationCenter + Offset);
    }
    if (bDefendingCapturedBridge)
    {
        const FVector Offset = ABHFirstLightBridge::CounterattackOffset(CurrentWave, EnemyIndex, AttemptIndex);
        return FTransform(FRotator(0, 180, 0), OperationCenter + Offset);
    }
    if (bBridgeAssault)
    {
        const FVector Location = OperationCenter + ABHFirstLightBridge::EnemyOffset(CurrentWave, EnemyIndex, AttemptIndex);
        return FTransform(FRotator::ZeroRotator, Location);
    }
    if (bDefendingCapturedCompound || (CurrentWave > 1 && StagingShelter.IsValid()))
    {
        // Attack A's reaction waves alternate between the two original approaches.
        const int32 Approach = bDefendingCapturedCompound ? CurrentWave : (CurrentWave % 2 == 0 ? 1 : 2);
        const FVector Location = OperationCenter + BHCounterattack::SpawnOffset(Approach, EnemyIndex, AttemptIndex);
        return FTransform((OperationCenter - Location).GetSafeNormal2D().Rotation(), Location);
    }

    const int32 Count =
        OperationType == EBHWarPriorityType::Defend
            ? EffectiveDefenseEnemiesPerWave
            : CurrentWave <= 1
                ? EffectiveAttackEnemyCount
                : EffectiveAttackReinforcementsPerWave;
    FTransform SpawnTransform;

    const bool bUseAuthoredAttackAFormation =
        UsesCompoundAttack() && CurrentWave <= 1;

    if (bUseAuthoredAttackAFormation)
    {
        // Attack A is an authored checkpoint assault. Keep the initial
        // garrison close to the site on clear ground outside the two authored
        // cover blocks.
        static const FVector AuthoredOffsets[] = {
            FVector(-200.0f, -650.0f, 95.0f),
            FVector(0.0f, -650.0f, 95.0f),
            FVector(200.0f, -650.0f, 95.0f),
            FVector(-200.0f, 650.0f, 95.0f),
            FVector(200.0f, 650.0f, 95.0f)
        };
        const FVector Offset =
            AuthoredOffsets[EnemyIndex % UE_ARRAY_COUNT(AuthoredOffsets)];
        const FVector SpawnLocation = OperationCenter + Offset;
        SpawnTransform = FTransform(
            (OperationCenter - SpawnLocation).Rotation(),
            SpawnLocation
        );
    }
    else if (IsValid(SectorAnchor))
    {
        SpawnTransform = SectorAnchor->BuildEnemySpawnTransform(
            EnemyIndex,
            Count,
            CurrentWave
        );
    }
    else
    {
        const float Angle =
            (360.0f / FMath::Max(1, Count)) * EnemyIndex +
            (CurrentWave * 47.0f);
        const FVector Direction(
            FMath::Cos(FMath::DegreesToRadians(Angle)),
            FMath::Sin(FMath::DegreesToRadians(Angle)),
            0.0f
        );

        SpawnTransform = FTransform(
            (-Direction).Rotation(),
            OperationCenter + (Direction * EffectiveSpawnRadius)
        );
    }

    const bool bAttackAOperationSite = UsesCompoundAttack();
    if (CurrentWave > 1 || bAttackAOperationSite)
    {
        const FVector ReinforcementOffset =
            SpawnTransform.GetLocation() - OperationCenter;
        const float ReinforcementDistance =
            ReinforcementOffset.Size2D();
        constexpr float MaximumOperationSpawnDistance = 2200.0f;
        if (ReinforcementDistance > MaximumOperationSpawnDistance)
        {
            const FVector CloseSpawnLocation =
                OperationCenter +
                ReinforcementOffset.GetSafeNormal2D() *
                    MaximumOperationSpawnDistance;
            SpawnTransform.SetLocation(CloseSpawnLocation);
            SpawnTransform.SetRotation(
                (OperationCenter - CloseSpawnLocation)
                    .Rotation()
                    .Quaternion()
            );
        }
    }

    const int32 SafeAttemptIndex =
        FMath::Max(0, AttemptIndex);

    if (SafeAttemptIndex > 0)
    {
        FVector SpawnOffset =
            SpawnTransform.GetLocation() - OperationCenter;
        float SpawnDistance = SpawnOffset.Size2D();

        if (SpawnDistance <= KINDA_SMALL_NUMBER)
        {
            SpawnOffset = FVector::ForwardVector;
        SpawnDistance = FMath::Max(500.0f, EffectiveSpawnRadius);
        }

        const int32 AttemptPair =
            (SafeAttemptIndex + 1) / 2;
        const float AttemptSign =
            (SafeAttemptIndex % 2) == 1
                ? 1.0f
                : -1.0f;
        const FVector AlternateDirection =
            SpawnOffset.GetSafeNormal2D().RotateAngleAxis(
                AttemptSign *
                    AlternateSpawnAngleStep *
                    AttemptPair,
                FVector::UpVector
            );
        const float AlternateDistance = FMath::Max(
            500.0f,
            SpawnDistance +
                (
                    AttemptSign *
                    AlternateSpawnRadiusStep *
                    AttemptPair
                )
        );
        const FVector AlternateLocation =
            OperationCenter +
            (AlternateDirection * AlternateDistance);
        SpawnTransform.SetLocation(AlternateLocation);
        SpawnTransform.SetRotation(
            (OperationCenter - AlternateLocation)
                .Rotation()
                .Quaternion()
        );
    }

    UNavigationSystemV1* NavigationSystem =
        FNavigationSystem::GetCurrent<UNavigationSystemV1>(
            GetWorld()
        );
    FNavLocation ProjectedLocation;

    if (bAttackAOperationSite)
    {
        const FVector FinalOffset =
            SpawnTransform.GetLocation() - OperationCenter;
        if (FinalOffset.Size2D() > 2200.0f)
        {
            const FVector FinalLocation =
                OperationCenter +
                FinalOffset.GetSafeNormal2D() * 2200.0f;
            SpawnTransform.SetLocation(FinalLocation);
            SpawnTransform.SetRotation(
                (OperationCenter - FinalLocation)
                    .Rotation()
                    .Quaternion()
            );
        }
    }

    const FVector RequestedSpawnLocation = SpawnTransform.GetLocation();
    if (!bUseAuthoredAttackAFormation &&
        IsValid(NavigationSystem) &&
        NavigationSystem->ProjectPointToNavigation(
            RequestedSpawnLocation,
            ProjectedLocation,
            FVector(3000.0f, 3000.0f, 20000.0f)) &&
        FVector::DistSquared2D(
            RequestedSpawnLocation,
            ProjectedLocation.Location
        ) <= FMath::Square(1000.0f))
    {
        SpawnTransform.SetLocation(ProjectedLocation.Location);
        const FVector FacingDirection =
            (OperationCenter - ProjectedLocation.Location)
                .GetSafeNormal2D();

        if (!FacingDirection.IsNearlyZero())
        {
            SpawnTransform.SetRotation(
                FacingDirection.Rotation().Quaternion()
            );
        }
    }

    return SpawnTransform;
}

FTransform
ABHOpenWorldOperationDirector::BuildFriendlySpawnTransform(
    int32 FriendlyIndex,
    int32 AttemptIndex
) const
{
    // The generic formation behind the player would be inside the
    // warehouse. Use the sheltered loading apron at the bay doors.
    if (bDefendingCapturedDepot)
    {
        static const FVector Bays[] = {
            {-465, -225, 65}, {465, -225, 65}, {-675, -80, 65},
            {675, -80, 65}, {-300, 80, 65}, {340, 80, 65}
        };
        const FVector Offset = Bays[(FriendlyIndex + AttemptIndex) % UE_ARRAY_COUNT(Bays)];
        return FTransform(FRotator(0, 90, 0), OperationCenter + Offset);
    }
    FVector InsertionDirection = IsValid(PlayerCharacter)
        ? (PlayerCharacter->GetActorLocation() - OperationCenter).GetSafeNormal2D()
        : FVector::ForwardVector;
    if (InsertionDirection.IsNearlyZero())
    {
        InsertionDirection = FVector::ForwardVector;
    }
    const FVector SideDirection(-InsertionDirection.Y, InsertionDirection.X, 0.0f);
    const float SideOffset =
        (FriendlyIndex - ((EffectiveFriendlySupportCount - 1) * 0.5f)) * 350.0f;
    const FVector SquadLocation = IsValid(PlayerCharacter)
        ? PlayerCharacter->GetActorLocation()
        : OperationCenter;
    FVector SpawnLocation =
        SquadLocation + InsertionDirection * 500.0f + SideDirection * SideOffset;

    const bool bUseAuthoredAttackAFormation =
        UsesCompoundAttack() &&
        FParse::Param(
            FCommandLine::Get(),
            TEXT("BHTestBeginCommittedOperation")
        );
    if (bUseAuthoredAttackAFormation)
    {
        // The active-operation fixture starts before the player has traveled
        // to the authored site. Keep support with the checkpoint formation
        // instead of spawning it at the map origin.
        SpawnLocation = OperationCenter +
            FVector((FriendlyIndex - 0.5f) * 700.0f, 0.0f, 95.0f);
    }

    const int32 SafeAttemptIndex =
        FMath::Max(0, AttemptIndex);

    if (SafeAttemptIndex > 0)
    {
        const int32 AttemptPair =
            (SafeAttemptIndex + 1) / 2;
        const float AttemptSign =
            (SafeAttemptIndex % 2) == 1
                ? 1.0f
                : -1.0f;
        SpawnLocation +=
            SideDirection *
            AttemptSign *
            AlternateSpawnRadiusStep *
            AttemptPair;
        SpawnLocation -=
            InsertionDirection *
            AlternateSpawnRadiusStep *
            (SafeAttemptIndex % 3);
    }

    UNavigationSystemV1* NavigationSystem =
        FNavigationSystem::GetCurrent<UNavigationSystemV1>(
            GetWorld()
        );
    FNavLocation ProjectedLocation;

    // The bridge nav tiles can be building during insertion. A broad
    // projection must never place the squad on the disconnected compound.
    const FVector ProjectionExtent = UsesFirstLightSite()
        ? FVector(100, 100, 170) : FVector(3000, 3000, 20000);
    if (!bUseAuthoredAttackAFormation &&
        IsValid(NavigationSystem) &&
        NavigationSystem->ProjectPointToNavigation(
            SpawnLocation,
            ProjectedLocation,
            ProjectionExtent))
    {
        SpawnLocation = ProjectedLocation.Location;
    }

    return FTransform(
        (OperationCenter - SpawnLocation).Rotation(),
        SpawnLocation
    );
}












