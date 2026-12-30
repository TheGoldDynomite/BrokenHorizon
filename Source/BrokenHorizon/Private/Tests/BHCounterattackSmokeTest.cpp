#if WITH_DEV_AUTOMATION_TESTS

#include "BHCharacter.h"
#include "BHEnemySoldier.h"
#include "BHHealthComponent.h"
#include "BHHitMarkerWidget.h"
#include "BHInjuryComponent.h"
#include "BHMissionCompleteWidget.h"
#include "BHMissionData.h"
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
struct FCounterattackProbe
{
    enum class EStep { Boot, Loading, Combat, Report, ReportCapture, Orders, OrdersCapture };
    enum class ELoad { Defense, Intermission, Report, ColdReport };
    EStep Step = EStep::Boot;
    ELoad Loading = ELoad::Defense;
    const bool bCold = FParse::Param(FCommandLine::Get(), TEXT("BHDefenseReportOnly"));
    const double Deadline = FPlatformTime::Seconds() + (bCold ? 60.0 : 130.0);
    const FName Sector = TEXT("KoronaCrossroads");
    const FName Staging = TEXT("WesternFOB");
    const FName EnemySource = TEXT("SouthBridge");
    const FVector Center = FVector(6100, 0, 40);
    TWeakObjectPtr<UGameInstance> Game;
    TWeakObjectPtr<UWorld> World;
    TWeakObjectPtr<ABHCharacter> Player;
    TWeakObjectPtr<APlayerController> Controller;
    TWeakObjectPtr<UBHHitMarkerWidget> Marker;
    TWeakObjectPtr<ABHEnemySoldier> Target;
    FString UserDir, Message, ReportImage;
    FName Operation;
    FBHCampaignProgressionState Baseline, Victory;
    FBHWarSectorState Home, Bridge, Compound;
    TArray<FBHFieldSquadMemberState> Survivors;
    TSet<FName> InitialSquad;
    FBHOpenWorldOperationState Waiting;
    int32 BootTurn = 0, Wave = 0, LastWait = 0, AmmoBefore = 0;
    float HealthBefore = 0.f, Progress = 0.f;
    bool bFiring = false, bMoving = false, bKill = false, bWaitRestored = false;
    bool bSprinting = false;
    int32 SearchStep = 0, Misses = 0;
    double SearchSide = 0.0, RepositionUntil = 0.0;
    FVector BlockedAt = FVector::ZeroVector;
    bool bOrderPressed = false, bHoldRequested = false, bFollowRequested = false;
    struct FReportInventory
    {
        float Health, Armor;
        int32 Magazine, Reserve, Dressings, Medkits, Frags, Smoke, Charges;
        bool bKeycard;
    };
    FReportInventory ReportInventory{};
    bool bDefenseShot = false, bWaitShot = false, bReinforcementShot = false, bHoldShot = false;
    FKey Action;
    double Since = 0.0, WaitAt = 0.0, HoldAt = -1.0, LastAid = -5.0, LastReload = -5.0, NextLog = 0.0;

    static bool IsFirstLight(UWorld* InWorld)
    {
        return IsValid(InWorld) && InWorld->WorldType == EWorldType::Game && InWorld->GetNetMode() == NM_Standalone &&
            InWorld->GetOutermost()->GetName() == TEXT("/Game/BrokenHorizon/Maps/L_FirstLight_Graybox");
    }

    bool IsIsolated(UWorld* InWorld)
    {
        const TCHAR* Args = FCommandLine::Get();
        FString Suffix, Token;
        FGuid Run;
        if (!IsFirstLight(InWorld) || !FParse::Param(Args, TEXT("game")) || !FParse::Param(Args, TEXT("unattended")) ||
            !FParse::Param(Args, TEXT("RenderOffscreen")) || FParse::Param(Args, TEXT("NullRHI")) ||
            !FParse::Value(Args, TEXT("UserDir="), UserDir) || FPaths::IsRelative(UserDir) ||
            !FParse::Value(Args, TEXT("BHTestSaveSlotSuffix="), Suffix) || !Suffix.StartsWith(TEXT("Defense_")) ||
            !FGuid::ParseExact(Suffix.RightChop(8), EGuidFormats::Digits, Run) || !Run.IsValid()) { return false; }
        const TCHAR* Cursor = Args;
        while (FParse::Token(Cursor, Token, false))
        {
            if ((Token.StartsWith(TEXT("-BH")) || Token.StartsWith(TEXT("/BH")) || Token.StartsWith(TEXT("BH"))) &&
                Token != TEXT("-BHTestSaveSlotSuffix=") + Suffix && Token != TEXT("-BHDefenseReportOnly")) { return false; }
        }
        FPaths::NormalizeDirectoryName(UserDir);
        const FString Expected = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectDir(), TEXT("Saved/TestUsers"), Suffix));
        if (!FPaths::IsSamePath(UserDir, Expected) ||
            !FPaths::IsUnderDirectory(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()), Expected)) { return false; }
        for (const TCHAR* File : {TEXT("Defense.png"), TEXT("Waiting.png"), TEXT("Reinforcements.png"), TEXT("Hold.png"), TEXT("Report.png"),
            TEXT("RestoredReport.png"), TEXT("ColdReport.png"), TEXT("Orders.png")})
        {
            if (FPaths::FileExists(UserDir / File)) { return false; }
        }
        World = InWorld;
        Game = InWorld->GetGameInstance();
        return Game.IsValid();
    }

    bool Finish(bool bSuccess, const TCHAR* Detail) const
    {
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_COUNTERATTACK result=%s detail=%s operation=%s step=%d wave=%d"),
            bSuccess ? TEXT("success") : TEXT("failure"), Detail, *Operation.ToString(), static_cast<int32>(Step), Wave);
        FPlatformMisc::RequestExitWithStatus(false, bSuccess ? 0 : 1);
        return false;
    }

    bool Captured(const TCHAR* File) const
    {
        return !FScreenshotRequest::IsScreenshotRequested() && IFileManager::Get().FileSize(*(UserDir / File)) > 0;
    }

    void Capture(const TCHAR* File) const
    {
        FScreenshotRequest::RequestScreenshot(UserDir / File, true, false);
    }

    void Input(const FKey& Key, bool bPressed) const
    {
        Controller->InputKey(FInputKeyEventArgs::CreateSimulated(Key, bPressed ? IE_Pressed : IE_Released,
            bPressed ? 1.f : 0.f, -1, FInputDeviceId::CreateFromInternalId(0), false, World->GetGameViewport()->Viewport));
    }

    void SetKey(const FKey& Key, bool& bHeld, bool bDown)
    {
        if (bHeld != bDown) { Input(Key, bDown); bHeld = bDown; }
    }

    void Release()
    {
        SetKey(EKeys::C, bOrderPressed, false);
        SetKey(EKeys::LeftShift, bSprinting, false);
        SetKey(EKeys::W, bMoving, false);
        SetKey(EKeys::LeftMouseButton, bFiring, false);
        if (Action.IsValid()) { Input(Action, false); Action = FKey(); }
    }

    bool Load(ELoad Which)
    {
        Release();
        Target.Reset();
        Marker.Reset();
        Misses = 0;
        RepositionUntil = 0.0;
        Loading = Which;
        Step = EStep::Loading;
        Since = FPlatformTime::Seconds();
        auto* Save = Game->GetSubsystem<UBHSaveSubsystem>();
        return (IsValid(Save) && Save->HasValidSaveGame() && Save->LoadProgress()) || Finish(false, TEXT("load_rejected"));
    }

    bool Boot(const UBHWarSubsystem* War)
    {
        Baseline = War->GetCampaignProgression();
        BootTurn = War->GetTurnNumber();
        Home = War->GetSectorState(Staging);
        Bridge = War->GetSectorState(EnemySource);
        Compound = War->GetSectorState(Sector);
        const auto& Last = Baseline.LastAfterAction;
        Operation = bCold ? Last.OperationID : War->GetCommittedOperationID();
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_COUNTERATTACK phase=boot operation=%s report_only=%d turn=%d completed=%d successful=%d merit=%d staging=%.2f southbridge=%.2f korona=%.2f"),
            *Operation.ToString(), bCold, BootTurn, Baseline.CompletedOperations, Baseline.SuccessfulOperations,
            Baseline.CampaignMerit, Home.Supply, Bridge.Supply, Compound.Supply);
        if (Operation.IsNone() || Last.OperationID.IsNone() || !Last.bSucceeded || Last.SectorID != Sector ||
            Last.OperationType != (bCold ? EBHWarPriorityType::Defend : EBHWarPriorityType::Attack) ||
            Baseline.CompletedOperations != (bCold ? 2 : 1) || Baseline.SuccessfulOperations != Baseline.CompletedOperations ||
            Home.Owner != EBHWarFaction::Friendly || Bridge.Owner != EBHWarFaction::Enemy || Compound.Owner != EBHWarFaction::Friendly ||
            War->HasCommittedOperation() == bCold || (!bCold && (Last.OperationID == Operation ||
                War->GetCommittedOperationSectorID() != Sector || War->GetCommittedOperationType() != EBHWarPriorityType::Defend ||
                War->GetCommittedOperationSupplySourceSectorID() != Staging || War->GetCommittedOperationEnemySourceSectorID() != EnemySource)))
        {
            return Finish(false, TEXT("wrong_campaign"));
        }
        return Load(bCold ? ELoad::ColdReport : ELoad::Defense);
    }

    // Each live death is already charged to its source. The outcome spends five at Korona,
    // recovers materiel there and applies any routed attackers separately at South Bridge.
    bool Economy(const UBHWarSubsystem* War, int32 Friendly, int32 Enemy, int32 Routed, bool bVictory) const
    {
        const auto A = War->GetSectorState(Staging);
        const auto B = War->GetSectorState(EnemySource);
        const auto C = War->GetSectorState(Sector);
        const auto& Report = War->GetCampaignProgression().LastAfterAction;
        const float Net = bVictory && !bCold ? Report.RecoveredMateriel - 5.f : 0.f;
        if (bCold) { Friendly = Enemy = Routed = 0; }
        return A.Owner == Home.Owner && B.Owner == Bridge.Owner && C.Owner == Compound.Owner &&
            A.FriendlyGarrison == FMath::Max(0, Home.FriendlyGarrison - Friendly) &&
            B.EnemyGarrison == FMath::Max(0, Bridge.EnemyGarrison - Enemy) &&
            FMath::IsNearlyEqual(A.Supply, Home.Supply - Friendly * 0.5f, 0.01f) &&
            FMath::IsNearlyEqual(B.Supply, Bridge.Supply - Enemy * 0.5f - Routed * 0.25f, 0.01f) &&
            FMath::IsNearlyEqual(C.Supply, Compound.Supply + Net, 0.01f) &&
            (!bVictory || bCold || FMath::IsNearlyEqual(Report.StrategicSupplyDelta, Net, 0.01f));
    }
    bool SquadInPath(const FVector& Eye, const FVector& Destination, const ABHRifle* Rifle) const
    {
        const FVector Direction = (Destination - Eye).GetSafeNormal2D();
        const FVector Muzzle = Rifle->GetPresentationMuzzleTransform().GetLocation();
        for (TActorIterator<ABHEnemySoldier> It(World.Get()); It; ++It)
        {
            if (It->IsDead() || It->GetCombatFaction() != EBHCombatFaction::Friendly) { continue; }
            const double Radius = It->GetCapsuleComponent()->GetScaledCapsuleRadius() + 45.0;
            for (double Lead : {0.0, 0.12})
            {
                const FVector Position = It->GetActorLocation() + It->GetVelocity() * Lead;
                const auto Blocked = [&](const FVector& Origin, double Length)
                {
                    const double Along = FVector::DotProduct(Position - Origin, Direction);
                    return Along >= 0.0 && Along <= Length + Radius &&
                        FVector::Dist2D(Position, Origin + Direction * Along) <= Radius + 0.07 * Along;
                };
                if (Blocked(Eye, FVector::Dist2D(Eye, Destination)) ||
                    Blocked(Muzzle, Rifle->GetConfig().MuzzleObstructionCheckDistance)) { return true; }
            }
        }
        return false;
    }

    ABHEnemySoldier* FindTarget(const ABHRifle* Rifle, FRotator& Error, ABHEnemySoldier*& Remaining) const
    {
        FVector Eye;
        FRotator View;
        Controller->GetPlayerViewPoint(Eye, View);
        FCollisionQueryParams Query(SCENE_QUERY_STAT(BHCounterattackSight), true, Player.Get());
        Query.AddIgnoredActor(Rifle);
        ABHEnemySoldier* Best = nullptr;
        double Range = BIG_NUMBER;
        for (TActorIterator<ABHEnemySoldier> It(World.Get()); It; ++It)
        {
            if (It->IsDead() || !It->IsOperationGarrisonActive() || !It->IsHostileTo(Player.Get()) ||
                !IsValid(It->GetHealthComponent())) { continue; }
            if (!Remaining || FVector::DistSquared(Eye, It->GetActorLocation()) <
                FVector::DistSquared(Eye, Remaining->GetActorLocation())) { Remaining = *It; }
            if (SquadInPath(Eye, It->GetActorLocation(), Rifle)) { continue; }
            for (double Height : {30.0, 55.0, 0.0})
            {
                const FVector Aim = It->GetActorLocation() + FVector(0, 0, Height) - Eye;
                FHitResult Hit;
                World->LineTraceSingleByChannel(Hit, Eye, Eye + Aim + Aim.GetSafeNormal() * 45.0, ECC_Visibility, Query);
                if (Hit.GetActor() != *It) { continue; }
                if (*It == Target.Get() || Aim.SizeSquared() < Range)
                {
                    Error = (Aim.Rotation() - View).GetNormalized();
                    Best = *It;
                    if (Best == Target.Get()) { return Best; }
                    Range = Aim.SizeSquared();
                }
                break;
            }
        }
        return Best;
    }

    void Look(const FRotator& Delta) const
    {
        Controller->AddYawInput(0.4f * FMath::Clamp(Delta.Yaw, -12.0, 12.0));
        Controller->AddPitchInput(-0.4f * FMath::Clamp(Delta.Pitch, -12.0, 12.0));
    }

    void WalkToLine(const ABHEnemySoldier* Contact, bool bSecuring)
    {
        const FVector Here = Player->GetActorLocation();
        // The walls at Y +/-280 span X 5550..6450. The console on the north side
        // extends to X 7000. Use the east end of the corridor to turn onto either flank.
        FVector Goal = bSecuring ? Center : FVector(6500, 0, 0);
        if (Contact)
        {
            if (SearchSide == 0.0) { SearchSide = Contact->GetActorLocation().Y < 0.0 ? -1.0 : 1.0; }
            const double Lane = SearchSide * 675.0;
            const FVector Route[] = {FVector(6910, 0, 0), FVector(7160, 0, 0), FVector(7160, Lane, 0),
                FVector(5370, Lane, 0), FVector(7160, Lane, 0), FVector(7160, 0, 0)};
            Goal = Route[SearchStep];
            if (FVector::Dist2D(Here, Goal) < 55.0)
            {
                SearchStep = (SearchStep + 1) % UE_ARRAY_COUNT(Route);
                if (!SearchStep) { SearchSide *= -1.0; }
                Goal = Route[SearchStep];
            }
        }
        else if (FMath::Abs(Here.Y) > 100.0)
        {
            Goal = Here.X < 7100.0 && FMath::Abs(Here.Y) > 540.0
                ? FVector(7160, Here.Y, 0) : FVector(Here.X, 0, 0);
        }
        const FVector Delta = Goal - Here;
        const bool bArrived = Delta.Size2D() < 35.0;
        const FRotator Desired(-3.0, bArrived ? 0.0 : Delta.Rotation().Yaw, 0.0);
        const FRotator Error = (Desired - Controller->GetControlRotation()).GetNormalized();
        Look(Error);
        const bool bForward = !bArrived && FMath::Abs(Error.Yaw) < 6.0;
        SetKey(EKeys::LeftShift, bSprinting, bForward && Delta.Size2D() > 200.0);
        SetKey(EKeys::W, bMoving, bForward);
    }

    bool MuzzleBlocked(const ABHRifle* Rifle, const ABHEnemySoldier* Visible) const
    {
        const FVector Muzzle = Rifle->GetPresentationMuzzleTransform().GetLocation();
        const FVector End = Muzzle + Controller->GetControlRotation().Vector() * Rifle->GetConfig().MuzzleObstructionCheckDistance;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(BHCounterattackMuzzle), true, Player.Get());
        Query.AddIgnoredActor(Rifle);
        FHitResult Hit;
        return World->LineTraceSingleByChannel(Hit, Muzzle, End, ECC_Visibility, Query) && Hit.GetActor() != Visible;
    }

    bool Fight(const FBHOpenWorldOperationState& State, double Now)
    {
        const auto* Weapon = Player->GetWeaponComponent();
        const auto* Rifle = IsValid(Weapon) ? Weapon->GetEquippedRifle() : nullptr;
        const auto* Injury = Player->GetInjuryComponent();
        if (!IsValid(Rifle) || !IsValid(Injury) || !Marker.IsValid()) { return Finish(false, TEXT("combat_equipment_missing")); }
        const int32 Ammo = Weapon->GetMagazineAmmo();
        const auto* Health = Target.IsValid() ? Target->GetHealthComponent() : nullptr;
        if (bFiring && Ammo < AmmoBefore && IsValid(Health))
        {
            Misses = Health->GetCurrentHealth() < HealthBefore ? 0 : Misses + AmmoBefore - Ammo;
        }
        if (bFiring && Ammo < AmmoBefore && HealthBefore > 0.f && IsValid(Health) &&
            Health->GetCurrentHealth() <= 0.f && Target->IsDead() && Marker->IsVisible())
        {
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_COUNTERATTACK phase=kill actor=%s rifle=%s marker=1 ammo_before=%d ammo_after=%d wave=%d"),
                *Target->GetName(), *Rifle->GetName(), AmmoBefore, Ammo, Wave);
            bKill = true;
        }
        FRotator Error = FRotator::ZeroRotator;
        ABHEnemySoldier* Remaining = nullptr;
        ABHEnemySoldier* Visible = State.LivingEnemyCount > 0 ? FindTarget(Rifle, Error, Remaining) : nullptr;
        const bool bAligned = Visible && FMath::Abs(Error.Yaw) < 1.5 && FMath::Abs(Error.Pitch) < 1.5;
        if (Visible != Target.Get()) { Misses = 0; }
        const FVector Here = Player->GetActorLocation();
        bool bRelocating = Now < RepositionUntil && FVector::Dist2D(Here, BlockedAt) < 210.0;
        const bool bObstructed = !bRelocating && bAligned && MuzzleBlocked(Rifle, Visible);
        if (Visible && (bObstructed || Misses >= 4))
        {
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_COUNTERATTACK phase=change_angle actor=%s muzzle_blocked=%d misses=%d ammo=%d heat=%.2f player=%s target=%s"),
                *Visible->GetName(), bObstructed, Misses, Ammo, Weapon->GetWeaponHeatNormalized(),
                *Here.ToCompactString(), *Visible->GetActorLocation().ToCompactString());
            Misses = 0;
            BlockedAt = Here;
            RepositionUntil = Now + 2.5;
            bRelocating = true;
        }
        if (Remaining && (bRelocating || Weapon->IsWeaponOverheated()))
        {
            SetKey(EKeys::LeftMouseButton, bFiring, false);
            WalkToLine(Remaining, false);
            return true;
        }
        if (bFiring && (!bAligned || Target.Get() != Visible || Ammo == 0))
        {
            SetKey(EKeys::LeftMouseButton, bFiring, false);
            return true;
        }
        const bool bBandage = Injury->IsBleeding() && Injury->GetFieldDressingCount() > 0;
        const bool bHeal = !Injury->IsBleeding() && Player->GetHealthComponent()->GetHealthPercentage() < 0.75f &&
            Injury->GetMedkitCount() > 0;
        const bool bAid = !Visible && (bBandage || bHeal) && Now - LastAid > 0.35;
        const bool bReload = Weapon->GetReserveAmmo() > 0 && (Ammo == 0 || (!Visible && Ammo <= 12));
        if (Injury->IsMedkitTreatmentActive() || Weapon->IsReloading() || bAid || bReload)
        {
            Release();
            if (Injury->IsMedkitTreatmentActive() || Weapon->IsReloading()) { return true; }
            if (bAid) { Action = bBandage ? EKeys::H : EKeys::J; LastAid = Now; }
            else if (Now - LastReload > 1.0) { Action = EKeys::R; LastReload = Now; }
            if (Action.IsValid()) { Input(Action, true); }
            return true;
        }
        if (!Visible)
        {
            WalkToLine(Remaining, State.bSecuringObjective || !State.bWaitingForWave);
            return true;
        }
        SetKey(EKeys::LeftShift, bSprinting, false);
        SetKey(EKeys::W, bMoving, false);
        Look(Error);
        Target = Visible;
        HealthBefore = Visible->GetHealthComponent()->GetCurrentHealth();
        AmmoBefore = Ammo;
        if (bAligned && Ammo > 0) { SetKey(EKeys::LeftMouseButton, bFiring, true); }
        return true;
    }

    bool CheckWave(const FBHOpenWorldOperationState& State)
    {
        if (State.CurrentWave != Wave + 1 || State.CurrentWave > 3 || State.LivingEnemyCount != 2 ||
            State.EnemyCasualties + State.EnemyRoutedCount != Wave * 2 || LastWait != Wave ||
            (Wave > 0 && !bWaitRestored)) { return Finish(false, TEXT("wave_sequence_invalid")); }
        int32 Hostiles = 0;
        int32 Directors = 0;
        for (TActorIterator<ABHOpenWorldOperationDirector> It(World.Get()); It; ++It)
        {
            if (It->IsOperationInProgress() && It->IsOperationActivated()) { ++Directors; }
        }
        for (TActorIterator<ABHEnemySoldier> It(World.Get()); It; ++It)
        {
            if (It->IsDead() || !It->IsOperationGarrisonActive()) { continue; }
            if (It->GetCombatFaction() == EBHCombatFaction::Friendly)
            {
                if (!Wave && !It->GetFieldOperativeID().IsNone()) { InitialSquad.Add(It->GetFieldOperativeID()); }
                if (!InitialSquad.Contains(It->GetFieldOperativeID())) { return Finish(false, TEXT("unexpected_support")); }
            }
            else
            {
                if (It->IsFirstLightRouteGuard() || It->ActorHasTag(TEXT("BH_Auto_AttackA_Garrison")) ||
                    It->IsHidden() || !It->IsHostileTo(Player.Get())) { return Finish(false, TEXT("wrong_attackers")); }
                ++Hostiles;
            }
        }
        Wave = State.CurrentWave;
        SearchStep = 0;
        SearchSide = RepositionUntil = 0.0;
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_COUNTERATTACK phase=wave wave=%d living=%d support=%d casualties=%d routed=%d active=%d directors=%d"),
            Wave, State.LivingEnemyCount, State.LivingAllyCount, State.EnemyCasualties, State.EnemyRoutedCount, Hostiles, Directors);
        return (Hostiles == 2 && Directors == 1 && InitialSquad.Num() == 2) || Finish(false, TEXT("unexpected_forces"));
    }

    bool Combat(const UBHWarSubsystem* War)
    {
        const double Now = World->GetTimeSeconds();
        SetKey(EKeys::C, bOrderPressed, false);
        const auto* Health = Player->GetHealthComponent();
        if (!IsValid(Health) || Health->IsDead() || Player->IsMissionFailed()) { return Finish(false, TEXT("defense_lost")); }
        if (Action.IsValid()) { Input(Action, false); Action = FKey(); }
        const double Distance = FVector::Dist2D(Player->GetActorLocation(), Center);
        if (Player->IsMissionComplete())
        {
            Release();
            const auto* GS = World->GetGameState<ABHWarGameState>();
            if (!IsValid(GS)) { return Finish(false, TEXT("missing_game_state")); }
            const auto Snapshot = GS->GetActiveOperationSnapshot();
            const auto& Final = Snapshot.OperationState;
            const auto& Result = War->GetCampaignProgression().LastAfterAction;
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_COUNTERATTACK phase=secured held=%.2f progress=%.2f distance_cm=%.1f kill=%d"),
                Now - HoldAt, Final.ObjectiveSecureProgress, Distance, bKill);
            if (Snapshot.Phase != EBHActiveOperationPhase::DebriefSuccess || Snapshot.OperationID != Operation ||
                Final.OperationID != Operation || Final.CurrentWave != 3 || Final.LivingEnemyCount != 0 ||
                Final.EnemyCasualties != Result.EnemyCasualties || Final.EnemyRoutedCount != Result.EnemyRouted ||
                Final.FriendlySupportCasualties != Result.FriendlyCasualties || !bKill || !bWaitRestored ||
                !bHoldShot || !Captured(TEXT("Hold.png")) || HoldAt < 0.0 || Now - HoldAt < 7.4 ||
                Final.ObjectiveSecureProgress < 8.f || Distance > 650.0) { return Finish(false, TEXT("unverified_hold")); }
            Step = EStep::Report;
            Since = FPlatformTime::Seconds();
            Survivors = Player->GetOperationSupportRoster();
            return CheckLiveSurvivors() || Finish(false, TEXT("survivors_disagree_with_field"));
        }
        const auto State = Player->GetOpenWorldOperationState();
        if (!State.bHasSnapshot || !State.bOperationActivated || !State.bDefendingCapturedCompound || State.OperationID != Operation ||
            !State.OperationCenter.Equals(Center, 1.0) || State.DefenseWaveCount != 3 || State.DefenseEnemiesPerWave != 2 ||
            State.EnemySourceSectorID != EnemySource || !Player->IsRuntimeWarOperation() ||
            Player->GetAssignedWarSectorID() != Sector || Player->GetAssignedWarPriorityType() != EBHWarPriorityType::Defend ||
            Player->GetCurrentObjectiveID() != BHObjectiveIds::EliminateGuard || !Player->InputEnabled() ||
            Controller->IsMoveInputIgnored() || Controller->IsLookInputIgnored() || Player->IsWarMapOpen() ||
            War->GetTurnNumber() != BootTurn || War->GetCommittedOperationID() != Operation ||
            War->GetCommittedOperationSectorID() != Sector || War->GetCommittedOperationType() != EBHWarPriorityType::Defend)
        {
            return Finish(false, TEXT("active_order_lost"));
        }
        if (State.CurrentWave != Wave && !CheckWave(State)) { return false; }
        // Keep the returning pair behind the compound entrance while the player covers the center.
        if (!bHoldRequested && Wave == 1 && !State.bWaitingForWave && State.LivingAllyCount > 0)
        {
            bHoldRequested = true;
            if (!State.bFriendlySupportHolding)
            {
                SetKey(EKeys::C, bOrderPressed, true);
                return true;
            }
        }
        if (!bFollowRequested && State.bSecuringObjective && State.ObjectiveSecureProgress >= 1.f &&
            State.bFriendlySupportHolding && State.LivingAllyCount > 0)
        {
            bFollowRequested = true;
            SetKey(EKeys::C, bOrderPressed, true);
            return true;
        }
        if (Now >= NextLog)
        {
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_COUNTERATTACK phase=sample wave=%d living=%d waiting=%d support=%d losses=%d health=%.1f position=%s distance_cm=%.1f breach=%.2f"),
                Wave, State.LivingEnemyCount, State.bWaitingForWave, State.LivingAllyCount, State.FriendlySupportCasualties,
                Health->GetCurrentHealth(), *Player->GetActorLocation().ToCompactString(), Distance, State.DefenseBreachProgress);
            const auto* Weapon = Player->GetWeaponComponent();
            if (State.LivingEnemyCount > 0 && IsValid(Weapon))
            {
                UE_LOG(LogTemp, Display, TEXT("BH_TEST_COUNTERATTACK phase=search leg=%d moving=%d sprint=%d firing=%d target=%s ammo=%d reserve=%d heat=%.2f"),
                    SearchStep, bMoving, bSprinting, bFiring, *GetNameSafe(Target.Get()), Weapon->GetMagazineAmmo(),
                    Weapon->GetReserveAmmo(), Weapon->GetWeaponHeatNormalized());
            }
            NextLog = Now + 1.0;
        }
        const auto* Movement = Player->GetCharacterMovement();
        const bool bGround = IsValid(Movement) && Movement->IsMovingOnGround() && Movement->CurrentFloor.IsWalkableFloor();
        if (!bDefenseShot && Wave == 1 && bGround && State.LivingEnemyCount == 2)
        {
            Capture(TEXT("Defense.png"));
            bDefenseShot = true;
        }
        if (!bReinforcementShot && Wave == 2 && State.LivingEnemyCount == 2 && Captured(TEXT("Defense.png")))
        {
            Capture(TEXT("Reinforcements.png"));
            bReinforcementShot = true;
        }
        if (!Fight(State, Now)) { return false; }
        if (State.bWaitingForWave)
        {
            if (State.LivingEnemyCount != 0 || State.EnemyCasualties + State.EnemyRoutedCount != 2 * Wave ||
                !Economy(War, State.FriendlySupportCasualties, State.EnemyCasualties, 0, false))
            {
                return Finish(false, TEXT("wave_attrition_mismatch"));
            }
            if (LastWait != Wave)
            {
                LastWait = Wave;
                WaitAt = Now;
                UE_LOG(LogTemp, Display, TEXT("BH_TEST_COUNTERATTACK phase=waiting wave=%d living=0 support=%d casualties=%d routed=%d"),
                    Wave, State.LivingAllyCount, State.EnemyCasualties, State.EnemyRoutedCount);
            }
            // Allow the director's coalesced 0.75 s casualty checkpoint to commit the waiting state.
            if (Wave == 1 && !bWaitRestored && !bWaitShot && Now - WaitAt >= 0.55 && Captured(TEXT("Defense.png")))
            {
                Capture(TEXT("Waiting.png"));
                bWaitShot = true;
            }
            if (Wave == 1 && !bWaitRestored && Now - WaitAt >= 1.1)
            {
                if (!bDefenseShot || !bWaitShot || !Captured(TEXT("Waiting.png"))) { return Finish(false, TEXT("missing_defense_frame")); }
                Waiting = State;
                UE_LOG(LogTemp, Display, TEXT("BH_TEST_COUNTERATTACK phase=reload_wait wave=1 operation=%s"), *Operation.ToString());
                return Load(ELoad::Intermission);
            }
        }
        if (State.bSecuringObjective)
        {
            if (Wave != 3 || LastWait != 2 || State.LivingEnemyCount != 0 || !bReinforcementShot ||
                !Captured(TEXT("Reinforcements.png")) || State.ObjectiveSecureProgress < Progress)
            {
                return Finish(false, TEXT("hold_interrupted"));
            }
            if (State.ObjectiveSecureProgress > 0.f)
            {
                if (Distance > 650.0 || !bGround) { return Finish(false, TEXT("player_outside_defense")); }
                if (HoldAt < 0.0) { HoldAt = Now; }
                if (Progress == 0.f || FMath::FloorToInt(State.ObjectiveSecureProgress) > FMath::FloorToInt(Progress))
                {
                    UE_LOG(LogTemp, Display, TEXT("BH_TEST_COUNTERATTACK phase=hold wave=3 progress=%.2f distance_cm=%.1f"),
                        State.ObjectiveSecureProgress, Distance);
                }
                Progress = State.ObjectiveSecureProgress;
                if (!bHoldShot && Progress >= 3.f) { Capture(TEXT("Hold.png")); bHoldShot = true; }
            }
        }
        return true;
    }
    bool CheckLiveSurvivors() const
    {
        TSet<FName> Seen;
        for (TActorIterator<ABHEnemySoldier> It(World.Get()); It; ++It)
        {
            if (It->GetCombatFaction() != EBHCombatFaction::Friendly || It->IsDead() || It->IsIncapacitated()) { continue; }
            const FName ID = It->GetFieldOperativeID();
            const auto* Member = Survivors.FindByPredicate([ID](const auto& S) { return S.MemberID == ID; });
            if (!Member || !InitialSquad.Contains(ID) || Seen.Contains(ID) || !IsValid(It->GetHealthComponent()) ||
                !FMath::IsNearlyEqual(Member->Health, It->GetHealthComponent()->GetCurrentHealth()) ||
                Member->MagazineAmmo != It->GetCurrentMagazineAmmo() || Member->ReserveAmmo != It->GetCurrentReserveAmmo() ||
                Member->FragGrenades != It->GetCurrentFragGrenades() || Member->Archetype != It->GetCombatantArchetype()) { return false; }
            Seen.Add(ID);
        }
        return Seen.Num() == Survivors.Num();
    }

    bool CheckInventory(const TCHAR* Stage, bool bFirst)
    {
        const auto* Health = Player->GetHealthComponent();
        const auto* Injury = Player->GetInjuryComponent();
        const auto* Weapon = Player->GetWeaponComponent();
        if (!IsValid(Health) || !IsValid(Injury) || !IsValid(Weapon)) { return false; }
        const FReportInventory Current{Health->GetCurrentHealth(), Injury->GetBodyArmorDurability(),
            Weapon->GetMagazineAmmo(), Weapon->GetReserveAmmo(), Injury->GetFieldDressingCount(), Injury->GetMedkitCount(),
            Player->GetFragGrenadeCount(), Player->GetSmokeGrenadeCount(), Player->GetEngineeringChargeCount(),
            Player->HasKeycard(TEXT("RedKeycard")) && Player->GetCollectedKeycardPersistenceIDs().Contains(FName(TEXT("FirstLightRedKeycard")))};
        if (bFirst) { ReportInventory = Current; }
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_COUNTERATTACK phase=inventory stage=%s health=%.2f armor=%.2f magazine=%d reserve=%d dressings=%d medkits=%d frag=%d smoke=%d charges=%d keycard=%d"),
            Stage, Current.Health, Current.Armor, Current.Magazine, Current.Reserve, Current.Dressings, Current.Medkits,
            Current.Frags, Current.Smoke, Current.Charges, Current.bKeycard);
        return Current.bKeycard && !Health->IsDead() && FMath::IsNearlyEqual(Current.Health, ReportInventory.Health) &&
            FMath::IsNearlyEqual(Current.Armor, ReportInventory.Armor) && Current.Magazine == ReportInventory.Magazine &&
            Current.Reserve == ReportInventory.Reserve && Current.Dressings == ReportInventory.Dressings &&
            Current.Medkits == ReportInventory.Medkits && Current.Frags == ReportInventory.Frags &&
            Current.Smoke == ReportInventory.Smoke && Current.Charges == ReportInventory.Charges;
    }

    bool CheckRoster(const TCHAR* Stage, int32 Lost) const
    {
        const auto Roster = Player->GetOperationSupportRoster();
        if (Roster.Num() != Survivors.Num() || Roster.Num() + Lost != 2 || Player->GetLivingFieldSquadCount() != 0 ||
            !Player->GetFieldSquadMemberStates().IsEmpty()) { return false; }
        TSet<FName> Seen;
        for (const auto& Member : Roster)
        {
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_COUNTERATTACK phase=survivor stage=%s actor=%s health=%.2f magazine=%d reserve=%d grenades=%d archetype=%d"),
                Stage, *Member.MemberID.ToString(), Member.Health, Member.MagazineAmmo, Member.ReserveAmmo, Member.FragGrenades,
                static_cast<int32>(Member.Archetype));
            const auto* Original = Survivors.FindByPredicate([&](const auto& S) { return S.MemberID == Member.MemberID; });
            if (!Original || Seen.Contains(Member.MemberID) || Member.MemberID.IsNone() || Member.bIncapacitated ||
                Member.Health <= 0.f || !FMath::IsNearlyEqual(Member.Health, Original->Health) ||
                Member.MagazineAmmo != Original->MagazineAmmo || Member.ReserveAmmo != Original->ReserveAmmo ||
                Member.FragGrenades != Original->FragGrenades || Member.Archetype != Original->Archetype) { return false; }
            Seen.Add(Member.MemberID);
        }
        return true;
    }

    bool VisibleScreen(bool bOrders) const
    {
        TArray<UUserWidget*> Widgets;
        UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World.Get(), Widgets,
            bOrders ? UBHWarMapWidget::StaticClass() : UBHMissionCompleteWidget::StaticClass(), true);
        if (Widgets.Num() != 1 || Widgets[0]->GetOwningPlayer() != Controller.Get() || !Widgets[0]->IsVisible()) { return false; }
        if (bOrders) { return Widgets[0]->HasKeyboardFocus() && Player->IsWarMapOpen() && Player->IsOperationDebriefAcknowledged() &&
            !Player->IsMissionComplete() && !Player->IsRuntimeWarOperation(); }
        const auto* Body = Cast<UTextBlock>(Widgets[0]->GetWidgetFromName(TEXT("MissionCompleteText")));
        return IsValid(Body) && Body->IsVisible() && Body->GetText().ToString() == Message &&
            Player->GetMissionCompleteMessage().ToString() == Message && Player->IsMissionComplete() &&
            !Player->IsOperationDebriefAcknowledged() && !Player->IsMissionFailed() && Player->IsRuntimeWarOperation() &&
            Player->GetAssignedWarSectorID() == Sector && Player->GetAssignedWarPriorityType() == EBHWarPriorityType::Defend;
    }

    bool CheckReport(const UBHWarSubsystem* War, bool bOrders)
    {
        const bool bFirst = Loading == ELoad::Intermission && !bOrders;
        const TCHAR* Stage = bOrders ? TEXT("orders") : bCold ? TEXT("cold_report") : bFirst ? TEXT("report") : TEXT("restored");
        const auto Campaign = War->GetCampaignProgression();
        const auto& Record = Campaign.LastAfterAction;
        if (bFirst || (bCold && !bOrders))
        {
            Message = Player->GetMissionCompleteMessage().ToString();
            Victory = bCold ? Baseline : Campaign;
            if (bCold) { Survivors = Player->GetOperationSupportRoster(); }
        }
        int32 Outcomes = 0, Summaries = 0;
        for (const auto& Event : War->GetRecentWarEvents())
        {
            if (Event.SectorID != Sector) { continue; }
            if (Event.EventType == TEXT("OperationSucceeded") && Event.TurnNumber == War->GetTurnNumber()) { ++Outcomes; }
            if (Event.EventType == TEXT("OperationCasualtiesApplied") && Event.TurnNumber == War->GetTurnNumber() - 1) { ++Summaries; }
        }
        int32 Active = 0;
        for (TActorIterator<ABHOpenWorldOperationDirector> It(World.Get()); It; ++It)
        {
            if (It->IsOperationInProgress()) { ++Active; }
        }
        int32 ActiveGuards = 0;
        for (TActorIterator<ABHEnemySoldier> It(World.Get()); It; ++It)
        {
            if (!It->IsFirstLightCompoundGuard() || It->IsDead()) { continue; }
            if (It->IsOperationGarrisonActive() || !It->IsHidden() || It->GetActorEnableCollision() || It->CanBeDamaged())
            {
                ++ActiveGuards;
                UE_LOG(LogTemp, Display, TEXT("BH_TEST_COUNTERATTACK phase=stale_guard stage=%s actor=%s active=%d hidden=%d collision=%d damageable=%d"),
                    Stage, *It->GetName(), It->IsOperationGarrisonActive(), It->IsHidden(), It->GetActorEnableCollision(), It->CanBeDamaged());
            }
        }
        const bool bManifest = CheckRoster(Stage, Record.FriendlyCasualties);
        if (!CheckInventory(Stage, bFirst || (bCold && !bOrders))) { return Finish(false, TEXT("defense_inventory_mismatch")); }
        const bool bAccounting = Economy(War, Record.FriendlyCasualties, Record.EnemyCasualties, Record.EnemyRouted, true);
        const bool bScreen = VisibleScreen(bOrders) && Message.Contains(TEXT("COUNTERATTACK REPELLED")) &&
            Message.Contains(FString::Printf(TEXT("NEXT DEPLOYMENT // RETURNING SUPPORT %d"), Survivors.Num()));
        const bool bValid = bScreen && bManifest && bAccounting && Outcomes == 1 && Summaries == 1 && !Active && !ActiveGuards &&
            !War->HasCommittedOperation() && War->GetTurnNumber() == BootTurn + (bCold ? 0 : 1) &&
            Campaign.CompletedOperations == 2 && Campaign.SuccessfulOperations == 2 && Record.TotalScore > 0 &&
            Campaign.CampaignMerit == Baseline.CampaignMerit + (bCold ? 0 : Record.TotalScore) &&
            Record.bSucceeded && Record.OperationType == EBHWarPriorityType::Defend && Record.SectorID == Sector &&
            Record.OperationID == Operation && Record.EnemyCasualties + Record.EnemyRouted == 6 &&
            FBHOperationAfterActionRecord::StaticStruct()->CompareScriptStruct(&Victory.LastAfterAction, &Record, 0);
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_COUNTERATTACK phase=%s operation=%s turn=%d completed=%d successful=%d merit=%d score=%d support=%d friendly_losses=%d casualties=%d routed=%d staging=%.2f southbridge=%.2f korona=%.2f success=%d screen=%d manifest=%d economy=%d outcomes=%d summaries=%d directors=%d active_guards=%d"),
            Stage, *Record.OperationID.ToString(), War->GetTurnNumber(), Campaign.CompletedOperations, Campaign.SuccessfulOperations,
            Campaign.CampaignMerit, Record.TotalScore, Survivors.Num(), Record.FriendlyCasualties, Record.EnemyCasualties,
            Record.EnemyRouted, War->GetSectorState(Staging).Supply, War->GetSectorState(EnemySource).Supply,
            War->GetSectorState(Sector).Supply, bValid, bScreen, bManifest, bAccounting, Outcomes, Summaries, Active, ActiveGuards);
        if (!bValid) { return Finish(false, TEXT("defense_report_mismatch")); }
        ReportImage = bOrders ? TEXT("Orders.png") : bCold ? TEXT("ColdReport.png") :
            bFirst ? TEXT("Report.png") : TEXT("RestoredReport.png");
        Capture(*ReportImage);
        Step = bOrders ? EStep::OrdersCapture : EStep::ReportCapture;
        return true;
    }

    bool AwaitLoad(UWorld* Current, const UBHWarSubsystem* War, double Now)
    {
        if (Now - Since > 30.0) { return Finish(false, TEXT("checkpoint_timeout")); }
        if (!IsValid(Current) || Current == World.Get() || !Current->HasBegunPlay()) { return true; }
        if (!IsFirstLight(Current) || Current->GetGameInstance() != Game.Get()) { return Finish(false, TEXT("wrong_destination")); }
        auto* PC = Current->GetFirstPlayerController();
        auto* Pawn = IsValid(PC) ? Cast<ABHCharacter>(PC->GetPawn()) : nullptr;
        const bool bTerminal = Loading == ELoad::Report || Loading == ELoad::ColdReport;
        if (!IsValid(Pawn) || Pawn == Player.Get() || !PC->IsLocalController() || Pawn->GetController() != PC ||
            !Pawn->IsRuntimeWarOperation() || (bTerminal ? !Pawn->IsMissionComplete() : !Pawn->GetOpenWorldOperationState().bOperationActivated))
        {
            return true;
        }
        World = Current;
        Controller = PC;
        Player = Pawn;
        Since = Now;
        if (bTerminal) { Step = EStep::Report; return true; }
        const auto Campaign = War->GetCampaignProgression();
        if (Campaign.CampaignMerit != Baseline.CampaignMerit || Campaign.CompletedOperations != 1 ||
            Campaign.SuccessfulOperations != 1 || Campaign.LastAfterAction.OperationID != Baseline.LastAfterAction.OperationID ||
            (Loading == ELoad::Defense && !Economy(War, 0, 0, 0, false)) ||
            War->GetCommittedOperationSupplySourceSectorID() != Staging || War->GetCommittedOperationEnemySourceSectorID() != EnemySource)
        {
            return Finish(false, TEXT("campaign_changed_on_load"));
        }
        TArray<UUserWidget*> Widgets;
        UWidgetBlueprintLibrary::GetAllWidgetsOfClass(Current, Widgets, UBHHitMarkerWidget::StaticClass(), true);
        if (Widgets.Num() != 1 || Widgets[0]->GetOwningPlayer() != PC) { return Finish(false, TEXT("missing_hit_marker")); }
        Marker = Cast<UBHHitMarkerWidget>(Widgets[0]);
        if (Loading == ELoad::Intermission)
        {
            const auto State = Pawn->GetOpenWorldOperationState();
            if (State.CurrentWave != 1 || !State.bWaitingForWave || State.LivingEnemyCount || State.SecondsUntilNextWave <= 0.f ||
                State.EnemyCasualties != Waiting.EnemyCasualties || State.EnemyRoutedCount != Waiting.EnemyRoutedCount ||
                State.FriendlySupportCasualties != Waiting.FriendlySupportCasualties || State.LivingAllyCount != Waiting.LivingAllyCount)
            {
                return Finish(false, TEXT("wave_checkpoint_mismatch"));
            }
            bWaitRestored = true;
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_COUNTERATTACK phase=resumed_wait wave=1 living=0 support=%d casualties=%d routed=%d remaining=%.2f"),
                State.LivingAllyCount, State.EnemyCasualties, State.EnemyRoutedCount, State.SecondsUntilNextWave);
        }
        NextLog = 0.0;
        LastAid = LastReload = -5.0;
        Step = EStep::Combat;
        return true;
    }

    bool Poll(float)
    {
        const double Now = FPlatformTime::Seconds();
        if (Now >= Deadline) { return Finish(false, TEXT("timeout")); }
        if (!Game.IsValid() || !FSlateApplication::IsInitialized()) { return Finish(false, TEXT("game_lost")); }
        auto* War = Game->GetSubsystem<UBHWarSubsystem>();
        if (!IsValid(War)) { return Finish(false, TEXT("missing_campaign")); }
        UWorld* Current = Game->GetWorld();
        if (Step == EStep::Loading) { return AwaitLoad(Current, War, Now); }
        if (!World.IsValid() || World.Get() != Current) { return Finish(false, TEXT("unexpected_travel")); }
        if (Step == EStep::Boot) { return !Current->HasBegunPlay() || Boot(War); }
        if (!Controller.IsValid() || !Player.IsValid() || Controller->GetPawn() != Player.Get() ||
            !Current->GetGameViewport() || !Current->GetGameViewport()->Viewport) { return Finish(false, TEXT("player_lost")); }
        if (Step == EStep::Combat) { return Combat(War); }
        if (Step == EStep::Report || Step == EStep::Orders) { return Now - Since < 0.45 || CheckReport(War, Step == EStep::Orders); }
        if (!Captured(*ReportImage)) { return true; }
        if (Step == EStep::OrdersCapture) { return Finish(true, TEXT("korona_counterattack_orders")); }
        if (!bCold)
        {
            if (Loading == ELoad::Intermission) { return Load(ELoad::Report); }
            return Finish(true, TEXT("korona_counterattack"));
        }
        const FKeyEvent Enter(EKeys::Enter, FModifierKeysState(), 0u, false, 13, 13);
        const bool bHandled = FSlateApplication::Get().ProcessKeyDownEvent(Enter);
        FSlateApplication::Get().ProcessKeyUpEvent(Enter);
        Step = EStep::Orders;
        Since = Now;
        return bHandled || Finish(false, TEXT("continue_unhandled"));
    }
};

FAutoConsoleCommandWithWorld GCounterattackSmokeTest(
    TEXT("BH.TestCounterattack"),
    TEXT("Play the saved Korona counterattack in an isolated offscreen First Light game."),
    FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
    {
        const auto Probe = MakeShared<FCounterattackProbe>();
        if (!Probe->IsIsolated(World))
        {
            UE_LOG(LogTemp, Error, TEXT("BH_TEST_COUNTERATTACK result=failure detail=unsafe_fixture"));
            return;
        }
        FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda(
            [Probe](float DeltaTime) { return Probe->Poll(DeltaTime); }), 0.035f);
    }));
}

#endif
