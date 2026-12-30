#if WITH_DEV_AUTOMATION_TESTS

#include "BHAmmoSupply.h"
#include "BHCharacter.h"
#include "BHEnemyAIController.h"
#include "BHEnemySoldier.h"
#include "BHFirstLightBridge.h"
#include "BHHealthComponent.h"
#include "BHHitMarkerWidget.h"
#include "BHInjuryComponent.h"
#include "BHMedicalSupply.h"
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
#include "Components/StaticMeshComponent.h"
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
#include "NavigationPath.h"
#include "NavigationSystem.h"

namespace
{
struct FCounterattackProbe : TSharedFromThis<FCounterattackProbe>
{
    enum class EStep { Boot, Loading, Combat, Report, ReportCapture, Orders, OrdersCapture,
        Confirm, BridgeLoading, Arrival, ArrivalCapture, Navigation, Crossing, CrossingCapture, LoadFailed };
    enum class ELoad { Defense, Intermission, Report, ColdReport };
    EStep Step = EStep::Boot;
    ELoad Loading = ELoad::Defense;
    const bool bCold = FParse::Param(FCommandLine::Get(), TEXT("BHDefenseReportOnly"));
    const bool bBridge = FParse::Param(FCommandLine::Get(), TEXT("BHSouthBridge"));
    const bool bBridgeCold = FParse::Param(FCommandLine::Get(), TEXT("BHBridgeColdResume"));
    const bool bAssault = FParse::Param(FCommandLine::Get(), TEXT("BHBridgeAssault"));
    const double Deadline = FPlatformTime::Seconds() + (bAssault ? 185.0 : bCold && !bBridge ? 60.0 : 130.0);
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
    const FVector WestBank = FVector(-4700, -1800, 0);
    TWeakObjectPtr<ABHFirstLightBridge> Crossing;
    FName SupplySource;
    float Cost = 0.f, ExpectedSupply = 0.f;
    bool bPaidReload = false;
    FVector Previous = FVector::ZeroVector;
    int32 DeckSamples = 0;
    struct FBridgeAlly
    {
        TWeakObjectPtr<ABHEnemySoldier> Unit;
        FName ID;
        FVector Last = FVector::ZeroVector;
        int32 Samples = 0;
        bool bWalkway = false, bCrossed = false;
    };
    TArray<FBridgeAlly> Escorts;
    TWeakObjectPtr<ABHSupplyBase> SupplyDrop;
    TSet<FName> BlockedDrops;
    double DropStarted = 0.0, AlignedAt = 0.0;
    int32 StockBefore = INDEX_NONE, MedkitsBefore = 0, SalvageWave = 0, MedicalWave = 0;
    bool bBacking = false;
    bool bRight = false, bInLane = false;
    double NextSquadLog = 0.0;
    int32 ReportTurn = 0;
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
        if ((bBridge ? bCold == bBridgeCold : bBridgeCold || bAssault) ||
            !IsFirstLight(InWorld) || !FParse::Param(Args, TEXT("game")) || !FParse::Param(Args, TEXT("unattended")) ||
            !FParse::Param(Args, TEXT("RenderOffscreen")) || FParse::Param(Args, TEXT("NullRHI")) ||
            !FParse::Value(Args, TEXT("UserDir="), UserDir) || FPaths::IsRelative(UserDir) ||
            !FParse::Value(Args, TEXT("BHTestSaveSlotSuffix="), Suffix) || !Suffix.StartsWith(TEXT("Defense_")) ||
            !FGuid::ParseExact(Suffix.RightChop(8), EGuidFormats::Digits, Run) || !Run.IsValid()) { return false; }
        const TCHAR* Cursor = Args;
        while (FParse::Token(Cursor, Token, false))
        {
            if ((Token.StartsWith(TEXT("-BH")) || Token.StartsWith(TEXT("/BH")) || Token.StartsWith(TEXT("BH"))) &&
                Token != TEXT("-BHTestSaveSlotSuffix=") + Suffix && Token != TEXT("-BHDefenseReportOnly") &&
                Token != TEXT("-BHSouthBridge") && Token != TEXT("-BHBridgeColdResume") && Token != TEXT("-BHBridgeAssault")) { return false; }
        }
        FPaths::NormalizeDirectoryName(UserDir);
        const FString Expected = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectDir(), TEXT("Saved/TestUsers"), Suffix));
        if (!FPaths::IsSamePath(UserDir, Expected) ||
            !FPaths::IsUnderDirectory(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()), Expected)) { return false; }
        for (const TCHAR* File : {TEXT("Defense.png"), TEXT("Waiting.png"), TEXT("Reinforcements.png"), TEXT("Hold.png"), TEXT("Report.png"),
            TEXT("RestoredReport.png"), TEXT("ColdReport.png"), TEXT("Orders.png"), TEXT("Bridge.png"),
            TEXT("Paid.png"), TEXT("Resume.png"), TEXT("Crossing.png"), TEXT("Wave2.png"), TEXT("Wave3.png"),
            TEXT("Secure.png"), TEXT("BridgeReport.png"), TEXT("ColdBridgeReport.png"), TEXT("BridgeOrders.png"),
            TEXT("Pickup.png"), TEXT("Medical.png")})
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
        SetKey(EKeys::S, bBacking, false);
        SetKey(EKeys::D, bRight, false);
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
        if (bBridgeCold)
        {
            Victory = Baseline;
            SupplySource = War->GetCommittedOperationSupplySourceSectorID();
            Cost = War->GetOperationSupplyCost(EnemySource, EBHWarPriorityType::Attack);
            ExpectedSupply = War->GetSectorState(SupplySource).Supply;
            return BridgeCampaign(War) ? LoadBridge() : Finish(false, TEXT("wrong_bridge_campaign"));
        }
        if (bAssault)
        {
            if (Operation.IsNone() || !Last.bSucceeded || Last.SectorID != EnemySource || Last.OperationType != EBHWarPriorityType::Attack ||
                Bridge.Owner != EBHWarFaction::Friendly || War->HasCommittedOperation() ||
                Baseline.CompletedOperations != 3 || Baseline.SuccessfulOperations != 3) { return Finish(false, TEXT("wrong_bridge_report")); }
            Victory = Baseline;
            ReportTurn = BootTurn;
            return Load(ELoad::ColdReport);
        }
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
                (bAssault && !ABHFirstLightBridge::ContainsPosition(It->GetActorLocation(), WestBank + FVector(0, 0, 40))) ||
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

    FVector WestBankGoal(const FVector& Local, const ABHEnemySoldier* Contact)
    {
        // Pass south of the two checkpoint barricades before turning into the central firing lane.
        if (Local.X > 140 && Local.Y < -450) { return FVector(0, -630, 0); }
        if (FMath::Abs(Local.Y) > 85) { return FVector(Local.X, 0, 0); }
        if (!Contact) { return FVector::ZeroVector; }
        const FVector Enemy = Contact->GetActorLocation() - WestBank;
        const double Side = Enemy.Y >= 0 ? 1.0 : -1.0;
        const FVector Route[] = {{0, 0, 0}, {-735, 0, 0}, {-1250, 0, 0}, {-735, Side * 65, 0}};
        if (FVector::Dist2D(Local, Route[SearchStep]) < 65) { SearchStep = (SearchStep + 1) % UE_ARRAY_COUNT(Route); }
        return Route[SearchStep];
    }

    void WalkToLine(const ABHEnemySoldier* Contact, bool bSecuring)
    {
        const FVector Here = Player->GetActorLocation();
        // The walls at Y +/-280 span X 5550..6450. The console on the north side
        // extends to X 7000. Use the east end of the corridor to turn onto either flank.
        FVector Goal = bSecuring ? Center : FVector(6500, 0, 0);
        if (bAssault) { Goal = WestBank + WestBankGoal(Here - WestBank, Contact); }
        else if (Contact)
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
        const FRotator Desired(-3.0, bArrived ? (bAssault ? 180.0 : 0.0) : Delta.Rotation().Yaw, 0.0);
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

    bool ApproachSupply(double Now, bool bMedical)
    {
        FVector Eye;
        FRotator View;
        Controller->GetPlayerViewPoint(Eye, View);
        if (!SupplyDrop.IsValid())
        {
            double Best = BIG_NUMBER;
            for (TActorIterator<ABHSupplyBase> It(World.Get()); It; ++It)
            {
                if (!It->IsRuntimeSupply() || It->IsConsumed() || BlockedDrops.Contains(It->GetFName())) { continue; }
                if (bMedical ? !It->IsA<ABHMedicalSupply>() : !It->IsA<ABHAmmoSupply>()) { continue; }
                const auto* Mesh = It->FindComponentByClass<UStaticMeshComponent>();
                if (!IsValid(Mesh) || !ABHFirstLightBridge::ContainsPosition(Mesh->Bounds.Origin, WestBank + FVector(0, 0, 40))) { continue; }
                const double Distance = FVector::Dist2D(Eye, Mesh->Bounds.Origin);
                if (Distance < Best) { SupplyDrop = *It; Best = Distance; }
            }
            if (!SupplyDrop.IsValid()) { return false; }
            DropStarted = Now;
            AlignedAt = 0.0;
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_COUNTERATTACK phase=approach_%s actor=%s distance_cm=%.1f wave=%d"),
                bMedical ? TEXT("medical") : TEXT("ammo"), *SupplyDrop->GetName(), Best, Wave);
        }
        const auto* Mesh = SupplyDrop->FindComponentByClass<UStaticMeshComponent>();
        if (!IsValid(Mesh) || SupplyDrop->IsConsumed() || Now - DropStarted > 2.8)
        {
            BlockedDrops.Add(SupplyDrop->GetFName());
            SupplyDrop.Reset();
            Release();
            return true;
        }
        const FVector Delta = Mesh->Bounds.Origin - Eye;
        const double Range = Delta.Size2D();
        const FRotator Desired = Range > 165 ? FRotator(-8, Delta.Rotation().Yaw, 0) : Delta.Rotation();
        const FRotator Error = (Desired - View).GetNormalized();
        const bool bForward = Range > 165 && FMath::Abs(Error.Yaw) < 10;
        SetKey(EKeys::LeftMouseButton, bFiring, false);
        SetKey(EKeys::LeftShift, bSprinting, bForward && Range > 380);
        SetKey(EKeys::W, bMoving, bForward);
        SetKey(EKeys::S, bBacking, Range < 55);
        Look(Error);
        if (Range >= 55 && Range <= 165 && FMath::Abs(Error.Yaw) < 2 && FMath::Abs(Error.Pitch) < 2)
        {
            FHitResult Hit;
            const FCollisionQueryParams Query(SCENE_QUERY_STAT(BHBridgeSupply), false, Player.Get());
            if (World->LineTraceSingleByChannel(Hit, Eye, Eye + View.Vector() * 290, ECC_Visibility, Query) &&
                Hit.GetActor() == SupplyDrop.Get())
            {
                // Let the local interaction prompt settle before recording the first pickup of each kind.
                if (AlignedAt == 0.0) { AlignedAt = Now; }
                if (Now - AlignedAt < 0.14) { return true; }
                const bool bMedicine = SupplyDrop->IsA<ABHMedicalSupply>();
                const TCHAR* Image = bMedicine ? TEXT("Medical.png") : TEXT("Pickup.png");
                if (!Captured(Image) && !FScreenshotRequest::IsScreenshotRequested()) { Capture(Image); return true; }
                if (FScreenshotRequest::IsScreenshotRequested()) { return true; }
                const auto* Injury = Player->GetInjuryComponent();
                MedkitsBefore = Injury->GetMedkitCount();
                StockBefore = bMedicine ? Injury->GetFieldDressingCount() : Player->GetWeaponComponent()->GetReserveAmmo();
                Action = EKeys::F;
                Input(Action, true);
                return true;
            }
        }
        AlignedAt = 0.0;
        return true;
    }

    bool Fight(const FBHOpenWorldOperationState& State, double Now)
    {
        const auto* Weapon = Player->GetWeaponComponent();
        const auto* Rifle = IsValid(Weapon) ? Weapon->GetEquippedRifle() : nullptr;
        const auto* Injury = Player->GetInjuryComponent();
        if (!IsValid(Rifle) || !IsValid(Injury) || !Marker.IsValid()) { return Finish(false, TEXT("combat_equipment_missing")); }
        const int32 Ammo = Weapon->GetMagazineAmmo();
        const int32 Reserve = Weapon->GetReserveAmmo();
        if (StockBefore != INDEX_NONE)
        {
            const bool bConsumed = SupplyDrop.IsValid() && SupplyDrop->IsConsumed();
            if (const auto* AmmoSupply = Cast<ABHAmmoSupply>(SupplyDrop.Get()))
            {
                UE_LOG(LogTemp, Display, TEXT("BH_TEST_COUNTERATTACK phase=salvage actor=%s before=%d after=%d consumed=%d wave=%d waiting=%d"),
                    *AmmoSupply->GetName(), StockBefore, Reserve, bConsumed, Wave, State.bWaitingForWave);
                if (!bConsumed || Reserve <= StockBefore || Reserve - StockBefore > AmmoSupply->GetReserveAmmoAmount())
                {
                    return Finish(false, TEXT("bridge_ammo_not_recovered"));
                }
                if (State.bWaitingForWave) { SalvageWave = Wave; }
            }
            else
            {
                UE_LOG(LogTemp, Display, TEXT("BH_TEST_COUNTERATTACK phase=medical actor=%s before=%d after=%d consumed=%d wave=%d waiting=%d medkits_before=%d medkits_after=%d bleeding=%d"),
                    *GetNameSafe(SupplyDrop.Get()), StockBefore, Injury->GetFieldDressingCount(), bConsumed, Wave, State.bWaitingForWave,
                    MedkitsBefore, Injury->GetMedkitCount(), Injury->IsBleeding());
                if (!bConsumed || !SupplyDrop->IsA<ABHMedicalSupply>() || Injury->GetFieldDressingCount() <= StockBefore ||
                    Injury->GetMedkitCount() <= MedkitsBefore) { return Finish(false, TEXT("bridge_medical_not_recovered")); }
                MedicalWave = Wave;
            }
            StockBefore = INDEX_NONE;
            SupplyDrop.Reset();
        }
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
        const bool bEmpty = bAssault && Ammo + Reserve == 0;
        if (bEmpty && Remaining) { Visible = nullptr; }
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
        const bool bGap = bAssault && State.bWaitingForWave;
        const bool bNeedAmmo = (bGap && SalvageWave != Wave && (!SalvageWave || Ammo + Reserve < 28)) ||
            (bEmpty && State.LivingEnemyCount > 0);
        const float HealThreshold = bNeedAmmo || (bGap && State.SecondsUntilNextWave < 4.f) ? 0.50f : 0.75f;
        const bool bHeal = !Injury->IsBleeding() && Player->GetHealthComponent()->GetHealthPercentage() < HealThreshold &&
            Injury->GetMedkitCount() > 0;
        const bool bAid = !Visible && (bBandage || bHeal) && Now - LastAid > 0.35;
        const bool bOutOfDressings = Injury->IsBleeding() && !Injury->GetFieldDressingCount();
        const bool bLowMedical = Injury->GetFieldDressingCount() <= 1 || !Injury->GetMedkitCount();
        const bool bNeedMedical = bAssault && !Visible && !State.bSecuringObjective &&
            (bOutOfDressings || (bGap && MedicalWave != Wave && bLowMedical && !bNeedAmmo && State.SecondsUntilNextWave > 2.f));
        if (!bAid && !Weapon->IsReloading() && !Injury->IsMedkitTreatmentActive())
        {
            if (bNeedMedical && ApproachSupply(Now, true)) { return true; }
            if (bNeedAmmo && ApproachSupply(Now, false)) { return true; }
        }
        if (SupplyDrop.IsValid()) { SupplyDrop.Reset(); Release(); }
        const bool bReload = Reserve > 0 && (Ammo == 0 || (!Visible && Ammo <= 12) ||
            (bGap && Ammo < 20 && State.SecondsUntilNextWave >= 2.f));
        if (Injury->IsMedkitTreatmentActive() || Weapon->IsReloading() || bAid || bReload)
        {
            Release();
            if (Injury->IsMedkitTreatmentActive() || Weapon->IsReloading()) { return true; }
            if (bAid)
            {
                Action = bBandage ? EKeys::H : EKeys::J;
                LastAid = Now;
                if (bAssault)
                {
                    UE_LOG(LogTemp, Display, TEXT("BH_TEST_COUNTERATTACK phase=treat key=%s wave=%d health=%.1f bleeding=%d dressings=%d medkits=%d"),
                        *Action.ToString(), Wave, Player->GetHealthComponent()->GetCurrentHealth(), Injury->IsBleeding(),
                        Injury->GetFieldDressingCount(), Injury->GetMedkitCount());
                }
            }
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

    int32 EnemiesThrough(int32 ThroughWave) const { return ThroughWave * 2 + (bAssault && ThroughWave > 0 ? 2 : 0); }

    bool CheckWave(const FBHOpenWorldOperationState& State)
    {
        if (State.CurrentWave != Wave + 1 || State.CurrentWave > 3 || State.LivingEnemyCount != 2 ||
            State.EnemyCasualties + State.EnemyRoutedCount != EnemiesThrough(Wave) || LastWait != Wave ||
            (!bAssault && Wave > 0 && !bWaitRestored)) { return Finish(false, TEXT("wave_sequence_invalid")); }
        int32 Hostiles = 0;
        int32 Directors = 0;
        for (TActorIterator<ABHOpenWorldOperationDirector> It(World.Get()); It; ++It)
        {
            if (It->IsOperationInProgress() && It->IsOperationActivated()) { ++Directors; }
        }
        for (TActorIterator<ABHEnemySoldier> It(World.Get()); It; ++It)
        {
            if (It->IsDead() || !It->IsOperationGarrisonActive()) { continue; }
            if (bAssault && !ABHFirstLightBridge::ContainsPosition(It->GetActorLocation(), State.OperationCenter)) { continue; }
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
        if (bAssault)
        {
            BlockedDrops.Reset();
            if (!Captured(Wave == 2 ? TEXT("Crossing.png") : TEXT("Wave2.png"))) { return Finish(false, TEXT("missing_bridge_frame")); }
            Capture(Wave == 2 ? TEXT("Wave2.png") : TEXT("Wave3.png"));
        }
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
        if (!IsValid(Health) || Health->IsDead() || Player->IsMissionFailed())
        {
            return Finish(false, bAssault ? TEXT("bridge_assault_lost") : TEXT("defense_lost"));
        }
        if (Action.IsValid()) { Input(Action, false); Action = FKey(); }
        const double Distance = FVector::Dist2D(Player->GetActorLocation(), bAssault ? WestBank : Center);
        const TCHAR* HoldImage = bAssault ? TEXT("Secure.png") : TEXT("Hold.png");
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
                Final.FriendlySupportCasualties != Result.FriendlyCasualties || !bKill || (!bAssault && !bWaitRestored) ||
                !bHoldShot || !Captured(HoldImage) || HoldAt < 0.0 || Now - HoldAt < 7.4 ||
                Final.ObjectiveSecureProgress < 8.f || Distance > 650.0) { return Finish(false, TEXT("unverified_hold")); }
            Step = EStep::Report;
            Since = FPlatformTime::Seconds();
            Survivors = Player->GetOperationSupportRoster();
            if (bAssault)
            {
                if (!SalvageWave) { return Finish(false, TEXT("missing_interwave_salvage")); }
                Victory = War->GetCampaignProgression();
                ReportTurn = War->GetTurnNumber();
                if (ReportTurn <= BootTurn || Victory.CampaignMerit != Baseline.CampaignMerit + Result.TotalScore ||
                    Survivors.IsEmpty() || Escorts.Num() != 2) { return Finish(false, TEXT("bridge_outcome_incomplete")); }
                for (const auto& Survivor : Survivors)
                {
                    if (!Escorts.ContainsByPredicate([&](const FBridgeAlly& Ally) { return Ally.ID == Survivor.MemberID &&
                        Ally.bCrossed && Ally.Unit.IsValid() && !Ally.Unit->IsDead() && !Ally.Unit->IsIncapacitated(); }))
                    {
                        return Finish(false, TEXT("bridge_survivor_did_not_cross"));
                    }
                }
            }
            return CheckLiveSurvivors() || Finish(false, TEXT("survivors_disagree_with_field"));
        }
        const auto State = Player->GetOpenWorldOperationState();
        const FName ActiveSector = bAssault ? EnemySource : Sector;
        const auto ActiveType = bAssault ? EBHWarPriorityType::Attack : EBHWarPriorityType::Defend;
        const bool bSite = bAssault
            ? State.OperationCenter.Equals(WestBank + FVector(0, 0, 40), 1.0) && State.OperationVariationIndex == 1 &&
                State.AttackEnemyCount == 4 && State.AttackReinforcementWaveCount == 2 && State.AttackReinforcementsPerWave == 2 &&
                Crossing.IsValid() && !Crossing->IsHidden() && War->GetCommittedOperationSupplySourceSectorID() == SupplySource
            : State.bDefendingCapturedCompound && State.OperationCenter.Equals(Center, 1.0) && State.DefenseWaveCount == 3 &&
                State.DefenseEnemiesPerWave == 2 && War->GetTurnNumber() == BootTurn;
        if (!State.bHasSnapshot || !State.bOperationActivated || !bSite || State.OperationID != Operation ||
            State.EnemySourceSectorID != EnemySource || !Player->IsRuntimeWarOperation() ||
            Player->GetAssignedWarSectorID() != ActiveSector || Player->GetAssignedWarPriorityType() != ActiveType ||
            Player->GetCurrentObjectiveID() != BHObjectiveIds::EliminateGuard || !Player->InputEnabled() ||
            Controller->IsMoveInputIgnored() || Controller->IsLookInputIgnored() || Player->IsWarMapOpen() ||
            War->GetCommittedOperationID() != Operation || War->GetCommittedOperationSectorID() != ActiveSector ||
            War->GetCommittedOperationType() != ActiveType)
        {
            return Finish(false, TEXT("active_order_lost"));
        }
        if (State.CurrentWave != Wave && !CheckWave(State)) { return false; }
        // Keep the returning pair behind the compound entrance while the player covers the center.
        if (!bAssault && !bHoldRequested && Wave == 1 && !State.bWaitingForWave && State.LivingAllyCount > 0)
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
        if (!bAssault && !bDefenseShot && Wave == 1 && bGround && State.LivingEnemyCount == 2)
        {
            Capture(TEXT("Defense.png"));
            bDefenseShot = true;
        }
        if (!bAssault && !bReinforcementShot && Wave == 2 && State.LivingEnemyCount == 2 && Captured(TEXT("Defense.png")))
        {
            Capture(TEXT("Reinforcements.png"));
            bReinforcementShot = true;
        }
        if (!Fight(State, Now)) { return false; }
        if (State.bWaitingForWave)
        {
            if (State.LivingEnemyCount != 0 || State.EnemyCasualties + State.EnemyRoutedCount != EnemiesThrough(Wave) ||
                (!bAssault && !Economy(War, State.FriendlySupportCasualties, State.EnemyCasualties, 0, false)))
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
            if (bAssault) { return true; }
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
            const bool bWaveFrame = bAssault ? Captured(TEXT("Wave3.png")) : bReinforcementShot && Captured(TEXT("Reinforcements.png"));
            if (Wave != 3 || LastWait != 2 || State.LivingEnemyCount != 0 || !bWaveFrame || State.ObjectiveSecureProgress < Progress)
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
                if (!bHoldShot && Progress >= 3.f) { Capture(HoldImage); bHoldShot = true; }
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
            Player->GetAssignedWarSectorID() == (bAssault ? EnemySource : Sector) &&
            Player->GetAssignedWarPriorityType() == (bAssault ? EBHWarPriorityType::Attack : EBHWarPriorityType::Defend);
    }

    bool CheckBridgeReport(const UBHWarSubsystem* War, bool bOrders)
    {
        const TCHAR* Stage = bOrders ? TEXT("bridge_orders") : bCold ? TEXT("cold_bridge_report") : TEXT("bridge_report");
        if (!bOrders)
        {
            Message = Player->GetMissionCompleteMessage().ToString();
            if (bCold) { Survivors = Player->GetOperationSupportRoster(); }
        }
        const auto Campaign = War->GetCampaignProgression();
        const auto& Record = Campaign.LastAfterAction;
        const auto CapturedSector = War->GetSectorState(EnemySource);
        int32 Outcomes = 0, Summaries = 0;
        for (const auto& Event : War->GetRecentWarEvents())
        {
            if (Event.SectorID != EnemySource) { continue; }
            if (Event.EventType == TEXT("OperationSucceeded") && Event.TurnNumber == ReportTurn) { ++Outcomes; }
            if (Event.EventType == TEXT("OperationCasualtiesApplied") && Event.TurnNumber == ReportTurn - 1) { ++Summaries; }
        }
        const bool bManifest = CheckInventory(Stage, !bOrders) && !Survivors.IsEmpty() && CheckRoster(Stage, Record.FriendlyCasualties);
        const bool bScreen = VisibleScreen(bOrders) && Message.Contains(TEXT("SOUTH BRIDGE SECURED // WEST BANK HELD")) &&
            Message.Contains(FString::Printf(TEXT("NEXT DEPLOYMENT // RETURNING SUPPORT %d"), Survivors.Num()));
        const bool bValid = bManifest && bScreen && Outcomes == 1 && Summaries == 1 && !War->HasCommittedOperation() &&
            War->GetTurnNumber() == ReportTurn && CapturedSector.Owner == EBHWarFaction::Friendly &&
            (!bCold || (FMath::IsNearlyEqual(CapturedSector.Supply, Bridge.Supply, 0.01f) &&
                FMath::IsNearlyEqual(War->GetSectorState(Staging).Supply, Home.Supply, 0.01f) &&
                FMath::IsNearlyEqual(War->GetSectorState(Sector).Supply, Compound.Supply, 0.01f))) &&
            Campaign.CompletedOperations == 3 && Campaign.SuccessfulOperations == 3 && Campaign.CampaignMerit == Victory.CampaignMerit &&
            Record.OperationID == Operation && Record.SectorID == EnemySource && Record.OperationType == EBHWarPriorityType::Attack &&
            Record.bSucceeded && Record.TotalScore > 0 && Record.EnemyCasualties + Record.EnemyRouted == 8 &&
            FBHOperationAfterActionRecord::StaticStruct()->CompareScriptStruct(&Victory.LastAfterAction, &Record, 0);
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_COUNTERATTACK phase=%s operation=%s turn=%d completed=%d successful=%d merit=%d score=%d support=%d friendly_losses=%d casualties=%d routed=%d success=%d staging=%.2f southbridge=%.2f korona=%.2f screen=%d manifest=%d outcomes=%d summaries=%d"),
            Stage, *Record.OperationID.ToString(), War->GetTurnNumber(), Campaign.CompletedOperations, Campaign.SuccessfulOperations,
            Campaign.CampaignMerit, Record.TotalScore, Survivors.Num(), Record.FriendlyCasualties, Record.EnemyCasualties,
            Record.EnemyRouted, bValid, War->GetSectorState(Staging).Supply, CapturedSector.Supply,
            War->GetSectorState(Sector).Supply, bScreen, bManifest, Outcomes, Summaries);
        if (!bValid) { return Finish(false, TEXT("bridge_report_mismatch")); }
        if (bOrders)
        {
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_COUNTERATTACK phase=recommended sector=%s type=%d turn=%d"),
                *War->GetPrioritySectorID().ToString(), static_cast<int32>(War->GetPriorityType()), ReportTurn);
        }
        ReportImage = bOrders ? TEXT("BridgeOrders.png") : bCold ? TEXT("ColdBridgeReport.png") : TEXT("BridgeReport.png");
        Capture(*ReportImage);
        Step = bOrders ? EStep::OrdersCapture : EStep::ReportCapture;
        return true;
    }

    bool CheckReport(const UBHWarSubsystem* War, bool bOrders)
    {
        if (bAssault) { return CheckBridgeReport(War, bOrders); }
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

    bool BridgeCampaign(const UBHWarSubsystem* War) const
    {
        const auto Campaign = War->GetCampaignProgression();
        const auto& Report = Campaign.LastAfterAction;
        const auto Source = War->GetSectorState(SupplySource);
        return War->GetTurnNumber() == BootTurn && Campaign.CompletedOperations == 2 && Campaign.SuccessfulOperations == 2 &&
            Campaign.CampaignMerit == Victory.CampaignMerit && !Report.OperationID.IsNone() && Report.bSucceeded &&
            Report.OperationType == EBHWarPriorityType::Defend && Report.SectorID == Sector && Report.FriendlyCasualties == 0 &&
            FBHOperationAfterActionRecord::StaticStruct()->CompareScriptStruct(&Victory.LastAfterAction, &Report, 0) &&
            War->GetSectorState(Sector).Owner == EBHWarFaction::Friendly && War->GetSectorState(EnemySource).Owner == EBHWarFaction::Enemy &&
            War->HasCommittedOperation() && !Operation.IsNone() && Operation != Report.OperationID && War->GetCommittedOperationID() == Operation &&
            War->GetCommittedOperationSectorID() == EnemySource && War->GetCommittedOperationType() == EBHWarPriorityType::Attack &&
            War->GetCommittedOperationEnemySourceSectorID() == EnemySource && War->GetCommittedOperationSupplySourceSectorID() == SupplySource &&
            !SupplySource.IsNone() && Cost > 0.f && Source.Owner == EBHWarFaction::Friendly && FMath::IsNearlyEqual(Source.Supply, ExpectedSupply, 0.01f);
    }

    const TCHAR* BridgeStage() const { return bBridgeCold ? TEXT("resume") : bPaidReload ? TEXT("paid") : TEXT("bridge"); }

    // Compare the manifest at the actual handoff. A scout arriving with an empty magazine can reload on the first AI tick.
    bool BridgeHandoff()
    {
        if (bBridgeCold) { Survivors = Player->GetOperationSupportRoster(); }
        for (const auto& Member : Survivors) { InitialSquad.Add(Member.MemberID); }
        Since = FPlatformTime::Seconds();
        Step = EStep::Arrival;
        return CheckInventory(BridgeStage(), bBridgeCold) && CheckRoster(BridgeStage(), 0) && CheckLiveSurvivors();
    }

    bool LoadBridge()
    {
        auto* Save = Game->GetSubsystem<UBHSaveSubsystem>();
        Step = EStep::BridgeLoading;
        Since = FPlatformTime::Seconds();
        bPaidReload = true;
        const FGuid Request = FGuid::NewGuid();
        const TWeakPtr<FCounterattackProbe> Weak = AsShared();
        auto Completion = FBHLoadProgressCompletion::CreateWeakLambda(Game.Get(),
            [Weak, Request](FGuid Completed, EBHLoadProgressResult Result, FName, UWorld* Applied)
            {
                const auto Probe = Weak.Pin();
                if (!Probe || Probe->Step != EStep::BridgeLoading) { return; }
                auto* PC = IsFirstLight(Applied) ? Applied->GetFirstPlayerController() : nullptr;
                auto* Pawn = IsValid(PC) ? Cast<ABHCharacter>(PC->GetPawn()) : nullptr;
                if (Request == Completed && Result == EBHLoadProgressResult::Applied && IsValid(Pawn) && PC->IsLocalController() &&
                    Applied != Probe->World.Get() && Applied->GetGameInstance() == Probe->Game.Get() && Pawn != Probe->Player.Get())
                {
                    Probe->World = Applied;
                    Probe->Controller = PC;
                    Probe->Player = Pawn;
                    if (Probe->BridgeHandoff()) { return; }
                }
                Probe->Step = EStep::LoadFailed;
            });
        return (IsValid(Save) && Save->HasValidSaveGame() && Save->PrepareLoadProgress(Request, MoveTemp(Completion)) &&
            Save->StartPreparedLoad(Request)) || Finish(false, TEXT("bridge_load_rejected"));
    }

    bool DeployBridge(const UBHWarSubsystem* War)
    {
        if (Step != EStep::Confirm)
        {
            SupplySource = War->GetOperationSupplySource(EnemySource, EBHWarPriorityType::Attack);
            Cost = War->GetOperationSupplyCost(EnemySource, EBHWarPriorityType::Attack);
            const float Supply = War->GetSectorState(SupplySource).Supply;
            ExpectedSupply = Supply - Cost;
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_COUNTERATTACK phase=bridge_order sector=%s type=%d source=%s cost=%.2f supply=%.2f turn=%d"),
                *War->GetPrioritySectorID().ToString(), static_cast<int32>(War->GetPriorityType()), *SupplySource.ToString(), Cost, Supply, BootTurn);
        }
        if (!VisibleScreen(true) || War->HasCommittedOperation() || War->GetPrioritySectorID() != EnemySource ||
            War->GetPriorityType() != EBHWarPriorityType::Attack || !War->CanFundOperation(EnemySource, EBHWarPriorityType::Attack) ||
            !FMath::IsNearlyEqual(War->GetSectorState(SupplySource).Supply, ExpectedSupply + Cost, 0.01f))
        {
            return Finish(false, TEXT("bridge_order_invalid"));
        }
        const FKeyEvent Enter(EKeys::Enter, FModifierKeysState(), 0u, false, 13, 13);
        const bool bHandled = FSlateApplication::Get().ProcessKeyDownEvent(Enter);
        FSlateApplication::Get().ProcessKeyUpEvent(Enter);
        if (!bHandled) { return Finish(false, TEXT("bridge_enter_unhandled")); }
        if (!War->HasCommittedOperation() && Step != EStep::Confirm && VisibleScreen(true))
        {
            Step = EStep::Confirm;
            Since = FPlatformTime::Seconds();
            return true;
        }
        Operation = War->GetCommittedOperationID();
        return (BridgeCampaign(War) && BridgeHandoff()) || Finish(false, TEXT("bridge_handoff_mismatch"));
    }

    bool Arrival(const UBHWarSubsystem* War, double Elapsed)
    {
        if (Elapsed < 0.15) { return true; }
        int32 Sites = 0, Directors = 0, Hostiles = 0, Support = 0, Grounded = 0;
        for (TActorIterator<ABHFirstLightBridge> It(World.Get()); It; ++It) { Crossing = *It; ++Sites; }
        if (Sites != 1 || !Crossing->GetActorLocation().Equals(WestBank, 1.0)) { return Finish(false, TEXT("missing_bridge")); }
        const auto OnBridge = [this](const ACharacter* Character)
        {
            const auto* Move = Character->GetCharacterMovement();
            return IsValid(Move) && Move->IsMovingOnGround() && Move->CurrentFloor.IsWalkableFloor() &&
                Move->CurrentFloor.HitResult.GetActor() == Crossing.Get();
        };
        bool bValid = BridgeCampaign(War) && Player->IsRuntimeWarOperation() && Player->InputEnabled() && !Player->IsWarMapOpen() &&
            !Controller->IsMoveInputIgnored() && !Controller->IsLookInputIgnored() && !Player->IsMissionComplete() && !Player->IsMissionFailed() &&
            Player->GetAssignedWarSectorID() == EnemySource && Player->GetAssignedWarPriorityType() == EBHWarPriorityType::Attack &&
            Player->GetAssignedWarSupplySourceSectorID() == SupplySource && Player->GetCurrentObjectiveID() == BHObjectiveIds::EliminateGuard;
        for (TActorIterator<ABHOpenWorldOperationDirector> It(World.Get()); It; ++It)
        {
            if (!It->IsOperationInProgress()) { continue; }
            ++Directors;
            bValid &= It->IsOperationActivated() && It->IsBridgeAssault() && It->GetLivingFriendlySupportCount() == 2 &&
                It->GetOperationCenter().Equals(WestBank + FVector(0, 0, 40), 1.0);
        }
        const FVector Here = Player->GetActorLocation() - WestBank;
        Grounded += OnBridge(Player.Get());
        for (TActorIterator<ABHEnemySoldier> It(World.Get()); It; ++It)
        {
            if (It->IsDead() || It->IsIncapacitated() || !It->IsOperationGarrisonActive()) { continue; }
            const FVector Local = It->GetActorLocation() - WestBank;
            if (It->GetCombatFaction() == EBHCombatFaction::Friendly)
            {
                ++Support;
                Grounded += OnBridge(*It);
                bValid &= InitialSquad.Contains(It->GetFieldOperativeID()) && Local.X > ABHFirstLightBridge::DeckEnd && FVector::Dist2D(Local, Here) < 1000;
            }
            else if (It->IsHostileTo(Player.Get()) && Local.Size2D() < 4500)
            {
                ++Hostiles;
                bValid &= Local.X < ABHFirstLightBridge::DeckStart && Local.X > -2200 && FMath::Abs(Local.Y) < 1500;
            }
        }
        if (Grounded < 3 && Elapsed < 1.5) { return true; }
        const auto State = Player->GetOpenWorldOperationState();
        Wave = State.CurrentWave;
        bValid &= !Crossing->IsHidden() && Directors == 1 && Grounded == 3 && Support == 2 && Hostiles == 4 &&
            FVector::Dist2D(Here, FVector(ABHFirstLightBridge::ApproachDistance, 0, 0)) <= 250 &&
            Controller->GetControlRotation().Vector().X < -0.95 && State.bHasSnapshot && State.bOperationActivated &&
            State.OperationID == Operation && State.OperationVariationIndex == 1 && Wave == 1 && !State.bWaitingForWave &&
            State.LivingEnemyCount == 4 && State.LivingAllyCount == 2 && State.AttackEnemyCount == 4 &&
            State.AttackReinforcementWaveCount == 2 && State.AttackReinforcementsPerWave == 2;
        const auto Campaign = War->GetCampaignProgression();
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_COUNTERATTACK phase=%s operation=%s sector=%s type=%d route=B source=%s cost=%.2f supply=%.2f turn=%d completed=%d successful=%d merit=%d wave=%d hostiles=%d support=%d directors=%d success=%d grounded=%d x=%.1f y=%.1f waves=%d per_wave=%d"),
            BridgeStage(), *Operation.ToString(), *War->GetCommittedOperationSectorID().ToString(), static_cast<int32>(War->GetCommittedOperationType()),
            *SupplySource.ToString(), Cost, War->GetSectorState(SupplySource).Supply, War->GetTurnNumber(), Campaign.CompletedOperations,
            Campaign.SuccessfulOperations, Campaign.CampaignMerit, Wave, Hostiles, Support, Directors, bValid, Grounded,
            Here.X, Here.Y, State.AttackReinforcementWaveCount + 1, State.AttackReinforcementsPerWave);
        if (!bValid) { return Finish(false, TEXT("bridge_arrival_mismatch")); }
        if (bAssault)
        {
            TArray<UUserWidget*> Widgets;
            UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World.Get(), Widgets, UBHHitMarkerWidget::StaticClass(), true);
            if (Widgets.Num() != 1 || Widgets[0]->GetOwningPlayer() != Controller.Get()) { return Finish(false, TEXT("missing_hit_marker")); }
            Marker = Cast<UBHHitMarkerWidget>(Widgets[0]);
            for (TActorIterator<ABHEnemySoldier> It(World.Get()); It; ++It)
            {
                if (!InitialSquad.Contains(It->GetFieldOperativeID()) || It->GetCombatFaction() != EBHCombatFaction::Friendly) { continue; }
                FBridgeAlly& Ally = Escorts.AddDefaulted_GetRef();
                Ally.Unit = *It;
                Ally.ID = It->GetFieldOperativeID();
                Ally.Last = It->GetActorLocation() - WestBank;
            }
            if (Escorts.Num() != 2 || Escorts[0].ID == Escorts[1].ID || State.bFriendlySupportHolding)
            {
                return Finish(false, TEXT("missing_bridge_followers"));
            }
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_COUNTERATTACK phase=wave wave=1 living=%d support=%d casualties=%d routed=%d active=%d directors=%d"),
                State.LivingEnemyCount, State.LivingAllyCount, State.EnemyCasualties, State.EnemyRoutedCount, Hostiles, Directors);
        }
        ReportImage = bBridgeCold ? TEXT("Resume.png") : bPaidReload ? TEXT("Paid.png") : TEXT("Bridge.png");
        Capture(*ReportImage);
        Step = EStep::ArrivalCapture;
        return true;
    }

    bool Navigation(double Elapsed)
    {
        const auto CheckLane = [this](double Y, bool& bClear)
        {
            const FVector Start = WestBank + FVector(2500, Y, 20);
            const FVector End = WestBank + FVector(565, Y, 20);
            const auto* Capsule = Player->GetCapsuleComponent();
            const FVector Lift(0, 0, Capsule->GetScaledCapsuleHalfHeight() - 18.0);
            bClear = !World->SweepTestByObjectType(Start + Lift, End + Lift, FQuat::Identity,
                FCollisionObjectQueryParams(ECC_WorldStatic), Capsule->GetCollisionShape());
            auto* Path = UNavigationSystemV1::FindPathToLocationSynchronously(World.Get(), Start, End, Player.Get());
            if (!IsValid(Path) || !Path->IsValid() || Path->IsPartial() || Path->PathPoints.Num() < 2 ||
                FVector::Dist2D(Path->PathPoints[0], Start) > 75 || FVector::Dist2D(Path->PathPoints.Last(), End) > 75) { return false; }
            for (const FVector& Point : Path->PathPoints)
            {
                if (FMath::Abs(Point.Y - Start.Y) > 165 || FMath::Abs(Point.Z - WestBank.Z) > 60) { return false; }
            }
            return true;
        };
        bool bRoadClear, bWalkwayClear;
        const bool bRoad = CheckLane(0, bRoadClear);
        const bool bWalkway = CheckLane(-750, bWalkwayClear);
        if ((!bRoad || !bWalkway) && Elapsed < 6.0) { return true; }
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_COUNTERATTACK phase=nav road=%d walkway=%d road_clear=%d walkway_clear=%d"),
            bRoad, bWalkway, bRoadClear, bWalkwayClear);
        if (!bRoad || !bWalkway || !bRoadClear || !bWalkwayClear) { return Finish(false, TEXT("bridge_route_blocked")); }
        Step = EStep::Crossing;
        Since = FPlatformTime::Seconds();
        Previous = Player->GetActorLocation() - WestBank;
        return Previous.X > ABHFirstLightBridge::DeckEnd || Finish(false, TEXT("wrong_start_bank"));
    }

    bool TrackBridgeSquad()
    {
        const double Now = World->GetTimeSeconds();
        for (FBridgeAlly& Ally : Escorts)
        {
            const auto* Unit = Ally.Unit.Get();
            if (!Unit || Unit->IsDead() || Unit->IsIncapacitated()) { continue; }
            const auto* AI = Cast<ABHEnemyAIController>(Unit->GetController());
            const auto* Move = Unit->GetCharacterMovement();
            const FVector Local = Unit->GetActorLocation() - WestBank;
            const bool bGround = IsValid(Move) && Move->IsMovingOnGround() && Move->CurrentFloor.IsWalkableFloor() &&
                Move->CurrentFloor.HitResult.GetActor() == Crossing.Get() && !Unit->GetAttachParentActor();
            if (Now >= NextSquadLog)
            {
                UE_LOG(LogTemp, Display, TEXT("BH_TEST_COUNTERATTACK phase=escort actor=%s x=%.1f y=%.1f hp=%.1f follow=%d state=%s grounded=%d crossed=%d"),
                    *Ally.ID.ToString(), Local.X, Local.Y, Unit->GetHealthComponent()->GetCurrentHealth(), AI && AI->HasFollowTarget(),
                    AI ? *UEnum::GetValueAsString(AI->GetCurrentState()) : TEXT("none"), bGround, Ally.bCrossed);
            }
            if (Ally.bCrossed) { continue; }
            if (Unit->GetFieldOperativeID() != Ally.ID || FVector::Dist2D(Local, Ally.Last) > 150 || !AI || !AI->HasFollowTarget())
            {
                return Finish(false, TEXT("bridge_follow_interrupted"));
            }
            Ally.Last = Local;
            if (Local.X > ABHFirstLightBridge::DeckEnd) { Ally.Samples = 0; continue; }
            if (Local.X >= ABHFirstLightBridge::DeckStart)
            {
                if (!bGround) { continue; }
                const bool bSide = Local.Y < -530;
                if ((Ally.Samples && Ally.bWalkway != bSide) || Local.Y < -930 || Local.Y > 480)
                {
                    return Finish(false, TEXT("invalid_escort_lane"));
                }
                ++Ally.Samples;
                Ally.bWalkway = bSide;
            }
            else if (bGround)
            {
                if (Ally.Samples < 10) { return Finish(false, TEXT("invalid_escort_crossing")); }
                Ally.bCrossed = true;
                UE_LOG(LogTemp, Display, TEXT("BH_TEST_COUNTERATTACK phase=bridge_ally actor=%s lane=%s grounded=1 deck=1 samples=%d x=%.1f y=%.1f"),
                    *Ally.ID.ToString(), Ally.bWalkway ? TEXT("walkway") : TEXT("road"), Ally.Samples, Local.X, Local.Y);
            }
        }
        if (Now >= NextSquadLog) { NextSquadLog = Now + 1.0; }
        return true;
    }

    bool TraverseBridge(const UBHWarSubsystem* War, double Elapsed)
    {
        const FVector Here = Player->GetActorLocation() - WestBank;
        const auto* Move = Player->GetCharacterMovement();
        const bool bOnRoad = IsValid(Move) && Move->IsMovingOnGround() && Move->CurrentFloor.IsWalkableFloor() &&
            Crossing.IsValid() && !Crossing->IsHidden() && Move->CurrentFloor.HitResult.GetActor() == Crossing.Get();
        const bool bOnDeck = Here.X <= ABHFirstLightBridge::DeckEnd && Here.X >= ABHFirstLightBridge::DeckStart;
        const double LaneY = bAssault ? -750.0 : 0.0;
        if (!bOnRoad || !IsValid(Player->GetHealthComponent()) || Player->GetHealthComponent()->IsDead() || Elapsed > 15.0 ||
            War->GetCommittedOperationID() != Operation || Player->GetOpenWorldOperationState().OperationID != Operation ||
            !Player->InputEnabled() || Controller->IsMoveInputIgnored() || FVector::Dist2D(Here, Previous) > 150 ||
            (bOnDeck && FMath::Abs(Here.Y - LaneY) > 150))
        {
            Release();
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_COUNTERATTACK phase=blocked grounded=%d samples=%d x=%.1f y=%.1f"), bOnRoad, DeckSamples, Here.X, Here.Y);
            return Finish(false, TEXT("bridge_traversal_interrupted"));
        }
        Previous = Here;
        if (bOnDeck) { ++DeckSamples; }
        if (Here.X > 565)
        {
            if (bAssault && !bInLane)
            {
                // With a west-facing view, right strafe clears both barricades on the approach.
                bInLane = Here.Y <= LaneY + 30;
                SetKey(EKeys::D, bRight, !bInLane);
                if (!bInLane) { return true; }
            }
            const FRotator Desired = FVector(-400, LaneY - Here.Y, 0).Rotation();
            Look((Desired - Controller->GetControlRotation()).GetNormalized());
            SetKey(EKeys::W, bMoving, true);
            SetKey(EKeys::LeftShift, bSprinting, true);
            return true;
        }
        Release();
        if (DeckSamples < 10) { return Finish(false, TEXT("insufficient_deck_samples")); }
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_COUNTERATTACK phase=crossing operation=%s grounded=1 deck=1 lane=%s samples=%d x=%.1f y=%.1f"),
            *Operation.ToString(), bAssault ? TEXT("walkway") : TEXT("road"), DeckSamples, Here.X, Here.Y);
        Capture(TEXT("Crossing.png"));
        Step = EStep::CrossingCapture;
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
        if (Step == EStep::LoadFailed) { return Finish(false, TEXT("bridge_load_handoff_mismatch")); }
        if (Step == EStep::BridgeLoading) { return Now - Since < 30.0 || Finish(false, TEXT("bridge_load_timeout")); }
        if (Step == EStep::Loading) { return AwaitLoad(Current, War, Now); }
        if (!World.IsValid() || World.Get() != Current) { return Finish(false, TEXT("unexpected_travel")); }
        if (Step == EStep::Boot) { return !Current->HasBegunPlay() || Boot(War); }
        if (!Controller.IsValid() || !Player.IsValid() || Controller->GetPawn() != Player.Get() ||
            !Current->GetGameViewport() || !Current->GetGameViewport()->Viewport) { return Finish(false, TEXT("player_lost")); }
        if (!Escorts.IsEmpty() && !Player->IsMissionComplete() && !TrackBridgeSquad()) { return false; }
        if (Step == EStep::Combat) { return Combat(War); }
        if (Step == EStep::Confirm) { return Now - Since < 0.25 || DeployBridge(War); }
        if (Step == EStep::Arrival) { return Arrival(War, Now - Since); }
        if (Step == EStep::ArrivalCapture)
        {
            if (!Captured(*ReportImage)) { return true; }
            if (!bPaidReload) { return LoadBridge(); }
            if (!bBridgeCold) { return Finish(true, TEXT("south_bridge_paid")); }
            Step = EStep::Navigation;
            Since = Now;
        }
        if (Step == EStep::Navigation) { return Navigation(Now - Since); }
        if (Step == EStep::Crossing) { return TraverseBridge(War, Now - Since); }
        if (Step == EStep::CrossingCapture)
        {
            if (!Captured(TEXT("Crossing.png"))) { return true; }
            if (!bAssault) { return Finish(true, TEXT("south_bridge_crossed")); }
            Step = EStep::Combat;
            return Combat(War);
        }
        if (Step == EStep::Report || Step == EStep::Orders) { return Now - Since < 0.45 || CheckReport(War, Step == EStep::Orders); }
        if (!Captured(*ReportImage)) { return true; }
        if (Step == EStep::OrdersCapture)
        {
            if (bAssault) { return Finish(true, TEXT("south_bridge_restored")); }
            return bBridge ? DeployBridge(War) : Finish(true, TEXT("korona_counterattack_orders"));
        }
        if (!bCold)
        {
            if (bAssault)
            {
                const auto* Save = Game->GetSubsystem<UBHSaveSubsystem>();
                return IsValid(Save) && Save->HasValidSaveGame() ? Finish(true, TEXT("south_bridge_secured")) :
                    Finish(false, TEXT("bridge_terminal_save_missing"));
            }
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
