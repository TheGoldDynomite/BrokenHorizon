#if WITH_DEV_AUTOMATION_TESTS

#include "BHCharacter.h"
#include "BHDoor.h"
#include "BHEnemySoldier.h"
#include "BHHealthComponent.h"
#include "BHHitMarkerWidget.h"
#include "BHInteractionPromptWidget.h"
#include "BHOpenWorldOperationDirector.h"
#include "BHWarMapWidget.h"
#include "BHWeaponComponent.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Containers/Ticker.h"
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
        !FPaths::FileExists(UserDir / TEXT("Door.png")) && !FPaths::FileExists(UserDir / TEXT("Engagement.png"));
}

struct FAttackDeploymentProbe
{
    enum class EStep
    {
        Ready, Map, MapCapture, Deploy, Sidestep, Move, Fire, Combat, CombatCapture,
        Align, Approach, Stop, Interact, Pickup, AccessCapture,
        BackOut, ClearAdmin, AlongAdmin, ReturnToRoad, DoorApproach, CenterDoor, LockedPrompt, LockedCapture,
        UseDoor, OpenDoor, DoorCapture, Crossing, Compound, Engage, ConfirmCasualty, EngagementCapture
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
    const double Deadline = FPlatformTime::Seconds() + (bBreach ? 90.0 : 60.0);
    TWeakObjectPtr<ABHDoor> Door;
    double ClosedYaw = 0.0;
    FKey Nudge;
    TWeakObjectPtr<UBHHitMarkerWidget> HitMarker;
    TWeakObjectPtr<ABHEnemySoldier> Target;
    TWeakObjectPtr<ABHEnemySoldier> HitSoldier;
    float PriorHealth = 0.0f;
    int32 PriorAmmo = 0;
    bool bFiring = false;
    bool bMarkerVisible = false;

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

    ABHEnemySoldier* VisibleGarrison(FRotator& Error) const
    {
        FVector Eye;
        FRotator View;
        Controller->GetPlayerViewPoint(Eye, View);
        FCollisionQueryParams Query(SCENE_QUERY_STAT(BHDeploymentSight), true, Player.Get());
        Query.AddIgnoredActor(Player->GetWeaponComponent()->GetEquippedRifle());
        ABHEnemySoldier* Best = nullptr;
        double BestDistance = BIG_NUMBER;
        for (TActorIterator<ABHEnemySoldier> It(World.Get()); It; ++It)
        {
            ABHEnemySoldier* Soldier = *It;
            if (!Soldier->ActorHasTag(FName(TEXT("BH_Auto_AttackA_Garrison"))) || Soldier->IsDead() ||
                !Soldier->IsHostileTo(Player.Get()) || !IsValid(Soldier->GetHealthComponent())) { continue; }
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

    bool Poll(float)
    {
        if (FPlatformTime::Seconds() >= Deadline) { return Finish(false, TEXT("timeout")); }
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
        if (!OperationID.IsNone())
        {
            const auto State = Pawn->GetOpenWorldOperationState();
            if (!Director.IsValid() || !Director->IsOperationInProgress() || !Director->IsOperationActivated() ||
                !State.bOperationActivated || State.OperationID != OperationID || !bControls || Pawn->IsWarMapOpen())
            {
                return Finish(false, TEXT("operation_or_controls_lost"));
            }
        }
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
            FRotator Error;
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
            FRotator Error;
            ABHEnemySoldier* Visible = VisibleGarrison(Error);
            const bool bOnTarget = Visible && FMath::Abs(Error.Yaw) < 1.5 && FMath::Abs(Error.Pitch) < 1.5;
            if (bFiring && (!bOnTarget || Visible != Target.Get()))
            {
                Input(EKeys::LeftMouseButton, IE_Released);
                bFiring = false;
                return true;
            }
            if (!Visible) { return true; }
            // Use the controller's normal accumulated look input (legacy yaw +2.5, pitch -2.5).
            PC->AddYawInput(0.4f * FMath::Clamp(Error.Yaw, -12.0, 12.0));
            PC->AddPitchInput(-0.4f * FMath::Clamp(Error.Pitch, -12.0, 12.0));
            Target = Visible;
            PriorHealth = Visible->GetHealthComponent()->GetCurrentHealth();
            PriorAmmo = Ammo;
            if (bOnTarget && !bFiring)
            {
                UE_LOG(LogTemp, Display, TEXT("BH_TEST_ATTACK_DEPLOYMENT phase=firing actor=%s position=%s range_m=%.2f health=%.1f ammo=%d rifle=%s"),
                    *Visible->GetName(), *Visible->GetActorLocation().ToCompactString(),
                    FVector::Distance(Location, Visible->GetActorLocation()) / 100.0, PriorHealth, Ammo, *GetNameSafe(Weapon->GetEquippedRifle()));
                Input(EKeys::LeftMouseButton, IE_Pressed);
                bFiring = true;
            }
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
            return Finish(true, TEXT("korona_attack_a_breach"));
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
