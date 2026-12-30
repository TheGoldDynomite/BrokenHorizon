#if WITH_DEV_AUTOMATION_TESTS

#include "BHCharacter.h"
#include "BHDoor.h"
#include "BHEnemyAIController.h"
#include "BHEnemySoldier.h"
#include "BHHealthComponent.h"
#include "BHHitMarkerWidget.h"
#include "BHInjuryComponent.h"
#include "BHInteractionPromptWidget.h"
#include "BHMissionData.h"
#include "BHMissionCompleteWidget.h"
#include "BHOpenWorldOperationDirector.h"
#include "BHRifle.h"
#include "BHSaveSubsystem.h"
#include "BHWarGameState.h"
#include "BHWarMapWidget.h"
#include "BHWarSubsystem.h"
#include "BHWeaponComponent.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/CapsuleComponent.h"
#include "Components/TextBlock.h"
#include "Containers/Ticker.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "HighResScreenshot.h"
#include "Input/Events.h"
#include "InputKeyEventArgs.h"
#include "Misc/CommandLine.h"
#include "Misc/Guid.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

namespace
{
bool IsIsolatedDeploymentRun(UWorld* World, FString& UserDir)
{
    const TCHAR* Args = FCommandLine::Get();
    FString Suffix;
    FGuid RunID;
    if (!IsValid(World) || World->WorldType != EWorldType::Game || World->GetNetMode() != NM_Standalone ||
        World->GetOutermost()->GetName() != TEXT("/Game/BrokenHorizon/Maps/L_FirstLight_Graybox") ||
        !FParse::Param(Args, TEXT("game")) || !FParse::Param(Args, TEXT("unattended")) ||
        !FParse::Param(Args, TEXT("RenderOffscreen")) || FParse::Param(Args, TEXT("NullRHI")) ||
        !FParse::Value(Args, TEXT("UserDir="), UserDir) || FPaths::IsRelative(UserDir) ||
        !FParse::Value(Args, TEXT("BHTestSaveSlotSuffix="), Suffix) ||
        !Suffix.StartsWith(TEXT("Deployment_")) ||
        !FGuid::ParseExact(Suffix.RightChop(11), EGuidFormats::Digits, RunID) || !RunID.IsValid())
    {
        return false;
    }

    // Reject any other BHTest options, including the forced-operation and rendered-review fixtures.
    FString Token;
    const TCHAR* Cursor = Args;
    while (FParse::Token(Cursor, Token, false))
    {
        if ((Token.StartsWith(TEXT("-BHTest")) || Token.StartsWith(TEXT("/BHTest")) ||
            Token.StartsWith(TEXT("BHTest"))) && Token != TEXT("-BHTestSaveSlotSuffix=") + Suffix)
        {
            return false;
        }
    }
    FPaths::NormalizeDirectoryName(UserDir);
    const FString Expected = FPaths::ConvertRelativePathToFull(
        FPaths::Combine(FPaths::ProjectDir(), TEXT("Saved/TestUsers"), Suffix));
    return FPaths::IsSamePath(UserDir, Expected) &&
        FPaths::IsUnderDirectory(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()), Expected) &&
        !FPaths::FileExists(UserDir / TEXT("Deployment.png")) && !FPaths::FileExists(UserDir / TEXT("Combat.png")) &&
        !FPaths::FileExists(UserDir / TEXT("Access.png")) && !FPaths::FileExists(UserDir / TEXT("Locked.png")) &&
        !FPaths::FileExists(UserDir / TEXT("Door.png")) && !FPaths::FileExists(UserDir / TEXT("Engagement.png")) &&
        !FPaths::FileExists(UserDir / TEXT("Assault.png")) && !FPaths::FileExists(UserDir / TEXT("Securing.png")) &&
        !FPaths::FileExists(UserDir / TEXT("Return.png")) && !FPaths::FileExists(UserDir / TEXT("Debrief.png")) &&
        !FPaths::FileExists(UserDir / TEXT("Restored.png"));
}

struct FAttackDeploymentProbe
{
    enum class EStep
    {
        Ready, Map, MapCapture, Deploy, Sidestep, Move, Fire, Combat, CombatCapture,
        Align, Approach, Stop, Interact, Pickup, AccessCapture,
        BackOut, ClearAdmin, AlongAdmin, ReturnToRoad, DoorApproach, CenterDoor, LockedPrompt, LockedCapture,
        UseDoor, OpenDoor, DoorCapture, Crossing, Compound, Engage, ConfirmCasualty, EngagementCapture,
        Assault, AssaultCapture, Reinforcements, Secure, ReturnHUD, ReturnCapture, ReturnWalk, DebriefCapture,
        ReloadDebrief, RestoredCapture
    };
    EStep Step = EStep::Ready;
    TWeakObjectPtr<UWorld> World;
    TWeakObjectPtr<ABHCharacter> Player;
    TWeakObjectPtr<APlayerController> Controller;
    TWeakObjectPtr<ABHOpenWorldOperationDirector> Director;
    FString UserDir;
    FName OperationID;
    FVector StartLocation;
    double StartDistance = 0.0;
    int32 InitialAmmo = 0;
    int32 InitialHostiles = 0;
    double ActivatedAt = 0;
    double StepStarted = 0;
    const bool bBreach = FParse::Param(FCommandLine::Get(), TEXT("BHAttackBreach"));
    const bool bAssault = bBreach && FParse::Param(FCommandLine::Get(), TEXT("BHCompoundAssault"));
    const bool bDebrief = bAssault && FParse::Param(FCommandLine::Get(), TEXT("BHCompoundDebrief"));
    const double Deadline = FPlatformTime::Seconds() + (bDebrief ? 225.0 : bAssault ? 120.0 : bBreach ? 90.0 : 60.0);
    TWeakObjectPtr<ABHDoor> Door;
    double ClosedYaw = 0.0;
    FVector DoorHinge;
    FBox ClosedDoorBounds = FBox(ForceInit);
    FKey Nudge;
    TWeakObjectPtr<UBHHitMarkerWidget> HitMarker;
    TWeakObjectPtr<ABHEnemySoldier> Target;
    TWeakObjectPtr<ABHEnemySoldier> HitSoldier;
    float PriorHealth = 0.0f;
    int32 PriorAmmo = 0;
    bool bFiring = false;
    bool bMarkerVisible = false;
    struct FSquadMember
    {
        TWeakObjectPtr<ABHEnemySoldier> Soldier;
        FVector Previous;
        bool bCrossed = false;
        bool bInside = false;
    };
    TArray<FSquadMember> Squad;
    TArray<TWeakObjectPtr<ABHEnemySoldier>> TutorialGuards;
    double NextSquadLog = 0.0;
    double NextWaveLog = 0.0;
    double ReinforcementsAt = -1.0;
    double ReloadAt = -10.0;
    double LastAidAt = -10.0;
    FKey ActionKey;
    int32 FlankStep = 0;
    double FlankSide = 0.0;
    double CenterUntil = 0.0;
    bool bAdvancing = false;
    bool bWaveCleared = false;
    bool bWaveTwoCleared = false;
    bool bSawWaveThree = false;
    int32 ExpectedHostiles = 0;
    double HoldStarted = -1.0;
    double LastProgress = 0.0;
    bool bSecureCapture = false;
    TArray<FVector> Waypoints;
    int32 Waypoint = 0;
    TWeakObjectPtr<UGameInstance> ReloadGame;
    FBHCampaignProgressionState Victory;
    int32 VictoryTurn = 0;
    FString VictoryMessage;
    double RestoredAt = 0.0;

    bool Finish(bool bPassed, const TCHAR* Detail) const
    {
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_ATTACK_DEPLOYMENT result=%s detail=%s operation=%s step=%d"),
            bPassed ? TEXT("success") : TEXT("failure"), Detail, *OperationID.ToString(), static_cast<int32>(Step));
        FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1);
        return false;
    }

    bool MapFocused() const
    {
        TArray<UUserWidget*> Maps;
        UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World.Get(), Maps, UBHWarMapWidget::StaticClass(), true);
        return Maps.Num() == 1 && Maps[0]->GetOwningPlayer() == Controller.Get() && Maps[0]->HasKeyboardFocus();
    }

    void Input(const FKey& Key, EInputEvent Event) const
    {
        Controller->InputKey(FInputKeyEventArgs::CreateSimulated(Key, Event, Event == IE_Pressed ? 1.f : 0.f,
            -1, FInputDeviceId::CreateFromInternalId(0), false, World->GetGameViewport()->Viewport));
    }

    void LogFriendlies(const TCHAR* Stage) const
    {
        for (TActorIterator<ABHEnemySoldier> It(World.Get()); It; ++It)
        {
            if (It->GetCombatFaction() == EBHCombatFaction::Friendly)
            {
                UE_LOG(LogTemp, Display, TEXT("BH_TEST_ATTACK_DEPLOYMENT phase=friendly stage=%s actor=%s position=%s alive=%d"),
                    Stage, *It->GetName(), *It->GetActorLocation().ToCompactString(), !It->IsDead());
            }
        }
    }

    bool CheckTutorialGuards(const TCHAR* Stage, int32 ExpectedActiveHostiles = INDEX_NONE)
    {
        const bool bBeforeDeployment = OperationID.IsNone();
        int32 ActiveHostiles = 0;
        TArray<ABHEnemySoldier*> Friendlies;
        for (TActorIterator<ABHEnemySoldier> It(World.Get()); It; ++It)
        {
            if (bBeforeDeployment && It->GetObjectiveIdToCompleteOnDeath() == BHObjectiveIds::EliminateGuard)
            {
                TutorialGuards.Add(*It);
            }
            if (It->IsDead() || !It->IsOperationGarrisonActive()) { continue; }
            if (It->GetCombatFaction() == EBHCombatFaction::Friendly)
            {
                Friendlies.Add(*It);
            }
            else
            {
                ++ActiveHostiles;
                if (ExpectedActiveHostiles != INDEX_NONE)
                {
                    UE_LOG(LogTemp, Display, TEXT("BH_TEST_ATTACK_DEPLOYMENT phase=active_hostile actor=%s objective=%s position=%s"),
                        *It->GetName(), *It->GetObjectiveIdToCompleteOnDeath().ToString(), *It->GetActorLocation().ToCompactString());
                }
            }
        }
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_ATTACK_DEPLOYMENT phase=guards stage=%s count=%d active_hostiles=%d expected=%d"),
            Stage, TutorialGuards.Num(), ActiveHostiles, ExpectedActiveHostiles);
        bool bValid = true;
        for (const auto& GuardRef : TutorialGuards)
        {
            const auto* Guard = GuardRef.Get();
            if (!Guard) { return Finish(false, TEXT("original_tutorial_guard_lost")); }
            const bool bTargetable = Friendlies.ContainsByPredicate(
                [Guard](const ABHEnemySoldier* Ally) { return Ally->IsHostileTo(Guard); });
            const FString Tags = FString::JoinBy(Guard->Tags, TEXT(","), [](FName Tag) { return Tag.ToString(); });
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_ATTACK_DEPLOYMENT phase=guard stage=%s actor=%s tags=[%s] active=%d alive=%d hidden=%d collision=%d damageable=%d targetable=%d"),
                Stage, *Guard->GetName(), *Tags, Guard->IsOperationGarrisonActive(), !Guard->IsDead(), Guard->IsHidden(),
                Guard->GetActorEnableCollision(), Guard->CanBeDamaged(), bTargetable);
            bValid &= !Guard->IsDead() && (bBeforeDeployment || (!Guard->IsOperationGarrisonActive() &&
                Guard->IsHidden() && !Guard->GetActorEnableCollision() && !Guard->CanBeDamaged() && !bTargetable));
        }
        if (TutorialGuards.Num() != 3) { return Finish(false, TEXT("expected_three_tutorial_guards")); }
        if (!bValid) { return Finish(false, TEXT("tutorial_guard_state_invalid")); }
        if (ExpectedActiveHostiles != INDEX_NONE && ActiveHostiles != ExpectedActiveHostiles)
        {
            return Finish(false, TEXT("active_hostile_count_mismatch"));
        }
        return true;
    }

    bool TrackSquad(double Now)
    {
        if (!Door.IsValid()) { return Finish(false, TEXT("security_door_lost")); }
        const bool bOpen = Door->IsOpen() && Door->IsUnlocked();
        // Require a grounded exit sample before the next soldier enters, regardless of roster order.
        bool bOccupied = Squad.ContainsByPredicate([](const FSquadMember& Member)
        {
            return Member.bCrossed && !Member.bInside;
        });
        for (FSquadMember& Member : Squad)
        {
            ABHEnemySoldier* Soldier = Member.Soldier.Get();
            if (!Soldier || Soldier->GetCombatFaction() != EBHCombatFaction::Friendly)
            {
                return Finish(false, TEXT("original_squad_member_lost"));
            }
            const FVector Here = Soldier->GetActorLocation();
            const auto* Move = Soldier->GetCharacterMovement();
            const bool bGrounded = IsValid(Move) && Move->IsMovingOnGround() && Move->CurrentFloor.IsWalkableFloor();
            const bool bAlive = !Soldier->IsDead() && !Soldier->IsIncapacitated();
            const FVector& Prev = Member.Previous;
            const double Travel = FVector::Distance(Prev, Here);
            const bool bWasInside = Member.bInside;
            // Interpolate the capsule centre at the door plane, not at the next ticker sample.
            if (!Member.bInside && Prev.X < DoorHinge.X && Here.X >= DoorHinge.X)
            {
                const FVector AtDoor = FMath::Lerp(Prev, Here, (DoorHinge.X - Prev.X) / (Here.X - Prev.X));
                const double Y = AtDoor.Y;
                const UCapsuleComponent* Capsule = Soldier->GetCapsuleComponent();
                const double Radius = IsValid(Capsule) ? Capsule->GetScaledCapsuleRadius() : 0.0;
                Member.bCrossed = !bOccupied && bOpen && bAlive && Travel <= 75.0 && Radius > 0.0 &&
                    Y - Radius >= ClosedDoorBounds.Min.Y && Y + Radius <= ClosedDoorBounds.Max.Y &&
                    AtDoor.Z >= ClosedDoorBounds.Min.Z && AtDoor.Z <= ClosedDoorBounds.Max.Z;
                UE_LOG(LogTemp, Display, TEXT("BH_TEST_ATTACK_DEPLOYMENT phase=squad_crossing actor=%s y=%.2f open=%d travel_cm=%.1f offset_cm=%.2f radius_cm=%.2f occupied=%d valid=%d"),
                    *Soldier->GetName(), Y, bOpen, Travel, Y - ClosedDoorBounds.GetCenter().Y, Radius, bOccupied, Member.bCrossed);
                if (bOccupied) { return Finish(false, TEXT("overlapping_squad_crossing")); }
                if (!Member.bCrossed) { return Finish(false, TEXT("invalid_squad_crossing")); }
                bOccupied = true;
            }
            if (!Member.bInside && Member.bCrossed)
            {
                if (Here.X < DoorHinge.X || Travel > 75.0) { Member.bCrossed = false; }
                else if (Here.X >= DoorHinge.X + 200.0 && bAlive && bGrounded)
                {
                    Member.bInside = true;
                }
            }
            const bool bEntered = !bWasInside && Member.bInside;
            if (Now >= NextSquadLog || (!Member.bInside && !bAlive) || bEntered)
            {
                const auto* AI = Cast<ABHEnemyAIController>(Soldier->GetController());
                UE_LOG(LogTemp, Display, TEXT("BH_TEST_ATTACK_DEPLOYMENT phase=squad actor=%s event=%s x=%.1f y=%.1f z=%.1f state=%s speed=%.1f alive=%d grounded=%d crossed=%d inside=%d"),
                    *Soldier->GetName(), bEntered ? TEXT("inside") : TEXT("sample"), Here.X, Here.Y, Here.Z,
                    AI ? *UEnum::GetValueAsString(AI->GetCurrentState()) : TEXT("none"),
                    Soldier->GetVelocity().Size2D(), bAlive, bGrounded, Member.bCrossed, Member.bInside);
            }
            if (!Member.bInside && !bAlive) { return Finish(false, TEXT("squad_casualty_before_passage")); }
            if (bDebrief && !bAlive) { return Finish(false, TEXT("support_lost_before_debrief")); }
            Member.Previous = Here;
        }
        if (Now >= NextSquadLog) { NextSquadLog = Now + 1.0; }
        return true;
    }

    bool SquadBlocksShot(const FVector& Eye, const FVector& Destination, const ABHRifle* Rifle) const
    {
        if (!IsValid(Rifle)) { return true; }
        const FVector Direction = (Destination - Eye).GetSafeNormal2D();
        const FVector Muzzle = Rifle->GetPresentationMuzzleTransform().GetLocation();
        const double Range = FVector::Dist2D(Eye, Destination);
        for (const FSquadMember& Member : Squad)
        {
            const auto* Ally = Member.Soldier.Get();
            if (!Ally || !IsValid(Ally->GetCapsuleComponent())) { return true; }
            // Check the camera trace and the rifle's parallel muzzle obstruction trace.
            // Leave room for movement between samples, weapon offset and shot spread.
            const double Radius = Ally->GetCapsuleComponent()->GetScaledCapsuleRadius() + 45.0;
            for (const double Lead : {0.0, 0.12})
            {
                const FVector Position = Ally->GetActorLocation() + Ally->GetVelocity() * Lead;
                const auto InPath = [&](const FVector& Origin, double Length)
                {
                    const double Along = FVector::DotProduct(Position - Origin, Direction);
                    return Along >= 0.0 && Along <= Length + Radius &&
                        FVector::Dist2D(Position, Origin + Direction * Along) <= Radius + 0.07 * Along;
                };
                if (InPath(Eye, Range) || InPath(Muzzle, Rifle->GetConfig().MuzzleObstructionCheckDistance))
                {
                    return true;
                }
            }
        }
        return false;
    }

    ABHEnemySoldier* VisibleGarrison(FRotator& Error, bool bReinforcements = false,
        ABHEnemySoldier** Remaining = nullptr) const
    {
        FVector Eye;
        FRotator View;
        Controller->GetPlayerViewPoint(Eye, View);
        FCollisionQueryParams Query(SCENE_QUERY_STAT(BHDeploymentSight), true, Player.Get());
        const auto* Rifle = Player->GetWeaponComponent()->GetEquippedRifle();
        Query.AddIgnoredActor(Rifle);
        ABHEnemySoldier* Best = nullptr;
        double BestDistance = BIG_NUMBER;
        for (TActorIterator<ABHEnemySoldier> It(World.Get()); It; ++It)
        {
            ABHEnemySoldier* Soldier = *It;
            const bool bCandidate = bReinforcements ? Soldier->HasAnyFlags(RF_Transient) :
                Soldier->ActorHasTag(FName(TEXT("BH_Auto_AttackA_Garrison")));
            if (!bCandidate || Soldier->IsDead() ||
                !Soldier->IsHostileTo(Player.Get()) || !IsValid(Soldier->GetHealthComponent())) { continue; }
            if (Remaining) { *Remaining = Soldier; }
            if (bAssault && SquadBlocksShot(Eye, Soldier->GetActorLocation(), Rifle)) { continue; }
            for (const double Height : {30.0, 55.0, 0.0})
            {
                const FVector Aim = Soldier->GetActorLocation() + FVector(0, 0, Height) - Eye;
                FHitResult Hit;
                World->LineTraceSingleByChannel(Hit, Eye, Eye + Aim + Aim.GetSafeNormal() * 45.0, ECC_Visibility, Query);
                if (Hit.GetActor() != Soldier) { continue; }
                if (Soldier == Target.Get() || Aim.SizeSquared() < BestDistance)
                {
                    Error = (Aim.Rotation() - View).GetNormalized();
                    if (Soldier == Target.Get()) { return Soldier; }
                    BestDistance = Aim.SizeSquared();
                    Best = Soldier;
                }
                break;
            }
        }
        return Best;
    }

    void StopWalking()
    {
        if (bAdvancing) { Input(EKeys::W, IE_Released); bAdvancing = false; }
    }

    bool WalkToward(const FVector& Delta)
    {
        const FRotator View = Controller->GetControlRotation().GetNormalized();
        const double Yaw = FRotator::NormalizeAxis(Delta.Rotation().Yaw - View.Yaw);
        if (Delta.Size2D() < 35.0)
        {
            StopWalking();
            return true;
        }
        Controller->AddYawInput(0.4f * FMath::Clamp(Yaw, -12.0, 12.0));
        Controller->AddPitchInput(0.4f * FMath::Clamp(View.Pitch + 4.0, -8.0, 8.0));
        if (FMath::Abs(Yaw) > 6.0) { StopWalking(); }
        else if (!bAdvancing)
        {
            Input(EKeys::W, IE_Pressed);
            bAdvancing = true;
        }
        return false;
    }

    void WalkRoute(const FVector& Location)
    {
        if (Waypoints.IsValidIndex(Waypoint) && WalkToward(Waypoints[Waypoint] - Location)) { ++Waypoint; }
    }

    void BeginReinforcementSearch(const FVector& Location, double Now)
    {
        if (FMath::Abs(Location.Y) < 140.0)
        {
            FlankStep = 0;
            FlankSide = 0.0;
            CenterUntil = Now + 3.5;
        }
    }

    static double WestLane(double Side)
    {
        // The boat blocks the north turn at X=5050. The south turn clears the cover there.
        return Side > 0.0 ? 4580.0 : 5050.0;
    }

    bool HasVisibleDebrief(UWorld* InWorld, APlayerController* Owner) const
    {
        TArray<UUserWidget*> Widgets;
        UWidgetBlueprintLibrary::GetAllWidgetsOfClass(InWorld, Widgets, UBHMissionCompleteWidget::StaticClass(), true);
        if (Widgets.Num() != 1 || Widgets[0]->GetOwningPlayer() != Owner || !Widgets[0]->IsVisible()) { return false; }
        const auto* Body = Cast<UTextBlock>(Widgets[0]->GetWidgetFromName(TEXT("MissionCompleteText")));
        return IsValid(Body) && Body->IsVisible() && Body->GetText().ToString() == VictoryMessage;
    }

    bool PollRestoredDebrief()
    {
        if (!ReloadGame.IsValid()) { return Finish(false, TEXT("reload_game_instance_lost")); }
        UWorld* Loaded = ReloadGame->GetWorld();
        if (!IsValid(Loaded) || Loaded == World.Get() || !Loaded->HasBegunPlay()) { return true; }
        if (Loaded->GetGameInstance() != ReloadGame.Get() || Loaded->GetNetMode() != NM_Standalone ||
            Loaded->GetOutermost()->GetName() != TEXT("/Game/BrokenHorizon/Maps/L_FirstLight_Graybox"))
        {
            return Finish(false, TEXT("unexpected_reload_destination"));
        }
        APlayerController* PC = Loaded->GetFirstPlayerController();
        const auto* Pawn = IsValid(PC) ? Cast<ABHCharacter>(PC->GetPawn()) : nullptr;
        if (!IsValid(Pawn) || !Pawn->IsMissionComplete())
        {
            return FPlatformTime::Seconds() - StepStarted < 30.0 || Finish(false, TEXT("terminal_restore_timeout"));
        }
        if (RestoredAt == 0.0) { RestoredAt = FPlatformTime::Seconds(); }
        if (FPlatformTime::Seconds() - RestoredAt < 0.6) { return true; }

        const auto* War = ReloadGame->GetSubsystem<UBHWarSubsystem>();
        if (!IsValid(War)) { return Finish(false, TEXT("restored_war_missing")); }
        const auto Progress = War->GetCampaignProgression();
        const auto& Report = Progress.LastAfterAction;
        const bool bWar = !War->HasCommittedOperation() &&
            War->GetSectorState(FName(TEXT("KoronaCrossroads"))).Owner == EBHWarFaction::Friendly &&
            War->GetTurnNumber() == VictoryTurn && Report.bSucceeded && Report.OperationID == OperationID &&
            Report.SectorID == Victory.LastAfterAction.SectorID && Report.OperationType == Victory.LastAfterAction.OperationType &&
            Report.FriendlyCasualties == Victory.LastAfterAction.FriendlyCasualties &&
            Report.EnemyCasualties == Victory.LastAfterAction.EnemyCasualties && Report.EnemyRouted == Victory.LastAfterAction.EnemyRouted &&
            Progress.CampaignMerit == Victory.CampaignMerit && Progress.CompletedOperations == Victory.CompletedOperations &&
            Progress.SuccessfulOperations == Victory.SuccessfulOperations;
        const bool bMission = Pawn != Player.Get() && Pawn->IsRuntimeWarOperation() && !Pawn->IsMissionFailed() &&
            !Pawn->IsOperationDebriefAcknowledged() && Pawn->GetAssignedWarSectorID() == Report.SectorID &&
            Pawn->GetAssignedWarPriorityType() == Report.OperationType;
        const bool bMessage = Pawn->GetMissionCompleteMessage().ToString() == VictoryMessage;
        const bool bWidget = HasVisibleDebrief(Loaded, PC);
        int32 ActiveDirectors = 0;
        for (TActorIterator<ABHOpenWorldOperationDirector> It(Loaded); It; ++It)
        {
            if (It->IsOperationInProgress()) { ++ActiveDirectors; }
        }
        const bool bSuccess = bMission && bMessage && bWidget && bWar && ActiveDirectors == 0;
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_ATTACK_DEPLOYMENT phase=restored operation=%s success=%d same_game=1 new_world=1 mission=%d message=%d widget=%d war=%d turn=%d completed=%d successful=%d directors=%d"),
            *Report.OperationID.ToString(), bSuccess, bMission, bMessage, bWidget, bWar, War->GetTurnNumber(),
            Progress.CompletedOperations, Progress.SuccessfulOperations, ActiveDirectors);
        if (!bSuccess) { return Finish(false, TEXT("restored_debrief_mismatch")); }
        FScreenshotRequest::RequestScreenshot(UserDir / TEXT("Restored.png"), true, false);
        Step = EStep::RestoredCapture;
        return true;
    }

    bool VerifyDebrief(const FBHActiveOperationSnapshot& Snapshot)
    {
        StopWalking();
        const auto& State = Snapshot.OperationState;
        const auto* Game = World->GetGameInstance();
        const auto* War = Game ? Game->GetSubsystem<UBHWarSubsystem>() : nullptr;
        const auto* Save = Game ? Game->GetSubsystem<UBHSaveSubsystem>() : nullptr;
        if (!IsValid(War) || !IsValid(Save)) { return Finish(false, TEXT("missing_debrief_subsystems")); }
        Victory = War->GetCampaignProgression();
        VictoryTurn = War->GetTurnNumber();
        VictoryMessage = Player->GetMissionCompleteMessage().ToString();
        const auto& Report = Victory.LastAfterAction;
        const bool bWar = !War->HasCommittedOperation() &&
            War->GetSectorState(FName(TEXT("KoronaCrossroads"))).Owner == EBHWarFaction::Friendly &&
            Report.bSucceeded && Report.OperationID == OperationID &&
            Report.OperationType == EBHWarPriorityType::Attack && Report.SectorID == FName(TEXT("KoronaCrossroads")) &&
            Report.FriendlyCasualties == State.FriendlySupportCasualties && Report.EnemyCasualties == State.EnemyCasualties &&
            Report.EnemyRouted == State.EnemyRoutedCount;
        const bool bSaved = Save->HasValidSaveGame();
        const bool bMission = Player->IsMissionComplete() && !Player->IsMissionFailed() &&
            Player->GetMissionCompleteMessage().ToString().StartsWith(TEXT("STAGING SHELTER // SQUAD RETURNED 2 // LOSSES 0"));
        const double PlayerDistance = FVector::Dist2D(Player->GetActorLocation(), StartLocation);
        int32 Returned = 0;
        for (const auto& Member : Squad)
        {
            const auto* Ally = Member.Soldier.Get();
            if (!Ally) { return Finish(false, TEXT("debrief_ally_missing")); }
            const double Distance = FVector::Dist2D(Ally->GetActorLocation(), StartLocation);
            const auto* Move = Ally->GetCharacterMovement();
            const bool bOnFoot = !Ally->GetAttachParentActor() && IsValid(Move) && Move->IsMovingOnGround();
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_ATTACK_DEPLOYMENT phase=staged actor=%s distance_cm=%.1f on_foot=%d"),
                *Ally->GetName(), Distance, bOnFoot);
            if (!Ally->IsDead() && !Ally->IsIncapacitated() && bOnFoot && Distance <= 750.0) { ++Returned; }
        }
        const bool bWidget = HasVisibleDebrief(World.Get(), Controller.Get());
        const bool bSuccess = bWidget && bWar && bSaved && bMission && Snapshot.OperationID == OperationID &&
            State.OperationID == OperationID && State.CurrentWave == 3 && State.LivingEnemyCount == 0 && State.LivingAllyCount == 2 &&
            State.EnemyCasualties + State.EnemyRoutedCount == ExpectedHostiles && State.FriendlySupportCasualties == 0 &&
            Returned == 2 && !Player->GetAttachParentActor() && PlayerDistance <= 450.0;
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_ATTACK_DEPLOYMENT phase=debrief operation=%s success=%d mission=%d war=%d save=%d support=%d friendly_losses=%d casualties=%d routed=%d living=%d wave=%d player_cm=%.1f widget=%d expected=%d"),
            *Snapshot.OperationID.ToString(), bSuccess, bMission, bWar, bSaved, Returned, State.FriendlySupportCasualties,
            State.EnemyCasualties, State.EnemyRoutedCount, State.LivingEnemyCount, State.CurrentWave, PlayerDistance, bWidget, ExpectedHostiles);
        if (!bSuccess) { return Finish(false, TEXT("debrief_contract_failed")); }
        FScreenshotRequest::RequestScreenshot(UserDir / TEXT("Debrief.png"), true, false);
        Step = EStep::DebriefCapture;
        return true;
    }

    void FlankCover(const FVector& Location, const FVector& Hostile)
    {
        // Walk around the compound's cover boxes before turning up the outside lane.
        if (FlankSide == 0.0) { FlankSide = Hostile.Y < 0.0 ? -1.0 : 1.0; }
        const FVector Route[] = {
            FVector(WestLane(FlankSide), 0, 0), FVector(WestLane(FlankSide), FlankSide * 685, 0),
            FVector(6050, FlankSide * 685, 0), FVector(7130, FlankSide * 685, 0),
            FVector(7130, 0, 0), FVector(6000, 0, 0)
        };
        const FVector Delta = Route[FlankStep] - Location;
        const double Yaw = FRotator::NormalizeAxis(Delta.Rotation().Yaw - Controller->GetControlRotation().Yaw);
        const bool bArrived = Delta.Size2D() < 55.0;
        const bool bMove = !bArrived && FMath::Abs(Yaw) < 6.0;
        if (bMove != bAdvancing)
        {
            Input(EKeys::W, bMove ? IE_Pressed : IE_Released);
            bAdvancing = bMove;
        }
        if (bArrived)
        {
            FlankStep = (FlankStep + 1) % UE_ARRAY_COUNT(Route);
            if (FlankStep == 0) { FlankSide = 0.0; }
            return;
        }
        Controller->AddYawInput(0.4f * FMath::Clamp(Yaw, -12.0, 12.0));
    }

    void AimAndFire(ABHEnemySoldier* Visible, const FRotator& Error, const UBHWeaponComponent* Weapon)
    {
        const int32 Ammo = Weapon->GetMagazineAmmo();
        const bool bOnTarget = Visible && FMath::Abs(Error.Yaw) < 1.5 && FMath::Abs(Error.Pitch) < 1.5;
        if (bFiring && (!bOnTarget || Visible != Target.Get()))
        {
            Input(EKeys::LeftMouseButton, IE_Released);
            bFiring = false;
            return;
        }
        if (!Visible) { return; }
        // Use the controller's normal accumulated look input (legacy yaw +2.5, pitch -2.5).
        Controller->AddYawInput(0.4f * FMath::Clamp(Error.Yaw, -12.0, 12.0));
        Controller->AddPitchInput(-0.4f * FMath::Clamp(Error.Pitch, -12.0, 12.0));
        Target = Visible;
        PriorHealth = Visible->GetHealthComponent()->GetCurrentHealth();
        PriorAmmo = Ammo;
        if (bOnTarget && !bFiring)
        {
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_ATTACK_DEPLOYMENT phase=firing actor=%s position=%s range_m=%.2f health=%.1f ammo=%d rifle=%s"),
                *Visible->GetName(), *Visible->GetActorLocation().ToCompactString(),
                FVector::Distance(Player->GetActorLocation(), Visible->GetActorLocation()) / 100.0, PriorHealth, Ammo, *GetNameSafe(Weapon->GetEquippedRifle()));
            Input(EKeys::LeftMouseButton, IE_Pressed);
            bFiring = true;
        }
    }

    bool Poll(float)
    {
        if (FPlatformTime::Seconds() >= Deadline) { return Finish(false, TEXT("timeout")); }
        // The core ticker survives map travel. Never poll the old world or its pawns after LoadProgress.
        if (Step == EStep::ReloadDebrief) { return PollRestoredDebrief(); }
        if (Step == EStep::RestoredCapture)
        {
            if (FScreenshotRequest::IsScreenshotRequested() ||
                IFileManager::Get().FileSize(*(UserDir / TEXT("Restored.png"))) <= 0) { return true; }
            return Finish(true, TEXT("korona_attack_a_debrief"));
        }
        if (!World.IsValid() || !FSlateApplication::IsInitialized()) { return Finish(false, TEXT("world_or_slate_lost")); }
        APlayerController* PC = World->GetFirstPlayerController();
        ABHCharacter* Pawn = IsValid(PC) ? Cast<ABHCharacter>(PC->GetPawn()) : nullptr;
        const auto* Health = IsValid(Pawn) ? Pawn->GetHealthComponent() : nullptr;
        const auto* Movement = IsValid(Pawn) ? Pawn->GetCharacterMovement() : nullptr;
        const auto* Weapon = IsValid(Pawn) ? Pawn->GetWeaponComponent() : nullptr;
        if (!IsValid(Health) || !IsValid(Movement) || !IsValid(Weapon) || !PC->IsLocalController() ||
            Pawn->GetController() != PC || !World->GetGameViewport() || !World->GetGameViewport()->Viewport)
        {
            return Step == EStep::Ready || Finish(false, TEXT("missing_local_player"));
        }
        if (Step != EStep::Ready && (Controller.Get() != PC || Player.Get() != Pawn || Health->IsDead()))
        {
            return Finish(false, TEXT("player_changed_or_died"));
        }
        const double Now = World->GetTimeSeconds();
        const double Elapsed = Now - StepStarted;
        const bool bGrounded = Movement->IsMovingOnGround() && Movement->CurrentFloor.IsWalkableFloor();
        const bool bControls = Pawn->InputEnabled() && !PC->IsMoveInputIgnored() && !PC->IsLookInputIgnored();
        const bool bLocked = PC->IsMoveInputIgnored() && PC->IsLookInputIgnored();
        const FString MapImage = UserDir / TEXT("Deployment.png");
        const FString CombatImage = UserDir / TEXT("Combat.png");
        const FString AccessImage = UserDir / TEXT("Access.png");
        const FString LockedImage = UserDir / TEXT("Locked.png");
        const FString DoorImage = UserDir / TEXT("Door.png");
        const FString EngagementImage = UserDir / TEXT("Engagement.png");
        const FString AssaultImage = UserDir / TEXT("Assault.png");
        const FVector Location = Pawn->GetActorLocation();
        const FName CardID(TEXT("RedKeycard"));
        const FName PickupID(TEXT("FirstLightRedKeycard"));
        const double DistanceMeters = Director.IsValid() ? FVector::Dist2D(Location, Director->GetOperationCenter()) / 100.0 : 0.0;
        const auto LogPosition = [&](const TCHAR* Phase)
        {
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_ATTACK_DEPLOYMENT phase=%s x=%.1f y=%.1f z=%.1f grounded=%d"),
                Phase, Location.X, Location.Y, Location.Z, bGrounded);
        };
        const auto CaptureDone = [Elapsed](const FString& File)
        {
            return Elapsed >= 0.2 && !FScreenshotRequest::IsScreenshotRequested() &&
                IFileManager::Get().FileSize(*File) > 0;
        };
        const FKeyEvent Enter(EKeys::Enter, FModifierKeysState(), 0u, false, 13, 13);
        if (Step == EStep::DebriefCapture)
        {
            if (FScreenshotRequest::IsScreenshotRequested() ||
                IFileManager::Get().FileSize(*(UserDir / TEXT("Debrief.png"))) <= 0) { return true; }
            ReloadGame = World->GetGameInstance();
            auto* Save = ReloadGame.IsValid() ? ReloadGame->GetSubsystem<UBHSaveSubsystem>() : nullptr;
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_ATTACK_DEPLOYMENT phase=reload_debrief operation=%s turn=%d completed=%d successful=%d"),
                *OperationID.ToString(), VictoryTurn, Victory.CompletedOperations, Victory.SuccessfulOperations);
            Step = EStep::ReloadDebrief;
            StepStarted = FPlatformTime::Seconds();
            return (IsValid(Save) && Save->LoadProgress()) || Finish(false, TEXT("terminal_load_rejected"));
        }
        if (Step == EStep::ReturnWalk)
        {
            const auto* GameState = World->GetGameState<ABHWarGameState>();
            if (!IsValid(GameState)) { return Finish(false, TEXT("missing_war_game_state")); }
            const auto Snapshot = GameState->GetActiveOperationSnapshot();
            if (Snapshot.Phase == EBHActiveOperationPhase::DebriefSuccess) { return VerifyDebrief(Snapshot); }
            if (Snapshot.Phase == EBHActiveOperationPhase::DebriefFailure) { return Finish(false, TEXT("mission_failed")); }
        }
        if (!OperationID.IsNone())
        {
            const auto State = Pawn->GetOpenWorldOperationState();
            if (!Director.IsValid() || !Director->IsOperationInProgress() || !Director->IsOperationActivated() ||
                !State.bOperationActivated || State.OperationID != OperationID || !bControls || Pawn->IsWarMapOpen())
            {
                return Finish(false, TEXT("operation_or_controls_lost"));
            }
        }
        if (!Squad.IsEmpty() && !TrackSquad(Now)) { return false; }
        switch (Step)
        {
        case EStep::Ready:
            if (Now < 1.0 || !bGrounded || !bControls || Weapon->GetMagazineAmmo() <= 0) { return true; }
            if (Pawn->IsWarMapOpen() || Pawn->IsRuntimeWarOperation()) { return Finish(false, TEXT("not_fresh")); }
            Player = Pawn;
            Controller = PC;
            Input(EKeys::M, IE_Pressed);
            Step = EStep::Map;
            break;
        case EStep::Map:
            if (Elapsed < 0.3) { return true; }
            Input(EKeys::M, IE_Released);
            if (!Pawn->IsWarMapOpen() || !bLocked || !MapFocused()) { return Finish(false, TEXT("map_not_focused_or_locked")); }
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_ATTACK_DEPLOYMENT phase=deployment map=1 focused=1 locked=1 ammo=%d"),
                Weapon->GetMagazineAmmo());
            FScreenshotRequest::RequestScreenshot(MapImage, true, false);
            Step = EStep::MapCapture;
            break;
        case EStep::MapCapture:
            if (!CaptureDone(MapImage)) { return true; }
            if (!MapFocused() || !bLocked || !Pawn->IsWarMapOpen()) { return Finish(false, TEXT("map_lost")); }
            if (bAssault && !CheckTutorialGuards(TEXT("before"))) { return false; }
            if (!FSlateApplication::Get().ProcessKeyDownEvent(Enter)) { return Finish(false, TEXT("enter_unhandled")); }
            Step = EStep::Deploy;
            break;
        case EStep::Deploy:
        {
            FSlateApplication::Get().ProcessKeyUpEvent(Enter);
            const auto State = Pawn->GetOpenWorldOperationState();
            const FName Sector = Pawn->GetAssignedWarSectorID();
            const auto Type = Pawn->GetAssignedWarPriorityType();
            int32 ActiveCount = 0;
            for (TActorIterator<ABHOpenWorldOperationDirector> It(World.Get()); It; ++It)
            {
                if (It->IsOperationInProgress() && It->IsOperationActivated())
                {
                    Director = *It;
                    ++ActiveCount;
                }
            }
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_ATTACK_DEPLOYMENT phase=activated sector=%s type=%d route=%s operation=%s directors=%d controls=%d grounded=%d hostiles=%d"),
                *Sector.ToString(), static_cast<int32>(Type), State.OperationVariationIndex == 0 ? TEXT("A") : TEXT("B"),
                *State.OperationID.ToString(), ActiveCount, bControls, bGrounded, State.LivingEnemyCount);
            if (!Pawn->IsRuntimeWarOperation() || Sector != FName(TEXT("KoronaCrossroads")) || Type != EBHWarPriorityType::Attack ||
                !State.bHasSnapshot || !State.bOperationActivated || State.OperationVariationIndex != 0 ||
                State.OperationID.IsNone() || ActiveCount != 1 || State.LivingEnemyCount <= 0)
            {
                return Finish(false, TEXT("expected_korona_attack_a"));
            }
            if (!bControls || !bGrounded || Pawn->IsWarMapOpen()) { return Finish(false, TEXT("controls_not_restored")); }
            OperationID = State.OperationID;
            InitialHostiles = State.LivingEnemyCount;
            if (bAssault && !CheckTutorialGuards(TEXT("deployed"), InitialHostiles)) { return false; }
            ActivatedAt = Now;
            StartLocation = Pawn->GetActorLocation();
            StartDistance = FVector::Dist2D(StartLocation, Director->GetOperationCenter());
            LogPosition(TEXT("spawn"));
            Input(EKeys::D, IE_Pressed);
            Step = EStep::Sidestep;
            break;
        }
        case EStep::Sidestep:
            // Walk along the open side of FL_RoadBarrier before lining up with the admin entrance.
            if (Location.Y < 210.0 && Elapsed < 3.0) { return true; }
            Input(EKeys::D, IE_Released);
            LogPosition(TEXT("lane"));
            if (Location.Y < 210.0 || !bGrounded) { return Finish(false, TEXT("lane_blocked")); }
            Input(EKeys::W, IE_Pressed);
            Step = EStep::Move;
            break;
        case EStep::Move:
        {
            if (Location.X < 1970.0 && Elapsed < 7.0) { return true; }
            Input(EKeys::W, IE_Released);
            LogPosition(TEXT("barrier"));
            const double Distance = FVector::Dist2D(Location, Director->GetOperationCenter());
            const double Displacement = FVector::Dist2D(StartLocation, Location);
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_ATTACK_DEPLOYMENT phase=movement displacement_cm=%.1f distance_m=%.2f grounded=%d controls=%d"),
                Displacement, Distance / 100.0, bGrounded, bControls);
            if (Location.X < 1970.0 || Distance >= 5000.0) { return Finish(false, TEXT("approach_blocked")); }
            if (!bGrounded || Displacement < 20.0 || StartDistance - Distance < 20.0)
            {
                return Finish(false, TEXT("no_grounded_movement"));
            }
            InitialAmmo = Weapon->GetMagazineAmmo();
            Input(EKeys::LeftMouseButton, IE_Pressed);
            Step = EStep::Fire;
            break;
        }
        case EStep::Fire:
            if (Elapsed < 0.15) { return true; }
            Input(EKeys::LeftMouseButton, IE_Released);
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_ATTACK_DEPLOYMENT phase=fire ammo_before=%d ammo_after=%d"),
                InitialAmmo, Weapon->GetMagazineAmmo());
            if (Weapon->GetMagazineAmmo() >= InitialAmmo) { return Finish(false, TEXT("no_shot")); }
            Step = EStep::Combat;
            break;
        case EStep::Combat:
            if (Now - ActivatedAt < 3.0 || FScreenshotRequest::IsScreenshotRequested()) { return true; }
            if (FVector::Dist2D(Pawn->GetActorLocation(), Director->GetOperationCenter()) >= 5000.0)
            {
                return Finish(false, TEXT("outside_capture_range"));
            }
            FScreenshotRequest::RequestScreenshot(CombatImage, true, false);
            Step = EStep::CombatCapture;
            break;
        case EStep::CombatCapture:
            if (!CaptureDone(CombatImage)) { return true; }
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_ATTACK_DEPLOYMENT phase=combat operation=%s controls=%d grounded=%d ammo=%d"),
                *OperationID.ToString(), bControls, bGrounded, Weapon->GetMagazineAmmo());
            Input(EKeys::A, IE_Pressed);
            Step = EStep::Align;
            break;
        case EStep::Align:
            if (Location.Y > 35.0 && Elapsed < 3.0) { return true; }
            Input(EKeys::A, IE_Released);
            LogPosition(TEXT("entrance"));
            if (Location.Y > 35.0 || !bGrounded) { return Finish(false, TEXT("entrance_blocked")); }
            Input(EKeys::W, IE_Pressed);
            Step = EStep::Approach;
            break;
        case EStep::Approach:
            if (Location.X < 2250.0 && Elapsed < 3.0) { return true; }
            Input(EKeys::W, IE_Released);
            LogPosition(TEXT("admin"));
            if (Location.X < 2250.0 || !bGrounded) { return Finish(false, TEXT("admin_blocked")); }
            Step = EStep::Stop;
            break;
        case EStep::Stop:
            if (Movement->Velocity.SizeSquared2D() > 1.0)
            {
                return Elapsed < 2.0 || Finish(false, TEXT("failed_to_stop"));
            }
            Step = EStep::Interact;
            break;
        case EStep::Interact:
            if (Elapsed < 0.25) { return true; }
            LogPosition(TEXT("interact"));
            if (!bGrounded || Movement->Velocity.SizeSquared2D() > 1.0) { return Finish(false, TEXT("not_at_rest")); }
            if (Pawn->HasKeycard(CardID) || Pawn->GetCollectedKeycardPersistenceIDs().Contains(PickupID))
            {
                return Finish(false, TEXT("keycard_already_owned"));
            }
            Input(EKeys::F, IE_Pressed);
            Step = EStep::Pickup;
            break;
        case EStep::Pickup:
            if (Elapsed < 0.15) { return true; }
            Input(EKeys::F, IE_Released);
            if (!Pawn->HasKeycard(CardID)) { return Finish(false, TEXT("keycard_not_collected")); }
            if (!Pawn->GetCollectedKeycardPersistenceIDs().Contains(PickupID))
            {
                return Finish(false, TEXT("keycard_persistence_missing"));
            }
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_ATTACK_DEPLOYMENT phase=access operation=%s keycard=%s pickup=%s"),
                *OperationID.ToString(), *CardID.ToString(), *PickupID.ToString());
            FScreenshotRequest::RequestScreenshot(AccessImage, true, false);
            Step = EStep::AccessCapture;
            break;
        case EStep::AccessCapture:
            if (!CaptureDone(AccessImage)) { return true; }
            if (!bBreach) { return Finish(true, TEXT("korona_attack_a_playable")); }
            for (TActorIterator<ABHDoor> It(World.Get()); It; ++It)
            {
                if (It->GetPersistenceID() == FName(TEXT("FirstLightSecurityDoor"))) { Door = *It; break; }
            }
            if (!Door.IsValid() || Door->IsUnlocked()) { return Finish(false, TEXT("expected_locked_security_door")); }
            if (bAssault)
            {
                DoorHinge = Door->GetActorLocation();
                ClosedDoorBounds = Door->GetComponentsBoundingBox(false);
                if (!ClosedDoorBounds.IsValid || ClosedDoorBounds.GetSize().Y <= 0.0 || Door->IsOpen())
                {
                    return Finish(false, TEXT("missing_closed_door_collision"));
                }
                UE_LOG(LogTemp, Display, TEXT("BH_TEST_ATTACK_DEPLOYMENT phase=aperture origin=%s y_min=%.2f y_max=%.2f"),
                    *DoorHinge.ToCompactString(), ClosedDoorBounds.Min.Y, ClosedDoorBounds.Max.Y);
                for (TActorIterator<ABHEnemySoldier> It(World.Get()); It; ++It)
                {
                    if (It->HasAnyFlags(RF_Transient) && It->GetCombatFaction() == EBHCombatFaction::Friendly)
                    {
                        FSquadMember& Member = Squad.AddDefaulted_GetRef();
                        Member.Soldier = *It;
                        Member.Previous = It->GetActorLocation();
                    }
                }
                if (Squad.Num() != 2 || Director->GetLivingFriendlySupportCount() != 2)
                {
                    return Finish(false, TEXT("expected_two_original_support"));
                }
            }
            ClosedYaw = Door->GetActorRotation().Yaw;
            Input(EKeys::S, IE_Pressed);
            Step = EStep::BackOut;
            break;
        case EStep::BackOut:
            // The only exit faces west. Leave room between the road cover and the admin wall.
            if (Location.X > 2085.0 && Elapsed < 3.0) { return true; }
            Input(EKeys::S, IE_Released);
            LogPosition(TEXT("admin_exit"));
            if (Location.X > 2085.0) { return Finish(false, TEXT("admin_exit_blocked")); }
            Input(EKeys::D, IE_Pressed);
            Step = EStep::ClearAdmin;
            break;
        case EStep::ClearAdmin:
            if (Location.Y < 860.0 && Elapsed < 5.0) { return true; }
            Input(EKeys::D, IE_Released);
            LogPosition(TEXT("admin_corner"));
            if (Location.Y < 860.0) { return Finish(false, TEXT("admin_corner_blocked")); }
            Input(EKeys::W, IE_Pressed);
            Step = EStep::AlongAdmin;
            break;
        case EStep::AlongAdmin:
            if (Location.X < 3850.0 && Elapsed < 8.0) { return true; }
            Input(EKeys::W, IE_Released);
            LogPosition(TEXT("admin_clear"));
            if (Location.X < 3850.0) { return Finish(false, TEXT("admin_flank_blocked")); }
            Input(EKeys::A, IE_Pressed);
            Step = EStep::ReturnToRoad;
            break;
        case EStep::ReturnToRoad:
            if (Location.Y > 53.0 && Elapsed < 5.0) { return true; }
            Input(EKeys::A, IE_Released);
            LogPosition(TEXT("checkpoint_road"));
            if (Location.Y > 53.0) { return Finish(false, TEXT("checkpoint_road_blocked")); }
            Input(EKeys::W, IE_Pressed);
            Step = EStep::DoorApproach;
            break;
        case EStep::DoorApproach:
            if (Location.X < 3980.0 && Elapsed < 3.0) { return true; }
            Input(EKeys::W, IE_Released);
            LogPosition(TEXT("door_approach"));
            LogFriendlies(TEXT("door"));
            if (Location.X < 3980.0) { return Finish(false, TEXT("door_approach_blocked")); }
            Step = EStep::CenterDoor;
            break;
        case EStep::CenterDoor:
            if (Nudge.IsValid())
            {
                Input(Nudge, IE_Released);
                Nudge = FKey();
                return true;
            }
            if (Elapsed >= 4.0) { LogPosition(TEXT("door_misaligned")); return Finish(false, TEXT("door_misaligned")); }
            if (!bGrounded || Movement->Velocity.SizeSquared2D() > 1.0) { return true; }
            // The open leaf and fixed panel leave a narrow gap for the player's capsule.
            if (FMath::Abs(Location.Y - 8.0) > 4.0)
            {
                Nudge = Location.Y < 8.0 ? EKeys::D : EKeys::A;
                Input(Nudge, IE_Pressed);
                return true;
            }
            Step = EStep::LockedPrompt;
            break;
        case EStep::LockedPrompt:
        {
            if (Elapsed < 0.35) { return true; }
            if (!Door.IsValid() || Door->IsUnlocked() || !Pawn->HasKeycard(CardID))
            {
                return Finish(false, TEXT("door_or_card_state_changed"));
            }
            TArray<UUserWidget*> Prompts;
            UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World.Get(), Prompts, UBHInteractionPromptWidget::StaticClass(), true);
            if (Prompts.Num() != 1 || Prompts[0]->GetOwningPlayer() != PC || !Prompts[0]->IsVisible())
            {
                return Elapsed < 2.0 || Finish(false, TEXT("locked_prompt_missing"));
            }
            LogPosition(TEXT("locked"));
            FScreenshotRequest::RequestScreenshot(LockedImage, true, false);
            Step = EStep::LockedCapture;
            break;
        }
        case EStep::LockedCapture:
            if (!CaptureDone(LockedImage)) { return true; }
            if (!Door.IsValid() || Door->IsUnlocked()) { return Finish(false, TEXT("door_unlocked_before_input")); }
            LogPosition(TEXT("door_interact"));
            Input(EKeys::F, IE_Pressed);
            Step = EStep::UseDoor;
            break;
        case EStep::UseDoor:
            if (Elapsed < 0.15) { return true; }
            Input(EKeys::F, IE_Released);
            Step = EStep::OpenDoor;
            break;
        case EStep::OpenDoor:
        {
            if (!Door.IsValid() || !Door->IsUnlocked()) { return Finish(false, TEXT("door_unlock_failed")); }
            const double Yaw = FRotator::NormalizeAxis(Door->GetActorRotation().Yaw - ClosedYaw);
            if (Yaw > -89.0) { return Elapsed < 3.0 || Finish(false, TEXT("door_swing_blocked")); }
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_ATTACK_DEPLOYMENT phase=door operation=%s locked_before=1 unlocked=1 yaw=%.1f distance_m=%.2f door_cm=%.1f ammo=%d"),
                *OperationID.ToString(), Yaw, DistanceMeters, FVector::Dist2D(Location, Door->GetActorLocation()), Weapon->GetMagazineAmmo());
            FScreenshotRequest::RequestScreenshot(DoorImage, true, false);
            Step = EStep::DoorCapture;
            break;
        }
        case EStep::DoorCapture:
            if (!CaptureDone(DoorImage)) { return true; }
            Input(EKeys::W, IE_Pressed);
            Step = EStep::Crossing;
            break;
        case EStep::Crossing:
            if (Location.X <= 4500.0 && Elapsed < 4.0) { return true; }
            if (Location.X <= 4500.0 || !bGrounded || !Door.IsValid() || !Door->IsUnlocked())
            {
                Input(EKeys::W, IE_Released);
                LogPosition(TEXT("crossing_blocked"));
                LogFriendlies(TEXT("crossing_blocked"));
                return Finish(false, TEXT("door_crossing_failed"));
            }
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_ATTACK_DEPLOYMENT phase=crossing operation=%s x=%.1f y=%.1f grounded=1 distance_m=%.2f ammo=%d"),
                *OperationID.ToString(), Location.X, Location.Y, DistanceMeters, Weapon->GetMagazineAmmo());
            Step = EStep::Compound;
            break;
        case EStep::Compound:
        {
            FRotator Error = FRotator::ZeroRotator;
            if (Elapsed < 5.0 && (Location.X < 4810.0 || (Location.X < 5400.0 && !VisibleGarrison(Error)))) { return true; }
            Input(EKeys::W, IE_Released);
            LogPosition(TEXT("compound"));
            LogFriendlies(TEXT("engagement"));
            if (Location.X < 4810.0 || !bGrounded) { return Finish(false, TEXT("compound_blocked")); }
            TArray<UUserWidget*> Markers;
            UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World.Get(), Markers, UBHHitMarkerWidget::StaticClass(), true);
            if (Markers.Num() != 1 || Markers[0]->GetOwningPlayer() != PC || Markers[0]->IsVisible())
            {
                return Finish(false, TEXT("expected_idle_local_hit_marker"));
            }
            HitMarker = Cast<UBHHitMarkerWidget>(Markers[0]);
            InitialAmmo = Weapon->GetMagazineAmmo();
            Step = EStep::Engage;
            break;
        }
        case EStep::Engage:
        {
            if (!HitMarker.IsValid()) { return Finish(false, TEXT("hit_marker_lost")); }
            const int32 Ammo = Weapon->GetMagazineAmmo();
            const bool bMarker = HitMarker->IsVisible();
            const auto* TargetHealth = Target.IsValid() ? Target->GetHealthComponent() : nullptr;
            if (bFiring && Ammo < PriorAmmo && IsValid(TargetHealth) && TargetHealth->GetCurrentHealth() < PriorHealth &&
                bMarker && (!bMarkerVisible || HitSoldier.Get() == Target.Get()))
            {
                HitSoldier = Target;
                UE_LOG(LogTemp, Display, TEXT("BH_TEST_ATTACK_DEPLOYMENT phase=hit actor=%s marker=1 health_before=%.1f health_after=%.1f ammo=%d"),
                    *Target->GetName(), PriorHealth, TargetHealth->GetCurrentHealth(), Ammo);
                if (PriorHealth > 0.0f && TargetHealth->GetCurrentHealth() <= 0.0f && Target->IsDead())
                {
                    Input(EKeys::LeftMouseButton, IE_Released);
                    bFiring = false;
                    Step = EStep::ConfirmCasualty;
                    break;
                }
            }
            bMarkerVisible = bMarker;
            if (Elapsed >= 8.0 || Ammo == 0)
            {
                if (bFiring) { Input(EKeys::LeftMouseButton, IE_Released); }
                if (!Target.IsValid() && Ammo == InitialAmmo) { return Finish(false, TEXT("no_visible_hostile_garrison")); }
                return Finish(false, Ammo == InitialAmmo ? TEXT("no_garrison_shot") : TEXT("no_confirmed_lethal_garrison_hit"));
            }
            FRotator Error = FRotator::ZeroRotator;
            ABHEnemySoldier* Visible = VisibleGarrison(Error);
            AimAndFire(Visible, Error, Weapon);
            return true;
        }
        case EStep::ConfirmCasualty:
        {
            // Let the operation checkpoint and HUD update after the lethal shot.
            if (Elapsed < 1.1) { return true; }
            const auto State = Pawn->GetOpenWorldOperationState();
            const int32 Casualties = Director->GetEnemyCasualties();
            const bool bCounted = Casualties >= 1 && State.EnemyCasualties == Casualties &&
                State.LivingEnemyCount >= 0 && State.LivingEnemyCount < InitialHostiles;
            if (!bCounted && Elapsed < 3.0) { return true; }
            LogFriendlies(TEXT("post_engagement"));
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_ATTACK_DEPLOYMENT phase=engagement operation=%s distance_m=%.2f health=%.1f ammo_before=%d ammo_after=%d marker=1 garrison_hit=1 down=1 casualties=%d player_casualties=%d initial_hostiles=%d hostiles=%d elapsed=%.2f"),
                *OperationID.ToString(), DistanceMeters, Health->GetCurrentHealth(), InitialAmmo, Weapon->GetMagazineAmmo(),
                Casualties, State.EnemyCasualties, InitialHostiles, State.LivingEnemyCount, Elapsed);
            if (!bCounted) { return Finish(false, TEXT("garrison_casualty_not_recorded")); }
            FScreenshotRequest::RequestScreenshot(EngagementImage, true, false);
            Step = EStep::EngagementCapture;
            break;
        }
        case EStep::EngagementCapture:
            if (!CaptureDone(EngagementImage)) { return true; }
            if (!bAssault) { return Finish(true, TEXT("korona_attack_a_breach")); }
            Step = EStep::Assault;
            break;
        case EStep::Assault:
        case EStep::Reinforcements:
        {
            const auto State = Pawn->GetOpenWorldOperationState();
            const bool bLaterWaves = Step == EStep::Reinforcements;
            const int32 Inside = static_cast<int32>(Squad[0].bInside) + static_cast<int32>(Squad[1].bInside);
            const bool bClear = State.CurrentWave == 1 && State.bWaitingForWave && State.LivingEnemyCount == 0;
            const bool bWaveTwo = State.CurrentWave == 2 && !State.bWaitingForWave && State.LivingEnemyCount > 0;
            const bool bLogWave = Now >= NextWaveLog || (bClear && !bWaveCleared) || (bWaveTwo && ReinforcementsAt < 0.0);
            if (bLogWave)
            {
                UE_LOG(LogTemp, Display, TEXT("BH_TEST_ATTACK_DEPLOYMENT phase=wave wave=%d living=%d casualties=%d routed=%d waiting=%d cleared=%d inside=%d health=%.1f ammo=%d x=%.1f y=%.1f"),
                    State.CurrentWave, State.LivingEnemyCount, State.EnemyCasualties, State.EnemyRoutedCount,
                    State.bWaitingForWave, bClear || bWaveCleared, Inside, Health->GetCurrentHealth(), Weapon->GetMagazineAmmo(), Location.X, Location.Y);
                NextWaveLog = Now + 1.0;
            }
            bWaveCleared |= bClear;
            if (bWaveTwo && ReinforcementsAt < 0.0) { ReinforcementsAt = Now; }
            if (ActionKey.IsValid())
            {
                Input(ActionKey, IE_Released);
                ActionKey = FKey();
            }
            bool bFacingCompound = false;
            if (!bLaterWaves && (bClear || (bWaveTwo && Inside == 2)))
            {
                FVector Eye;
                FRotator View;
                PC->GetPlayerViewPoint(Eye, View);
                FRotator Desired = (Director->GetOperationCenter() - Eye).Rotation();
                Desired.Pitch = -4.0;
                const FRotator Correction = (Desired - View).GetNormalized();
                PC->AddYawInput(0.4f * FMath::Clamp(Correction.Yaw, -8.0, 8.0));
                PC->AddPitchInput(-0.4f * FMath::Clamp(Correction.Pitch, -8.0, 8.0));
                bFacingCompound = FMath::Abs(Correction.Yaw) < 3.0 && FMath::Abs(Correction.Pitch) < 3.0;
            }
            if (!bLaterWaves && bWaveCleared && bWaveTwo && Inside == 2)
            {
                if (bFiring) { Input(EKeys::LeftMouseButton, IE_Released); bFiring = false; }
                if (bAdvancing) { Input(EKeys::W, IE_Released); bAdvancing = false; }
                if (Now - ReinforcementsAt < 0.6) { return true; }
                if (!bFacingCompound) { return Now - ReinforcementsAt < 3.0 || Finish(false, TEXT("compound_view_not_settled")); }
                if (!CheckTutorialGuards(TEXT("wave2"))) { return false; }
                ExpectedHostiles = InitialHostiles + State.AttackReinforcementsPerWave * 2;
                UE_LOG(LogTemp, Display, TEXT("BH_TEST_ATTACK_DEPLOYMENT phase=assault operation=%s inside=2 cleared=1 wave=%d living=%d casualties=%d routed=%d waiting=%d health=%.1f ammo=%d"),
                    *OperationID.ToString(), State.CurrentWave, State.LivingEnemyCount, State.EnemyCasualties,
                    State.EnemyRoutedCount, State.bWaitingForWave, Health->GetCurrentHealth(), Weapon->GetMagazineAmmo());
                FScreenshotRequest::RequestScreenshot(AssaultImage, true, false);
                Step = EStep::AssaultCapture;
                break;
            }
            if (bLaterWaves)
            {
                if (Elapsed > 78.0) { return Finish(false, TEXT("reinforcements_timeout")); }
                if (State.CurrentWave == 2 && State.bWaitingForWave && State.LivingEnemyCount == 0)
                {
                    bWaveTwoCleared = true;
                }
                if (!bSawWaveThree && State.CurrentWave == 3 && State.LivingEnemyCount > 0)
                {
                    if (!bWaveTwoCleared) { return Finish(false, TEXT("wave_two_wait_missing")); }
                    bSawWaveThree = true;
                    BeginReinforcementSearch(Location, Now);
                    UE_LOG(LogTemp, Display, TEXT("BH_TEST_ATTACK_DEPLOYMENT phase=wave3 wave=3 living=%d casualties=%d routed=%d"),
                        State.LivingEnemyCount, State.EnemyCasualties, State.EnemyRoutedCount);
                }
                if (State.bSecuringObjective)
                {
                    if (!bSawWaveThree || State.CurrentWave != 3 || State.LivingEnemyCount != 0 ||
                        State.EnemyCasualties + State.EnemyRoutedCount != ExpectedHostiles)
                    {
                        return Finish(false, TEXT("incomplete_wave_accounting"));
                    }
                    if (bFiring) { Input(EKeys::LeftMouseButton, IE_Released); bFiring = false; }
                    StopWalking();
                    if (FMath::Abs(Location.Y) > 240.0)
                    {
                        const double Lane = Location.X < 6225.0 ? WestLane(Location.Y) : 7130.0;
                        Waypoints.Add(FVector(Lane, Location.Y < 0.0 ? -685.0 : 685.0, 0));
                        Waypoints.Add(FVector(Lane, 0, 0));
                    }
                    Waypoints.Add(Director->GetOperationCenter());
                    Step = EStep::Secure;
                    NextWaveLog = 0.0;
                    break;
                }
            }
            else if (Elapsed > 65.0)
            {
                return Finish(false, !bWaveCleared ? TEXT("first_wave_timeout") :
                    Inside < 2 ? TEXT("squad_passage_timeout") : TEXT("live_wave_two_timeout"));
            }
            FRotator Error = FRotator::ZeroRotator;
            ABHEnemySoldier* Remaining = nullptr;
            ABHEnemySoldier* Visible = VisibleGarrison(Error, State.CurrentWave > 1, &Remaining);
            const auto* Injury = Pawn->GetInjuryComponent();
            if (!IsValid(Injury)) { return Finish(false, TEXT("missing_injury_component")); }
            if (bLogWave && !Visible && Remaining)
            {
                UE_LOG(LogTemp, Display, TEXT("BH_TEST_ATTACK_DEPLOYMENT phase=hidden actor=%s position=%s flank_step=%d bleeding=%d treating=%d"),
                    *Remaining->GetName(), *Remaining->GetActorLocation().ToCompactString(), FlankStep,
                    Injury->IsBleeding(), Injury->IsMedkitTreatmentActive());
            }
            const bool bBandage = Injury->IsBleeding() && Injury->GetFieldDressingCount() > 0;
            const bool bHeal = !Injury->IsBleeding() && Health->GetHealthPercentage() < 0.70f && Injury->GetMedkitCount() > 0;
            const bool bAid = !Visible && (bBandage || bHeal) && Now - LastAidAt > 0.3;
            const int32 ReloadThreshold = bDebrief && State.bWaitingForWave ? 12 : 6;
            const bool bReload = Weapon->GetReserveAmmo() > 0 &&
                (Weapon->GetMagazineAmmo() == 0 || (!Visible && Weapon->GetMagazineAmmo() <= ReloadThreshold));
            const bool bBusy = Injury->IsMedkitTreatmentActive() || Weapon->IsReloading();
            if (bAdvancing && (Visible || !Remaining || (!bLaterWaves && bWaveCleared) || bBusy || bAid || bReload))
            {
                Input(EKeys::W, IE_Released);
                bAdvancing = false;
            }
            if (bBusy || bAid || bReload)
            {
                if (bFiring) { Input(EKeys::LeftMouseButton, IE_Released); bFiring = false; }
                if (bBusy) { return true; }
                if (bAid)
                {
                    ActionKey = bBandage ? EKeys::H : EKeys::J;
                    LastAidAt = Now;
                    UE_LOG(LogTemp, Display, TEXT("BH_TEST_ATTACK_DEPLOYMENT phase=aid key=%s health=%.1f dressings=%d medkits=%d"),
                        *ActionKey.ToString(), Health->GetCurrentHealth(), Injury->GetFieldDressingCount(), Injury->GetMedkitCount());
                }
                else if (Now - ReloadAt > 1.0)
                {
                    UE_LOG(LogTemp, Display, TEXT("BH_TEST_ATTACK_DEPLOYMENT phase=reload reserve=%d"), Weapon->GetReserveAmmo());
                    ActionKey = EKeys::R;
                    ReloadAt = Now;
                }
                if (ActionKey.IsValid()) { Input(ActionKey, IE_Pressed); }
                return true;
            }
            AimAndFire(Visible, Error, Weapon);
            if (!Visible && Remaining && (!bWaveCleared || bLaterWaves))
            {
                if (bLaterWaves && Now < CenterUntil)
                {
                    WalkToward(Director->GetOperationCenter() - Location);
                }
                else
                {
                    FlankCover(Location, Remaining->GetActorLocation());
                }
            }
            return true;
        }
        case EStep::AssaultCapture:
            if (!CaptureDone(AssaultImage)) { return true; }
            if (!bDebrief) { return Finish(true, TEXT("korona_attack_a_assault")); }
            BeginReinforcementSearch(Location, Now);
            Step = EStep::Reinforcements;
            NextWaveLog = 0.0;
            break;
        case EStep::Secure:
        {
            const auto State = Pawn->GetOpenWorldOperationState();
            if (!State.bSecuringObjective || State.LivingEnemyCount != 0) { return Finish(false, TEXT("secure_phase_lost")); }
            if (Elapsed > 40.0) { return Finish(false, TEXT("securing_timeout")); }
            if (Now >= NextWaveLog)
            {
                UE_LOG(LogTemp, Display, TEXT("BH_TEST_ATTACK_DEPLOYMENT phase=securing wave=3 living=0 progress=%.2f player=%s distance_m=%.2f waypoint=%d"),
                    State.ObjectiveSecureProgress, *Location.ToCompactString(), DistanceMeters, Waypoint);
                NextWaveLog = Now + 1.0;
            }
            if (State.ObjectiveSecureProgress > 0.0f && HoldStarted < 0.0) { HoldStarted = Now; }
            if (State.ObjectiveSecureProgress < LastProgress) { return Finish(false, TEXT("objective_progress_lost")); }
            LastProgress = State.ObjectiveSecureProgress;
            if (State.bReturningToStaging)
            {
                StopWalking();
                // The first sample already includes the director's quarter-second update.
                if (LastProgress < 8.0 || HoldStarted < 0.0 || Now - HoldStarted < 7.4 ||
                    !bSecureCapture || !CaptureDone(UserDir / TEXT("Securing.png")))
                {
                    return Finish(false, TEXT("incomplete_objective_hold"));
                }
                UE_LOG(LogTemp, Display, TEXT("BH_TEST_ATTACK_DEPLOYMENT phase=return operation=%s progress=%.2f held=%.2f player=%s"),
                    *OperationID.ToString(), LastProgress, Now - HoldStarted, *Location.ToCompactString());
                Step = EStep::ReturnHUD;
                break;
            }
            WalkRoute(Location);
            if (!bSecureCapture && LastProgress >= 3.0 && DistanceMeters <= 6.5 && bGrounded)
            {
                FScreenshotRequest::RequestScreenshot(UserDir / TEXT("Securing.png"), true, false);
                bSecureCapture = true;
            }
            return true;
        }
        case EStep::ReturnHUD:
            if (Elapsed < 0.45) { return true; }
            FScreenshotRequest::RequestScreenshot(UserDir / TEXT("Return.png"), true, false);
            Step = EStep::ReturnCapture;
            break;
        case EStep::ReturnCapture:
        {
            if (!CaptureDone(UserDir / TEXT("Return.png"))) { return true; }
            const double DoorY = ClosedDoorBounds.GetCenter().Y;
            Waypoints = {FVector(4670, DoorY, 0), FVector(3890, DoorY, 0), FVector(3890, 890, 0),
                FVector(1540, 890, 0), FVector(1540, 240, 0), FVector(1170, 240, 0),
                FVector(1170, 0, 0), FVector(120, 0, 0)};
            Waypoint = 0;
            Step = EStep::ReturnWalk;
            NextWaveLog = 0.0;
            break;
        }
        case EStep::ReturnWalk:
        {
            const auto State = Pawn->GetOpenWorldOperationState();
            if (!State.bReturningToStaging || !State.bSecuringObjective || !Door.IsValid() || !Door->IsOpen())
            {
                return Finish(false, TEXT("return_phase_or_door_lost"));
            }
            if (Now >= NextWaveLog)
            {
                UE_LOG(LogTemp, Display, TEXT("BH_TEST_ATTACK_DEPLOYMENT phase=return_walk waypoint=%d player=%s distance_cm=%.1f grounded=%d health=%.1f"),
                    Waypoint, *Location.ToCompactString(), FVector::Dist2D(StartLocation, Location), bGrounded, Health->GetCurrentHealth());
                NextWaveLog = Now + 1.0;
            }
            if (Elapsed > 70.0) { return Finish(false, TEXT("staging_timeout")); }
            WalkRoute(Location);
            return true;
        }
        case EStep::DebriefCapture:
        case EStep::ReloadDebrief:
        case EStep::RestoredCapture:
            return true;
        }
        StepStarted = Now;
        return true;
    }
};

FAutoConsoleCommandWithWorld GAttackDeploymentSmokeTest(
    TEXT("BH.TestAttackDeployment"),
    TEXT("Test normal deployment and player input in an isolated offscreen First Light game."),
    FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
    {
        const auto Probe = MakeShared<FAttackDeploymentProbe>();
        if (!IsIsolatedDeploymentRun(World, Probe->UserDir))
        {
            UE_LOG(LogTemp, Error, TEXT("BH_TEST_ATTACK_DEPLOYMENT result=failure detail=unsafe_fixture"));
            return;
        }
        Probe->World = World;
        FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda(
            [Probe](float DeltaTime) { return Probe->Poll(DeltaTime); }), 0.05f);
    }));
}

#endif
