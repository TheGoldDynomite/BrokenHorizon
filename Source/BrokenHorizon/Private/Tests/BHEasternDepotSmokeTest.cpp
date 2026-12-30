#if WITH_DEV_AUTOMATION_TESTS

#include "BHCharacter.h"
#include "BHEnemySoldier.h"
#include "BHFirstLightDepot.h"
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
#include "BHSectorResupplyStation.h"
#include "BHTacticalSupportZone.h"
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
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
struct FDepotProbe
{
    enum class EPhase { Boot, Load, Report, Continue, Orders, Deploy, Confirm, Inspect, Reload, Aim, Interact, Nav, Flank, Fight, End };
    EPhase Phase = EPhase::Boot, AfterLoad = EPhase::Report;
    const bool bResume = FParse::Param(FCommandLine::Get(), TEXT("BHDepotResume"));
    const bool bReview = FParse::Param(FCommandLine::Get(), TEXT("BHDepotReport"));
    const FName Depot = TEXT("EasternDepot"), Source = TEXT("DovrenVillage");
    const FVector Center = FVector(9000, 5500, 40);
    const double Deadline = FPlatformTime::Seconds() + (bResume ? 190.0 : 95.0);
    TWeakObjectPtr<UGameInstance> Game;
    TWeakObjectPtr<UWorld> World;
    TWeakObjectPtr<ABHCharacter> Pawn;
    TWeakObjectPtr<APlayerController> PC;
    TWeakObjectPtr<ABHSectorResupplyStation> Station;
    TWeakObjectPtr<ABHEnemySoldier> Target;
    TWeakObjectPtr<UBHHitMarkerWidget> HitMarker;
    TStrongObjectPtr<UBHSaveGame> Original;
    FString Folder, Shot, CrateName;
    FName Order;
    bool bReloaded = false, bServiced = false, bMoving = false, bRunning = false, bFiring = false;
    bool bAtFlank = false, bApproachFrame = false, bKill = false, bHoldFrame = false;
    FKey Tap;
    double Since = 0, AlignedAt = 0, NextLog = 0, LastTap = -5, HoldAt = -1, MoveUntil = 0;
    float Cost = 0, Progress = 0, LastHealth = 0;
    int32 Needy = 0, Samples = 0, Wave = 1, Waited = 0, LastAmmo = 0, Misses = 0;
    int32 SmokeBefore = INDEX_NONE;
    double SmokeAt = -1, RallyAt = -1;
    FVector Previous = FVector::ZeroVector;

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
        if (!FirstLight(W) || (bResume && bReview) || !FParse::Param(Args, TEXT("game")) ||
            !FParse::Param(Args, TEXT("unattended")) || !FParse::Param(Args, TEXT("RenderOffscreen")) || FParse::Param(Args, TEXT("NullRHI")) ||
            !FParse::Value(Args, TEXT("UserDir="), Folder) || FPaths::IsRelative(Folder) ||
            !FParse::Value(Args, TEXT("BHTestSaveSlotSuffix="), Suffix) || !Suffix.StartsWith(TEXT("Defense_")) ||
            !FGuid::ParseExact(Suffix.RightChop(8), EGuidFormats::Digits, ID) || !ID.IsValid()) { return false; }
        const TCHAR* Cursor = Args;
        while (FParse::Token(Cursor, Token, false))
        {
            if ((Token.StartsWith(TEXT("-BH")) || Token.StartsWith(TEXT("/BH")) || Token.StartsWith(TEXT("BH"))) &&
                Token != TEXT("-BHTestSaveSlotSuffix=") + Suffix && Token != TEXT("-BHDepotResume") && Token != TEXT("-BHDepotReport"))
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
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_EASTERN_DEPOT result=%s detail=%s operation=%s step=%d wave=%d"),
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

    bool Enter() const
    {
        const FKeyEvent Key(EKeys::Enter, FModifierKeysState(), 0u, false, 13, 13);
        const bool bHandled = FSlateApplication::Get().ProcessKeyDownEvent(Key);
        FSlateApplication::Get().ProcessKeyUpEvent(Key);
        return bHandled || Finish(TEXT("enter_unhandled"));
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
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_EASTERN_DEPOT phase=inventory stage=%s health=%.2f armor=%.2f magazine=%d reserve=%d dressings=%d medkits=%d frag=%d smoke=%d charges=%d keycard=%d"),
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
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_EASTERN_DEPOT phase=survivor stage=%s actor=%s health=%.2f magazine=%d reserve=%d grenades=%d archetype=%d"),
                Stage, *M.MemberID.ToString(), M.Health, M.MagazineAmmo, M.ReserveAmmo, M.FragGrenades, static_cast<int32>(M.Archetype));
            auto Match = [&](const auto& Other) { return M.MemberID == Other.MemberID && M.Archetype == Other.Archetype; };
            auto Exact = [&](const auto& Other) { return Match(Other) && FMath::IsNearlyEqual(Other.Health, M.Health) &&
                Other.MagazineAmmo == M.MagazineAmmo && Other.ReserveAmmo == M.ReserveAmmo && Other.FragGrenades == M.FragGrenades; };
            bValid &= !M.MemberID.IsNone() && !Seen.Contains(M.MemberID) && !M.bIncapacitated && M.Health > 0 &&
                Saved.OperationSupportRoster.ContainsByPredicate(Exact) && Original->OperationSupportRoster.ContainsByPredicate(Match);
            if (bActive && (!bFull || bResume)) { bValid &= Original->OperationSupportRoster.ContainsByPredicate(Exact); }
            Seen.Add(M.MemberID);
        }
        return bValid && Members.Num() == Saved.OperationSupportRoster.Num() && (!bActive || Members.Num() == 2);
    }

    bool Report(const UBHWarSubsystem& War)
    {
        const bool bFourth = !bResume && !bReview;
        const TCHAR* Stage = bFourth ? TEXT("fourth") : bResume ? TEXT("report") : TEXT("cold_report");
        const auto* Save = UBHSaveSubsystem::ReadPrimaryForTest();
        const auto* Widget = Screen<UBHMissionCompleteWidget>();
        if (!Save || !Widget || !Widget->IsVisible()) { return Finish(TEXT("report_unavailable")); }
        const auto* Body = Cast<UTextBlock>(Widget->GetWidgetFromName(TEXT("MissionCompleteText")));
        const FString Copy = Save->OperationDebrief.ToString();
        const FName Sector = bFourth ? FName(TEXT("SouthBridge")) : Depot;
        const auto Results = War.GetCampaignProgression();
        const auto& Last = Results.LastAfterAction;
        const int32 Support = Save->OperationSupportRoster.Num();
        const bool bValid = Kit(Stage, *Save, false, false) && IsValid(Body) && Body->IsVisible() && Body->GetText().ToString() == Copy &&
            Copy.Contains(bFourth ? TEXT("SOUTH BRIDGE HELD // COUNTERATTACK REPELLED") : TEXT("EASTERN DEPOT SECURED // FREIGHT YARD HELD")) &&
            Copy.Contains(FString::Printf(TEXT("NEXT DEPLOYMENT // RETURNING SUPPORT %d"), Support)) &&
            Pawn->IsMissionComplete() && !Pawn->IsMissionFailed() && !Pawn->IsOperationDebriefAcknowledged() &&
            !Save->bOperationDebriefAcknowledged && !War.HasCommittedOperation() && War.GetSectorState(Sector).Owner == EBHWarFaction::Friendly &&
            War.GetTurnNumber() == Save->WarTurnNumber && (!bResume || War.GetTurnNumber() > Original->WarTurnNumber) &&
            Results.CompletedOperations == (bFourth ? 4 : 5) && Results.SuccessfulOperations == Results.CompletedOperations &&
            Last.SectorID == Sector && Last.OperationID == Order && Last.bSucceeded && Last.TotalScore > 0 &&
            Last.OperationType == (bFourth ? EBHWarPriorityType::Defend : EBHWarPriorityType::Attack) &&
            Last.EnemyCasualties + Last.EnemyRouted == (bFourth ? 9 : 8) && Support + Last.FriendlyCasualties == 2 &&
            Results.CampaignMerit == Original->CampaignProgression.CampaignMerit + (bResume ? Last.TotalScore : 0) &&
            FBHOperationAfterActionRecord::StaticStruct()->CompareScriptStruct(&Last, &Save->CampaignProgression.LastAfterAction, 0);
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_EASTERN_DEPOT phase=%s operation=%s turn=%d completed=%d successful=%d merit=%d score=%d support=%d friendly_losses=%d casualties=%d routed=%d success=%d depot=%.2f dovren=%.2f"),
            Stage, *Last.OperationID.ToString(), War.GetTurnNumber(), Results.CompletedOperations, Results.SuccessfulOperations, Results.CampaignMerit,
            Last.TotalScore, Support, Last.FriendlyCasualties, Last.EnemyCasualties, Last.EnemyRouted, bValid,
            War.GetSectorState(Depot).Supply, War.GetSectorState(Source).Supply);
        return bValid ? Go(bResume ? EPhase::End : EPhase::Continue,
            bFourth ? TEXT("Fourth.png") : bReview ? TEXT("ColdReport.png") : TEXT("Report.png")) : Finish(TEXT("wrong_report"));
    }

    bool Map(const UBHWarSubsystem& War)
    {
        const auto* MapWidget = Screen<UBHWarMapWidget>();
        if (!MapWidget || !MapWidget->IsVisible() || !MapWidget->HasKeyboardFocus() || !Pawn->IsWarMapOpen() ||
            !Pawn->IsOperationDebriefAcknowledged() || War.HasCommittedOperation() || !PC->IsMoveInputIgnored() || !PC->IsLookInputIgnored())
        {
            return Finish(TEXT("orders_not_focused"));
        }
        const auto Sector = War.GetPrioritySectorID();
        const auto Type = War.GetPriorityType();
        const auto Staging = War.GetOperationSupplySource(Sector, Type);
        const float Charge = War.GetOperationSupplyCost(Sector, Type);
        const float Balance = War.GetSectorState(Staging).Supply;
        if (Phase == EPhase::Orders)
        {
            const TCHAR* Stage = bReview ? TEXT("next_orders") : TEXT("orders");
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_EASTERN_DEPOT phase=%s sector=%s type=%d source=%s cost=%.2f supply=%.2f turn=%d support=%d"),
                Stage, *Sector.ToString(), static_cast<int32>(Type), *Staging.ToString(), Charge, Balance, War.GetTurnNumber(),
                Original->OperationSupportRoster.Num());
            if (!Kit(Stage, *Original, false, false) || War.GetTurnNumber() != Original->WarTurnNumber ||
                War.GetCampaignProgression().CampaignMerit != Original->CampaignProgression.CampaignMerit) { return Finish(TEXT("command_changed")); }
            return bReview ? Go(EPhase::End, TEXT("NextOrders.png")) : Go(EPhase::Deploy, TEXT("Orders.png"));
        }
        if (Sector != Depot || Type != EBHWarPriorityType::Attack || Staging != Source || !FMath::IsNearlyEqual(Balance, 55.f) ||
            !FMath::IsNearlyEqual(Charge, 10.f) || !War.CanFundOperation(Sector, Type)) { return Finish(TEXT("wrong_order")); }
        if (!Enter()) { return false; }
        if (!War.HasCommittedOperation() && Phase == EPhase::Deploy) { return Go(EPhase::Confirm); }
        Order = War.GetCommittedOperationID();
        return Order.IsNone() || Order == Original->CampaignProgression.LastAfterAction.OperationID ?
            Finish(TEXT("missing_new_id")) : Go(EPhase::Inspect);
    }

    bool Active(const UBHWarSubsystem& War, const FBHOpenWorldOperationState& State) const
    {
        return State.bHasSnapshot && State.bOperationActivated && State.OperationID == Order && State.OperationVariationIndex == 1 &&
            State.OperationCenter.Equals(Center, 1) && State.AttackEnemyCount == 4 && State.AttackReinforcementWaveCount == 2 &&
            State.AttackReinforcementsPerWave == 2 && War.GetCommittedOperationID() == Order && War.GetCommittedOperationSectorID() == Depot &&
            War.GetCommittedOperationType() == EBHWarPriorityType::Attack && War.GetCommittedOperationSupplySourceSectorID() == Source &&
            War.GetCommittedOperationEnemySourceSectorID() == Depot && Pawn->GetAssignedWarSectorID() == Depot &&
            Pawn->GetAssignedWarPriorityType() == EBHWarPriorityType::Attack && Pawn->GetAssignedWarSupplySourceSectorID() == Source &&
            Pawn->IsRuntimeWarOperation() && Pawn->GetCurrentObjectiveID() == BHObjectiveIds::EliminateGuard &&
            Pawn->InputEnabled() && !PC->IsMoveInputIgnored() && !PC->IsLookInputIgnored() && !Pawn->IsWarMapOpen();
    }

    static bool Grounded(const ACharacter& Unit)
    {
        const auto* M = Unit.GetCharacterMovement();
        const auto* Floor = IsValid(M) ? Cast<ABHFirstLightDepot>(M->CurrentFloor.HitResult.GetActor()) : nullptr;
        return IsValid(Floor) && !Floor->IsHidden() && M->IsMovingOnGround() && M->CurrentFloor.IsWalkableFloor() && !Unit.GetAttachParentActor();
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
        const auto* Dovren = Save->WarSectorStates.FindByPredicate([this](const auto& S) { return S.SectorID == Source; });
        int32 Directors = 0, Crates = 0, Hostiles = 0;
        ABHOpenWorldOperationDirector* Director = nullptr;
        for (TActorIterator<ABHOpenWorldOperationDirector> It(World.Get()); It; ++It)
        {
            if (It->IsOperationInProgress()) { Director = *It; ++Directors; }
        }
        if (Directors != 1 || !Director->IsDepotAssault() || !Director->IsOperationActivated()) { return Finish(TEXT("wrong_site")); }
        for (TActorIterator<ABHSectorResupplyStation> It(World.Get()); It; ++It)
        {
            auto* Crate = *It;
            if (!ABHFirstLightDepot::ContainsPosition(Crate->GetActorLocation(), Center)) { continue; }
            const bool bUsable = Director->CanUsePreparationStation(*Crate);
            if (!bUsable && Crate->IsHidden() && !Crate->GetActorEnableCollision()) { continue; }
            ++Crates;
            if (!bUsable || Crate->GetOwner() != Director || Crate->GetSectorID() != Source || Crate->IsHidden() ||
                !Crate->GetActorEnableCollision() || FVector::Dist2D(Crate->GetActorLocation(), Center + FVector(-161, 3044, 0)) > 2)
            {
                return Finish(TEXT("invalid_staging_crate"));
            }
            Station = Crate;
        }
        const bool bStock = Kit(Stage, *Save, true, bUsed);
        TSet<FName> Friends;
        bool bOnSite = Grounded(*Pawn.Get()) && FVector::Dist2D(Local, FVector(0, ABHFirstLightDepot::ApproachDistance, 0)) < 35 &&
            (bUsed || PC->GetControlRotation().Vector().Y < -0.97);
        for (TActorIterator<ABHEnemySoldier> It(World.Get()); It; ++It)
        {
            if (It->IsDead() || !It->IsOperationGarrisonActive()) { continue; }
            if (It->GetCombatFaction() == EBHCombatFaction::Friendly)
            {
                const FName ID = It->GetFieldOperativeID();
                bOnSite &= !Friends.Contains(ID) && Grounded(**It) && FVector::Dist2D(It->GetActorLocation(), Pawn->GetActorLocation()) < 1200 &&
                    (!bUsed || !It->NeedsCombatService()) && Save->OperationSupportRoster.ContainsByPredicate([ID](const auto& M) { return M.MemberID == ID; });
                Friends.Add(ID);
            }
            else if (It->IsHostileTo(Pawn.Get()) && ABHFirstLightDepot::ContainsPosition(It->GetActorLocation(), Center))
            {
                ++Hostiles;
                bOnSite &= FVector::Dist2D(It->GetActorLocation(), Center) < 2000 && !It->IsHidden();
            }
        }
        const float Rate = 2.f * FMath::Clamp(War.GetCampaignDifficulty().MedicalPressureMultiplier, 0.5f, 2.f) *
            (War.HasCampaignCapability(EBHCampaignCapability::CasualtyRecoveryNetwork) ? 0.85f : 1.f);
        const bool bBudget = Dovren && FMath::IsNearlyEqual(Dovren->Supply, Balance, 0.001f) &&
            (bResume ? (FMath::IsNearlyEqual(Balance, 40.f - Rate, 0.001f) || FMath::IsNearlyEqual(Balance, 40.f - 2.f * Rate, 0.001f))
                : FMath::IsNearlyEqual(Balance, bUsed ? 45.f - Cost : 45.f, 0.001f));
        const bool bSnapshot = Save->SchemaVersion >= 64 && Disk.OperationID == Order && Save->WarCommittedOperationID == Order &&
            Disk.bDepotResupplied == bUsed && Disk.CurrentWave == 1 && Disk.LivingEnemyCount == 4 && Disk.LivingAllyCount == 2 &&
            Results.CompletedOperations == 4 && Results.SuccessfulOperations == 4 && War.GetTurnNumber() == Original->WarTurnNumber &&
            Results.CampaignMerit == Original->CampaignProgression.CampaignMerit &&
            FBHOperationAfterActionRecord::StaticStruct()->CompareScriptStruct(&Results.LastAfterAction, &Original->CampaignProgression.LastAfterAction, 0);
        const bool bValid = bStock && bOnSite && bSnapshot && bBudget && Active(War, State) && Crates == (bUsed ? 0 : 1) &&
            State.CurrentWave == 1 && State.LivingEnemyCount == 4 && State.LivingAllyCount == 2 && Friends.Num() == 2 &&
            State.bDepotResupplied == bUsed && Hostiles == 4 && !State.bWaitingForWave;
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_EASTERN_DEPOT phase=%s operation=%s sector=%s type=%d route=B source=%s turn=%d merit=%d wave=%d hostiles=%d support=%d used=%d crates=%d dovren=%.2f depot=%.2f success=%d stock=%d site=%d saved=%d budget=%d"),
            Stage, *Order.ToString(), *War.GetCommittedOperationSectorID().ToString(), static_cast<int32>(War.GetCommittedOperationType()),
            *War.GetCommittedOperationSupplySourceSectorID().ToString(), War.GetTurnNumber(), Results.CampaignMerit, State.CurrentWave,
            Hostiles, Friends.Num(), State.bDepotResupplied, Crates, Balance, War.GetSectorState(Depot).Supply, bValid, bStock, bOnSite, bSnapshot, bBudget);
        if (!bValid) { return Finish(TEXT("depot_handoff")); }
        if (bResume)
        {
            if (Save->SavedHealth < 80.f) { SmokeBefore = Pawn->GetSmokeGrenadeCount(); }
            HitMarker = Screen<UBHHitMarkerWidget>();
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_EASTERN_DEPOT phase=wave wave=1 living=4 support=2 casualties=0 routed=0"));
            return HitMarker.IsValid() ? Go(EPhase::Nav, TEXT("Resume.png")) : Finish(TEXT("missing_marker"));
        }
        if (bServiced)
        {
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_EASTERN_DEPOT phase=station actor=%s needy=%d cost=%.2f before=45.00 after=%.2f"),
                *CrateName, Needy, Cost, Balance);
            return Go(EPhase::End, TEXT("Refit.png"));
        }
        if (!bReloaded) { return Go(EPhase::Reload, TEXT("Deploy.png")); }
        CrateName = Station->GetName();
        Needy = Director->GetSupportForResupply(*Station.Get(), 1600.f).Num();
        Cost = 5.f + Needy * Rate;
        if (Needy < 1 || Needy > 2 || !FMath::IsNearlyEqual(Cost, Station->GetResupplySupplyCost(Needy), 0.001f) ||
            !IBHInteractable::Execute_GetInteractionText(Station.Get()).ToString().EndsWith(FText::AsNumber(Cost).ToString() + TEXT(" from ") + War.GetSectorState(Source).DisplayName.ToString()))
        {
            return Finish(TEXT("wrong_quote"));
        }
        return Go(EPhase::Aim, TEXT("Paid.png"));
    }

    bool Aim()
    {
        if (!Station.IsValid()) { return Finish(TEXT("lost_station")); }
        FVector Eye;
        FRotator View;
        PC->GetPlayerViewPoint(Eye, View);
        FHitResult Hit;
        if (!Look((Station->GetActorLocation() - Eye).Rotation(), 2) ||
            !World->LineTraceSingleByChannel(Hit, Eye, Eye + View.Vector() * 300, ECC_Visibility,
                FCollisionQueryParams(SCENE_QUERY_STAT(BHDepotStation), false, Pawn.Get())) || Hit.GetActor() != Station.Get())
        {
            AlignedAt = 0;
            return true;
        }
        const auto Now = World->GetTimeSeconds();
        if (!AlignedAt) { AlignedAt = Now; }
        return Now - AlignedAt < 0.25 || Go(EPhase::Interact, TEXT("Station.png"));
    }

    bool Path(double Side) const
    {
        const FVector Points[] = {{0, 3150, -20}, {Side, 3150, -20}, {Side, 350, -20}, {0, 350, -20}};
        for (int32 Leg = 1; Leg < static_cast<int32>(UE_ARRAY_COUNT(Points)); ++Leg)
        {
            const FVector A = Points[Leg - 1] + Center, B = Points[Leg] + Center;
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

    void Stop()
    {
        Hold(EKeys::LeftMouseButton, bFiring, false);
        Hold(EKeys::LeftShift, bRunning, false);
        Hold(EKeys::W, bMoving, false);
    }

    void Walk(double X, double Y)
    {
        const FVector Delta = Center + FVector(X, Y, 0) - Pawn->GetActorLocation();
        const bool bTravel = Delta.Size2D() > 35;
        const bool bFacing = Look(FRotator(-3, bTravel ? Delta.Rotation().Yaw : -90, 0), 9);
        Hold(EKeys::LeftShift, bRunning, bFacing && Delta.Size2D() > 220);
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
            // Throw through the gap above the blast wall from the protected entry.
            if (!Look(FRotator(11, -77, 0), 0.5)) { return true; }
            Press(EKeys::K);
            SmokeAt = Now;
            return true;
        }
        if (Now - SmokeAt < 2.4) { return true; }
        const int32 Remaining = Pawn->GetSmokeGrenadeCount();
        if (Remaining != SmokeBefore - 1) { return Finish(TEXT("smoke_not_consumed")); }
        const FVector Lane = Center + FVector(760, 2150, 115);
        for (TActorIterator<ABHEnemySoldier> It(World.Get()); It; ++It)
        {
            const FVector Guard = It->GetActorLocation();
            if (!It->IsDead() && It->IsOperationGarrisonActive() && It->IsHostileTo(Pawn.Get()) &&
                ABHFirstLightDepot::ContainsPosition(Guard, Center) &&
                ABHTacticalSupportZone::IsLineObscuredBySmoke(World.Get(), Lane, Guard + FVector(0, 0, 55)))
            {
                UE_LOG(LogTemp, Display, TEXT("BH_TEST_EASTERN_DEPOT phase=smoke before=%d after=%d obscured=1 guard=%s elapsed=%.2f"),
                    SmokeBefore, Remaining, *It->GetName(), Now - SmokeAt);
                SmokeBefore = INDEX_NONE;
                return true;
            }
        }
        return Now - SmokeAt < 4 || Finish(TEXT("smoke_missed_approach"));
    }

    bool Flank()
    {
        const auto Here = Pawn->GetActorLocation() - Center;
        if (!Grounded(*Pawn.Get()) || FVector::Dist2D(Previous, Here) > 150 || (Here.Y < 2980 && FMath::Abs(Here.X - 760) > 170))
        {
            return Finish(TEXT("flank_interrupted"));
        }
        Previous = Here;
        if (!bAtFlank && TreatOrReload(true)) { return true; }
        if (SmokeBefore != INDEX_NONE) { return CoverApproach(); }
        if (!bAtFlank && Here.X < 715) { Walk(760, 3180); return true; }
        bAtFlank = true;
        if (SmokeAt >= 0 && Here.Y <= 1310)
        {
            const double Now = World->GetTimeSeconds();
            if (RallyAt < 0)
            {
                RallyAt = Now;
                const FVector Feet = Pawn->GetActorLocation();
                const bool bInside = ABHTacticalSupportZone::IsLineObscuredBySmoke(World.Get(), Feet, Feet + FVector(0, 0, 60));
                UE_LOG(LogTemp, Display, TEXT("BH_TEST_EASTERN_DEPOT phase=rally x=%.1f y=%.1f smoke=%d wait=4.5"), Here.X, Here.Y, bInside);
                if (!bInside) { return Finish(TEXT("rally_outside_smoke")); }
                FScreenshotRequest::RequestScreenshot(Folder / TEXT("Smoke.png"), true, false);
            }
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
                UE_LOG(LogTemp, Display, TEXT("BH_TEST_EASTERN_DEPOT phase=approach lane=right x=%.1f y=%.1f"), Here.X, Here.Y);
            }
        }
        if (Here.Y > 410) { Walk(760, 350); return true; }
        Stop();
        if (!bApproachFrame || IFileManager::Get().FileSize(*(Folder / TEXT("Approach.png"))) <= 0)
        {
            return Finish(TEXT("approach_frame_missing"));
        }
        if (Samples < 15) { return Finish(TEXT("flank_not_walked")); }
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_EASTERN_DEPOT phase=flank lane=right grounded=1 samples=%d x=%.1f y=%.1f"),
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
                    UE_LOG(LogTemp, Display, TEXT("BH_TEST_EASTERN_DEPOT phase=ally actor=%s x=%.1f y=%.1f health=%.1f"),
                        *It->GetName(), Local.X, Local.Y, It->GetHealthComponent()->GetCurrentHealth());
                }
            }
        }
        for (TActorIterator<ABHEnemySoldier> It(World.Get()); It; ++It)
        {
            const auto Location = It->GetActorLocation();
            const double Distance = FVector::Dist2D(Eye, Location);
            if (It->IsDead() || !It->IsOperationGarrisonActive() || !It->IsHostileTo(Pawn.Get()) || !IsValid(It->GetHealthComponent()) ||
                !ABHFirstLightDepot::ContainsPosition(Location, Center)) { continue; }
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
                UE_LOG(LogTemp, Display, TEXT("BH_TEST_EASTERN_DEPOT phase=guard actor=%s x=%.1f y=%.1f health=%.1f smoke=%d sight=%d muzzle=%d friendly=%d clear=%d"),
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
                UE_LOG(LogTemp, Display, TEXT("BH_TEST_EASTERN_DEPOT phase=kill actor=%s wave=%d ammo_before=%d ammo_after=%d marker=1"),
                    *Target->GetName(), Wave, LastAmmo, Ammo);
            }
        }
        FRotator Desired = FRotator::ZeroRotator;
        ABHEnemySoldier* Contact = State.LivingEnemyCount ? Sight(Rifle, Desired, bDiagnostics) : nullptr;
        if (Contact != Target.Get()) { Misses = 0; }
        if (Misses >= 4) { MoveUntil = Now + 1.3; Misses = 0; }
        const bool bBusy = TreatOrReload(State.LivingEnemyCount == 0);
        if (bDiagnostics && State.LivingEnemyCount)
        {
            const FRotator Control = PC->GetControlRotation();
            const FRotator Delta = (Desired - Control).GetNormalized();
            const TCHAR* Gate = bBusy ? TEXT("service") : !Contact ? TEXT("no_sight") : Now < MoveUntil ? TEXT("reposition") :
                Weapon->IsWeaponOverheated() ? TEXT("heat") : !Ammo ? TEXT("empty") :
                FMath::Abs(Delta.Pitch) >= 1.35 || FMath::Abs(Delta.Yaw) >= 1.35 ? TEXT("align") : TEXT("fire");
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_EASTERN_DEPOT phase=aim contact=%s gate=%s control=%.1f,%.1f desired=%.1f,%.1f held=%d firing=%d reload=%d sprint=%d"),
                *GetNameSafe(Contact), Gate, Control.Pitch, Control.Yaw, Desired.Pitch, Desired.Yaw, bFiring, Weapon->IsFiring(), Weapon->IsReloading(), bRunning);
        }
        if (bBusy) { return true; }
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
        if (State.bSecuringObjective || State.bWaitingForWave || !State.LivingEnemyCount)
        {
            // Leave the south face of the warehouse before returning to the capture point.
            if (Local.Y < -315) { Walk(Local.X, 0); }
            else { Walk(0, 0); }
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
        if (!Active(War, State) || !State.bDepotResupplied || !IsValid(Pawn->GetWeaponComponent()) || !IsValid(Pawn->GetInjuryComponent()))
        {
            return Finish(TEXT("active_order_lost"));
        }
        const bool bDiagnostics = SmokeAt >= 0 && Now >= NextLog;
        if (Now >= NextLog)
        {
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_EASTERN_DEPOT phase=sample wave=%d living=%d support=%d health=%.1f magazine=%d reserve=%d x=%.1f y=%.1f target=%s"),
                Wave, State.LivingEnemyCount, State.LivingAllyCount, H->GetCurrentHealth(), Pawn->GetWeaponComponent()->GetMagazineAmmo(),
                Pawn->GetWeaponComponent()->GetReserveAmmo(), Local.X, Local.Y, *GetNameSafe(Target.Get()));
            NextLog = Now + 1.0;
        }
        if (Phase == EPhase::Nav)
        {
            const bool bLeft = Path(-760), bRight = Path(760);
            if ((!bLeft || !bRight) && FPlatformTime::Seconds() - Since < 6) { return true; }
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_EASTERN_DEPOT phase=nav left=%d right=%d"), bLeft, bRight);
            Previous = Local;
            return bLeft && bRight ? Go(EPhase::Flank) : Finish(TEXT("depot_paths_missing"));
        }
        if (Phase == EPhase::Flank)
        {
            if (bDiagnostics && IsValid(Pawn->GetWeaponComponent()->GetEquippedRifle()))
            {
                FRotator Preview = FRotator::ZeroRotator;
                Sight(Pawn->GetWeaponComponent()->GetEquippedRifle(), Preview, true);
            }
            return FPlatformTime::Seconds() - Since < 24 ? Flank() : Finish(TEXT("flank_blocked"));
        }
        const int32 Accounted = State.EnemyCasualties + State.EnemyRoutedCount;
        if (State.CurrentWave != Wave)
        {
            if (Waited != Wave || State.CurrentWave != Wave + 1 || State.CurrentWave > 3 || State.LivingEnemyCount != 2 ||
                Accounted != 2 + Wave * 2 || State.bWaitingForWave) { return Finish(TEXT("bad_wave")); }
            Wave = State.CurrentWave;
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_EASTERN_DEPOT phase=wave wave=%d living=%d support=%d casualties=%d routed=%d"),
                Wave, State.LivingEnemyCount, State.LivingAllyCount, State.EnemyCasualties, State.EnemyRoutedCount);
            Go(EPhase::Fight, Wave == 2 ? TEXT("Wave2.png") : TEXT("Wave3.png"));
        }
        if (State.bWaitingForWave && Waited != Wave)
        {
            if (State.LivingEnemyCount || Accounted != 2 + Wave * 2) { return Finish(TEXT("wave_not_clear")); }
            Waited = Wave;
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_EASTERN_DEPOT phase=waiting wave=%d living=0"), Wave);
        }
        if (State.bSecuringObjective)
        {
            if (Wave != 3 || Waited != 2 || Accounted != 8 || State.ObjectiveSecureProgress < Progress)
            {
                return Finish(TEXT("invalid_secure_progress"));
            }
            if (State.ObjectiveSecureProgress > 0)
            {
                if (Local.Size2D() > 650 || !Grounded(*Pawn.Get())) { return Finish(TEXT("off_apron")); }
                if (HoldAt < 0) { HoldAt = Now; }
                if (!Progress || FMath::FloorToInt(State.ObjectiveSecureProgress) > FMath::FloorToInt(Progress))
                {
                    UE_LOG(LogTemp, Display, TEXT("BH_TEST_EASTERN_DEPOT phase=hold wave=3 progress=%.2f distance_cm=%.1f"),
                        State.ObjectiveSecureProgress, Local.Size2D());
                }
                Progress = State.ObjectiveSecureProgress;
                if (!bHoldFrame && Progress >= 3) { bHoldFrame = true; Go(EPhase::Fight, TEXT("Hold.png")); }
            }
        }
        return Engage(State, Now, bDiagnostics);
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
            Order = bResume ? War->GetCommittedOperationID() : War->GetCampaignProgression().LastAfterAction.OperationID;
            if (Order.IsNone() || War->HasCommittedOperation() != bResume || Original->WarTurnNumber != War->GetTurnNumber() ||
                Original->CampaignProgression.CompletedOperations != (bReview ? 5 : 4) ||
                (!bReview && Original->OperationSupportRoster.Num() != 2) ||
                (bResume && (Original->WarCommittedOperationID != Order || !Original->OpenWorldOperationState.bDepotResupplied)))
            {
                return Finish(TEXT("wrong_campaign"));
            }
            return Load(bResume ? EPhase::Inspect : EPhase::Report);
        }
        if (Phase == EPhase::Load)
        {
            if (Time - Since > 35) { return Finish(TEXT("load_timeout")); }
            if (!IsValid(Current) || Current == World.Get() || !Current->HasBegunPlay()) { return true; }
            if (!FirstLight(Current) || Current->GetGameInstance() != Game.Get()) { return Finish(TEXT("wrong_world")); }
            auto* Controller = Current->GetFirstPlayerController();
            auto* Character = IsValid(Controller) ? Cast<ABHCharacter>(Controller->GetPawn()) : nullptr;
            if (!IsValid(Character) || !Controller->IsLocalController() || !Character->IsRuntimeWarOperation() ||
                (AfterLoad == EPhase::Report ? !Character->IsMissionComplete() : !Character->GetOpenWorldOperationState().bOperationActivated))
            {
                return true;
            }
            World = Current;
            Pawn = Character;
            PC = Controller;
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
        case EPhase::Continue: return Enter() && Go(EPhase::Orders);
        case EPhase::Orders:
        case EPhase::Deploy:
        case EPhase::Confirm: return Time - Since < 0.4 || Map(*War);
        case EPhase::Inspect: return Time - Since < 0.5 || Inspect(*War);
        case EPhase::Reload: bReloaded = true; return Load(EPhase::Inspect);
        case EPhase::Aim: return Time - Since < 5 ? Aim() : Finish(TEXT("station_blocked"));
        case EPhase::Interact: Press(EKeys::F); bServiced = true; return Go(EPhase::Inspect);
        case EPhase::Nav:
        case EPhase::Flank:
        case EPhase::Fight: return Field(*War);
        case EPhase::End:
            return Finish(bResume ? TEXT("eastern_depot_secured") : bReview ? TEXT("eastern_depot_restored") : TEXT("eastern_depot_refit"), true);
        default: return Finish(TEXT("invalid_phase"));
        }
    }
};

FAutoConsoleCommandWithWorld GDepotSmokeProbe(TEXT("BH.TestEasternDepot"),
    TEXT("Exercise the fifth First Light operation using an isolated offscreen save."),
    FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
    {
        const auto Probe = MakeShared<FDepotProbe>();
        if (!Probe->Isolated(World))
        {
            UE_LOG(LogTemp, Error, TEXT("BH_TEST_EASTERN_DEPOT result=failure detail=unsafe_fixture"));
            return;
        }
        FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda(
            [Probe](float DeltaTime) { return Probe->Poll(DeltaTime); }), 0.035f);
    }));
}
#endif
