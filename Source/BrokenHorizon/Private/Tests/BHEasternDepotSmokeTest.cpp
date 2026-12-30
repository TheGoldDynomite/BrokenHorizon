#if WITH_DEV_AUTOMATION_TESTS

#include "BHCharacter.h"
#include "BHDeathWidget.h"
#include "BHEnemySoldier.h"
#include "BHFirstLightDepot.h"
#include "BHFirstLightPass.h"
#include "BHFirstLightShelter.h"
#include "BHHealthComponent.h"
#include "BHHitMarkerWidget.h"
#include "BHInjuryComponent.h"
#include "BHInteractable.h"
#include "BHMissionCompleteWidget.h"
#include "BHMissionData.h"
#include "BHOpenWorldOperationDirector.h"
#include "BHRifle.h"
#include "BHSaveGame.h"
#include "BHSaveSubsystem.h"
#include "BHSaveTestScope.h"
#include "BHSectorResupplyStation.h"
#include "BHTacticalSupportZone.h"
#include "BHWarGameState.h"
#include "BHWarMapWidget.h"
#include "BHWarSubsystem.h"
#include "BHWeaponComponent.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SkyAtmosphereComponent.h"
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
#include "GameFramework/PlayerStart.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "HighResScreenshot.h"
#include "Input/Events.h"
#include "InputKeyEventArgs.h"
#include "Materials/Material.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
struct FFirstLightAssaultProbe
{
    explicit FFirstLightAssaultProbe(bool bUsePass) : bPass(bUsePass) {}

    enum class EPhase { Boot, Load, Report, Continue, Orders, Select, Deploy, Confirm, Inspect, Reload, Aim, Interact,
        Nav, Flank, Fight, Radio, Lethal, Respawn, RadioWalk, AimRadio, Transmit, Victory, Epilogue, FreeRoam, OpenReturn, ReturnMap, TryReturn,
        CheckReturn, RefuseSave, CheckRefusal, RetryReturn, Home, CloseReview, HomeWalk, WalkStopped, End };
    EPhase Phase = EPhase::Boot, AfterLoad = EPhase::Report;
    const bool bPass;
    const TCHAR* const Prefix = bPass ? TEXT("BH_TEST_NORTH_PASS") : TEXT("BH_TEST_EASTERN_DEPOT");
    const FString Flag = bPass ? TEXT("BHNorthPass") : TEXT("BHDepot");
    const bool bResume = FParse::Param(FCommandLine::Get(), *(Flag + TEXT("Resume")));
    const bool bReview = FParse::Param(FCommandLine::Get(), *(Flag + TEXT("Report")));
    const bool bTransmit = bPass && FParse::Param(FCommandLine::Get(), TEXT("BHNorthPassTransmit"));
    const bool bRecovery = bPass && FParse::Param(FCommandLine::Get(), TEXT("BHNorthPassRecovery"));
    const bool bRestoreRadio = bRecovery || bTransmit;
    const bool bColdHome = bPass && FParse::Param(FCommandLine::Get(), TEXT("BHNorthPassHome"));
    const bool bFreeRoam = bColdHome || (bPass && FParse::Param(FCommandLine::Get(), TEXT("BHNorthPassEpilogue")));
    const FName Objective = bPass ? TEXT("NorthPass") : TEXT("EasternDepot");
    FName Source = TEXT("DovrenVillage"), EnemySource = TEXT("EasternDepot");
    const FVector Center = bPass ? FVector(-17500, -4500, 40) : FVector(9000, 5500, 40);
    const double Approach = bPass ? ABHFirstLightPass::ApproachDistance : ABHFirstLightDepot::ApproachDistance;
    const double LaneX = bPass ? 900.0 : 760.0;
    // Both nav queries and live movement follow the same gates around the screen.
    inline static const FVector PassLane[] = {
        {0, 3550, -20}, {900, 3550, -20}, {900, 2650, -20}, {1240, 2650, -20},
        {1240, 1830, -20}, {900, 1250, -20}, {900, 350, -20}, {0, 350, -20}
    };
    int32 PassLeg = 1;
    double PassAimSince = -1;
    double ReturnLaneCm = 0;
    bool bPassedScreen = false;
    const int32 PriorWins = bPass ? 6 : 4;
    int32 InitialHostiles = 4, Waves = 3, PerWave = 2;
    float PaidSupply = 45.f;
    const double Deadline = FPlatformTime::Seconds() + (bResume ? 190.0 : 95.0);
    TWeakObjectPtr<UGameInstance> Game;
    TWeakObjectPtr<UWorld> World;
    TWeakObjectPtr<ABHCharacter> Pawn;
    TWeakObjectPtr<APlayerController> PC;
    TWeakObjectPtr<ABHSectorResupplyStation> Station;
    TWeakObjectPtr<ABHPassRadio> Radio;
    TWeakObjectPtr<ABHOpenWorldOperationDirector> PassDirector;
    TWeakObjectPtr<ABHEnemySoldier> Target;
    TWeakObjectPtr<UBHHitMarkerWidget> HitMarker;
    TStrongObjectPtr<UBHSaveGame> Original;
    TWeakObjectPtr<APlayerStart> Shelter;
    TWeakObjectPtr<AActor> Obstacle;
    TArray<uint8> PrimaryBytes;
    FTransform BeforeReturn;
    FString Folder, Shot, CrateName;
    FName Order;
    bool bReloaded = false, bServiced = false, bMoving = false, bRunning = false, bFiring = false;
    bool bAtFlank = false, bApproachFrame = false, bKill = false, bHoldFrame = false;
    FKey Tap;
    double Since = 0, AlignedAt = 0, NextLog = 0, LastTap = -5, HoldAt = -1, MoveUntil = 0;
    float Cost = 0, Progress = 0, LastHealth = 0;
    int32 Needy = 0, Samples = 0, Wave = 1, Waited = 0, LastAmmo = 0, Misses = 0;
    int32 SmokeBefore = INDEX_NONE;
    double SmokeAt = -1, RallyAt = -1, PassSide = 1;
    FVector Previous = FVector::ZeroVector;

    bool OnSite(const FVector& Position) const
    {
        return bPass ? ABHFirstLightPass::ContainsPosition(Position, Center) : ABHFirstLightDepot::ContainsPosition(Position, Center);
    }

    bool Serviced(const FBHOpenWorldOperationState& State) const
    {
        return bPass ? State.bPassResupplied : State.bDepotResupplied;
    }

    static bool FirstLight(const UWorld* W)
    {
        return IsValid(W) && W->WorldType == EWorldType::Game && W->GetNetMode() == NM_Standalone &&
            W->GetOutermost()->GetName() == TEXT("/Game/BrokenHorizon/Maps/L_FirstLight_Graybox");
    }

    bool Isolated(UWorld* W)
    {
        const TCHAR* Args = FCommandLine::Get();
        FString Suffix, Token;
        FGuid ID;
        if (!FirstLight(W) || bResume + bReview + bTransmit + bFreeRoam + bRecovery > 1 || !FParse::Param(Args, TEXT("game")) ||
            (bColdHome && FParse::Param(Args, TEXT("BHNorthPassEpilogue"))) ||
            !FParse::Param(Args, TEXT("unattended")) || !FParse::Param(Args, TEXT("RenderOffscreen")) || FParse::Param(Args, TEXT("NullRHI")) ||
            !FParse::Value(Args, TEXT("UserDir="), Folder) || FPaths::IsRelative(Folder) ||
            !FParse::Value(Args, TEXT("BHTestSaveSlotSuffix="), Suffix) || !Suffix.StartsWith(TEXT("Defense_")) ||
            !FGuid::ParseExact(Suffix.RightChop(8), EGuidFormats::Digits, ID) || !ID.IsValid()) { return false; }
        const TCHAR* Cursor = Args;
        while (FParse::Token(Cursor, Token, false))
        {
            if ((Token.StartsWith(TEXT("-BH")) || Token.StartsWith(TEXT("/BH")) || Token.StartsWith(TEXT("BH"))) &&
                Token != TEXT("-BHTestSaveSlotSuffix=") + Suffix && Token != TEXT("-") + Flag + TEXT("Resume") &&
                Token != TEXT("-") + Flag + TEXT("Report") && !(bTransmit && Token == TEXT("-BHNorthPassTransmit")) &&
                !(bRecovery && Token == TEXT("-BHNorthPassRecovery")) &&
                !(bFreeRoam && Token == TEXT("-BHNorthPassEpilogue")) && !(bColdHome && Token == TEXT("-BHNorthPassHome")))
            {
                return false;
            }
        }
        FPaths::NormalizeDirectoryName(Folder);
        const auto Expected = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectDir(), TEXT("Saved/TestUsers"), Suffix));
        TArray<FString> Images;
        IFileManager::Get().FindFiles(Images, *(Folder / TEXT("*.png")), true, false);
        if (!Images.IsEmpty() || !FPaths::IsSamePath(Folder, Expected) ||
            !FPaths::IsUnderDirectory(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()), Expected)) { return false; }
        World = W;
        Game = W->GetGameInstance();
        return Game.IsValid();
    }

    bool Finish(const TCHAR* Detail, bool bOk = false) const
    {
        if (Obstacle.IsValid()) { Obstacle->Destroy(); }
        UE_LOG(LogTemp, Display, TEXT("%s result=%s detail=%s operation=%s step=%d wave=%d"), Prefix,
            bOk ? TEXT("success") : TEXT("failure"), Detail, *Order.ToString(), static_cast<int32>(Phase), Wave);
        FPlatformMisc::RequestExitWithStatus(false, bOk ? 0 : 1);
        return false;
    }

    bool Go(EPhase Next, const TCHAR* File = nullptr)
    {
        Phase = Next;
        Since = FPlatformTime::Seconds();
        if (File)
        {
            Shot = Folder / File;
            FScreenshotRequest::RequestScreenshot(Shot, true, false);
        }
        return true;
    }

    bool Load(EPhase Next)
    {
        AfterLoad = Next;
        Go(EPhase::Load);
        auto* Save = Game->GetSubsystem<UBHSaveSubsystem>();
        return (IsValid(Save) && Save->HasValidSaveGame() && Save->LoadProgress()) || Finish(TEXT("load_rejected"));
    }

    bool MenuKey(FKey Button = EKeys::Enter) const
    {
        const uint32 FunctionCode = Button == EKeys::F6 ? 0x75u : Button == EKeys::F7 ? 0x76u : 0u;
        const uint32 Code = Button == EKeys::D ? 68u : Button == EKeys::M ? 77u : Button == EKeys::R ? 82u : 13u;
        const FKeyEvent Key(Button, FModifierKeysState(), 0u, false, FunctionCode ? 0u : Code, FunctionCode ? FunctionCode : Code);
        const bool bHandled = FSlateApplication::Get().ProcessKeyDownEvent(Key);
        FSlateApplication::Get().ProcessKeyUpEvent(Key);
        return bHandled || Finish(TEXT("menu_key_unhandled"));
    }

    void Input(FKey Key, bool bDown) const
    {
        PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key, bDown ? IE_Pressed : IE_Released, bDown ? 1.f : 0.f,
            -1, FInputDeviceId::CreateFromInternalId(0), false, World->GetGameViewport()->Viewport));
    }

    void Hold(FKey Key, bool& bHeld, bool bDown)
    {
        if (bDown != bHeld) { Input(Key, bDown); bHeld = bDown; }
    }

    void Press(FKey Key)
    {
        Tap = Key;
        Input(Key, true);
        LastTap = World->GetTimeSeconds();
    }

    bool Look(FRotator Desired, double Tolerance) const
    {
        const auto Delta = (Desired - PC->GetControlRotation()).GetNormalized();
        PC->AddYawInput(0.4f * FMath::Clamp(Delta.Yaw, -12.0, 12.0));
        PC->AddPitchInput(-0.4f * FMath::Clamp(Delta.Pitch, -12.0, 12.0));
        return FMath::Abs(Delta.Yaw) < Tolerance && FMath::Abs(Delta.Pitch) < Tolerance;
    }

    template<typename T> T* Screen() const
    {
        TArray<UUserWidget*> Found;
        UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World.Get(), Found, T::StaticClass(), true);
        return Found.Num() == 1 && Found[0]->GetOwningPlayer() == PC.Get() ? Cast<T>(Found[0]) : nullptr;
    }

    bool Kit(const TCHAR* Stage, const UBHSaveGame& Saved, bool bActive, bool bFull) const
    {
        const auto* H = Pawn->GetHealthComponent();
        const auto* I = Pawn->GetInjuryComponent();
        const auto* W = Pawn->GetWeaponComponent();
        if (!IsValid(H) || !IsValid(I) || !IsValid(W) || H->IsDead()) { return false; }
        const bool bKey = Pawn->HasKeycard(TEXT("RedKeycard")) &&
            Pawn->GetCollectedKeycardPersistenceIDs().Contains(FName(TEXT("FirstLightRedKeycard")));
        UE_LOG(LogTemp, Display, TEXT("%s phase=inventory stage=%s health=%.2f armor=%.2f magazine=%d reserve=%d dressings=%d medkits=%d frag=%d smoke=%d charges=%d keycard=%d"), Prefix,
            Stage, H->GetCurrentHealth(), I->GetBodyArmorDurability(), W->GetMagazineAmmo(), W->GetReserveAmmo(), I->GetFieldDressingCount(),
            I->GetMedkitCount(), Pawn->GetFragGrenadeCount(), Pawn->GetSmokeGrenadeCount(), Pawn->GetEngineeringChargeCount(), bKey);
        bool bValid = bKey && !Pawn->GetLivingFieldSquadCount() && Pawn->GetFieldSquadMemberStates().IsEmpty() &&
            FMath::IsNearlyEqual(H->GetCurrentHealth(), Saved.SavedHealth, 0.01f) &&
            FMath::IsNearlyEqual(I->GetBodyArmorDurability(), Saved.SavedBodyArmorDurability, 0.01f) &&
            FMath::IsNearlyEqual(I->GetHelmetDurability(), Saved.SavedHelmetDurability, 0.01f) &&
            W->GetMagazineAmmo() == Saved.SavedMagazineAmmo && W->GetReserveAmmo() == Saved.SavedReserveAmmo &&
            I->GetFieldDressingCount() == Saved.SavedFieldDressingCount && I->GetMedkitCount() == Saved.SavedMedkitCount &&
            Pawn->GetFragGrenadeCount() == Saved.SavedFragGrenadeCount && Pawn->GetSmokeGrenadeCount() == Saved.SavedSmokeGrenadeCount &&
            Pawn->GetEngineeringChargeCount() == Saved.SavedEngineeringChargeCount;
        const bool bKeepKit = bFreeRoam || bRecovery || Phase == EPhase::RadioWalk ||
            (bTransmit && Phase == EPhase::Radio && FVector::Dist2D(Original->PlayerTransform.GetLocation(), Center) > 650);
        if (bKeepKit)
        {
            bValid &= (Phase == EPhase::Respawn || Saved.SavedHealth == Original->SavedHealth) &&
                Saved.SavedBodyArmorDurability == Original->SavedBodyArmorDurability &&
                Saved.SavedHelmetDurability == Original->SavedHelmetDurability && Saved.SavedMagazineAmmo == Original->SavedMagazineAmmo &&
                Saved.SavedReserveAmmo == Original->SavedReserveAmmo && Saved.SavedFieldDressingCount == Original->SavedFieldDressingCount &&
                Saved.SavedMedkitCount == Original->SavedMedkitCount && Saved.SavedFragGrenadeCount == Original->SavedFragGrenadeCount &&
                Saved.SavedSmokeGrenadeCount == 0 && Original->SavedSmokeGrenadeCount == 0 &&
                Saved.SavedEngineeringChargeCount == Original->SavedEngineeringChargeCount &&
                Saved.OwnedKeycardIDs.Contains(FName(TEXT("RedKeycard"))) &&
                Saved.CollectedKeycardPersistenceIDs.Contains(FName(TEXT("FirstLightRedKeycard"))) &&
                Saved.OperationSupportRoster.Num() == Original->OperationSupportRoster.Num();
        }
        if (bActive && !bResume)
        {
            bValid &= FMath::IsNearlyEqual(Saved.SavedHealth, Original->SavedHealth, 0.01f) && Saved.SavedMagazineAmmo == Original->SavedMagazineAmmo &&
                Saved.SavedReserveAmmo == FMath::Min(W->GetMaxReserveAmmo(), Original->SavedReserveAmmo + (bFull ? 90 : 0)) &&
                Saved.SavedMedkitCount == FMath::Max(Original->SavedMedkitCount, bFull ? 2 : 0) &&
                Saved.SavedFieldDressingCount == FMath::Max(Original->SavedFieldDressingCount, bFull ? 3 : 0) &&
                Saved.SavedFragGrenadeCount == FMath::Max(Original->SavedFragGrenadeCount, bFull ? 2 : 0) &&
                Saved.SavedSmokeGrenadeCount == FMath::Max(Original->SavedSmokeGrenadeCount, bFull ? 1 : 0) &&
                Saved.SavedEngineeringChargeCount == FMath::Max(Original->SavedEngineeringChargeCount, bFull ? 2 : 0);
            if (!bFull) { bValid &= Saved.SavedBodyArmorDurability == Original->SavedBodyArmorDurability &&
                Saved.SavedHelmetDurability == Original->SavedHelmetDurability; }
        }
        if (bFull) { bValid &= I->GetBodyArmorDurabilityPercentage() >= 0.999f && I->GetHelmetDurabilityPercentage() >= 0.999f; }
        const auto Members = Pawn->GetOperationSupportRoster();
        TSet<FName> Seen;
        for (const auto& M : Members)
        {
            UE_LOG(LogTemp, Display, TEXT("%s phase=survivor stage=%s actor=%s health=%.2f magazine=%d reserve=%d grenades=%d archetype=%d"), Prefix,
                Stage, *M.MemberID.ToString(), M.Health, M.MagazineAmmo, M.ReserveAmmo, M.FragGrenades, static_cast<int32>(M.Archetype));
            auto Match = [&](const auto& Other) { return M.MemberID == Other.MemberID && M.Archetype == Other.Archetype; };
            auto Exact = [&](const auto& Other) { return Match(Other) && Other.bIncapacitated == M.bIncapacitated && FMath::IsNearlyEqual(Other.Health, M.Health) &&
                Other.MagazineAmmo == M.MagazineAmmo && Other.ReserveAmmo == M.ReserveAmmo && Other.FragGrenades == M.FragGrenades; };
            bValid &= !M.MemberID.IsNone() && !Seen.Contains(M.MemberID) &&
                ((!M.bIncapacitated && M.Health > 0) || (bPass && (Phase == EPhase::Radio || Phase == EPhase::Respawn ||
                    Phase == EPhase::RadioWalk) && M.bIncapacitated)) &&
                Saved.OperationSupportRoster.ContainsByPredicate(Exact) && Original->OperationSupportRoster.ContainsByPredicate(Match);
            if (bKeepKit || (bActive && (!bFull || bResume))) { bValid &= Original->OperationSupportRoster.ContainsByPredicate(Exact); }
            Seen.Add(M.MemberID);
        }
        return bValid && Members.Num() == Saved.OperationSupportRoster.Num() && (!bActive || Members.Num() == 2);
    }

    bool Liberated(const UBHWarSubsystem& War) const
    {
        const auto Sectors = War.GetSectorStates();
        return War.GetCampaignOutcome() == EBHWarCampaignOutcome::FriendlyVictory && !War.HasCommittedOperation() &&
            War.GetPrioritySectorID().IsNone() && War.GetPriorityType() == EBHWarPriorityType::None && Sectors.Num() == 6 &&
            !Sectors.ContainsByPredicate([](const auto& S) { return S.Owner != EBHWarFaction::Friendly; }) &&
            War.GetRecentWarEvents().FilterByPredicate([](const auto& E) { return E.EventType == TEXT("CampaignVictory"); }).Num() == 1;
    }

    bool FacingRadio(const TCHAR* Stage, const UBHSaveGame& Save) const
    {
        // The transmit process started from the earlier, unacknowledged radio checkpoint.
        const double ExpectedYaw = (bTransmit ? Save.PlayerTransform : Original->PlayerTransform).Rotator().Yaw;
        const double DiskYaw = Save.PlayerTransform.Rotator().Yaw;
        const double ActorYaw = Pawn->GetActorRotation().Yaw;
        const double ControlYaw = PC->GetControlRotation().Yaw;
        const FVector ToRadio = Center + FVector(0, -170, 82) - Save.PlayerTransform.GetLocation();
        const auto Aligned = [ExpectedYaw](double Yaw) { return FMath::Abs(FMath::FindDeltaAngleDegrees(ExpectedYaw, Yaw)) <= 3; };
        const bool bValid = Aligned(DiskYaw) && Aligned(ActorYaw) && Aligned(ControlYaw) && ToRadio.Size2D() <= 300 &&
            FMath::Abs(FMath::FindDeltaAngleDegrees(ExpectedYaw, ToRadio.Rotation().Yaw)) <= 8 &&
            Save.SavedSmokeGrenadeCount == 0 && Pawn->GetSmokeGrenadeCount() == 0;
        UE_LOG(LogTemp, Display, TEXT("%s phase=facing stage=%s expected=%.1f saved=%.1f actor=%.1f controller=%.1f radio=%.1f smoke=%d success=%d"),
            Prefix, Stage, ExpectedYaw, DiskYaw, ActorYaw, ControlYaw, ToRadio.Rotation().Yaw, Pawn->GetSmokeGrenadeCount(), bValid);
        return bValid;
    }

    bool Report(const UBHWarSubsystem& War)
    {
        const bool bPrior = !bResume && !bReview && !bTransmit;
        const bool bVictory = bPass && !bPrior;
        const bool bFresh = bResume || bTransmit;
        const TCHAR* Stage = bPass ? (bPrior ? TEXT("sixth") : bReview ? TEXT("cold_victory") : TEXT("victory"))
            : (bPrior ? TEXT("fourth") : bReview ? TEXT("cold_report") : TEXT("report"));
        const auto* Save = UBHSaveSubsystem::ReadPrimaryForTest();
        const auto* Widget = Screen<UBHMissionCompleteWidget>();
        if (!Save || !Widget || !Widget->IsVisible()) { return Finish(TEXT("report_unavailable")); }
        const auto* Body = Cast<UTextBlock>(Widget->GetWidgetFromName(TEXT("MissionCompleteText")));
        const FString Copy = Save->OperationDebrief.ToString();
        const FName Sector = bPrior ? FName(bPass ? TEXT("EasternDepot") : TEXT("SouthBridge")) : Objective;
        const auto Results = War.GetCampaignProgression();
        const auto& Last = Results.LastAfterAction;
        const int32 Support = Save->OperationSupportRoster.Num();
        const int32 Resolved = Last.EnemyCasualties + Last.EnemyRouted;
        const bool bLosses = bPass ? (bPrior ? Resolved == 6 || Resolved == 8 :
            bTransmit ? Resolved == InitialHostiles + PerWave * (Waves - 1) : Resolved > 0) : Resolved == (bPrior ? 9 : 8);
        const TCHAR* Heading = bPass
            ? (bPrior ? TEXT("EASTERN DEPOT HELD // RECEIVING BAYS SECURE") : TEXT("CAMPAIGN VICTORY // KORONA LIBERATED"))
            : (bPrior ? TEXT("SOUTH BRIDGE HELD // COUNTERATTACK REPELLED") : TEXT("EASTERN DEPOT SECURED // FREIGHT YARD HELD"));
        const bool bValid = Kit(Stage, *Save, false, false) && IsValid(Body) && Body->IsVisible() && Body->GetText().ToString() == Copy &&
            Copy.Contains(Heading) && (bVictory ? !Copy.Contains(TEXT("NEXT DEPLOYMENT")) && Liberated(War) && FacingRadio(Stage, *Save) &&
                Copy.Contains(FString::Printf(TEXT("FINAL ROSTER // SURVIVING SUPPORT %d"), Support)) :
                Copy.Contains(FString::Printf(TEXT("NEXT DEPLOYMENT // RETURNING SUPPORT %d"), Support))) &&
            Pawn->IsMissionComplete() && !Pawn->IsMissionFailed() && !Pawn->IsOperationDebriefAcknowledged() &&
            !Save->bOperationDebriefAcknowledged && !Save->bCampaignEpilogueAcknowledged && !War.HasCommittedOperation() &&
            War.GetSectorState(Sector).Owner == EBHWarFaction::Friendly && War.IsCampaignResolved() == bVictory &&
            War.GetTurnNumber() == Save->WarTurnNumber && (!bResume || War.GetTurnNumber() > Original->WarTurnNumber) &&
            Results.CompletedOperations == PriorWins + (bPrior ? 0 : 1) && Results.SuccessfulOperations == Results.CompletedOperations &&
            Last.SectorID == Sector && Last.OperationID == Order && Last.bSucceeded && Last.TotalScore > 0 &&
            Last.OperationType == (bPrior ? EBHWarPriorityType::Defend : EBHWarPriorityType::Attack) &&
            bLosses && Support + Last.FriendlyCasualties == 2 &&
            Results.CampaignMerit == Original->CampaignProgression.CampaignMerit + (bFresh ? Last.TotalScore : 0) &&
            FBHOperationAfterActionRecord::StaticStruct()->CompareScriptStruct(&Last, &Save->CampaignProgression.LastAfterAction, 0);
        const FString Balances = bPass ? FString::Printf(TEXT("resolved=%d pass=%.2f"), War.IsCampaignResolved(), War.GetSectorState(Objective).Supply) :
            FString::Printf(TEXT("depot=%.2f dovren=%.2f"), War.GetSectorState(Objective).Supply, War.GetSectorState(Source).Supply);
        UE_LOG(LogTemp, Display, TEXT("%s phase=%s operation=%s turn=%d completed=%d successful=%d merit=%d score=%d support=%d friendly_losses=%d casualties=%d routed=%d success=%d %s"), Prefix,
            Stage, *Last.OperationID.ToString(), War.GetTurnNumber(), Results.CompletedOperations, Results.SuccessfulOperations, Results.CampaignMerit,
            Last.TotalScore, Support, Last.FriendlyCasualties, Last.EnemyCasualties, Last.EnemyRouted, bValid, *Balances);
        if (!bValid) { return Finish(TEXT("wrong_report")); }
        const TCHAR* Frame = bPass ? (bPrior ? TEXT("Sixth.png") : bReview ? TEXT("ColdVictory.png") : TEXT("Victory.png")) :
            (bPrior ? TEXT("Fourth.png") : bReview ? TEXT("ColdReport.png") : TEXT("Report.png"));
        return Go(bFresh ? EPhase::End : EPhase::Continue, Frame);
    }

    bool Map(const UBHWarSubsystem& War)
    {
        const auto* MapWidget = Screen<UBHWarMapWidget>();
        if (!MapWidget || !MapWidget->IsVisible() || !MapWidget->HasKeyboardFocus() || !Pawn->IsWarMapOpen() ||
            !Pawn->IsOperationDebriefAcknowledged() || War.HasCommittedOperation() || !PC->IsMoveInputIgnored() || !PC->IsLookInputIgnored())
        {
            return Finish(TEXT("orders_not_focused"));
        }
        const bool bPassSelected = bPass && Phase != EPhase::Orders;
        const auto Sector = bPassSelected ? Objective : War.GetPrioritySectorID();
        const auto Type = bPassSelected ? EBHWarPriorityType::Attack : War.GetPriorityType();
        const auto Staging = War.GetOperationSupplySource(Sector, Type);
        const float Charge = War.GetOperationSupplyCost(Sector, Type);
        const float Balance = War.GetSectorState(Staging).Supply;
        if (Phase == EPhase::Orders || Phase == EPhase::Select)
        {
            const TCHAR* Stage = bPassSelected ? TEXT("selected") : bReview ? TEXT("next_orders") : TEXT("orders");
            if (bPass && !bPassSelected && (Sector != TEXT("SouthBridge") || Type != EBHWarPriorityType::Defend))
            {
                return Finish(TEXT("unexpected_priority"));
            }
            if (bPassSelected)
            {
                // North Pass is the first sector after the priority. Recon only appears when viable.
                const auto Sectors = War.GetSectorStates();
                if (Sectors.IsEmpty() || Sectors[0].SectorID != Objective || !War.IsViableOperation(Objective, Type) ||
                    !MenuKey(EKeys::D) || (War.IsViableOperation(Objective, EBHWarPriorityType::Recon) && !MenuKey(EKeys::D)))
                {
                    return Finish(TEXT("map_selection_failed"));
                }
                Source = Staging;
                EnemySource = War.GetOperationEnemySource(Objective, Type);
                PaidSupply = Balance - Charge;
            }
            UE_LOG(LogTemp, Display, TEXT("%s phase=%s sector=%s type=%d source=%s cost=%.2f supply=%.2f turn=%d support=%d"), Prefix,
                Stage, *Sector.ToString(), static_cast<int32>(Type), *Staging.ToString(), Charge, Balance, War.GetTurnNumber(),
                Original->OperationSupportRoster.Num());
            if (!Kit(Stage, *Original, false, false) || War.GetTurnNumber() != Original->WarTurnNumber ||
                War.GetCampaignProgression().CampaignMerit != Original->CampaignProgression.CampaignMerit) { return Finish(TEXT("command_changed")); }
            if (bPass) { return bPassSelected ? Go(EPhase::Deploy, TEXT("Selected.png")) : Go(EPhase::Select, TEXT("Orders.png")); }
            return bReview ? Go(EPhase::End, TEXT("NextOrders.png")) : Go(EPhase::Deploy, TEXT("Orders.png"));
        }
        if (Sector != Objective || Type != EBHWarPriorityType::Attack || Staging != Source || !FMath::IsNearlyEqual(Balance, PaidSupply + 10.f) ||
            !FMath::IsNearlyEqual(Charge, 10.f) || !War.CanFundOperation(Sector, Type)) { return Finish(TEXT("wrong_order")); }
        if (!MenuKey()) { return false; }
        if (!War.HasCommittedOperation() && Phase == EPhase::Deploy) { return Go(EPhase::Confirm); }
        Order = War.GetCommittedOperationID();
        return Order.IsNone() || Order == Original->CampaignProgression.LastAfterAction.OperationID ||
            War.GetCommittedOperationSectorID() != Objective || War.GetCommittedOperationType() != Type ?
            Finish(TEXT("missing_new_id")) : Go(EPhase::Inspect);
    }

    bool ReadPassPackage(const FBHOpenWorldOperationState& State)
    {
        InitialHostiles = State.AttackEnemyCount;
        Waves = 1 + State.AttackReinforcementWaveCount;
        PerWave = State.AttackReinforcementsPerWave;
        return InitialHostiles >= 3 && InitialHostiles <= 6 && Waves >= 2 && Waves <= 3 && PerWave >= 2 && PerWave <= 3;
    }

    bool Active(const UBHWarSubsystem& War, const FBHOpenWorldOperationState& State) const
    {
        return State.bHasSnapshot && State.bOperationActivated && State.OperationID == Order && State.OperationVariationIndex == (bPass ? 0 : 1) &&
            State.OperationCenter.Equals(Center, 1) && State.AttackEnemyCount == InitialHostiles && State.AttackReinforcementWaveCount == Waves - 1 &&
            State.AttackReinforcementsPerWave == PerWave && War.GetCommittedOperationID() == Order && War.GetCommittedOperationSectorID() == Objective &&
            War.GetCommittedOperationType() == EBHWarPriorityType::Attack && War.GetCommittedOperationSupplySourceSectorID() == Source &&
            War.GetCommittedOperationEnemySourceSectorID() == EnemySource && Pawn->GetAssignedWarSectorID() == Objective &&
            Pawn->GetAssignedWarPriorityType() == EBHWarPriorityType::Attack && Pawn->GetAssignedWarSupplySourceSectorID() == Source &&
            Pawn->IsRuntimeWarOperation() && Pawn->GetCurrentObjectiveID() == BHObjectiveIds::EliminateGuard &&
            Pawn->InputEnabled() && !PC->IsMoveInputIgnored() && !PC->IsLookInputIgnored() && !Pawn->IsWarMapOpen();
    }

    bool Grounded(const ACharacter& Unit) const
    {
        const auto* M = Unit.GetCharacterMovement();
        const auto* Floor = IsValid(M) ? M->CurrentFloor.HitResult.GetActor() : nullptr;
        return IsValid(Floor) && (bPass ? Floor->IsA<ABHFirstLightPass>() : Floor->IsA<ABHFirstLightDepot>()) &&
            !Floor->IsHidden() && M->IsMovingOnGround() && M->CurrentFloor.IsWalkableFloor() && !Unit.GetAttachParentActor();
    }

    bool Inspect(const UBHWarSubsystem& War)
    {
        const TCHAR* Stage = bResume ? TEXT("resume") : bServiced ? TEXT("refit") : bReloaded ? TEXT("paid") : TEXT("deploy");
        const auto* Save = UBHSaveSubsystem::ReadPrimaryForTest();
        if (!Save) { return Finish(TEXT("missing_primary")); }
        const auto State = Pawn->GetOpenWorldOperationState();
        const auto& Disk = Save->OpenWorldOperationState;
        const bool bUsed = bResume || bServiced;
        const auto Results = War.GetCampaignProgression();
        const auto Local = Pawn->GetActorLocation() - Center;
        const float Balance = War.GetSectorState(Source).Supply;
        const auto* Staging = Save->WarSectorStates.FindByPredicate([this](const auto& S) { return S.SectorID == Source; });
        int32 Directors = 0, Crates = 0, Hostiles = 0;
        ABHOpenWorldOperationDirector* Director = nullptr;
        for (TActorIterator<ABHOpenWorldOperationDirector> It(World.Get()); It; ++It)
        {
            if (It->IsOperationInProgress()) { Director = *It; ++Directors; }
        }
        if (Directors != 1 || !(bPass ? Director->IsPassAssault() : Director->IsDepotAssault()) ||
            !Director->IsOperationActivated()) { return Finish(TEXT("wrong_site")); }
        if (bPass)
        {
            PassDirector = Director;
            if (Director->IsAwaitingPassSignal() || TActorIterator<ABHPassRadio>(World.Get())) { return Finish(TEXT("radio_armed_early")); }
            if (!bReloaded && !bResume && !ReadPassPackage(State)) { return Finish(TEXT("invalid_pass_package")); }
        }
        for (TActorIterator<ABHSectorResupplyStation> It(World.Get()); It; ++It)
        {
            auto* Crate = *It;
            if (!OnSite(Crate->GetActorLocation())) { continue; }
            const bool bUsable = Director->CanUsePreparationStation(*Crate);
            if (!bUsable && Crate->IsHidden() && !Crate->GetActorEnableCollision()) { continue; }
            ++Crates;
            if (!bUsable || Crate->GetOwner() != Director || Crate->GetSectorID() != Source || Crate->IsHidden() ||
                !Crate->GetActorEnableCollision() || FVector::Dist2D(Crate->GetActorLocation(), Center + FVector(-161, Approach - 156, 0)) > 2)
            {
                return Finish(TEXT("invalid_staging_crate"));
            }
            Station = Crate;
        }
        const bool bStock = Kit(Stage, *Save, true, bUsed);
        TSet<FName> Friends;
        bool bOnSite = Grounded(*Pawn.Get()) && FVector::Dist2D(Local, FVector(0, Approach, 0)) < 35 &&
            (bUsed || PC->GetControlRotation().Vector().Y < -0.97);
        for (TActorIterator<ABHEnemySoldier> It(World.Get()); It; ++It)
        {
            if (It->IsDead() || !It->IsOperationGarrisonActive()) { continue; }
            if (bPass && It->IsFirstLightCompoundGuard())
            {
                return Finish(TEXT("compound_guard_active"));
            }
            if (It->GetCombatFaction() == EBHCombatFaction::Friendly)
            {
                const FName ID = It->GetFieldOperativeID();
                bOnSite &= !Friends.Contains(ID) && Grounded(**It) && FVector::Dist2D(It->GetActorLocation(), Pawn->GetActorLocation()) < 1200 &&
                    (!bUsed || !It->NeedsCombatService()) && Save->OperationSupportRoster.ContainsByPredicate([ID](const auto& M) { return M.MemberID == ID; });
                Friends.Add(ID);
            }
            else if (It->IsHostileTo(Pawn.Get()) && OnSite(It->GetActorLocation()))
            {
                ++Hostiles;
                bOnSite &= FVector::Dist2D(It->GetActorLocation(), Center) < 2000 && !It->IsHidden();
            }
        }
        const float Rate = 2.f * FMath::Clamp(War.GetCampaignDifficulty().MedicalPressureMultiplier, 0.5f, 2.f) *
            (War.HasCampaignCapability(EBHCampaignCapability::CasualtyRecoveryNetwork) ? 0.85f : 1.f);
        const bool bBudget = Staging && FMath::IsNearlyEqual(Staging->Supply, Balance, 0.001f) &&
            (bResume && !bPass ? (FMath::IsNearlyEqual(Balance, 40.f - Rate, 0.001f) || FMath::IsNearlyEqual(Balance, 40.f - 2.f * Rate, 0.001f))
                : FMath::IsNearlyEqual(Balance, PaidSupply - (bUsed ? Cost : 0.f), 0.001f));
        const bool bSnapshot = Save->SchemaVersion >= (bPass ? 66 : 64) && Disk.OperationID == Order && Save->WarCommittedOperationID == Order &&
            Serviced(Disk) == bUsed && Disk.CurrentWave == 1 && Disk.LivingEnemyCount == InitialHostiles && Disk.LivingAllyCount == 2 &&
            (!bPass || (Active(War, Disk) && Save->AssignedWarSupplySourceSectorID == Source && Disk.EnemySourceSectorID == EnemySource)) &&
            Results.CompletedOperations == PriorWins && Results.SuccessfulOperations == PriorWins && War.GetTurnNumber() == Original->WarTurnNumber &&
            Results.CampaignMerit == Original->CampaignProgression.CampaignMerit &&
            FBHOperationAfterActionRecord::StaticStruct()->CompareScriptStruct(&Results.LastAfterAction, &Original->CampaignProgression.LastAfterAction, 0);
        const bool bValid = bStock && bOnSite && bSnapshot && bBudget && Active(War, State) && Crates == (bUsed ? 0 : 1) &&
            State.CurrentWave == 1 && State.LivingEnemyCount == InitialHostiles && State.LivingAllyCount == 2 && Friends.Num() == 2 &&
            Serviced(State) == bUsed && Hostiles == InitialHostiles && !State.bWaitingForWave;
        UE_LOG(LogTemp, Display, TEXT("%s phase=%s operation=%s sector=%s type=%d route=%s source=%s turn=%d merit=%d wave=%d hostiles=%d support=%d used=%d crates=%d %s=%.2f %s=%.2f success=%d stock=%d site=%d saved=%d budget=%d waves=%d per_wave=%d"), Prefix,
            Stage, *Order.ToString(), *War.GetCommittedOperationSectorID().ToString(), static_cast<int32>(War.GetCommittedOperationType()),
            bPass ? TEXT("A") : TEXT("B"), *War.GetCommittedOperationSupplySourceSectorID().ToString(), War.GetTurnNumber(), Results.CampaignMerit, State.CurrentWave,
            Hostiles, Friends.Num(), Serviced(State), Crates, bPass ? TEXT("supply") : TEXT("dovren"), Balance, bPass ? TEXT("pass") : TEXT("depot"),
            War.GetSectorState(Objective).Supply, bValid, bStock, bOnSite, bSnapshot, bBudget, Waves, PerWave);
        if (!bValid) { return Finish(TEXT("assault_handoff")); }
        if (bResume)
        {
            if (bPass || Save->SavedHealth < 80.f) { SmokeBefore = Pawn->GetSmokeGrenadeCount(); }
            HitMarker = Screen<UBHHitMarkerWidget>();
            UE_LOG(LogTemp, Display, TEXT("%s phase=wave wave=1 living=%d support=2 casualties=0 routed=0"), Prefix, Hostiles);
            return HitMarker.IsValid() ? Go(EPhase::Nav, TEXT("Resume.png")) : Finish(TEXT("missing_marker"));
        }
        if (bServiced)
        {
            UE_LOG(LogTemp, Display, TEXT("%s phase=station actor=%s needy=%d cost=%.2f before=%.2f after=%.2f"), Prefix,
                *CrateName, Needy, Cost, PaidSupply, Balance);
            return Go(EPhase::End, TEXT("Refit.png"));
        }
        if (!bReloaded) { return Go(EPhase::Reload, TEXT("Deploy.png")); }
        CrateName = Station->GetName();
        Needy = Director->GetSupportForResupply(*Station.Get(), 1600.f).Num();
        Cost = 5.f + Needy * Rate;
        if (Needy < 1 || Needy > 2 || !FMath::IsNearlyEqual(Cost, Station->GetResupplySupplyCost(Needy), 0.001f) ||
            !Station->GetClass()->ImplementsInterface(UBHInteractable::StaticClass()) ||
            !IBHInteractable::Execute_GetInteractionText(Station.Get()).ToString().EndsWith(FText::AsNumber(Cost).ToString() + TEXT(" from ") + War.GetSectorState(Source).DisplayName.ToString()))
        {
            return Finish(TEXT("wrong_quote"));
        }
        return Go(EPhase::Aim, TEXT("Paid.png"));
    }

    bool Aim(bool bSignal = false)
    {
        AActor* Panel = bSignal ? static_cast<AActor*>(Radio.Get()) : static_cast<AActor*>(Station.Get());
        if (!IsValid(Panel) || !Panel->GetClass()->ImplementsInterface(UBHInteractable::StaticClass()))
        {
            return Finish(TEXT("lost_interaction_target"));
        }
        FVector Eye;
        FRotator View;
        PC->GetPlayerViewPoint(Eye, View);
        FHitResult Hit;
        if (bSignal && FVector::Dist2D(Pawn->GetActorLocation(), Center) > 90) { Walk(0, 0); return true; }
        if (bSignal) { Stop(); }
        if (!Look((Panel->GetActorLocation() - Eye).Rotation(), 2) ||
            !World->LineTraceSingleByChannel(Hit, Eye, Eye + View.Vector() * 300, ECC_Visibility,
                FCollisionQueryParams(SCENE_QUERY_STAT(BHAssaultInteraction), false, Pawn.Get())) || Hit.GetActor() != Panel)
        {
            AlignedAt = 0;
            return true;
        }
        const auto Now = World->GetTimeSeconds();
        if (!AlignedAt) { AlignedAt = Now; }
        if (Now - AlignedAt < 0.25) { return true; }
        if (bSignal)
        {
            if (!PassDirector.IsValid() || !PassDirector->IsAwaitingPassSignal() ||
                IBHInteractable::Execute_GetInteractionText(Panel).IsEmpty()) { return Finish(TEXT("radio_not_usable")); }
            UE_LOG(LogTemp, Display, TEXT("%s phase=transmit actor=%s distance_cm=%.1f yaw=%.1f"), Prefix, *Panel->GetName(), Hit.Distance, View.Yaw);
            return Go(EPhase::Transmit, TEXT("Transmit.png"));
        }
        return Go(EPhase::Interact, TEXT("Station.png"));
    }

    bool Path(double Side) const
    {
        const FVector DepotLane[] = {{0, Approach - 50, -20}, {LaneX, Approach - 50, -20}, {LaneX, 350, -20}, {0, 350, -20}};
        const FVector* Points = bPass ? PassLane : DepotLane;
        const int32 PointCount = static_cast<int32>(bPass ? UE_ARRAY_COUNT(PassLane) : UE_ARRAY_COUNT(DepotLane));
        const FVector Mirror(Side < 0 ? -1 : 1, 1, 1);
        for (int32 Leg = 1; Leg < PointCount; ++Leg)
        {
            const FVector A = Points[Leg - 1] * Mirror + Center, B = Points[Leg] * Mirror + Center;
            auto* Route = UNavigationSystemV1::FindPathToLocationSynchronously(World.Get(), A, B, Pawn.Get());
            if (!IsValid(Route) || !Route->IsValid() || Route->IsPartial() || Route->PathPoints.Num() < 2 ||
                FVector::Dist2D(Route->PathPoints[0], A) > 85 || FVector::Dist2D(Route->PathPoints.Last(), B) > 85) { return false; }
            for (const FVector& P : Route->PathPoints)
            {
                if (FMath::PointDistToSegment(P, A, B) > 215) { return false; }
            }
        }
        return true;
    }

    bool PassCover(double Side) const
    {
        const auto* Movement = Pawn->GetCharacterMovement();
        const auto* Site = IsValid(Movement) ? Cast<ABHFirstLightPass>(Movement->CurrentFloor.HitResult.GetActor()) : nullptr;
        if (!IsValid(Site) || Site->IsHidden()) { return false; }
        // Use the road surface as the height datum. The objective marker sits 40 cm above it.
        const FVector Start = Site->GetActorLocation() + FVector(Side * 1240, 1870, 145);
        const FVector End = Site->GetActorLocation() + FVector(Side * 1090, -240, 145);
        FCollisionQueryParams Query(SCENE_QUERY_STAT(BHPassCover), false, Pawn.Get());
        Query.MobilityType = EQueryMobilityType::Static;
        FHitResult Hit;
        return World->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Query) &&
            Hit.GetActor() == Site && !Hit.bStartPenetrating && FMath::Abs(Hit.ImpactPoint.Y - Site->GetActorLocation().Y - 1100) <= 5;
    }

    void Stop()
    {
        Hold(EKeys::LeftMouseButton, bFiring, false);
        Hold(EKeys::LeftShift, bRunning, false);
        Hold(EKeys::W, bMoving, false);
    }

    void Walk(double X, double Y, bool bSprint = true)
    {
        const FVector Delta = Center + FVector(X, Y, 0) - Pawn->GetActorLocation();
        const bool bTravel = Delta.Size2D() > 35;
        const bool bFacing = Look(FRotator(-3, bTravel ? Delta.Rotation().Yaw : -90, 0), 9);
        Hold(EKeys::LeftShift, bRunning, bSprint && bFacing && Delta.Size2D() > 220);
        Hold(EKeys::W, bMoving, bFacing && bTravel);
    }

    bool TreatOrReload(bool bSafe)
    {
        const auto* Injury = Pawn->GetInjuryComponent();
        const auto* Weapon = Pawn->GetWeaponComponent();
        const bool bDressing = Injury->IsBleeding() && Injury->GetFieldDressingCount() > 0;
        const bool bMedkit = !Injury->IsBleeding() && Injury->GetMedkitCount() && Pawn->GetHealthComponent()->GetHealthPercentage() < 0.77f;
        const bool bAid = bSafe && (bDressing || bMedkit);
        const bool bReload = Weapon->GetReserveAmmo() > 0 && (Weapon->GetMagazineAmmo() == 0 || (bSafe && Weapon->GetMagazineAmmo() < 19));
        const bool bBusy = Weapon->IsReloading() || Injury->IsMedkitTreatmentActive();
        if (!bBusy && !bAid && !bReload) { return false; }
        Stop();
        if (!bBusy && World->GetTimeSeconds() - LastTap > 0.4) { Press(bAid ? (bDressing ? EKeys::H : EKeys::J) : EKeys::R); }
        return true;
    }

    bool CoverApproach()
    {
        if (SmokeBefore == 0) { return Finish(TEXT("smoke_missing")); }
        const double Now = World->GetTimeSeconds();
        if (SmokeAt < 0)
        {
            // Throw over the pass screen or through the depot blast wall opening.
            if (!Look(FRotator(11, bPass ? -88 : -77, 0), 0.5)) { return true; }
            if (bPass)
            {
                const FRotator View = PC->GetControlRotation().GetNormalized();
                UE_LOG(LogTemp, Display, TEXT("%s phase=throw leg=1 x=%.1f y=%.1f pitch=%.1f yaw=%.1f"), Prefix,
                    Previous.X, Previous.Y, View.Pitch, View.Yaw);
            }
            Press(EKeys::K);
            SmokeAt = Now;
            return true;
        }
        if (Now - SmokeAt < 2.4) { return true; }
        const int32 Remaining = Pawn->GetSmokeGrenadeCount();
        if (Remaining != SmokeBefore - 1) { return Finish(TEXT("smoke_not_consumed")); }
        const FVector Lane = Center + (bPass ? FVector(1190, 1900, 115) : FVector(760, 2150, 115));
        for (TActorIterator<ABHEnemySoldier> It(World.Get()); It; ++It)
        {
            const FVector Guard = It->GetActorLocation();
            if (!It->IsDead() && It->IsOperationGarrisonActive() && It->IsHostileTo(Pawn.Get()) &&
                OnSite(Guard) &&
                ABHTacticalSupportZone::IsLineObscuredBySmoke(World.Get(), Lane, Guard + FVector(0, 0, 55)))
            {
                UE_LOG(LogTemp, Display, TEXT("%s phase=smoke before=%d after=%d obscured=1 guard=%s elapsed=%.2f"), Prefix,
                    SmokeBefore, Remaining, *It->GetName(), Now - SmokeAt);
                SmokeBefore = INDEX_NONE;
                return true;
            }
        }
        return Now - SmokeAt < 4 || Finish(TEXT("smoke_missed_approach"));
    }

    bool BeginRally(const FVector& Here, double Now)
    {
        RallyAt = Now;
        const FVector Feet = Pawn->GetActorLocation();
        const bool bInside = ABHTacticalSupportZone::IsLineObscuredBySmoke(World.Get(), Feet, Feet + FVector(0, 0, 60));
        UE_LOG(LogTemp, Display, TEXT("%s phase=rally x=%.1f y=%.1f smoke=%d wait=4.5"), Prefix, Here.X, Here.Y, bInside);
        if (!bInside) { return Finish(TEXT("rally_outside_smoke")); }
        FScreenshotRequest::RequestScreenshot(Folder / TEXT("Smoke.png"), true, false);
        return true;
    }

    bool ObservePassFlank(const FVector& Here, double Now)
    {
        const bool bReturn = Phase == EPhase::RadioWalk;
        const double Step = FVector::Dist2D(Previous, Here);
        const bool bAtScreen = Here.Y >= 2220 && Here.Y <= 2420;
        const bool bTimedOut = FPlatformTime::Seconds() - Since > 55;
        const bool bGrounded = Grounded(*Pawn.Get());
        if (bTimedOut || !bGrounded || Step > 150 || (bAtScreen && (Here.X < 1130 || Here.X > 1410)) ||
            (Here.Y < 1250 && (!bReturn || PassLeg < 7) && FMath::Abs(Here.X - LaneX) > 170))
        {
            const auto* Movement = Pawn->GetCharacterMovement();
            const auto* Floor = IsValid(Movement) ? Movement->CurrentFloor.HitResult.GetActor() : nullptr;
            UE_LOG(LogTemp, Display, TEXT("%s phase=flank_failure leg=%d x=%.1f y=%.1f z=%.1f grounded=%d step=%.1f floor=%s walking=%d walkable=%d"), Prefix,
                PassLeg, Here.X, Here.Y, Here.Z, bGrounded, Step, *GetNameSafe(Floor),
                IsValid(Movement) && Movement->IsMovingOnGround(), IsValid(Movement) && Movement->CurrentFloor.IsWalkableFloor());
            return Finish(bTimedOut ? TEXT("pass_approach_blocked") : TEXT("pass_flank_interrupted"));
        }
        if (!bPassedScreen && Previous.Y >= 2320 && Here.Y < 2320)
        {
            bPassedScreen = true;
            UE_LOG(LogTemp, Display, TEXT("%s phase=screen x=%.1f y=%.1f grounded=1"), Prefix, Here.X, Here.Y);
        }
        const double ForwardStep = Previous.Y - Here.Y;
        Previous = Here;
        if (Here.Y < 3000 && Step > 1) { ++Samples; }
        if (PassLeg == 4 && !bApproachFrame && Here.X > 1140 && !FScreenshotRequest::IsScreenshotRequested())
        {
            FVector Eye;
            FRotator View;
            PC->GetPlayerViewPoint(Eye, View);
            const FVector Forward = View.Vector();
            // Let the camera settle after the turn before capturing the walk back to the radio.
            if (bReturn)
            {
                ReturnLaneCm = bMoving && Forward.Y < -0.98 && ForwardStep > Step * 0.97 ? ReturnLaneCm + ForwardStep : 0;
            }
            FCollisionQueryParams Query(SCENE_QUERY_STAT(BHPassApproach), false, Pawn.Get());
            Query.AddIgnoredActor(Pawn->GetWeaponComponent()->GetEquippedRifle());
            if ((!bReturn || ReturnLaneCm >= 180) && Forward.Y < -0.93 &&
                !World->LineTraceTestByChannel(Eye, Eye + Forward * 380, ECC_Visibility, Query))
            {
                FScreenshotRequest::RequestScreenshot(Folder / (bReturn ? TEXT("ReturnLane.png") : TEXT("Approach.png")), true, false);
                bApproachFrame = true;
                UE_LOG(LogTemp, Display, TEXT("%s phase=approach lane=right x=%.1f y=%.1f"), Prefix, Here.X, Here.Y);
            }
        }
        if (FVector::Dist2D(Here, PassLane[PassLeg]) <= 55)
        {
            if (PassLeg == 2)
            {
                UE_LOG(LogTemp, Display, TEXT("%s phase=cover leg=2 x=%.1f y=%.1f health=%.1f"), Prefix,
                    Here.X, Here.Y, Pawn->GetHealthComponent()->GetCurrentHealth());
            }
            if (!bReturn && PassLeg == 4 && !BeginRally(Here, Now)) { return false; }
            ++PassLeg;
        }
        return true;
    }

    bool Flank()
    {
        const auto Here = Pawn->GetActorLocation() - Center;
        if (!Grounded(*Pawn.Get()) || FVector::Dist2D(Previous, Here) > 150 || (Here.Y < Approach - 220 && FMath::Abs(Here.X - LaneX) > 170))
        {
            return Finish(TEXT("flank_interrupted"));
        }
        Previous = Here;
        if (!bAtFlank && TreatOrReload(true)) { return true; }
        if (SmokeBefore != INDEX_NONE) { return CoverApproach(); }
        if (!bAtFlank && Here.X < LaneX - 45) { Walk(LaneX, Approach - 20); return true; }
        bAtFlank = true;
        if (SmokeAt >= 0 && Here.Y <= 1310)
        {
            const double Now = World->GetTimeSeconds();
            if (RallyAt < 0 && !BeginRally(Here, Now)) { return false; }
            if (Now - RallyAt < 4.5) { Stop(); return true; }
        }
        if (Here.Y < 3000) { ++Samples; }
        if (!bApproachFrame && Here.Y <= 2400 && Here.Y >= 2050 && !FScreenshotRequest::IsScreenshotRequested())
        {
            FVector Eye;
            FRotator View;
            PC->GetPlayerViewPoint(Eye, View);
            const FVector Forward = View.Vector();
            FCollisionQueryParams Query(SCENE_QUERY_STAT(BHDepotApproach), false, Pawn.Get());
            Query.AddIgnoredActor(Pawn->GetWeaponComponent()->GetEquippedRifle());
            if (Forward.Y < -0.97 && !World->LineTraceTestByChannel(Eye, Eye + Forward * 900, ECC_Visibility, Query))
            {
                // Keep walking while the frame is written.
                FScreenshotRequest::RequestScreenshot(Folder / TEXT("Approach.png"), true, false);
                bApproachFrame = true;
                UE_LOG(LogTemp, Display, TEXT("%s phase=approach lane=right x=%.1f y=%.1f"), Prefix, Here.X, Here.Y);
            }
        }
        if (Here.Y > 410) { Walk(LaneX, 350); return true; }
        return FinishFlank(Here);
    }

    bool FinishFlank(const FVector& Here)
    {
        Stop();
        if (bPass && !bPassedScreen) { return Finish(TEXT("screen_not_crossed")); }
        if (!bApproachFrame || IFileManager::Get().FileSize(*(Folder / TEXT("Approach.png"))) <= 0)
        {
            return Finish(TEXT("approach_frame_missing"));
        }
        if (Samples < 15) { return Finish(TEXT("flank_not_walked")); }
        UE_LOG(LogTemp, Display, TEXT("%s phase=flank lane=right grounded=1 samples=%d x=%.1f y=%.1f"), Prefix,
            Samples, Here.X, Here.Y);
        return Go(EPhase::Fight, TEXT("Flank.png"));
    }

    // Confirm a clear shot from both the sight line and the muzzle. Leave space for moving support.
    ABHEnemySoldier* Sight(const ABHRifle* Rifle, FRotator& Desired, bool bDiagnostics) const
    {
        FVector Eye;
        FRotator View;
        PC->GetPlayerViewPoint(Eye, View);
        const FVector Muzzle = Rifle->GetPresentationMuzzleTransform().GetLocation();
        FCollisionQueryParams Query(SCENE_QUERY_STAT(BHDepotSight), true, Pawn.Get());
        Query.AddIgnoredActor(Rifle);
        ABHEnemySoldier* Best = nullptr;
        double Range = BIG_NUMBER;
        TArray<FVector, TInlineAllocator<2>> Allies;
        for (TActorIterator<ABHEnemySoldier> It(World.Get()); It; ++It)
        {
            if (It->GetCombatFaction() == EBHCombatFaction::Friendly && !It->IsDead())
            {
                Allies.Add(It->GetActorLocation() + It->GetVelocity() * 0.10);
                if (bDiagnostics && IsValid(It->GetHealthComponent()))
                {
                    const FVector Local = It->GetActorLocation() - Center;
                    UE_LOG(LogTemp, Display, TEXT("%s phase=ally actor=%s x=%.1f y=%.1f health=%.1f"), Prefix,
                        *It->GetName(), Local.X, Local.Y, It->GetHealthComponent()->GetCurrentHealth());
                }
            }
        }
        for (TActorIterator<ABHEnemySoldier> It(World.Get()); It; ++It)
        {
            const auto Location = It->GetActorLocation();
            const double Distance = FVector::Dist2D(Eye, Location);
            if (It->IsDead() || !It->IsOperationGarrisonActive() || !It->IsHostileTo(Pawn.Get()) || !IsValid(It->GetHealthComponent()) ||
                !OnSite(Location)) { continue; }
            // On diagnostic samples, examine all guards without replacing an already visible tracked target.
            const bool bPreferred = !(Best && Best == Target.Get()) && (Distance < Range || *It == Target.Get());
            const bool bFriendly = Allies.ContainsByPredicate([&](const FVector& P)
                { return FMath::PointDistToSegment(FVector(P.X, P.Y, Muzzle.Z), Muzzle, FVector(Location.X, Location.Y, Muzzle.Z)) < 85; });
            if (!bDiagnostics && (!bPreferred || bFriendly)) { continue; }
            int32 Smoke = 0, Obstructed = 0, BlockedMuzzle = 0;
            bool bClear = false;
            for (double Height : {30.0, 55.0, 0.0})
            {
                const auto Point = Location + FVector(0, 0, Height);
                if (ABHTacticalSupportZone::IsLineObscuredBySmoke(World.Get(), Eye, Point) ||
                    ABHTacticalSupportZone::IsLineObscuredBySmoke(World.Get(), Muzzle, Point)) { ++Smoke; continue; }
                FHitResult Hit;
                if (!World->LineTraceSingleByChannel(Hit, Eye, Point, ECC_Visibility, Query) || Hit.GetActor() != *It) { ++Obstructed; continue; }
                if (World->LineTraceSingleByChannel(Hit, Muzzle, Point, ECC_Visibility, Query) && Hit.GetActor() != *It) { ++BlockedMuzzle; continue; }
                bClear = true;
                if (!bPreferred || bFriendly) { break; }
                Desired = (Point - Eye).Rotation();
                Best = *It;
                Range = Distance;
                break;
            }
            if (bDiagnostics)
            {
                const FVector Local = Location - Center;
                UE_LOG(LogTemp, Display, TEXT("%s phase=guard actor=%s x=%.1f y=%.1f health=%.1f smoke=%d sight=%d muzzle=%d friendly=%d clear=%d"), Prefix,
                    *It->GetName(), Local.X, Local.Y, It->GetHealthComponent()->GetCurrentHealth(), Smoke, Obstructed, BlockedMuzzle, bFriendly, bClear);
            }
            else if (Best && Best == Target.Get()) { return Best; }
        }
        return Best;
    }

    bool Engage(const FBHOpenWorldOperationState& State, double Now, bool bDiagnostics)
    {
        const auto* Weapon = Pawn->GetWeaponComponent();
        const auto* Rifle = Weapon->GetEquippedRifle();
        if (!IsValid(Rifle) || !HitMarker.IsValid()) { return Finish(TEXT("weapon_lost")); }
        const int32 Ammo = Weapon->GetMagazineAmmo();
        if (bFiring && Target.IsValid() && Ammo < LastAmmo && IsValid(Target->GetHealthComponent()))
        {
            const float Health = Target->GetHealthComponent()->GetCurrentHealth();
            Misses = Health < LastHealth ? 0 : Misses + LastAmmo - Ammo;
            if (Health <= 0 && LastHealth > 0 && Target->IsDead() && HitMarker->IsVisible())
            {
                bKill = true;
                UE_LOG(LogTemp, Display, TEXT("%s phase=kill actor=%s wave=%d ammo_before=%d ammo_after=%d marker=1"), Prefix,
                    *Target->GetName(), Wave, LastAmmo, Ammo);
            }
        }
        // Move through the exposed bend under smoke before engaging at the sentry huts.
        const bool bPassApproach = bPass && Phase == EPhase::Flank;
        const bool bCrossing = bPassApproach && PassLeg <= 5;
        const bool bRally = bCrossing && PassLeg == 5 && Now - RallyAt < 4.5;
        FRotator Desired = FRotator::ZeroRotator;
        ABHEnemySoldier* Contact = State.LivingEnemyCount && (!bCrossing || bDiagnostics) ? Sight(Rifle, Desired, bDiagnostics) : nullptr;
        if (Contact != Target.Get()) { Misses = 0; }
        if (Misses >= 4) { MoveUntil = Now + 1.3; Misses = 0; }
        const bool bBusy = (!bCrossing || PassLeg == 5) && TreatOrReload(State.LivingEnemyCount == 0 || bRally);
        if (bPass && !bCrossing)
        {
            if (!Contact || bBusy || Ammo <= 0 || Now < MoveUntil || Weapon->IsWeaponOverheated()) { PassAimSince = -1; }
            else if (PassAimSince < 0 || Ammo < LastAmmo) { PassAimSince = Now; }
            else if (Now - PassAimSince >= 1.4)
            {
                UE_LOG(LogTemp, Display, TEXT("%s phase=aim_blocked actor=%s leg=%d elapsed=%.2f ammo=%d"), Prefix,
                    *GetNameSafe(Contact), PassLeg, Now - PassAimSince, Ammo);
                MoveUntil = Now + 1.1;
                PassAimSince = -1;
            }
        }
        if (bDiagnostics && State.LivingEnemyCount)
        {
            const FRotator Control = PC->GetControlRotation();
            const FRotator Delta = (Desired - Control).GetNormalized();
            const TCHAR* Gate = bBusy ? TEXT("service") : bRally ? TEXT("rally") : bCrossing ? TEXT("crossing") :
                !Contact ? TEXT("no_sight") : Now < MoveUntil ? TEXT("reposition") :
                Weapon->IsWeaponOverheated() ? TEXT("heat") : !Ammo ? TEXT("empty") :
                FMath::Abs(Delta.Pitch) >= 1.35 || FMath::Abs(Delta.Yaw) >= 1.35 ? TEXT("align") : TEXT("fire");
            UE_LOG(LogTemp, Display, TEXT("%s phase=aim contact=%s gate=%s control=%.1f,%.1f desired=%.1f,%.1f held=%d firing=%d reload=%d sprint=%d"), Prefix,
                *GetNameSafe(Contact), Gate, Control.Pitch, Control.Yaw, Desired.Pitch, Desired.Yaw, bFiring, Weapon->IsFiring(), Weapon->IsReloading(), bRunning);
        }
        if (bBusy) { return true; }
        if (bCrossing)
        {
            if (PassLeg == 2 && SmokeBefore != INDEX_NONE) { Stop(); return CoverApproach(); }
            if (bRally) { Stop(); return true; }
            const FVector& Goal = PassLane[PassLeg];
            Walk(Goal.X, Goal.Y);
            return true;
        }
        if (Contact && Now >= MoveUntil && !Weapon->IsWeaponOverheated())
        {
            Hold(EKeys::W, bMoving, false);
            Hold(EKeys::LeftShift, bRunning, false);
            Hold(EKeys::LeftMouseButton, bFiring, Look(Desired, 1.35) && Ammo > 0);
            Target = Contact;
            LastHealth = Contact->GetHealthComponent()->GetCurrentHealth();
            LastAmmo = Ammo;
            return true;
        }
        Hold(EKeys::LeftMouseButton, bFiring, false);
        const auto Local = Pawn->GetActorLocation() - Center;
        if (bPassApproach)
        {
            const FVector Goal = PassLane[PassLeg];
            Walk(Goal.X, Goal.Y, false);
            return true;
        }
        if (State.bSecuringObjective || State.bWaitingForWave || !State.LivingEnemyCount)
        {
            // Clear the desk or warehouse before crossing back to the objective.
            if (Local.Y < (bPass ? -100 : -315)) { Walk(Local.X, 0); }
            else { Walk(0, 0); }
        }
        else if (bPass)
        {
            // Cross in front of the radio desk. The reinforcement lanes flank it on both sides.
            if (Local.X * PassSide > 810) { PassSide *= -1; }
            if (Local.Y < -100) { Walk(Local.X, 150); }
            else { Walk(PassSide * (Now < MoveUntil ? 310 : 900), 140); }
        }
        else
        {
            const double Side = Wave == 2 ? -1.0 : 1.0;
            if (Local.Y < -320 && Local.X * Side < 0) { Walk(Local.X, 0); }
            else if (Now < MoveUntil) { Walk(Local.X > 0 ? -50 : 50, 125); }
            else if (Wave == 1) { Walk(0, 50); }
            else if (Local.X * Side < 880) { Walk(Side * 1020, -30); }
            else { Walk(Side * 1000, -640); }
        }
        return true;
    }

    bool Field(const UBHWarSubsystem& War)
    {
        const auto* H = Pawn->GetHealthComponent();
        if (!IsValid(H) || H->IsDead() || Pawn->IsMissionFailed()) { return Finish(TEXT("assault_lost")); }
        const double Now = World->GetTimeSeconds();
        const auto Local = Pawn->GetActorLocation() - Center;
        if (Pawn->IsMissionComplete())
        {
            if (bPass) { return Finish(TEXT("victory_before_radio")); }
            Stop();
            const auto* GS = World->GetGameState<ABHWarGameState>();
            if (!GS) { return Finish(TEXT("missing_game_state")); }
            const auto Result = GS->GetActiveOperationSnapshot();
            const auto& Final = Result.OperationState;
            const auto& Record = War.GetCampaignProgression().LastAfterAction;
            if (Result.Phase != EBHActiveOperationPhase::DebriefSuccess || Result.OperationID != Order ||
                Final.CurrentWave != 3 || Final.LivingEnemyCount || Final.EnemyCasualties != Record.EnemyCasualties ||
                Final.EnemyRoutedCount != Record.EnemyRouted || Final.FriendlySupportCasualties != Record.FriendlyCasualties ||
                !bKill || !bHoldFrame || HoldAt < 0 || Now - HoldAt < 7.4 || Local.Size2D() > 650 || Final.ObjectiveSecureProgress < 8.f)
            {
                return Finish(TEXT("depot_unverified"));
            }
            return Go(EPhase::Report);
        }
        const auto State = Pawn->GetOpenWorldOperationState();
        if (!Active(War, State) || !Serviced(State) || !IsValid(Pawn->GetWeaponComponent()) || !IsValid(Pawn->GetInjuryComponent()))
        {
            return Finish(TEXT("active_order_lost"));
        }
        if (bPass && (!PassDirector.IsValid() || (State.ObjectiveSecureProgress < 8.f &&
            (PassDirector->IsAwaitingPassSignal() || TActorIterator<ABHPassRadio>(World.Get()))))) { return Finish(TEXT("premature_radio")); }
        const bool bDiagnostics = Now >= NextLog && (bPass ? Phase == EPhase::Flank ||
            (PassAimSince >= 0 && Now - PassAimSince >= 0.25) : SmokeAt >= 0);
        if (Now >= NextLog)
        {
            UE_LOG(LogTemp, Display, TEXT("%s phase=sample wave=%d living=%d support=%d health=%.1f magazine=%d reserve=%d x=%.1f y=%.1f target=%s"), Prefix,
                Wave, State.LivingEnemyCount, State.LivingAllyCount, H->GetCurrentHealth(), Pawn->GetWeaponComponent()->GetMagazineAmmo(),
                Pawn->GetWeaponComponent()->GetReserveAmmo(), Local.X, Local.Y, *GetNameSafe(Target.Get()));
            NextLog = Now + 1.0;
        }
        if (Phase == EPhase::Nav)
        {
            const bool bLeft = Path(-LaneX), bRight = Path(LaneX);
            if ((!bLeft || !bRight) && FPlatformTime::Seconds() - Since < 6) { return true; }
            UE_LOG(LogTemp, Display, TEXT("%s phase=nav left=%d right=%d"), Prefix, bLeft, bRight);
            if (bPass)
            {
                const bool bLeftCover = PassCover(-1), bRightCover = PassCover(1);
                UE_LOG(LogTemp, Display, TEXT("%s phase=cover_check left=%d right=%d"), Prefix, bLeftCover, bRightCover);
                if (!bLeftCover || !bRightCover) { return Finish(TEXT("pass_cover_missing")); }
            }
            Previous = Local;
            return bLeft && bRight ? Go(EPhase::Flank) : Finish(TEXT("depot_paths_missing"));
        }
        if (Phase == EPhase::Flank && !bPass)
        {
            if (bDiagnostics && IsValid(Pawn->GetWeaponComponent()->GetEquippedRifle()))
            {
                FRotator Preview = FRotator::ZeroRotator;
                Sight(Pawn->GetWeaponComponent()->GetEquippedRifle(), Preview, true);
            }
            return FPlatformTime::Seconds() - Since < 24 ? Flank() : Finish(TEXT("flank_blocked"));
        }
        if (Phase == EPhase::Flank)
        {
            if (!ObservePassFlank(Local, Now)) { return false; }
            if (PassLeg == static_cast<int32>(UE_ARRAY_COUNT(PassLane)) - 1) { return FinishFlank(Local); }
        }
        const int32 Accounted = State.EnemyCasualties + State.EnemyRoutedCount;
        if (State.CurrentWave != Wave)
        {
            if (Waited != Wave || State.CurrentWave != Wave + 1 || State.CurrentWave > Waves || State.LivingEnemyCount != PerWave ||
                Accounted != InitialHostiles + (Wave - 1) * PerWave || State.bWaitingForWave) { return Finish(TEXT("bad_wave")); }
            Wave = State.CurrentWave;
            UE_LOG(LogTemp, Display, TEXT("%s phase=wave wave=%d living=%d support=%d casualties=%d routed=%d"), Prefix,
                Wave, State.LivingEnemyCount, State.LivingAllyCount, State.EnemyCasualties, State.EnemyRoutedCount);
            Go(Phase, Wave == 2 ? TEXT("Wave2.png") : TEXT("Wave3.png"));
        }
        if (State.bWaitingForWave && Waited != Wave)
        {
            if (State.LivingEnemyCount || Accounted != InitialHostiles + (Wave - 1) * PerWave) { return Finish(TEXT("wave_not_clear")); }
            Waited = Wave;
            UE_LOG(LogTemp, Display, TEXT("%s phase=waiting wave=%d living=0"), Prefix, Wave);
        }
        if (State.bSecuringObjective)
        {
            if (Wave != Waves || Waited != Waves - 1 || Accounted != InitialHostiles + (Waves - 1) * PerWave || State.ObjectiveSecureProgress < Progress)
            {
                return Finish(TEXT("invalid_secure_progress"));
            }
            if (State.ObjectiveSecureProgress > 0)
            {
                if (Local.Size2D() > 650 || !Grounded(*Pawn.Get())) { return Finish(TEXT("off_apron")); }
                if (HoldAt < 0) { HoldAt = Now; }
                if (!Progress || FMath::FloorToInt(State.ObjectiveSecureProgress) > FMath::FloorToInt(Progress))
                {
                    UE_LOG(LogTemp, Display, TEXT("%s phase=hold wave=%d progress=%.2f distance_cm=%.1f"), Prefix,
                        Wave, State.ObjectiveSecureProgress, Local.Size2D());
                }
                Progress = State.ObjectiveSecureProgress;
                if (!bHoldFrame && Progress >= 3) { bHoldFrame = true; Go(EPhase::Fight, TEXT("Hold.png")); }
                if (bPass && Progress >= 8.f)
                {
                    Stop();
                    if (!bHoldFrame || !bKill || Now - HoldAt < 7.4) { return Finish(TEXT("pass_hold_unverified")); }
                    return Go(EPhase::Radio);
                }
            }
        }
        return Engage(State, Now, bDiagnostics);
    }

    bool AwaitingSignal(const FBHOpenWorldOperationState& State) const
    {
        return State.bHasSnapshot && State.OperationID == Order && State.bOperationActivated && State.bPassResupplied &&
            State.bSecuringObjective && !State.bWaitingForWave && !State.bReturningToStaging && State.LivingEnemyCount == 0 &&
            State.CurrentWave == Waves && State.ObjectiveSecureProgress >= 8.f &&
            State.EnemyCasualties + State.EnemyRoutedCount == InitialHostiles + (Waves - 1) * PerWave;
    }

    bool HeldPost(const UBHWarSubsystem& War) const
    {
        return PassDirector.IsValid() && PassDirector->IsAwaitingPassSignal() && Radio.IsValid() &&
            Radio->GetOwner() == PassDirector.Get() && War.GetCommittedOperationID() == Order && !War.IsCampaignResolved() &&
            !Pawn->IsMissionComplete() && AwaitingSignal(Pawn->GetOpenWorldOperationState());
    }

    bool RecoverAtPost(const UBHWarSubsystem& War, double Time)
    {
        auto* Health = Pawn->GetHealthComponent();
        const auto* Movement = Pawn->GetCharacterMovement();
        const auto* Injury = Pawn->GetInjuryComponent();
        if (!bRecovery || !HeldPost(War) || !IsValid(Health) || !IsValid(Movement) || !IsValid(Injury))
        {
            return Finish(TEXT("recovery_post_lost"));
        }
        if (Phase == EPhase::Lethal)
        {
            if (FVector::Dist2D(Pawn->GetActorLocation(), Center) > 650 || !Grounded(*Pawn.Get()) || !FreeControls())
            {
                return Finish(TEXT("not_at_held_post"));
            }
            const bool bDepleted = (Injury->GetFieldDressingCount() < 3 || Injury->GetMedkitCount() < 2) &&
                (!Health->IsFullHealth() || Injury->GetBodyArmorDurabilityPercentage() < 0.999f || Injury->GetHelmetDurabilityPercentage() < 0.999f);
            Health->ApplyDamage(Health->GetCurrentHealth() + 10.f, Pawn.Get());
            if (!Health->IsDead() || Pawn->InputEnabled() || Movement->MovementMode != MOVE_None ||
                !PC->IsMoveInputIgnored() || !PC->IsLookInputIgnored()) { return Finish(TEXT("death_state_missing")); }
            const auto* Overlay = Screen<UBHDeathWidget>();
            if (!Overlay || !Overlay->IsVisible()) { return Finish(TEXT("death_overlay_missing")); }
            UE_LOG(LogTemp, Display, TEXT("%s phase=dead operation=%s controls=0 depleted=%d overlay=1"), Prefix, *Order.ToString(), bDepleted);
            return Go(EPhase::Respawn, TEXT("Death.png"));
        }
        // Allow the normal death timer, floor update and checkpoint to finish without requesting a save.
        if (Time - Since < 10)
        {
            if (Health->IsDead() || Pawn->IsPlayerIncapacitated() || !Grounded(*Pawn.Get()) || !FreeControls()) { return true; }
            if (!AlignedAt) { AlignedAt = Time; }
            if (Time - AlignedAt < 1.25) { return true; }
        }
        return VerifyRadio(War);
    }

    bool VerifyReinsertion(const UBHSaveGame* Save) const
    {
        const auto* Health = Pawn->GetHealthComponent();
        const auto* Injury = Pawn->GetInjuryComponent();
        if (!IsValid(Health) || !IsValid(Injury)) { return false; }
        const FVector Local = Pawn->GetActorLocation() - Center;
        const FVector Disk = Save ? Save->PlayerTransform.GetLocation() - Center : FVector::ZeroVector;
        UE_LOG(LogTemp, Display, TEXT("%s phase=recovery_check live_health=%.2f saved_health=%.2f live_armor=%.2f saved_armor=%.2f live_dressings=%d saved_dressings=%d live_medkits=%d saved_medkits=%d live_distance_m=%.1f saved_distance_m=%.1f"),
            Prefix, Health->GetCurrentHealth(), Save ? Save->SavedHealth : -1.f, Injury->GetBodyArmorDurability(),
            Save ? Save->SavedBodyArmorDurability : -1.f, Injury->GetFieldDressingCount(), Save ? Save->SavedFieldDressingCount : -1,
            Injury->GetMedkitCount(), Save ? Save->SavedMedkitCount : -1, Local.Size2D() * 0.01, Disk.Size2D() * 0.01);
        return Save && Health->IsFullHealth() && !Health->IsDead() && !Pawn->IsPlayerIncapacitated() && !Injury->IsBleeding() &&
            !Injury->IsArmInjured() && !Injury->IsLegInjured() && !Save->bSavedBleeding && !Save->bSavedArmInjured && !Save->bSavedLegInjured &&
            Grounded(*Pawn.Get()) && FreeControls() && Local.Equals(Disk, 10) && FVector::Dist2D(Local, FVector(0, Approach, 0)) < 35 &&
            FMath::Abs(PC->GetControlRotation().GetNormalized().Yaw + 90) < 3 && FMath::Abs(Save->PlayerTransform.Rotator().Yaw + 90) < 3;
    }

    bool WalkToRadio(const UBHWarSubsystem& War)
    {
        if (!HeldPost(War) || !FreeControls() || !IsValid(Pawn->GetWeaponComponent())) { return Finish(TEXT("radio_walk_lost_post")); }
        const FVector Here = Pawn->GetActorLocation() - Center;
        if (!ObservePassFlank(Here, World->GetTimeSeconds())) { return false; }
        if (PassLeg < static_cast<int32>(UE_ARRAY_COUNT(PassLane)))
        {
            const FVector& Goal = PassLane[PassLeg];
            Walk(Goal.X, Goal.Y, false);
            return true;
        }
        Stop();
        if (!bPassedScreen || !bApproachFrame || Samples < 15 || Here.Size2D() > 425 ||
            IFileManager::Get().FileSize(*(Folder / TEXT("ReturnLane.png"))) <= 0 ||
            !Kit(TEXT("radio_walk"), *Original.Get(), false, false)) { return Finish(TEXT("radio_walk_unverified")); }
        UE_LOG(LogTemp, Display, TEXT("%s phase=radio_walk grounded=1 screen=1 samples=%d distance_cm=%.1f"), Prefix, Samples, Here.Size2D());
        return Go(EPhase::AimRadio);
    }

    bool VerifyRadio(const UBHWarSubsystem& War)
    {
        const bool bRecovered = Phase == EPhase::Respawn;
        const bool bWalk = bTransmit && FVector::Dist2D(Original->PlayerTransform.GetLocation(), Center) > 650;
        const TCHAR* Stage = bRecovered ? TEXT("recovered") : bRestoreRadio ? TEXT("radio_restored") : TEXT("radio");
        const auto* Save = UBHSaveSubsystem::ReadPrimaryForTest();
        if ((bRecovered || bWalk) && !VerifyReinsertion(Save)) { return Finish(TEXT("recovery_insertion_changed")); }
        const auto State = Pawn->GetOpenWorldOperationState();
        if (War.IsCampaignResolved() || Pawn->IsMissionComplete() || !Active(War, State) || !AwaitingSignal(State))
        {
            return Finish(TEXT("signal_state_lost"));
        }
        int32 Radios = 0;
        for (TActorIterator<ABHPassRadio> It(World.Get()); It; ++It) { Radio = *It; ++Radios; }
        if (Radios != 1 || !Grounded(*Pawn.Get())) { return Finish(TEXT("missing_radio_or_floor")); }
        PassDirector = Cast<ABHOpenWorldOperationDirector>(Radio->GetOwner());
        if (!PassDirector.IsValid() || !PassDirector->IsPassAssault() || !PassDirector->IsAwaitingPassSignal() ||
            !Radio->GetActorLocation().Equals(Center + FVector(0, -170, 82), 1.0) ||
            !Radio->GetClass()->ImplementsInterface(UBHInteractable::StaticClass()) ||
            !IBHInteractable::Execute_GetInteractionText(Radio.Get()).ToString().Contains(TEXT("Transmit")))
        {
            return Finish(TEXT("invalid_signal_panel"));
        }
        if (!Save || !AwaitingSignal(Save->OpenWorldOperationState)) { return Finish(TEXT("signal_not_saved")); }
        const auto& Disk = Save->OpenWorldOperationState;
        const auto Results = War.GetCampaignProgression();
        const auto* Balance = Save->WarSectorStates.FindByPredicate([this](const auto& S) { return S.SectorID == Source; });
        if (bRestoreRadio && (War.GetTurnNumber() != Original->WarTurnNumber || !Balance ||
            !FMath::IsNearlyEqual(Balance->Supply, PaidSupply, 0.001f))) { return Finish(TEXT("held_post_cost_changed")); }
        if (Save->WarCommittedOperationID != Order || Save->WarTurnNumber != War.GetTurnNumber() ||
            Save->bMissionComplete || Save->bCampaignEpilogueAcknowledged || !Active(War, Disk) ||
            Save->AssignedWarSupplySourceSectorID != Source || Disk.EnemySourceSectorID != EnemySource ||
            Disk.EnemyCasualties != State.EnemyCasualties || Disk.EnemyRoutedCount != State.EnemyRoutedCount ||
            Disk.LivingAllyCount != State.LivingAllyCount || Disk.FriendlySupportCasualties != State.FriendlySupportCasualties ||
            !Balance || !FMath::IsNearlyEqual(Balance->Supply, War.GetSectorState(Source).Supply, 0.001f) ||
            Results.CompletedOperations != 6 || Results.SuccessfulOperations != 6 || Results.CampaignMerit != Original->CampaignProgression.CampaignMerit ||
            !FBHOperationAfterActionRecord::StaticStruct()->CompareScriptStruct(&Results.LastAfterAction, &Original->CampaignProgression.LastAfterAction, 0) ||
            Save->SavedSmokeGrenadeCount != 0 || !Kit(Stage, *Save, false, false)) { return Finish(TEXT("radio_checkpoint_changed")); }
        Wave = State.CurrentWave;
        if (bRecovered || bWalk)
        {
            const auto* Overlay = Screen<UBHDeathWidget>();
            if (Overlay && Overlay->IsVisible()) { return Finish(TEXT("death_overlay_still_visible")); }
            Previous = Pawn->GetActorLocation() - Center;
            UE_LOG(LogTemp, Display, TEXT("%s phase=reinsertion stage=%s distance_m=%.1f grounded=1 controls=1 saved=1 health=%.2f overlay=0"),
                Prefix, Stage, Previous.Size2D() * 0.01, Save->SavedHealth);
        }
        UE_LOG(LogTemp, Display, TEXT("%s phase=%s operation=%s turn=%d merit=%d wave=%d living=0 support=%d casualties=%d routed=%d progress=%.2f ready=1 supply=%.2f"),
            Prefix, Stage, *Order.ToString(), War.GetTurnNumber(), Results.CampaignMerit, Wave, State.LivingAllyCount,
            State.EnemyCasualties, State.EnemyRoutedCount, State.ObjectiveSecureProgress, Balance->Supply);
        if (bRecovery) { return bRecovered ? Go(EPhase::End, TEXT("Recovered.png")) : Go(EPhase::Lethal, TEXT("RadioRestored.png")); }
        return bTransmit ? Go(bWalk ? EPhase::RadioWalk : EPhase::AimRadio, TEXT("RadioRestored.png")) : Go(EPhase::End, TEXT("Radio.png"));
    }

    bool TerminalOrdersUnchanged(const UBHWarSubsystem& War) const
    {
        const auto& Baseline = Original->CampaignProgression;
        const auto Victory = [](const auto& Event) { return Event.EventType == TEXT("CampaignVictory"); };
        const auto* Expected = Original->WarEventHistory.FindByPredicate(Victory);
        const auto Events = War.GetRecentWarEvents();
        const auto* Current = Events.FindByPredicate(Victory);
        return Expected && Current && FBHWarEventRecord::StaticStruct()->CompareScriptStruct(Expected, Current, 0) &&
            War.GetCampaignDifficulty().Preset == Original->CampaignDifficulty.Preset &&
            War.GetActiveTacticalOption() == Baseline.ActiveTacticalOption &&
            War.GetCampaignProgression().CampaignMerit == Baseline.CampaignMerit &&
            War.GetTurnNumber() == Original->WarTurnNumber && Liberated(War);
    }

    bool ReturnCampaign(const TCHAR* Stage, const UBHWarSubsystem& War, const UBHSaveGame& Save) const
    {
        const auto Results = War.GetCampaignProgression();
        const auto* ProgressionStruct = FBHCampaignProgressionState::StaticStruct();
        const auto Victory = [](const auto& Event) { return Event.EventType == TEXT("CampaignVictory"); };
        const auto* Expected = Original->WarEventHistory.FindByPredicate(Victory);
        const auto Events = Save.WarEventHistory.FilterByPredicate(Victory);
        if (!Save.bCampaignEpilogueAcknowledged || !Save.WarCommittedOperationID.IsNone() ||
            Save.WarTurnNumber != Original->WarTurnNumber || Save.CampaignDifficulty.Preset != Original->CampaignDifficulty.Preset ||
            !ProgressionStruct->CompareScriptStruct(&Original->CampaignProgression, &Results, 0) ||
            !ProgressionStruct->CompareScriptStruct(&Original->CampaignProgression, &Save.CampaignProgression, 0) ||
            !Expected || Events.Num() != 1 || !FBHWarEventRecord::StaticStruct()->CompareScriptStruct(Expected, &Events[0], 0) ||
            Save.WarSectorStates.Num() != 6 || Original->WarSectorStates.Num() != 6) { return false; }
        TSet<FName> Seen;
        for (const auto& Sector : War.GetSectorStates())
        {
            const auto Same = [&](const auto& Other) { return Sector.SectorID == Other.SectorID && Sector.Owner == Other.Owner &&
                FMath::IsNearlyEqual(Sector.Supply, Other.Supply, 0.001f); };
            if (Sector.SectorID.IsNone() || Seen.Contains(Sector.SectorID) || Sector.Owner != EBHWarFaction::Friendly ||
                !Save.WarSectorStates.ContainsByPredicate(Same) || !Original->WarSectorStates.ContainsByPredicate(Same)) { return false; }
            Seen.Add(Sector.SectorID);
            if (Stage)
            {
                UE_LOG(LogTemp, Display, TEXT("%s phase=sector stage=%s sector=%s owner=%d supply=%.2f"), Prefix, Stage,
                    *Sector.SectorID.ToString(), static_cast<int32>(Sector.Owner), Sector.Supply);
            }
        }
        return Seen.Num() == 6;
    }

    bool FreeControls() const
    {
        return !Screen<UBHWarMapWidget>() && !Pawn->IsWarMapOpen() && Pawn->InputEnabled() &&
            !PC->IsMoveInputIgnored() && !PC->IsLookInputIgnored();
    }

    bool ShelterScene(const TCHAR* Stage = nullptr) const
    {
        const ABHFirstLightShelter* Scene = nullptr;
        for (TActorIterator<ABHFirstLightShelter> It(World.Get()); It; ++It)
        {
            if (It->IsHidden()) { continue; }
            if (Scene || !Stage) { return false; }
            Scene = *It;
        }
        if (!Stage) { return true; }
        if (!Scene) { return false; }
        const auto* Sky = Scene->FindComponentByClass<USkyAtmosphereComponent>();
        const auto* Grade = Scene->FindComponentByClass<UPostProcessComponent>();
        const bool bSky = IsValid(Sky) && Sky->IsRegistered() && Sky->ShouldRender();
        const bool bPost = IsValid(Grade) && Grade->IsRegistered() && Grade->bEnabled && Grade->BlendWeight > 0;
        const auto* Movement = Pawn->GetCharacterMovement();
        const auto* Ground = IsValid(Movement) ? Cast<UStaticMeshComponent>(Movement->CurrentFloor.HitResult.GetComponent()) : nullptr;
        const auto* Surface = IsValid(Ground) ? Ground->GetMaterial(0) : nullptr;
        const bool bFloor = IsValid(Surface) && IsValid(Surface->GetMaterial()) && !Surface->GetMaterial()->IsDefaultMaterial() &&
            Ground->GetOwner() != Scene && Ground->ShouldRender() && Movement->CurrentFloor.IsWalkableFloor();
        TSet<FName> Seen;
        TInlineComponentArray<USkeletalMeshComponent*> Visuals(Scene);
        for (const auto* Mesh : Visuals)
        {
            if (!Mesh->ComponentHasTag(TEXT("BHStagedSurvivor"))) { continue; }
            FName MemberID;
            for (const auto& Member : Original->OperationSupportRoster)
            {
                if (!Mesh->ComponentHasTag(Member.MemberID)) { continue; }
                if (!MemberID.IsNone()) { return false; }
                MemberID = Member.MemberID;
            }
            const bool bVisible = Mesh->IsRegistered() && Mesh->ShouldRender() && Mesh->GetSkeletalMeshAsset();
            const bool bAnimated = Mesh->GetSingleNodeInstance() && Mesh->IsPlaying();
            if (MemberID.IsNone() || Seen.Contains(MemberID) || !bVisible || !bAnimated ||
                Mesh->GetCollisionEnabled() != ECollisionEnabled::NoCollision)
            {
                UE_LOG(LogTemp, Display, TEXT("%s phase=invalid_visual stage=%s id=%s visible=%d animated=%d collision=%d"), Prefix,
                    Stage, *MemberID.ToString(), bVisible, bAnimated, static_cast<int32>(Mesh->GetCollisionEnabled()));
                return false;
            }
            Seen.Add(MemberID);
        }
        UE_LOG(LogTemp, Display, TEXT("%s phase=shelter_scene stage=%s members=%d sky=%d floor=%d post=%d"), Prefix,
            Stage, Seen.Num(), bSky, bFloor, bPost);
        return bSky && bFloor && bPost && Seen.Num() == Original->OperationSupportRoster.Num();
    }

    bool AtShelter(const TCHAR* Stage, const UBHSaveGame& Save) const
    {
        if (!Shelter.IsValid()) { return false; }
        const auto* Movement = Pawn->GetCharacterMovement();
        const bool bGround = IsValid(Movement) && Movement->IsMovingOnGround() && Movement->CurrentFloor.IsWalkableFloor() &&
            IsValid(Movement->CurrentFloor.HitResult.GetActor()) && !Pawn->GetAttachParentActor();
        const FVector Location = Pawn->GetActorLocation(), Start = Shelter->GetActorLocation();
        const FVector Disk = Save.PlayerTransform.GetLocation();
        const double Distance = FVector::Dist2D(Location, Start);
        const double Yaw = PC->GetControlRotation().GetNormalized().Yaw;
        const bool bSaved = FVector::Dist2D(Disk, Start) <= 100 && FMath::Abs(Disk.Z - Start.Z) <= 75 &&
            FVector::Dist2D(Disk, Location) <= 10 && FMath::Abs(Save.PlayerTransform.Rotator().Yaw) <= 3;
        const bool bControls = FreeControls();
        UE_LOG(LogTemp, Display, TEXT("%s phase=shelter stage=%s grounded=%d saved=%d controls=%d distance_cm=%.1f yaw=%.1f"),
            Prefix, Stage, bGround, bSaved, bControls, Distance, Yaw);
        return bGround && bSaved && bControls && Distance <= 100 && FMath::Abs(Location.Z - Start.Z) <= 75 &&
            FMath::Abs(Yaw) <= 3 && FMath::Abs(Pawn->GetActorRotation().GetNormalized().Yaw) <= 3 && !OnSite(Location) &&
            ShelterScene(Stage);
    }

    bool VerifyEpilogue(const UBHWarSubsystem& War)
    {
        if (!TerminalOrdersUnchanged(War)) { return Finish(TEXT("terminal_orders_changed")); }
        if (!bFreeRoam)
        {
            for (const FKey& Button : {EKeys::F6, EKeys::F7})
            {
                const auto* Focused = Screen<UBHWarMapWidget>();
                if (!Focused || !Focused->IsVisible() || !Focused->HasKeyboardFocus() || !Pawn->IsWarMapOpen())
                {
                    return Finish(TEXT("terminal_map_unfocused"));
                }
                if (!MenuKey(Button)) { return false; }
                const bool bUnchanged = TerminalOrdersUnchanged(War);
                UE_LOG(LogTemp, Display, TEXT("%s phase=terminal_key key=%s preset=%d plan=%d merit=%d committed=%d unchanged=%d"), Prefix,
                    *Button.ToString(), static_cast<int32>(War.GetCampaignDifficulty().Preset), static_cast<int32>(War.GetActiveTacticalOption()),
                    War.GetCampaignProgression().CampaignMerit, War.HasCommittedOperation(), bUnchanged);
                if (!bUnchanged) { return Finish(TEXT("terminal_key_changed_orders")); }
            }
        }
        const auto* Save = UBHSaveSubsystem::ReadPrimaryForTest();
        const auto Results = War.GetCampaignProgression();
        const auto* MapWidget = Screen<UBHWarMapWidget>();
        const bool bHome = Phase == EPhase::Home;
        const TCHAR* Stage = bHome ? (bColdHome ? TEXT("cold_home") : TEXT("home")) : bFreeRoam ? TEXT("free_roam") : TEXT("epilogue");
        const bool bPresentation = bHome ? Save && AtShelter(Stage, *Save) : bFreeRoam
            ? FreeControls() && Grounded(*Pawn.Get()) && OnSite(Pawn->GetActorLocation())
            : MapWidget && MapWidget->IsVisible() && MapWidget->HasKeyboardFocus() && Pawn->IsWarMapOpen();
        if (!Save || !Save->bCampaignEpilogueAcknowledged || !Liberated(War) || !Pawn->IsCampaignEpilogueAcknowledged() ||
            (!bHome && (!FacingRadio(Stage, *Save) || !ShelterScene())) || !Save->WarCommittedOperationID.IsNone() ||
            (bFreeRoam && !ReturnCampaign(Stage, War, *Save)) ||
            Save->CampaignDifficulty.Preset != Original->CampaignDifficulty.Preset ||
            Save->CampaignProgression.ActiveTacticalOption != Original->CampaignProgression.ActiveTacticalOption ||
            Save->CampaignProgression.CampaignMerit != Original->CampaignProgression.CampaignMerit ||
            Pawn->IsMissionComplete() || Pawn->IsRuntimeWarOperation() || !Pawn->GetAssignedWarSectorID().IsNone() ||
            Screen<UBHMissionCompleteWidget>() || TActorIterator<ABHPassRadio>(World.Get()) || !bPresentation ||
            Results.CompletedOperations != 7 || Results.SuccessfulOperations != 7 || Results.LastAfterAction.OperationID != Order ||
            Results.CampaignMerit != Original->CampaignProgression.CampaignMerit || War.GetTurnNumber() != Original->WarTurnNumber ||
            !FBHOperationAfterActionRecord::StaticStruct()->CompareScriptStruct(&Results.LastAfterAction, &Original->CampaignProgression.LastAfterAction, 0) ||
            !Kit(Stage, *Save, false, false)) { return Finish(TEXT("epilogue_changed")); }
        UE_LOG(LogTemp, Display, TEXT("%s phase=%s operation=%s turn=%d completed=7 successful=7 merit=%d support=%d acknowledged=1 map=%d committed=0"),
            Prefix, Stage, *Order.ToString(), War.GetTurnNumber(), Results.CampaignMerit, Save->OperationSupportRoster.Num(), Pawn->IsWarMapOpen());
        if (bHome) { return bColdHome ? Go(EPhase::OpenReturn, TEXT("ColdHome.png")) : Go(EPhase::End, TEXT("Home.png")); }
        return bFreeRoam ? Go(EPhase::OpenReturn, TEXT("FreeRoam.png")) : Go(EPhase::End, TEXT("Epilogue.png"));
    }

    bool LoadPrimaryBytes(TArray<uint8>& Bytes) const
    {
        const FString File = TEXT("BrokenHorizon_Checkpoint_") + FPaths::GetCleanFilename(Folder) + TEXT(".sav");
        return FFileHelper::LoadFileToArray(Bytes, *(FPaths::ProjectSavedDir() / TEXT("SaveGames") / File)) && !Bytes.IsEmpty();
    }

    bool BlockShelter()
    {
        FActorSpawnParameters Spawn;
        Spawn.ObjectFlags |= RF_Transient;
        Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        Obstacle = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator, Spawn);
        if (!Obstacle.IsValid() || !Shelter.IsValid()) { return false; }
        auto* Box = NewObject<UBoxComponent>(Obstacle.Get(), NAME_None, RF_Transient);
        Obstacle->SetRootComponent(Box);
        Box->SetCanEverAffectNavigation(false);
        Box->SetMobility(EComponentMobility::Static);
        Box->SetWorldLocation(Shelter->GetActorLocation());
        Box->InitBoxExtent(FVector(550, 550, 250));
        Box->SetGenerateOverlapEvents(false);
        Box->SetCollisionObjectType(ECC_WorldStatic);
        Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Box->SetCollisionResponseToAllChannels(ECR_Ignore);
        Box->SetCollisionResponseToChannel(Pawn->GetCapsuleComponent()->GetCollisionObjectType(), ECR_Block);
        Box->RegisterComponent();
        return Box->IsRegistered() && Box->IsQueryCollisionEnabled();
    }

    bool CheckReturnKey(const UBHWarSubsystem& War)
    {
        const auto* MapWidget = Screen<UBHWarMapWidget>();
        if (!MapWidget || !MapWidget->IsVisible() || !MapWidget->HasKeyboardFocus() || !Pawn->IsWarMapOpen())
        {
            return Finish(TEXT("return_map_unfocused"));
        }
        if (Phase == EPhase::ReturnMap)
        {
            BeforeReturn = Pawn->GetActorTransform();
            if (!LoadPrimaryBytes(PrimaryBytes) || (!bColdHome && !BlockShelter())) { return Finish(TEXT("return_fixture_failed")); }
            return Go(EPhase::TryReturn, bColdHome ? TEXT("HomeMap.png") : TEXT("ReturnMap.png"));
        }
        if (Phase == EPhase::TryReturn) { return MenuKey(EKeys::R) && Go(EPhase::CheckReturn); }
        TArray<uint8> CurrentBytes;
        const bool bSameSave = LoadPrimaryBytes(CurrentBytes) && CurrentBytes == PrimaryBytes;
        const bool bSameLocation = Pawn->GetActorLocation().Equals(BeforeReturn.GetLocation(), 0.5) &&
            Pawn->GetActorRotation().Equals(BeforeReturn.Rotator(), 0.5) && OnSite(Pawn->GetActorLocation()) != bColdHome;
        if (!bSameSave || !bSameLocation || (!bColdHome && !ShelterScene()) || !TerminalOrdersUnchanged(War) ||
            !ReturnCampaign(nullptr, War, *Original.Get())) { return Finish(TEXT("invalid_return_changed_state")); }
        if (Phase == EPhase::CheckReturn || Phase == EPhase::CheckRefusal)
        {
            const TCHAR* Stage = bColdHome ? TEXT("ignored") : Phase == EPhase::CheckRefusal ? TEXT("failed") : TEXT("blocked");
            if (!Kit(Stage, *Original.Get(), false, false)) { return Finish(TEXT("invalid_return_changed_loadout")); }
            if (Phase == EPhase::CheckRefusal)
            {
                // A refused checkpoint must restore the pass trigger as well as the transform.
                TArray<AActor*> Sites;
                Pawn->GetOverlappingActors(Sites, ABHFirstLightPass::StaticClass());
                if (Sites.Num() != 1 || Sites[0]->IsHidden() || !Grounded(*Pawn.Get()))
                {
                    return Finish(TEXT("return_rollback_lost_site"));
                }
                UE_LOG(LogTemp, Display, TEXT("%s phase=return_failed map=1 same_location=1 same_save=1 overlap=1"), Prefix);
                return Go(EPhase::RetryReturn, TEXT("SaveRefused.png"));
            }
            UE_LOG(LogTemp, Display, TEXT("%s phase=return_%s map=1 same_location=1 same_save=1"), Prefix, Stage);
            if (bColdHome) { return MenuKey(EKeys::M) && Go(EPhase::CloseReview); }
            return Go(EPhase::RefuseSave, TEXT("Blocked.png"));
        }
        if (Phase == EPhase::RefuseSave)
        {
            if (!Obstacle.IsValid() || !Obstacle->Destroy()) { return Finish(TEXT("return_fixture_lost")); }
            Obstacle.Reset();
            auto* Save = Game->GetSubsystem<UBHSaveSubsystem>();
            auto* Root = Pawn->GetRootComponent();
            if (!IsValid(Save) || !IsValid(Root) || !Shelter.IsValid()) { return Finish(TEXT("return_save_unavailable")); }
            // Observe actual travel so a second collision rejection cannot count as a rollback.
            bool bReachedShelter = false;
            const FVector Start = Shelter->GetActorLocation();
            const FDelegateHandle Watch = Root->TransformUpdated.AddLambda(
                [Start, &bReachedShelter](USceneComponent* Component, EUpdateTransformFlags, ETeleportType)
                {
                    const FVector Delta = Component->GetComponentLocation() - Start;
                    bReachedShelter |= Delta.Size2D() <= 100 && FMath::Abs(Delta.Z) <= 75;
                });
            // Only this synchronous R press and release run with writes disabled.
            const bool bHandled = BHSaveTest::WithCheckpointWritesProtected(*Save, [this]() { return MenuKey(EKeys::R); });
            Root->TransformUpdated.Remove(Watch);
            if (!bHandled) { return false; }
            return bReachedShelter ? Go(EPhase::CheckRefusal) : Finish(TEXT("checkpoint_refusal_not_exercised"));
        }
        return MenuKey(EKeys::R) && Go(EPhase::Home);
    }

    bool Poll(float)
    {
        const double Time = FPlatformTime::Seconds();
        if (Time >= Deadline || !Game.IsValid() || !FSlateApplication::IsInitialized()) { return Finish(TEXT("timeout_or_game_lost")); }
        const auto* War = Game->GetSubsystem<UBHWarSubsystem>();
        auto* Current = Game->GetWorld();
        if (!IsValid(War)) { return Finish(TEXT("no_campaign")); }
        if (Phase == EPhase::Boot)
        {
            if (!FirstLight(Current) || !Current->HasBegunPlay()) { return true; }
            Original.Reset(UBHSaveSubsystem::ReadPrimaryForTest());
            if (!Original.IsValid()) { return Finish(TEXT("no_primary")); }
            const bool bActive = bResume || bRestoreRadio;
            const bool bTerminal = bReview || bFreeRoam;
            Order = bActive ? War->GetCommittedOperationID() : War->GetCampaignProgression().LastAfterAction.OperationID;
            const auto& Disk = Original->OpenWorldOperationState;
            if (Order.IsNone() || War->HasCommittedOperation() != bActive || Original->WarTurnNumber != War->GetTurnNumber() ||
                Original->CampaignProgression.CompletedOperations != PriorWins + (bTerminal ? 1 : 0) ||
                (!bTerminal && !bRestoreRadio && Original->OperationSupportRoster.Num() != 2) ||
                (bActive && (Original->WarCommittedOperationID != Order || !Serviced(Disk))))
            {
                return Finish(TEXT("wrong_campaign"));
            }
            if (bPass)
            {
                if (War->IsCampaignResolved() != bTerminal || Original->bCampaignEpilogueAcknowledged != bFreeRoam ||
                    Original->CampaignProgression.SuccessfulOperations != Original->CampaignProgression.CompletedOperations)
                {
                    return Finish(TEXT("wrong_pass_outcome"));
                }
                if (bActive)
                {
                    Source = War->GetCommittedOperationSupplySourceSectorID();
                    EnemySource = War->GetCommittedOperationEnemySourceSectorID();
                    const auto* Balance = Original->WarSectorStates.FindByPredicate([this](const auto& S) { return S.SectorID == Source; });
                    if (!Balance || Source.IsNone() || !ReadPassPackage(Disk) || AwaitingSignal(Disk) != bRestoreRadio ||
                        Original->SchemaVersion < 66 || Disk.EnemySourceSectorID != EnemySource ||
                        Original->AssignedWarSupplySourceSectorID != Source) { return Finish(TEXT("wrong_pass_checkpoint")); }
                    PaidSupply = Balance->Supply;
                }
            }
            return Load(bFreeRoam ? EPhase::FreeRoam : bRestoreRadio ? EPhase::Radio : bResume ? EPhase::Inspect : EPhase::Report);
        }
        if (Phase == EPhase::Load)
        {
            if (Time - Since > 35) { return Finish(TEXT("load_timeout")); }
            if (!IsValid(Current) || Current == World.Get() || !Current->HasBegunPlay()) { return true; }
            if (!FirstLight(Current) || Current->GetGameInstance() != Game.Get()) { return Finish(TEXT("wrong_world")); }
            auto* Controller = Current->GetFirstPlayerController();
            auto* Character = IsValid(Controller) ? Cast<ABHCharacter>(Controller->GetPawn()) : nullptr;
            if (!IsValid(Character) || !Controller->IsLocalController()) { return true; }
            if (bFreeRoam ? !Character->IsCampaignEpilogueAcknowledged() : (!Character->IsRuntimeWarOperation() ||
                (AfterLoad == EPhase::Report ? !Character->IsMissionComplete() : !Character->GetOpenWorldOperationState().bOperationActivated)))
            {
                return true;
            }
            World = Current;
            Pawn = Character;
            PC = Controller;
            if (bFreeRoam)
            {
                for (TActorIterator<APlayerStart> It(Current); It; ++It)
                {
                    if (!It->GetActorLocation().Equals(FVector(0, 0, 120), 5)) { continue; }
                    if (Shelter.IsValid()) { return Finish(TEXT("ambiguous_shelter")); }
                    Shelter = *It;
                }
                if (!Shelter.IsValid()) { return Finish(TEXT("missing_shelter")); }
                if (bColdHome) { return Go(EPhase::Home); }
            }
            return Go(AfterLoad);
        }
        if (!Current || Current != World.Get() || !PC.IsValid() || !Pawn.IsValid() || PC->GetPawn() != Pawn.Get() ||
            !Current->GetGameViewport() || !Current->GetGameViewport()->Viewport) { return Finish(TEXT("pawn_lost")); }
        if (Tap.IsValid()) { Input(Tap, false); Tap = FKey(); }
        if (!Shot.IsEmpty())
        {
            if (FScreenshotRequest::IsScreenshotRequested() || IFileManager::Get().FileSize(*Shot) <= 0) { return true; }
            Shot.Reset();
        }
        switch (Phase)
        {
        case EPhase::Report: return Time - Since < 0.5 || Report(*War);
        case EPhase::Continue: return MenuKey() && Go(bPass && bReview ? EPhase::Epilogue : EPhase::Orders);
        case EPhase::Orders:
        case EPhase::Select:
        case EPhase::Deploy:
        case EPhase::Confirm: return Time - Since < 0.4 || Map(*War);
        case EPhase::Inspect: return Time - Since < 0.5 || Inspect(*War);
        case EPhase::Reload: bReloaded = true; return Load(EPhase::Inspect);
        case EPhase::Aim: return Time - Since < 5 ? Aim() : Finish(TEXT("station_blocked"));
        case EPhase::Interact: Press(EKeys::F); bServiced = true; return Go(EPhase::Inspect);
        case EPhase::Nav:
        case EPhase::Flank:
        case EPhase::Fight: return Field(*War);
        case EPhase::Radio: return Time - Since < (bRestoreRadio ? 0.6 : 1.25) || VerifyRadio(*War);
        case EPhase::Lethal:
        case EPhase::Respawn: return RecoverAtPost(*War, Time);
        case EPhase::RadioWalk: return WalkToRadio(*War);
        case EPhase::AimRadio: return Time - Since < 7 ? Aim(true) : Finish(TEXT("radio_blocked"));
        case EPhase::Transmit: Press(EKeys::F); return Go(EPhase::Victory);
        case EPhase::Victory:
            if (Time - Since > 5) { return Finish(TEXT("transmission_unconfirmed")); }
            return Time - Since < 0.6 || !Pawn->IsMissionComplete() || Report(*War);
        case EPhase::Epilogue:
        case EPhase::Home:
        case EPhase::FreeRoam: return Time - Since < 0.8 || VerifyEpilogue(*War);
        case EPhase::OpenReturn: Press(EKeys::M); return Go(EPhase::ReturnMap);
        case EPhase::ReturnMap:
        case EPhase::TryReturn:
        case EPhase::CheckReturn:
        case EPhase::RefuseSave:
        case EPhase::CheckRefusal:
        case EPhase::RetryReturn: return Time - Since < 0.4 || CheckReturnKey(*War);
        case EPhase::CloseReview:
            if (Time - Since < 0.4) { return true; }
            if (!FreeControls() || !TerminalOrdersUnchanged(*War) || !Pawn->GetActorTransform().Equals(BeforeReturn, 0.5))
            {
                return Finish(TEXT("shelter_map_not_closed"));
            }
            Previous = Pawn->GetActorLocation();
            Hold(EKeys::W, bMoving, true);
            return Go(EPhase::HomeWalk);
        case EPhase::HomeWalk:
        case EPhase::WalkStopped:
        {
            const auto* Movement = Pawn->GetCharacterMovement();
            const FVector Location = Pawn->GetActorLocation();
            const FVector Delta = Location - BeforeReturn.GetLocation();
            if (!FreeControls() || !IsValid(Movement) || !Movement->IsMovingOnGround() || !Movement->CurrentFloor.IsWalkableFloor() ||
                Pawn->GetAttachParentActor() || FVector::Dist2D(Previous, Location) > 60 || FMath::Abs(Delta.Y) > 20 || Time - Since > 3)
            {
                Hold(EKeys::W, bMoving, false);
                return Finish(TEXT("shelter_walk_interrupted"));
            }
            Previous = Location;
            if (Phase == EPhase::HomeWalk)
            {
                if (Delta.X < 100) { return true; }
                Hold(EKeys::W, bMoving, false);
                return Go(EPhase::WalkStopped);
            }
            if (Time - Since < 0.25 || Pawn->GetVelocity().Size2D() > 5) { return true; }
            TArray<uint8> CurrentBytes;
            if (Delta.X < 100 || Delta.X > 175 || !LoadPrimaryBytes(CurrentBytes) || CurrentBytes != PrimaryBytes ||
                !TerminalOrdersUnchanged(*War) || !Kit(TEXT("walk"), *Original.Get(), false, false))
            {
                return Finish(TEXT("shelter_walk_changed_state"));
            }
            UE_LOG(LogTemp, Display, TEXT("%s phase=walk grounded=1 same_save=1 distance_cm=%.1f"), Prefix, Delta.X);
            return Go(EPhase::End, TEXT("Walk.png"));
        }
        case EPhase::End:
            if (bPass)
            {
                return Finish(bRecovery ? TEXT("north_pass_recovered") : bResume ? TEXT("north_pass_radio_ready") : bTransmit ? TEXT("north_pass_victory") :
                    bReview ? TEXT("north_pass_acknowledged") : bColdHome ? TEXT("north_pass_home_restored") :
                    bFreeRoam ? TEXT("north_pass_home") : TEXT("north_pass_refit"), true);
            }
            return Finish(bResume ? TEXT("eastern_depot_secured") : bReview ? TEXT("eastern_depot_restored") : TEXT("eastern_depot_refit"), true);
        default: return Finish(TEXT("invalid_phase"));
        }
    }
};

void StartFirstLightAssaultProbe(UWorld* World, bool bPass)
{
    const auto Probe = MakeShared<FFirstLightAssaultProbe>(bPass);
    if (!Probe->Isolated(World))
    {
        UE_LOG(LogTemp, Error, TEXT("%s result=failure detail=unsafe_fixture"), Probe->Prefix);
        return;
    }
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda(
        [Probe](float DeltaTime) { return Probe->Poll(DeltaTime); }), 0.035f);
}

FAutoConsoleCommandWithWorld GDepotSmokeProbe(TEXT("BH.TestEasternDepot"),
    TEXT("Exercise the fifth First Light operation using an isolated offscreen save."),
    FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World) { StartFirstLightAssaultProbe(World, false); }));
FAutoConsoleCommandWithWorld GPassSmokeProbe(TEXT("BH.TestNorthPass"),
    TEXT("Exercise the final First Light assault and epilogue using an isolated offscreen save."),
    FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World) { StartFirstLightAssaultProbe(World, true); }));
}
#endif
