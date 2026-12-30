#if WITH_DEV_AUTOMATION_TESTS

#include "BHCharacter.h"
#include "BHHealthComponent.h"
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
        !FPaths::FileExists(UserDir / TEXT("Access.png"));
}

struct FAttackDeploymentProbe
{
    enum class EStep
    {
        Ready, Map, MapCapture, Deploy, Sidestep, Move, Fire, Combat, CombatCapture,
        Align, Approach, Stop, Interact, Pickup, AccessCapture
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
    double ActivatedAt = 0;
    double StepStarted = 0;
    const double Deadline = FPlatformTime::Seconds() + 60.0;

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
        const FVector Location = Pawn->GetActorLocation();
        const FName CardID(TEXT("RedKeycard"));
        const FName PickupID(TEXT("FirstLightRedKeycard"));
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
            return Finish(true, TEXT("korona_attack_a_playable"));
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
