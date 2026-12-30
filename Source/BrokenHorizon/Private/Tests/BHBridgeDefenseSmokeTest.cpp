#if WITH_DEV_AUTOMATION_TESTS

#include "BHCharacter.h"
#include "BHEnemySoldier.h"
#include "BHFirstLightBridge.h"
#include "BHHealthComponent.h"
#include "BHHitMarkerWidget.h"
#include "BHInjuryComponent.h"
#include "BHInteractable.h"
#include "BHMissionCompleteWidget.h"
#include "BHMissionData.h"
#include "BHOpenWorldOperationDirector.h"
#include "BHRifle.h"
#include "BHSaveSubsystem.h"
#include "BHSectorResupplyStation.h"
#include "BHSaveGame.h"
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
#include "UObject/StrongObjectPtr.h"

namespace
{
struct FBridgeDefenseProbe
{
    enum class EStep { Boot, Loading, Report, Continue, Orders, Deploy, Confirm, Prepare, Reload, Paid,
        Aim, Interact, Refit, Resume, Combat, Skip, End };
    EStep Step = EStep::Boot;
    EStep Destination = EStep::Report;
    const bool bResume = FParse::Param(FCommandLine::Get(), TEXT("BHBridgeDefenseResume"));
    const bool bColdReport = FParse::Param(FCommandLine::Get(), TEXT("BHBridgeDefenseReport"));
    const bool bSkip = FParse::Param(FCommandLine::Get(), TEXT("BHBridgeDefenseSkipRefit"));
    const double Deadline = FPlatformTime::Seconds() + (bResume ? 190.0 : 100.0);
    const FName Sector = TEXT("SouthBridge"), Source = TEXT("KoronaCrossroads");
    const FVector WestBank = FVector(-4700, -1800, 0);
    FString UserDir, Image, StationName;
    FName Operation, EnemySource;
    TWeakObjectPtr<UGameInstance> Game;
    TWeakObjectPtr<UWorld> World;
    TWeakObjectPtr<ABHCharacter> Player;
    TWeakObjectPtr<APlayerController> Controller;
    TWeakObjectPtr<ABHSectorResupplyStation> Station;
    TWeakObjectPtr<ABHEnemySoldier> Target;
    TWeakObjectPtr<UBHHitMarkerWidget> Marker;
    FBHCampaignProgressionState Original;
    TStrongObjectPtr<UBHSaveGame> Initial;
    TStrongObjectPtr<UBHSaveGame> Unserviced;
    double ExpectedWaveAt = 0.0;
    bool bVerifiedUnused = false;
    TArray<FBHFieldSquadMemberState> Roster;
    int32 Turn = 0, Wave = 0, Waited = 0, Needy = 0, PreviousAmmo = 0, Misses = 0;
    float SupplyCost = 0.f, SavedTime = 0.f, Progress = 0.f, PreviousHealth = 0.f;
    double Since = 0.0, Aligned = 0.0, HoldAt = -1.0, LastAction = -5.0, NextLog = 0.0, ShiftUntil = 0.0;
    bool bFiring = false, bForward = false, bOrdered = false, bKill = false, bHoldShot = false;
    FKey Action;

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
        if ((bResume && bColdReport) || (bSkip && (bResume || bColdReport)) ||
            !IsFirstLight(InWorld) || !FParse::Param(Args, TEXT("game")) || !FParse::Param(Args, TEXT("unattended")) ||
            !FParse::Param(Args, TEXT("RenderOffscreen")) || FParse::Param(Args, TEXT("NullRHI")) ||
            !FParse::Value(Args, TEXT("UserDir="), UserDir) || FPaths::IsRelative(UserDir) ||
            !FParse::Value(Args, TEXT("BHTestSaveSlotSuffix="), Suffix) || !Suffix.StartsWith(TEXT("Defense_")) ||
            !FGuid::ParseExact(Suffix.RightChop(8), EGuidFormats::Digits, Run) || !Run.IsValid()) { return false; }
        const TCHAR* Cursor = Args;
        while (FParse::Token(Cursor, Token, false))
        {
            if ((Token.StartsWith(TEXT("-BH")) || Token.StartsWith(TEXT("/BH")) || Token.StartsWith(TEXT("BH"))) &&
                Token != TEXT("-BHTestSaveSlotSuffix=") + Suffix && Token != TEXT("-BHBridgeDefenseResume") &&
                Token != TEXT("-BHBridgeDefenseReport") && Token != TEXT("-BHBridgeDefenseSkipRefit")) { return false; }
        }
        FPaths::NormalizeDirectoryName(UserDir);
        const FString Expected = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectDir(), TEXT("Saved/TestUsers"), Suffix));
        if (!FPaths::IsSamePath(UserDir, Expected) ||
            !FPaths::IsUnderDirectory(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()), Expected)) { return false; }
        for (const TCHAR* File : {TEXT("Third.png"), TEXT("Orders.png"), TEXT("Prepare.png"), TEXT("Paid.png"),
            TEXT("Station.png"), TEXT("Refit.png"), TEXT("Resume.png"), TEXT("Wave1.png"), TEXT("Wave2.png"),
            TEXT("Wave3.png"), TEXT("Hold.png"), TEXT("Report.png"), TEXT("ColdReport.png"), TEXT("NextOrders.png"), TEXT("Skip.png")})
        {
            if (FPaths::FileExists(UserDir / File)) { return false; }
        }
        World = InWorld;
        Game = InWorld->GetGameInstance();
        return Game.IsValid();
    }

    bool Finish(bool bSuccess, const TCHAR* Detail) const
    {
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_BRIDGE_DEFENSE result=%s detail=%s operation=%s step=%d wave=%d"),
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

    UBHSaveGame* ReadPrimary() const
    {
        return UBHSaveSubsystem::ReadPrimaryForTest();
    }

    bool Travel(EStep Next)
    {
        auto* Save = Game->GetSubsystem<UBHSaveSubsystem>();
        Destination = Next;
        Step = EStep::Loading;
        Since = FPlatformTime::Seconds();
        return (IsValid(Save) && Save->HasValidSaveGame() && Save->LoadProgress()) || Finish(false, TEXT("load_failed"));
    }

    bool Frame(const TCHAR* File, EStep Next)
    {
        Image = File;
        Capture(File);
        Since = FPlatformTime::Seconds();
        Step = Next;
        return true;
    }

    bool Enter() const
    {
        const FKeyEvent Key(EKeys::Enter, FModifierKeysState(), 0u, false, 13, 13);
        const bool bHandled = FSlateApplication::Get().ProcessKeyDownEvent(Key);
        FSlateApplication::Get().ProcessKeyUpEvent(Key);
        return bHandled || Finish(false, TEXT("enter_unhandled"));
    }

    static bool SameMember(const FBHFieldSquadMemberState& A, const FBHFieldSquadMemberState& B)
    {
        return A.MemberID == B.MemberID && A.Archetype == B.Archetype && FMath::IsNearlyEqual(A.Health, B.Health) &&
            A.MagazineAmmo == B.MagazineAmmo && A.ReserveAmmo == B.ReserveAmmo && A.FragGrenades == B.FragGrenades &&
            A.bIncapacitated == B.bIncapacitated;
    }

    // Cross-check the live HUD resources against the primary checkpoint, never a backup or another profile.
    bool PlayerKit(const TCHAR* Stage, const UBHSaveGame* Disk, bool bFull, bool bAllowDamage) const
    {
        const auto* Weapon = Player->GetWeaponComponent();
        const auto* Injury = Player->GetInjuryComponent();
        const auto* Health = Player->GetHealthComponent();
        if (!Disk || !IsValid(Weapon) || !IsValid(Injury) || !IsValid(Health) || Health->IsDead()) { return false; }
        const bool bKey = Player->HasKeycard(TEXT("RedKeycard")) &&
            Player->GetCollectedKeycardPersistenceIDs().Contains(FName(TEXT("FirstLightRedKeycard")));
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_BRIDGE_DEFENSE phase=inventory stage=%s health=%.2f armor=%.2f magazine=%d reserve=%d dressings=%d medkits=%d frag=%d smoke=%d charges=%d keycard=%d"),
            Stage, Health->GetCurrentHealth(), Injury->GetBodyArmorDurability(), Weapon->GetMagazineAmmo(), Weapon->GetReserveAmmo(),
            Injury->GetFieldDressingCount(), Injury->GetMedkitCount(), Player->GetFragGrenadeCount(), Player->GetSmokeGrenadeCount(),
            Player->GetEngineeringChargeCount(), bKey);
        const auto Condition = [bAllowDamage](float Current, float Saved)
        {
            return FMath::IsNearlyEqual(Current, Saved, 0.01f) || (bAllowDamage && Current < Saved);
        };
        const auto Match = [&](const UBHSaveGame& Saved)
        {
            return Condition(Health->GetCurrentHealth(), Saved.SavedHealth) &&
                Condition(Injury->GetBodyArmorDurability(), Saved.SavedBodyArmorDurability) &&
                Condition(Injury->GetHelmetDurability(), Saved.SavedHelmetDurability) &&
                Weapon->GetMagazineAmmo() == Saved.SavedMagazineAmmo && Weapon->GetReserveAmmo() == Saved.SavedReserveAmmo &&
                Injury->GetMedkitCount() == Saved.SavedMedkitCount && Injury->GetFieldDressingCount() == Saved.SavedFieldDressingCount &&
                Player->GetFragGrenadeCount() == Saved.SavedFragGrenadeCount && Player->GetSmokeGrenadeCount() == Saved.SavedSmokeGrenadeCount &&
                Player->GetEngineeringChargeCount() == Saved.SavedEngineeringChargeCount;
        };
        bool bValid = bKey && Match(*Disk) && !Player->GetLivingFieldSquadCount() && Player->GetFieldSquadMemberStates().IsEmpty();
        if (!bResume && !bFull) { bValid &= Match(*Initial); }
        if (bFull)
        {
            bValid &= Injury->GetHelmetDurabilityPercentage() > 0.999f && Injury->GetBodyArmorDurabilityPercentage() > 0.999f;
            if (!bResume)
            {
                bValid &= Weapon->GetReserveAmmo() == FMath::Min(Weapon->GetMaxReserveAmmo(), Initial->SavedReserveAmmo + 90) &&
                    Weapon->GetMagazineAmmo() == Initial->SavedMagazineAmmo && FMath::IsNearlyEqual(Health->GetCurrentHealth(), Initial->SavedHealth, 0.01f) &&
                    Injury->GetMedkitCount() == FMath::Max(2, Initial->SavedMedkitCount) &&
                    Injury->GetFieldDressingCount() == FMath::Max(3, Initial->SavedFieldDressingCount) &&
                    Player->GetFragGrenadeCount() == FMath::Max(2, Initial->SavedFragGrenadeCount) &&
                    Player->GetSmokeGrenadeCount() == FMath::Max(1, Initial->SavedSmokeGrenadeCount) &&
                    Player->GetEngineeringChargeCount() == FMath::Max(2, Initial->SavedEngineeringChargeCount);
            }
        }
        return bValid;
    }

    bool Loadout(const TCHAR* Stage, const UBHSaveGame* Disk, bool bLive, bool bFull)
    {
        if (!Disk) { return false; }
        bool bValid = PlayerKit(Stage, Disk, bFull, false);
        const auto Members = Player->GetOperationSupportRoster();
        bValid &= Members.Num() == Disk->OperationSupportRoster.Num() && (!bLive || Members.Num() == 2);
        TSet<FName> Seen;
        for (const auto& M : Members)
        {
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_BRIDGE_DEFENSE phase=survivor stage=%s actor=%s health=%.2f magazine=%d reserve=%d grenades=%d archetype=%d"),
                Stage, *M.MemberID.ToString(), M.Health, M.MagazineAmmo, M.ReserveAmmo, M.FragGrenades, static_cast<int32>(M.Archetype));
            bValid &= !M.MemberID.IsNone() && !Seen.Contains(M.MemberID) && !M.bIncapacitated && M.Health > 0.f &&
                Disk->OperationSupportRoster.ContainsByPredicate([&](const auto& Other) { return SameMember(M, Other); });
            Seen.Add(M.MemberID);
        }
        if (bLive)
        {
            for (const auto& Veteran : Roster)
            {
                bValid &= Members.ContainsByPredicate([&](const auto& M) { return bFull ?
                    M.MemberID == Veteran.MemberID && M.Archetype == Veteran.Archetype : SameMember(M, Veteran); });
            }
            int32 Allies = 0;
            for (TActorIterator<ABHEnemySoldier> It(World.Get()); It; ++It)
            {
                if (It->IsDead() || It->GetCombatFaction() != EBHCombatFaction::Friendly) { continue; }
                ++Allies;
                const auto* Move = It->GetCharacterMovement();
                bValid &= Seen.Remove(It->GetFieldOperativeID()) == 1 && !It->IsIncapacitated() && IsValid(Move) &&
                    Move->IsMovingOnGround() && Move->CurrentFloor.IsWalkableFloor() && FVector::Dist2D(It->GetActorLocation(), WestBank) < 1600;
                if (bFull) { bValid &= !It->NeedsCombatService(); }
            }
            bValid &= Allies == 2 && Seen.IsEmpty();
        }
        if (!bResume || bLive) { Roster = Members; }
        return bValid;
    }

    bool Report(const UBHWarSubsystem* War)
    {
        const bool bThird = !bResume && !bColdReport;
        const TCHAR* Stage = bThird ? TEXT("third") : bResume ? TEXT("report") : TEXT("cold_report");
        const auto* Disk = ReadPrimary();
        const auto Campaign = War->GetCampaignProgression();
        const auto& Last = Campaign.LastAfterAction;
        const int32 Completed = bThird ? 3 : 4;
        TArray<UUserWidget*> Widgets;
        UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World.Get(), Widgets, UBHMissionCompleteWidget::StaticClass(), true);
        const auto* Body = Widgets.Num() == 1 && Widgets[0]->IsVisible() && Widgets[0]->GetOwningPlayer() == Controller.Get()
            ? Cast<UTextBlock>(Widgets[0]->GetWidgetFromName(TEXT("MissionCompleteText"))) : nullptr;
        const FString Message = Player->GetMissionCompleteMessage().ToString();
        const auto Returned = Player->GetOperationSupportRoster();
        bool bValid = Loadout(Stage, Disk, false, false) && IsValid(Body) && Body->IsVisible() && Body->GetText().ToString() == Message &&
            Disk->OperationDebrief.ToString() == Message && !Disk->bOperationDebriefAcknowledged && Disk->WarTurnNumber == War->GetTurnNumber() &&
            Message.Contains(bThird ? TEXT("SOUTH BRIDGE SECURED // WEST BANK HELD") : TEXT("SOUTH BRIDGE HELD // COUNTERATTACK REPELLED")) &&
            Message.Contains(FString::Printf(TEXT("NEXT DEPLOYMENT // RETURNING SUPPORT %d"), Returned.Num())) &&
            Player->IsMissionComplete() && !Player->IsMissionFailed() && !Player->IsOperationDebriefAcknowledged() &&
            !War->HasCommittedOperation() && Last.OperationID == Operation && Last.SectorID == Sector && Last.bSucceeded &&
            Last.OperationType == (bThird ? EBHWarPriorityType::Attack : EBHWarPriorityType::Defend) && Last.TotalScore > 0 &&
            Campaign.CompletedOperations == Completed && Campaign.SuccessfulOperations == Completed &&
            Campaign.CampaignMerit == Original.CampaignMerit + (bResume ? Last.TotalScore : 0) &&
            War->GetTurnNumber() == Turn + (bResume ? 1 : 0) && War->GetSectorState(Sector).Owner == EBHWarFaction::Friendly &&
            Returned.Num() + Last.FriendlyCasualties == 2 && (!bThird || !Returned.IsEmpty()) &&
            Last.EnemyCasualties + Last.EnemyRouted == (bThird ? 8 : 9) &&
            FBHOperationAfterActionRecord::StaticStruct()->CompareScriptStruct(&Disk->CampaignProgression.LastAfterAction, &Last, 0);
        if (bResume)
        {
            for (const auto& M : Returned)
            {
                bValid &= Roster.ContainsByPredicate([&](const auto& Before) { return Before.MemberID == M.MemberID && Before.Archetype == M.Archetype; });
            }
        }
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_BRIDGE_DEFENSE phase=%s operation=%s turn=%d completed=%d successful=%d merit=%d score=%d support=%d friendly_losses=%d casualties=%d routed=%d success=%d southbridge=%.2f korona=%.2f"),
            Stage, *Last.OperationID.ToString(), War->GetTurnNumber(), Campaign.CompletedOperations, Campaign.SuccessfulOperations,
            Campaign.CampaignMerit, Last.TotalScore, Returned.Num(), Last.FriendlyCasualties, Last.EnemyCasualties, Last.EnemyRouted, bValid,
            War->GetSectorState(Sector).Supply, War->GetSectorState(Source).Supply);
        if (!bValid) { return Finish(false, TEXT("report_mismatch")); }
        return Frame(bThird ? TEXT("Third.png") : bResume ? TEXT("Report.png") : TEXT("ColdReport.png"), bResume ? EStep::End : EStep::Continue);
    }

    bool FocusedMap() const
    {
        TArray<UUserWidget*> Maps;
        UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World.Get(), Maps, UBHWarMapWidget::StaticClass(), true);
        return Maps.Num() == 1 && Maps[0]->GetOwningPlayer() == Controller.Get() && Maps[0]->HasKeyboardFocus() &&
            Maps[0]->IsVisible() && Player->IsWarMapOpen() && Controller->IsMoveInputIgnored() && Controller->IsLookInputIgnored();
    }

    bool Orders(const UBHWarSubsystem* War)
    {
        const auto Priority = War->GetPrioritySectorID();
        const auto Type = War->GetPriorityType();
        const auto From = War->GetOperationSupplySource(Priority, Type);
        const float Cost = War->GetOperationSupplyCost(Priority, Type);
        const float Supply = War->GetSectorState(From).Supply;
        const TCHAR* Stage = bColdReport ? TEXT("next_orders") : TEXT("orders");
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_BRIDGE_DEFENSE phase=%s sector=%s type=%d source=%s cost=%.2f supply=%.2f turn=%d support=%d"),
            Stage, *Priority.ToString(), static_cast<int32>(Type), *From.ToString(), Cost, Supply, War->GetTurnNumber(), Roster.Num());
        if (!FocusedMap() || !Player->IsOperationDebriefAcknowledged() || Player->IsMissionComplete() || War->HasCommittedOperation() ||
            War->GetTurnNumber() != Turn || War->GetCampaignProgression().CampaignMerit != Original.CampaignMerit ||
            !Loadout(Stage, Initial.Get(), false, false)) { return Finish(false, TEXT("orders_changed")); }
        if (bColdReport) { return Frame(TEXT("NextOrders.png"), EStep::End); }
        EnemySource = War->GetOperationEnemySource(Priority, Type);
        if (Priority != Sector || Type != EBHWarPriorityType::Defend || From != Source || EnemySource.IsNone() ||
            !FMath::IsNearlyEqual(Cost, 10.f) || !FMath::IsNearlyEqual(Supply, 59.5f) || !War->CanFundOperation(Priority, Type))
        {
            return Finish(false, TEXT("unexpected_priority"));
        }
        return Frame(TEXT("Orders.png"), EStep::Deploy);
    }

    bool OrderActive(const UBHWarSubsystem* War, const FBHOpenWorldOperationState& State) const
    {
        return !Operation.IsNone() && Operation != Original.LastAfterAction.OperationID && War->GetCommittedOperationID() == Operation &&
            War->GetCommittedOperationSectorID() == Sector && War->GetCommittedOperationType() == EBHWarPriorityType::Defend &&
            War->GetCommittedOperationSupplySourceSectorID() == Source && War->GetCommittedOperationEnemySourceSectorID() == EnemySource &&
            State.bHasSnapshot && State.bOperationActivated && State.bDefendingCapturedBridge && State.OperationID == Operation &&
            State.OperationVariationIndex == 1 && State.OperationCenter.Equals(WestBank + FVector(0, 0, 40), 1.0) &&
            State.EnemySourceSectorID == EnemySource && State.DefenseWaveCount == 3 && State.DefenseEnemiesPerWave == 3 &&
            Player->IsRuntimeWarOperation() && Player->GetAssignedWarSectorID() == Sector &&
            Player->GetAssignedWarPriorityType() == EBHWarPriorityType::Defend && Player->GetAssignedWarSupplySourceSectorID() == Source &&
            Player->GetCurrentObjectiveID() == BHObjectiveIds::EliminateGuard && !Player->IsWarMapOpen() &&
            Player->InputEnabled() && !Controller->IsMoveInputIgnored() && !Controller->IsLookInputIgnored();
    }

    bool Preparation(const UBHWarSubsystem* War)
    {
        const auto State = Player->GetOpenWorldOperationState();
        const bool bUsed = bResume || Step == EStep::Refit;
        auto* Disk = ReadPrimary();
        if (!Disk) { return Finish(false, TEXT("missing_primary")); }
        const auto& Saved = Disk->OpenWorldOperationState;
        const TCHAR* Stage = bResume ? TEXT("resume") : bUsed ? TEXT("refit") : Step == EStep::Paid ? TEXT("paid") : TEXT("prepare");
        const auto Campaign = War->GetCampaignProgression();
        const auto Local = Player->GetActorLocation() - WestBank;
        const auto* Move = Player->GetCharacterMovement();
        const auto* Site = IsValid(Move) ? Cast<ABHFirstLightBridge>(Move->CurrentFloor.HitResult.GetActor()) : nullptr;
        int32 Directors = 0, Crates = 0, Hostiles = 0;
        ABHOpenWorldOperationDirector* Director = nullptr;
        for (TActorIterator<ABHOpenWorldOperationDirector> It(World.Get()); It; ++It)
        {
            if (It->IsOperationInProgress()) { ++Directors; Director = *It; }
        }
        if (Directors != 1 || !Director->IsDefendingCapturedBridge() || !Director->IsOperationActivated())
        {
            return Finish(false, TEXT("wrong_director"));
        }
        for (TActorIterator<ABHSectorResupplyStation> It(World.Get()); It; ++It)
        {
            if (!ABHFirstLightBridge::ContainsPosition(It->GetActorLocation(), State.OperationCenter)) { continue; }
            const bool bUsable = Director->CanUsePreparationStation(*(*It));
            if (!bUsable && It->IsHidden() && !It->GetActorEnableCollision()) { continue; }
            ++Crates;
            if (!bUsable || It->GetOwner() != Director || It->GetSectorID() != Sector || It->IsHidden() || !It->GetActorEnableCollision() ||
                !It->GetActorLocation().Equals(WestBank + FVector(-154, -161, 48), 1.0)) { return Finish(false, TEXT("wrong_station")); }
            Station = *It;
        }
        for (TActorIterator<ABHEnemySoldier> It(World.Get()); It; ++It)
        {
            if (!It->IsDead() && It->IsOperationGarrisonActive() && It->IsHostileTo(Player.Get()) &&
                ABHFirstLightBridge::ContainsPosition(It->GetActorLocation(), State.OperationCenter)) { ++Hostiles; }
        }
        const float Supply = War->GetSectorState(Sector).Supply;
        const float Korona = War->GetSectorState(Source).Supply;
        const float Remaining = State.SecondsUntilNextWave;
        const float Checkpoint = Saved.SecondsUntilNextWave;
        const bool bClock = Remaining > 0 && Remaining <= Checkpoint + 0.05f && Checkpoint <= ABHFirstLightBridge::PreparationSeconds &&
            Checkpoint - Remaining < 3.f && (Step != EStep::Paid || FMath::IsNearlyEqual(Checkpoint, SavedTime, 0.01f));
        const bool bLive = OrderActive(War, State) && State.bWaitingForWave && !State.CurrentWave && !State.LivingEnemyCount &&
            State.LivingAllyCount == 2 && !Hostiles && State.bBridgeResupplied == bUsed && Crates == (bUsed ? 0 : 1) &&
            IsValid(Site) && !Site->IsHidden() && Move->IsMovingOnGround() && Move->CurrentFloor.IsWalkableFloor() &&
            FVector::Dist2D(Local, FVector(-310, 0, 0)) < 35 && (bUsed || Controller->GetControlRotation().Vector().X > 0.97);
        const bool bSaved = Disk->SchemaVersion >= 63 && Saved.bDefendingCapturedBridge && Saved.bBridgeResupplied == bUsed &&
            Saved.OperationID == Operation && Saved.bWaitingForWave && !Saved.CurrentWave && Disk->WarCommittedOperationID == Operation &&
            Campaign.CompletedOperations == 3 && Campaign.SuccessfulOperations == 3 && Campaign.CampaignMerit == Original.CampaignMerit &&
            War->GetTurnNumber() == Turn && FBHOperationAfterActionRecord::StaticStruct()->CompareScriptStruct(&Campaign.LastAfterAction, &Original.LastAfterAction, 0);
        const float Rate = 2.f * FMath::Clamp(War->GetCampaignDifficulty().MedicalPressureMultiplier, 0.5f, 2.f) *
            (War->HasCampaignCapability(EBHCampaignCapability::CasualtyRecoveryNetwork) ? 0.85f : 1.f);
        const auto* Balance = Disk->WarSectorStates.FindByPredicate([this](const auto& Entry) { return Entry.SectorID == Sector; });
        const bool bSupply = Balance && FMath::IsNearlyEqual(Supply, Balance->Supply, 0.001f) &&
            FMath::IsNearlyEqual(Korona, 49.5f, 0.01f) && (bResume ?
                (FMath::IsNearlyEqual(Supply, 43.f - (5.f + Rate), 0.001f) ||
                 FMath::IsNearlyEqual(Supply, 43.f - (5.f + 2.f * Rate), 0.001f)) :
                FMath::IsNearlyEqual(Supply, bUsed ? 43.f - SupplyCost : 43.f, 0.001f));
        const bool bKit = Loadout(Stage, Disk, true, bUsed);
        const bool bValid = bClock && bLive && bSaved && bSupply && bKit;
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_BRIDGE_DEFENSE phase=%s operation=%s sector=%s type=%d route=B source=%s enemy=%s turn=%d merit=%d wave=%d waiting=%d hostiles=%d support=%d remaining=%.2f saved=%.2f used=%d crates=%d korona=%.2f southbridge=%.2f success=%d clock=%d live=%d saved_ok=%d kit=%d x=%.1f y=%.1f"),
            Stage, *Operation.ToString(), *War->GetCommittedOperationSectorID().ToString(), static_cast<int32>(War->GetCommittedOperationType()),
            *War->GetCommittedOperationSupplySourceSectorID().ToString(), *EnemySource.ToString(), War->GetTurnNumber(), Campaign.CampaignMerit,
            State.CurrentWave, State.bWaitingForWave, Hostiles, State.LivingAllyCount, Remaining, Checkpoint, State.bBridgeResupplied,
            Crates, Korona, Supply, bValid, bClock, bLive, bSaved, bKit, Local.X, Local.Y);
        if (!bValid) { return Finish(false, TEXT("preparation_mismatch")); }
        if (bResume)
        {
            TArray<UUserWidget*> Widgets;
            UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World.Get(), Widgets, UBHHitMarkerWidget::StaticClass(), true);
            if (Widgets.Num() != 1 || Widgets[0]->GetOwningPlayer() != Controller.Get()) { return Finish(false, TEXT("missing_marker")); }
            Marker = Cast<UBHHitMarkerWidget>(Widgets[0]);
            return Frame(TEXT("Resume.png"), EStep::Combat);
        }
        if (bUsed)
        {
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_BRIDGE_DEFENSE phase=station actor=%s needy=%d cost=%.2f before=43.00 after=%.2f"),
                *StationName, Needy, SupplyCost, Supply);
            return Frame(TEXT("Refit.png"), EStep::End);
        }
        if (Step == EStep::Prepare) { SavedTime = Checkpoint; return Frame(TEXT("Prepare.png"), EStep::Reload); }
        StationName = Station->GetName();
        Needy = Director->GetSupportForResupply(*Station.Get(), 1600.f).Num();
        SupplyCost = 5.f + Rate * Needy;
        const FString Prompt = IBHInteractable::Execute_GetInteractionText(Station.Get()).ToString();
        const FString Price = FText::AsNumber(SupplyCost).ToString() + TEXT(" supply");
        if (Needy < 1 || Needy > 2 || !FMath::IsNearlyEqual(Station->GetResupplySupplyCost(Needy), SupplyCost, 0.001f) ||
            !Prompt.EndsWith(Price)) { return Finish(false, TEXT("service_quote")); }
        if (bSkip)
        {
            Unserviced.Reset(Disk);
            ExpectedWaveAt = World->GetTimeSeconds() + Remaining;
        }
        return Frame(TEXT("Paid.png"), bSkip ? EStep::Skip : EStep::Aim);
    }

    bool SkipRefit(const UBHWarSubsystem* War)
    {
        const auto State = Player->GetOpenWorldOperationState();
        const float Supply = War->GetSectorState(Sector).Supply;
        if (!OrderActive(War, State) || State.bBridgeResupplied || !FMath::IsNearlyEqual(Supply, 43.f) ||
            !FMath::IsNearlyEqual(War->GetSectorState(Source).Supply, 49.5f) || War->GetTurnNumber() != Turn)
        {
            return Finish(false, TEXT("unrequested_service"));
        }
        if (State.CurrentWave == 0 && State.bWaitingForWave)
        {
            if (!bVerifiedUnused && State.SecondsUntilNextWave > 0.f && State.SecondsUntilNextWave <= 1.f)
            {
                if (State.LivingEnemyCount || !Loadout(TEXT("skip_before"), Unserviced.Get(), true, false))
                {
                    return Finish(false, TEXT("skip_precontact_loadout_changed"));
                }
                bVerifiedUnused = true;
                UE_LOG(LogTemp, Display, TEXT("BH_TEST_BRIDGE_DEFENSE phase=skip_before remaining=%.2f supply=%.2f support=%d kit=1 roster=1"),
                    State.SecondsUntilNextWave, Supply, State.LivingAllyCount);
            }
            return World->GetTimeSeconds() < ExpectedWaveAt + 2.0 || Finish(false, TEXT("preparation_did_not_expire"));
        }
        int32 Crates = 0, Hostiles = 0;
        for (TActorIterator<ABHSectorResupplyStation> It(World.Get()); It; ++It)
        {
            if (ABHFirstLightBridge::ContainsPosition(It->GetActorLocation(), State.OperationCenter) &&
                (!It->IsHidden() || It->GetActorEnableCollision())) { ++Crates; }
        }
        for (TActorIterator<ABHEnemySoldier> It(World.Get()); It; ++It)
        {
            if (!It->IsDead() && It->IsOperationGarrisonActive() && It->IsHostileTo(Player.Get()) &&
                ABHFirstLightBridge::ContainsPosition(It->GetActorLocation(), State.OperationCenter)) { ++Hostiles; }
        }
        // A rifle hit may land in the same frame as the wave. Only health and armor can decrease here.
        if (!bVerifiedUnused || World->GetTimeSeconds() < ExpectedWaveAt - 0.1 || State.CurrentWave != 1 || State.bWaitingForWave ||
            State.LivingEnemyCount != 3 || Hostiles != 3 || Crates ||
            !PlayerKit(TEXT("skip"), Unserviced.Get(), false, true)) { return Finish(false, TEXT("unused_station_changed_loadout")); }
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_BRIDGE_DEFENSE phase=skip supply=%.2f hostiles=%d crates=%d used=%d"),
            Supply, Hostiles, Crates, State.bBridgeResupplied);
        return Frame(TEXT("Skip.png"), EStep::End);
    }

    bool SquadInPath(const FVector& Eye, const FVector& AimPoint, const ABHRifle* Rifle) const
    {
        const FVector Direction = (AimPoint - Eye).GetSafeNormal2D();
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
                if (Blocked(Eye, FVector::Dist2D(Eye, AimPoint)) ||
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
        FCollisionQueryParams Query(SCENE_QUERY_STAT(BHBridgeDefenseSight), true, Player.Get());
        Query.AddIgnoredActor(Rifle);
        ABHEnemySoldier* Best = nullptr;
        double Range = BIG_NUMBER;
        for (TActorIterator<ABHEnemySoldier> It(World.Get()); It; ++It)
        {
            if (It->IsDead() || !It->IsOperationGarrisonActive() || !It->IsHostileTo(Player.Get()) ||
                (!ABHFirstLightBridge::ContainsPosition(It->GetActorLocation(), WestBank + FVector(0, 0, 40))) ||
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

    bool AimStation()
    {
        if (!Station.IsValid()) { return Finish(false, TEXT("station_lost")); }
        FVector Eye;
        FRotator View;
        Controller->GetPlayerViewPoint(Eye, View);
        const FRotator Error = ((Station->GetActorLocation() - Eye).Rotation() - View).GetNormalized();
        Look(Error);
        FHitResult Hit;
        if (FMath::Abs(Error.Yaw) > 2 || FMath::Abs(Error.Pitch) > 2 ||
            !World->LineTraceSingleByChannel(Hit, Eye, Eye + View.Vector() * 300, ECC_Visibility,
                FCollisionQueryParams(SCENE_QUERY_STAT(BHBridgeSupplyStation), false, Player.Get())) ||
            Hit.GetActor() != Station.Get()) { Aligned = 0.0; return true; }
        const double Now = World->GetTimeSeconds();
        if (!Aligned) { Aligned = Now; }
        return Now - Aligned < 0.25 || Frame(TEXT("Station.png"), EStep::Interact);
    }

    void MoveToLane(const FVector& Goal)
    {
        const FVector Delta = Goal - (Player->GetActorLocation() - WestBank);
        const bool bWalk = Delta.Size2D() > 45;
        const FRotator Error = (FRotator(-2, bWalk ? Delta.Rotation().Yaw : 0, 0) - Controller->GetControlRotation()).GetNormalized();
        Look(Error);
        SetKey(EKeys::W, bForward, bWalk && FMath::Abs(Error.Yaw) < 8);
    }

    bool Fight(const FBHOpenWorldOperationState& State, double Now)
    {
        const auto* Injury = Player->GetInjuryComponent();
        const auto* Weapon = Player->GetWeaponComponent();
        const auto* Rifle = IsValid(Weapon) ? Weapon->GetEquippedRifle() : nullptr;
        if (!IsValid(Rifle) || !IsValid(Injury) || !Marker.IsValid()) { return Finish(false, TEXT("missing_weapon_or_marker")); }
        const int32 Ammo = Weapon->GetMagazineAmmo();
        if (bFiring && Target.IsValid() && Ammo < PreviousAmmo && IsValid(Target->GetHealthComponent()))
        {
            const float Current = Target->GetHealthComponent()->GetCurrentHealth();
            Misses = Current < PreviousHealth ? 0 : Misses + PreviousAmmo - Ammo;
            if (PreviousHealth > 0 && Current <= 0 && Target->IsDead() && Marker->IsVisible())
            {
                bKill = true;
                UE_LOG(LogTemp, Display, TEXT("BH_TEST_BRIDGE_DEFENSE phase=kill actor=%s wave=%d ammo_before=%d ammo_after=%d marker=1"),
                    *Target->GetName(), Wave, PreviousAmmo, Ammo);
            }
        }
        FRotator Error = FRotator::ZeroRotator;
        ABHEnemySoldier* Nearest = nullptr;
        ABHEnemySoldier* Visible = State.LivingEnemyCount > 0 ? FindTarget(Rifle, Error, Nearest) : nullptr;
        if (Visible != Target.Get()) { Misses = 0; }
        if (Misses >= 4) { ShiftUntil = Now + 1.25; Misses = 0; }
        const bool bMove = ShiftUntil > Now || Weapon->IsWeaponOverheated();
        const bool bBandage = Injury->IsBleeding() && Injury->GetFieldDressingCount() > 0;
        const bool bHeal = !Injury->IsBleeding() && Injury->GetMedkitCount() > 0 && Player->GetHealthComponent()->GetHealthPercentage() < 0.78f;
        const bool bReload = Weapon->GetReserveAmmo() > 0 && (!Ammo || (!Visible && Ammo < 20));
        const bool bTreat = !Visible && (bBandage || bHeal);
        const bool bBusy = Weapon->IsReloading() || Injury->IsMedkitTreatmentActive();
        const bool bAligned = Visible && !bMove && !bBusy && Ammo > 0 && FMath::Abs(Error.Yaw) < 1.4 && FMath::Abs(Error.Pitch) < 1.4;
        SetKey(EKeys::LeftMouseButton, bFiring, bAligned);
        Target = Visible;
        PreviousAmmo = Ammo;
        PreviousHealth = Visible ? Visible->GetHealthComponent()->GetCurrentHealth() : 0;
        if (bBusy || bTreat || bReload)
        {
            SetKey(EKeys::W, bForward, false);
            if (!bBusy && Now - LastAction > 0.4)
            {
                Action = bTreat ? (bBandage ? EKeys::H : EKeys::J) : EKeys::R;
                Input(Action, true);
                LastAction = Now;
            }
        }
        else if (Visible && !bMove)
        {
            SetKey(EKeys::W, bForward, false);
            Look(Error);
        }
        else
        {
            const auto Local = Player->GetActorLocation() - WestBank;
            const bool bSide = Nearest ? Nearest->GetActorLocation().Y - WestBank.Y < -520 : State.bWaitingForWave && Wave == 1;
            // Stay west of the barricades, covering the mouth of either lane.
            const double AimY = State.bSecuringObjective ? 0.0 : bSide ? -695.0 : 0.0;
            const double AimX = State.bSecuringObjective ? 0.0 : bMove ? (Local.X > -80 ? -275.0 : 135.0) : 25.0;
            MoveToLane(FVector(AimX, AimY, 0));
        }
        return true;
    }

    bool Combat(const UBHWarSubsystem* War)
    {
        const double Now = World->GetTimeSeconds();
        const auto* Health = Player->GetHealthComponent();
        if (!IsValid(Health) || Health->IsDead() || Player->IsMissionFailed()) { return Finish(false, TEXT("defense_lost")); }
        const double Distance = FVector::Dist2D(Player->GetActorLocation(), WestBank);
        if (Player->IsMissionComplete())
        {
            SetKey(EKeys::W, bForward, false);
            SetKey(EKeys::LeftMouseButton, bFiring, false);
            const auto* GS = World->GetGameState<ABHWarGameState>();
            if (!IsValid(GS)) { return Finish(false, TEXT("missing_operation_result")); }
            const auto Snapshot = GS->GetActiveOperationSnapshot();
            const auto& Final = Snapshot.OperationState;
            const auto& Last = War->GetCampaignProgression().LastAfterAction;
            if (Snapshot.OperationID != Operation || Snapshot.Phase != EBHActiveOperationPhase::DebriefSuccess ||
                Final.CurrentWave != 3 || Final.LivingEnemyCount || Final.EnemyCasualties != Last.EnemyCasualties ||
                Final.EnemyRoutedCount != Last.EnemyRouted || Final.FriendlySupportCasualties != Last.FriendlyCasualties ||
                !bKill || HoldAt < 0 || Now - HoldAt < 7.4 || Final.ObjectiveSecureProgress < 8.f || Distance > 650 ||
                !bHoldShot || !Captured(TEXT("Hold.png"))) { return Finish(false, TEXT("incomplete_hold")); }
            Step = EStep::Report;
            Since = FPlatformTime::Seconds();
            return true;
        }
        const auto State = Player->GetOpenWorldOperationState();
        if (!OrderActive(War, State) || !State.bBridgeResupplied) { return Finish(false, TEXT("active_order_lost")); }
        if (Now >= NextLog)
        {
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_BRIDGE_DEFENSE phase=sample wave=%d living=%d support=%d health=%.1f position=%s target=%s"),
                Wave, State.LivingEnemyCount, State.LivingAllyCount, Health->GetCurrentHealth(),
                *(Player->GetActorLocation() - WestBank).ToCompactString(), *GetNameSafe(Target.Get()));
            NextLog = Now + 1.0;
        }
        if (!bOrdered && Wave == 0)
        {
            bOrdered = true;
            if (!State.bFriendlySupportHolding) { Action = EKeys::C; Input(Action, true); return true; }
        }
        if (Wave != State.CurrentWave)
        {
            if (State.CurrentWave != Wave + 1 || State.CurrentWave > 3 || State.bWaitingForWave || State.LivingEnemyCount != 3 ||
                State.EnemyCasualties + State.EnemyRoutedCount != 3 * Wave || Waited != Wave)
            {
                return Finish(false, TEXT("wave_sequence"));
            }
            Wave = State.CurrentWave;
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_BRIDGE_DEFENSE phase=wave wave=%d living=%d support=%d casualties=%d routed=%d"),
                Wave, State.LivingEnemyCount, State.LivingAllyCount, State.EnemyCasualties, State.EnemyRoutedCount);
            Capture(*FString::Printf(TEXT("Wave%d.png"), Wave));
        }
        if (State.bWaitingForWave && Wave > 0 && Waited != Wave)
        {
            if (State.LivingEnemyCount || State.EnemyCasualties + State.EnemyRoutedCount != 3 * Wave ||
                !Captured(*FString::Printf(TEXT("Wave%d.png"), Wave))) { return Finish(false, TEXT("wave_attrition")); }
            Waited = Wave;
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_BRIDGE_DEFENSE phase=waiting wave=%d living=0"), Wave);
        }
        if (State.bSecuringObjective && State.ObjectiveSecureProgress > 0)
        {
            if (Wave != 3 || Waited != 2 || !Captured(TEXT("Wave3.png")) || State.LivingEnemyCount ||
                State.ObjectiveSecureProgress < Progress || Distance > 650 || !Player->GetCharacterMovement()->IsMovingOnGround())
            {
                return Finish(false, TEXT("hold_interrupted"));
            }
            if (HoldAt < 0) { HoldAt = Now; }
            if (!Progress || FMath::FloorToInt(Progress) < FMath::FloorToInt(State.ObjectiveSecureProgress))
            {
                UE_LOG(LogTemp, Display, TEXT("BH_TEST_BRIDGE_DEFENSE phase=hold wave=3 progress=%.2f distance_cm=%.1f"),
                    State.ObjectiveSecureProgress, Distance);
            }
            Progress = State.ObjectiveSecureProgress;
            if (!bHoldShot && Progress >= 3) { Capture(TEXT("Hold.png")); bHoldShot = true; }
        }
        return Fight(State, Now);
    }

    bool Poll(float)
    {
        const double Now = FPlatformTime::Seconds();
        if (Now > Deadline || !Game.IsValid() || !FSlateApplication::IsInitialized()) { return Finish(false, TEXT("timeout_or_game_lost")); }
        auto* War = Game->GetSubsystem<UBHWarSubsystem>();
        if (!IsValid(War)) { return Finish(false, TEXT("no_campaign")); }
        auto* Current = Game->GetWorld();
        if (Step == EStep::Boot)
        {
            if (!IsFirstLight(Current) || !Current->HasBegunPlay()) { return true; }
            Initial.Reset(ReadPrimary());
            if (!Initial.IsValid()) { return Finish(false, TEXT("missing_fixture")); }
            Original = War->GetCampaignProgression();
            Turn = War->GetTurnNumber();
            Operation = bResume ? War->GetCommittedOperationID() : Original.LastAfterAction.OperationID;
            EnemySource = War->GetCommittedOperationEnemySourceSectorID();
            if (Operation.IsNone() || Turn != Initial->WarTurnNumber || War->HasCommittedOperation() != bResume ||
                Original.CompletedOperations != (bColdReport ? 4 : 3) || Original.SuccessfulOperations != Original.CompletedOperations ||
                Original.CampaignMerit != Initial->CampaignProgression.CampaignMerit || !Original.LastAfterAction.bSucceeded ||
                Original.LastAfterAction.SectorID != Sector || War->GetSectorState(Sector).Owner != EBHWarFaction::Friendly ||
                (bResume && (!Initial->OpenWorldOperationState.bBridgeResupplied || EnemySource.IsNone() ||
                    Initial->WarCommittedOperationID != Operation))) { return Finish(false, TEXT("wrong_fixture")); }
            return Travel(bResume ? EStep::Resume : EStep::Report);
        }
        if (Step == EStep::Loading)
        {
            if (Now - Since > 35.0) { return Finish(false, TEXT("load_timeout")); }
            if (!IsValid(Current) || Current == World.Get() || !Current->HasBegunPlay()) { return true; }
            if (!IsFirstLight(Current) || Current->GetGameInstance() != Game.Get()) { return Finish(false, TEXT("wrong_map")); }
            auto* PC = Current->GetFirstPlayerController();
            auto* Pawn = IsValid(PC) ? Cast<ABHCharacter>(PC->GetPawn()) : nullptr;
            if (!IsValid(Pawn) || !PC->IsLocalController() || !Pawn->IsRuntimeWarOperation() ||
                (Destination == EStep::Report ? !Pawn->IsMissionComplete() : !Pawn->GetOpenWorldOperationState().bOperationActivated)) { return true; }
            World = Current;
            Controller = PC;
            Player = Pawn;
            Step = Destination;
            Since = Now;
            return true;
        }
        if (Current != World.Get() || !Player.IsValid() || !Controller.IsValid() || Controller->GetPawn() != Player.Get() ||
            !Current->GetGameViewport() || !Current->GetGameViewport()->Viewport) { return Finish(false, TEXT("player_lost")); }
        if (Action.IsValid()) { Input(Action, false); Action = FKey(); }
        if (!Image.IsEmpty())
        {
            if (!Captured(*Image)) { return true; }
            Image.Reset();
        }
        if (Step == EStep::End)
        {
            return Finish(true, bSkip ? TEXT("south_bridge_skipped") : bResume ? TEXT("south_bridge_defended") : bColdReport ?
                TEXT("south_bridge_defense_restored") : TEXT("south_bridge_refit"));
        }
        if (Step == EStep::Combat) { return Combat(War); }
        if (Step == EStep::Skip) { return SkipRefit(War); }
        if (Step == EStep::Reload) { return Travel(EStep::Paid); }
        if (Step == EStep::Aim) { return Now - Since < 5.0 ? AimStation() : Finish(false, TEXT("station_not_targetable")); }
        if (Step == EStep::Interact)
        {
            Action = EKeys::F;
            Input(Action, true);
            Step = EStep::Refit;
            Since = Now;
            return true;
        }
        if (Step == EStep::Continue)
        {
            Step = EStep::Orders;
            Since = Now;
            return Enter();
        }
        if (Now - Since < 0.5) { return true; }
        if (Step == EStep::Report) { return Report(War); }
        if (Step == EStep::Orders) { return Orders(War); }
        if (Step == EStep::Deploy || Step == EStep::Confirm)
        {
            if (!FocusedMap() || War->HasCommittedOperation()) { return Finish(false, TEXT("lost_orders")); }
            if (!Enter()) { return false; }
            Since = Now;
            if (!War->HasCommittedOperation() && Step == EStep::Deploy) { Step = EStep::Confirm; return true; }
            Operation = War->GetCommittedOperationID();
            Step = EStep::Prepare;
            return !Operation.IsNone() || Finish(false, TEXT("order_not_committed"));
        }
        return Preparation(War);
    }
};

FAutoConsoleCommandWithWorld GBridgeDefenseSmokeTest(
    TEXT("BH.TestBridgeDefense"),
    TEXT("Play the fourth First Light operation in an isolated offscreen campaign."),
    FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
    {
        const auto Probe = MakeShared<FBridgeDefenseProbe>();
        if (!Probe->IsIsolated(World))
        {
            UE_LOG(LogTemp, Error, TEXT("BH_TEST_BRIDGE_DEFENSE result=failure detail=unsafe_fixture"));
            return;
        }
        FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda(
            [Probe](float DeltaTime) { return Probe->Poll(DeltaTime); }), 0.035f);
    }));
}

#endif
