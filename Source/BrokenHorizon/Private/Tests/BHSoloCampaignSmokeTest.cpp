#if WITH_DEV_AUTOMATION_TESTS

#include "BHAmmoSupply.h"
#include "BHCharacter.h"
#include "BHEnemySoldier.h"
#include "BHFirstLightBridge.h"
#include "BHFirstLightDepot.h"
#include "BHFirstLightPass.h"
#include "BHFirstLightShelter.h"
#include "BHHealthComponent.h"
#include "BHInjuryComponent.h"
#include "BHInteractable.h"
#include "BHMainMenuGameMode.h"
#include "BHMainMenuWidget.h"
#include "BHMissionCompleteWidget.h"
#include "BHOpenWorldOperationDirector.h"
#include "BHSaveGame.h"
#include "BHSaveLoadTestObserver.h"
#include "BHSaveSubsystem.h"
#include "BHSessionSubsystem.h"
#include "BHSupplyBase.h"
#include "BHWarMapWidget.h"
#include "BHWarSubsystem.h"
#include "BHWeaponComponent.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/Button.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PostProcessComponent.h"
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
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "HighResScreenshot.h"
#include "Input/Events.h"
#include "Input/HittestGrid.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/Material.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/SWindow.h"

namespace
{
struct FSoloCampaignProbe : TSharedFromThis<FSoloCampaignProbe>
{
    enum class EStep { Menu, Enter, Travel, Fresh, Map, Deploy, Order, Leave, Returning, Resume, Invalid,
        Confirm, Withdraw, Report, VerifyFailure, Acknowledge, Command, Dispatch, Defense, End };
    EStep Step = EStep::Menu;
    FString Scenario, Folder, Suffix, Shot;
    double Since = FPlatformTime::Seconds();
    const double Deadline = Since + 120;
    TWeakObjectPtr<UGameInstance> Game;
    TWeakObjectPtr<UWorld> World;
    TStrongObjectPtr<UBHSaveGame> Expected;
    TStrongObjectPtr<UBHSaveLoadTestObserver> ReadyObserver;
    TWeakObjectPtr<UWorld> ReadyWorld;
    TWeakObjectPtr<ABHCharacter> ReadyPlayer;
    const TCHAR* ReadyFailure = TEXT("missing_ready_event");
    TArray<uint8> InvalidPrimary, InvalidBackup;
    FName NewOrder;
    FName NextSector;
    EBHWarPriorityType NextType = EBHWarPriorityType::None;
    FName SupplySource;
    float SupplyBefore = 0.f;
    float Cost = 0.f;
    bool bConfirmed = false;
    bool bPickup = false;
    int32 PickupReserve = INDEX_NONE;

    bool IsReport() const { return Scenario == TEXT("Debrief") || Scenario == TEXT("Victory") || Scenario == TEXT("FailedReport"); }

    static bool IsMap(const UWorld* W, bool bMenu)
    {
        return IsValid(W) && W->WorldType == EWorldType::Game && W->GetNetMode() == NM_Standalone &&
            W->GetOutermost()->GetName() == (bMenu ? TEXT("/Game/BrokenHorizon/Maps/L_MainMenu") :
                TEXT("/Game/BrokenHorizon/Maps/L_FirstLight_Graybox"));
    }

    bool Isolated(UWorld* W)
    {
        const auto Reject = [](const TCHAR* Reason)
        {
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_SOLO_MENU phase=isolation reason=%s"), Reason);
            return false;
        };
        const TCHAR* Args = FCommandLine::Get();
        FGuid ID;
        if (!IsMap(W, true)) { return Reject(TEXT("standalone_menu_required")); }
        if (!FParse::Param(Args, TEXT("game")) || !FParse::Param(Args, TEXT("RenderOffscreen")) ||
            !FParse::Param(Args, TEXT("unattended")) || FParse::Param(Args, TEXT("NullRHI"))) { return Reject(TEXT("render_flags")); }
        if (!FParse::Value(Args, TEXT("BHTestSoloCase="), Scenario) ||
            (Scenario != TEXT("New") && Scenario != TEXT("Resume") && Scenario != TEXT("Backup") &&
                Scenario != TEXT("WrongMap") && Scenario != TEXT("Invalid") && Scenario != TEXT("Withdraw") && !IsReport()))
        {
            return Reject(TEXT("unknown_case"));
        }
        bPickup = FParse::Param(Args, TEXT("BHTestSoloPickup"));
        if (bPickup && Scenario != TEXT("New")) { return Reject(TEXT("pickup_requires_new")); }
        if (!FParse::Value(Args, TEXT("BHTestSaveSlotSuffix="), Suffix) || !Suffix.StartsWith(TEXT("Solo_")) ||
            !FGuid::ParseExact(Suffix.RightChop(5), EGuidFormats::Digits, ID) || !ID.IsValid()) { return Reject(TEXT("invalid_suffix")); }
        if (!FParse::Value(Args, TEXT("UserDir="), Folder) || FPaths::IsRelative(Folder)) { return Reject(TEXT("absolute_user_dir_required")); }
        const TCHAR* Cursor = Args;
        FString Token;
        while (FParse::Token(Cursor, Token, false))
        {
            if ((Token.StartsWith(TEXT("-BH")) || Token.StartsWith(TEXT("/BH")) || Token.StartsWith(TEXT("BH"))) &&
                Token != TEXT("-BHTestSaveSlotSuffix=") + Suffix && Token != TEXT("-BHTestSoloCase=") + Scenario &&
                !(bPickup && Token == TEXT("-BHTestSoloPickup")))
            {
                return Reject(TEXT("unexpected_test_flag"));
            }
        }
        FPaths::NormalizeDirectoryName(Folder);
        const FString Profile = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("Saved/TestUsers") / Suffix);
        if (!FPaths::IsSamePath(Folder, Profile)) { return Reject(TEXT("profile_mismatch")); }
        // ProjectSavedDir ends in a slash. IsSamePath keeps that trailing separator.
        FString SavedDir = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir());
        FPaths::NormalizeDirectoryName(SavedDir);
        if (!FPaths::IsSamePath(SavedDir, Profile / TEXT("Saved"))) { return Reject(TEXT("saved_dir_mismatch")); }
        TArray<FString> Frames;
        IFileManager::Get().FindFiles(Frames, *(Folder / TEXT("*.png")), true, false);
        if (!Frames.IsEmpty()) { return Reject(TEXT("existing_frames")); }
        Game = W->GetGameInstance();
        World = W;
        return Game.IsValid() || Reject(TEXT("missing_game_instance"));
    }

    void StopObserving()
    {
        if (!ReadyObserver.IsValid()) { return; }
        if (auto* Session = Game.IsValid() ? Game->GetSubsystem<UBHSessionSubsystem>() : nullptr)
        {
            Session->OnSessionStateChanged.RemoveDynamic(ReadyObserver.Get(), &UBHSaveLoadTestObserver::HandleSessionStateChanged);
        }
        ReadyObserver->OnSessionIdle = nullptr;
        ReadyObserver.Reset();
    }

    bool Finish(const TCHAR* Detail, bool bSuccess = false)
    {
        StopObserving();
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_SOLO_MENU result=%s case=%s detail=%s step=%d"),
            bSuccess ? TEXT("success") : TEXT("failure"), *Scenario, Detail, static_cast<int32>(Step));
        FPlatformMisc::RequestExitWithStatus(false, bSuccess ? 0 : 1);
        return false;
    }

    bool Go(EStep Next, const TCHAR* Image = nullptr)
    {
        Step = Next;
        Since = FPlatformTime::Seconds();
        if (Image)
        {
            Shot = Folder / Image;
            FScreenshotRequest::RequestScreenshot(Shot, true, false);
        }
        return true;
    }

    template<class T> T* Screen() const
    {
        TArray<UUserWidget*> Widgets;
        UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World.Get(), Widgets, T::StaticClass(), true);
        return Widgets.Num() == 1 && Widgets[0]->IsVisible() && Widgets[0]->GetOwningPlayer() == World->GetFirstPlayerController()
            ? Cast<T>(Widgets[0]) : nullptr;
    }

    static bool MenuKey(const FKey& Input = EKeys::Enter)
    {
        const uint32 Code = Input == EKeys::BackSpace ? 8 : 13;
        const FKeyEvent Key(Input, FModifierKeysState(), 0u, false, Code, Code);
        const bool bDown = FSlateApplication::Get().ProcessKeyDownEvent(Key);
        const bool bUp = FSlateApplication::Get().ProcessKeyUpEvent(Key);
        return bDown || bUp;
    }

    void MapKey(bool bPressed) const
    {
        World->GetFirstPlayerController()->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::M, bPressed ? IE_Pressed : IE_Released,
            bPressed ? 1.f : 0.f, -1, FInputDeviceId::CreateFromInternalId(0), false, World->GetGameViewport()->Viewport));
    }

    bool ReadSlot(bool bBackup, TArray<uint8>& Bytes) const
    {
        const FString Name = FString(bBackup ? TEXT("BrokenHorizon_Solo_Backup_") : TEXT("BrokenHorizon_Solo_")) + Suffix + TEXT(".sav");
        const FString File = FPaths::ProjectSavedDir() / TEXT("SaveGames") / Name;
        // Distinguish a missing slot from an existing empty/corrupt file.
        if (!IFileManager::Get().FileExists(*File)) { Bytes.Reset(); return true; }
        if (!FFileHelper::LoadFileToArray(Bytes, *File)) { return false; }
        Bytes.Add(1);
        return true;
    }

    bool CheckMenu(const UBHSaveSubsystem& Save, UBHWarSubsystem& War)
    {
        const auto* Menu = Screen<UBHMainMenuWidget>();
        if (!Menu || Save.IsSoloCampaign() || War.GetWorld() != World.Get() ||
            !World->GetAuthGameMode<ABHMainMenuGameMode>()) { return Finish(TEXT("menu_context")); }
        const bool bReturned = Step == EStep::Returning;
        int32 HitCount = 0;
        for (const TCHAR* Name : {TEXT("SoloCampaignButton"), TEXT("NewGameButton"), TEXT("ContinueButton"), TEXT("JoinCampaignButton"),
            TEXT("SettingsButton"), TEXT("QuitButton")})
        {
            const auto* Button = Cast<UButton>(Menu->GetWidgetFromName(Name));
            if (!Button || !Button->IsVisible()) { return Finish(TEXT("menu_button_missing")); }
            if (!Button->GetIsEnabled()) { continue; }
            const auto SlateButton = Button->GetCachedWidget();
            if (!SlateButton.IsValid()) { return Finish(TEXT("button_not_rendered")); }
            const auto Window = FSlateApplication::Get().FindWidgetWindow(SlateButton.ToSharedRef());
            if (!Window.IsValid()) { return Finish(TEXT("button_window_missing")); }
            const FVector2f Center = Button->GetTickSpaceGeometry().GetAbsolutePositionAtCoordinates(FVector2f(0.5f, 0.5f));
            const auto Path = Window->GetHittestGrid().GetBubblePath(Center, 0.f, false, 0);
            if (!Path.ContainsByPredicate([&](const auto& Hit) { return Hit.GetWidgetPtr() == SlateButton.Get(); }))
            {
                UE_LOG(LogTemp, Display, TEXT("BH_TEST_SOLO_MENU phase=mismatch reason=hit_test button=%s center=%.1f,%.1f"),
                    Name, Center.X, Center.Y);
                return Finish(TEXT("button_obstructed"));
            }
            ++HitCount;
        }
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_SOLO_MENU phase=hit_test stage=%s enabled=%d clear=1"),
            bReturned ? TEXT("returned") : TEXT("menu"), HitCount);
        const int32 Turn = War.GetTurnNumber();
        const float Accumulator = War.GetSimulationAccumulator();
        // Cross a turn boundary with a nonzero remainder, including on the return trip.
        War.Tick(War.GetCurrentSimulationIntervalSeconds() + 1.f);
        const bool bFrozen = Turn == War.GetTurnNumber() && Accumulator == War.GetSimulationAccumulator();
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_SOLO_MENU phase=menu_clock stage=%s turn=%d accumulator=%.3f frozen=%d"),
            bReturned ? TEXT("returned") : TEXT("menu"), Turn, Accumulator, bFrozen);
        if (!bFrozen) { return Finish(TEXT("menu_advanced_war")); }
        const bool bNew = Scenario == TEXT("New") && !bReturned;
        const bool bInvalid = Scenario == TEXT("Invalid");
        const bool bWrongMap = Scenario == TEXT("WrongMap");
        const bool bBackup = Scenario == TEXT("Backup") || bWrongMap;
        if (bWrongMap)
        {
            const FString Slot = TEXT("BrokenHorizon_Solo_") + Suffix;
            TArray<uint8> Existing;
            if (Step != EStep::Menu || !ReadSlot(false, Existing) || !Existing.IsEmpty() ||
                UGameplayStatics::DoesSaveGameExist(Slot, 0)) { return Finish(TEXT("wrong_map_primary_exists")); }
            // Only the isolated primary is written. The expected First Light backup is read afresh below.
            auto* Fixture = UBHSaveSubsystem::ReadSoloBackupForTest();
            if (!IsValid(Fixture) || Fixture->SavedLevelName != TEXT("L_FirstLight_Graybox"))
            {
                return Finish(TEXT("wrong_map_backup_invalid"));
            }
            Fixture->SavedLevelName = TEXT("L_BrokenHorizon_World");
            if (!UGameplayStatics::SaveGameToSlot(Fixture, Slot, 0)) { return Finish(TEXT("wrong_map_write_failed")); }
            const auto* Primary = UBHSaveSubsystem::ReadPrimaryForTest(true);
            if (!IsValid(Primary) || Primary->SavedLevelName != Fixture->SavedLevelName)
            {
                return Finish(TEXT("wrong_map_primary_unreadable"));
            }
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_SOLO_MENU phase=wrong_map case=WrongMap primary=%s readable=1"),
                *Primary->SavedLevelName.ToString());
        }
        const auto Info = Save.GetSoloCampaignSummary();
        const auto* Solo = Cast<UButton>(Menu->GetWidgetFromName(TEXT("SoloCampaignButton")));
        const auto* Label = Solo ? Cast<UTextBlock>(Solo->GetContent()) : nullptr;
        const auto* Focus = bInvalid ? Cast<UButton>(Menu->GetWidgetFromName(TEXT("SettingsButton"))) : Solo;
        const FString Text = Label ? Label->GetText().ToString().ToUpper() : FString();
        if (!Solo || !Solo->IsVisible() || Solo->GetIsEnabled() == bInvalid || !Focus || !Focus->HasKeyboardFocus() ||
            !Focus->GetIsEnabled() || Text.IsEmpty() || (!bInvalid && !Text.Contains(bNew ? TEXT("START SOLO") : TEXT("CONTINUE SOLO"))) ||
            Info.bExists == bNew || Info.bAvailable == bInvalid || Info.bFromBackup != bBackup) { return Finish(TEXT("wrong_solo_button")); }
        const auto* Hosted = UBHSaveSubsystem::ReadPrimaryForTest();
        if (Hosted && (War.GetTurnNumber() != Hosted->WarTurnNumber ||
            War.GetCampaignProgression().CampaignMerit != Hosted->CampaignProgression.CampaignMerit ||
            War.GetCommittedOperationID() != Hosted->WarCommittedOperationID)) { return Finish(TEXT("hosted_context_lost")); }
        if (bInvalid)
        {
            if (!ReadSlot(false, InvalidPrimary) || !ReadSlot(true, InvalidBackup)) { return Finish(TEXT("invalid_slot_unreadable")); }
        }
        else if (!bNew)
        {
            Expected.Reset(bBackup ? UBHSaveSubsystem::ReadSoloBackupForTest() : UBHSaveSubsystem::ReadPrimaryForTest(true));
            if (!Expected.IsValid() || Expected->SavedLevelName != FName(TEXT("L_FirstLight_Graybox")) ||
                Info.bVictory != (!Expected->WarSectorStates.IsEmpty() &&
                    !Expected->WarSectorStates.ContainsByPredicate([](const auto& S) { return S.Owner != EBHWarFaction::Friendly; })) ||
                Info.Turn != Expected->WarTurnNumber || Info.Merit != Expected->CampaignProgression.CampaignMerit ||
                Info.Operations != Expected->CampaignProgression.CompletedOperations ||
                (bReturned && Expected->WarCommittedOperationID != NewOrder)) { return Finish(TEXT("wrong_solo_summary")); }
        }
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_SOLO_MENU phase=%s case=%s exists=%d available=%d backup=%d victory=%d turn=%d operations=%d merit=%d focus=%s label=%s"),
            bReturned ? TEXT("returned") : TEXT("menu"), *Scenario, Info.bExists, Info.bAvailable, Info.bFromBackup, Info.bVictory,
            Info.Turn, Info.Operations, Info.Merit, bInvalid ? TEXT("settings") : TEXT("solo"),
            bInvalid ? TEXT("disabled") : bNew ? TEXT("start") : TEXT("continue"));
        return Go(bInvalid ? EStep::Invalid : EStep::Enter, bReturned ? TEXT("Returned.png") : TEXT("Menu.png"));
    }

    static bool Playable(const ABHCharacter& Player, const APlayerController& PC)
    {
        const auto* M = Player.GetCharacterMovement();
        return Player.InputEnabled() && !PC.IsMoveInputIgnored() && !PC.IsLookInputIgnored() && !Player.IsWarMapOpen() &&
            IsValid(M) && M->IsMovingOnGround() && M->CurrentFloor.IsWalkableFloor() && !Player.GetAttachParentActor();
    }

    bool PickupRecorded(const UBHSaveGame& Data) const
    {
        return Data.ConsumedWorldItemIDs.Contains(FName(TEXT("FirstLightAmmoSupply"))) &&
            PickupReserve != INDEX_NONE && Data.SavedReserveAmmo == PickupReserve;
    }

    bool CheckPickup(ABHCharacter& Player)
    {
        const auto* Weapon = Player.GetWeaponComponent();
        for (TActorIterator<ABHAmmoSupply> It(World.Get()); It; ++It)
        {
            auto* Case = *It;
            if (Case->GetPersistenceID() != TEXT("FirstLightAmmoSupply")) { continue; }
            if (Case->IsRuntimeSupply() || Case->IsConsumed() || Case->IsHidden() || !IsValid(Weapon)) { return false; }
            const int32 Before = Weapon->GetReserveAmmo();
            const int32 Grant = Case->GetReserveAmmoAmount();
            // Leave room for a second grant so the ammo cap cannot mask a duplicate pickup.
            if (Weapon->GetMaxReserveAmmo() - Before <= Grant) { return false; }
            const auto Interact = [&]()
            {
                if (!IsValid(Case) || !Case->GetClass()->ImplementsInterface(UBHInteractable::StaticClass())) { return false; }
                IBHInteractable::Execute_Interact(Case, &Player);
                return IsValid(Case) && Case->IsConsumed() && Case->IsHidden();
            };
            if (!Interact()) { return false; }
            PickupReserve = Weapon->GetReserveAmmo();
            if (PickupReserve != Before + Grant || !Interact()) { return false; }
            const int32 Repeat = Weapon->GetReserveAmmo();
            const auto* Primary = UBHSaveSubsystem::ReadPrimaryForTest(true);
            if (Repeat != PickupReserve || !IsValid(Primary) || !PickupRecorded(*Primary)) { return false; }
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_SOLO_MENU phase=pickup id=FirstLightAmmoSupply before=%d after=%d repeat=%d consumed=1"),
                Before, PickupReserve, Repeat);
            return true;
        }
        return false;
    }

    bool CheckSupplies(const TCHAR* Stage) const
    {
        const bool bFresh = Step == EStep::Fresh;
        TArray<uint8> Primary, Backup, After;
        if (bFresh && (!ReadSlot(false, Primary) || !ReadSlot(true, Backup))) { return false; }
        const TSet<FName> Required{TEXT("FirstLightAmmoSupply"), TEXT("FirstLightMedicalSupply"),
            TEXT("FirstLightArmorPlateSupply"), TEXT("FirstLightHelmetSupply")};
        TSet<FName> Seen;
        int32 Consumed = 0;
        for (TActorIterator<ABHSupplyBase> It(World.Get()); It; ++It)
        {
            const FName ID = It->GetPersistenceID();
            if (!Required.Contains(ID)) { continue; }
            if (Seen.Contains(ID) || It->IsRuntimeSupply()) { return false; }
            Seen.Add(ID);
            const bool bConsumed = !bFresh && Expected->ConsumedWorldItemIDs.Contains(ID);
            Consumed += bConsumed;
            const auto* Mesh = Cast<UStaticMeshComponent>(It->GetDefaultSubobjectByName(TEXT("SupplyMesh")));
            const auto Finished = [](const UPrimitiveComponent* Part)
            {
                const auto* Material = IsValid(Part) ? Part->GetMaterial(0) : nullptr;
                return IsValid(Material) && IsValid(Material->GetMaterial()) && !Material->GetMaterial()->IsDefaultMaterial();
            };
            const bool bFinished = Finished(Mesh);
            const bool bDressed = bFinished && Mesh->ComponentHasTag(TEXT("BH_FL_StoreTarget"));
            TInlineComponentArray<UPrimitiveComponent*> Parts(*It);
            const auto Matches = [&](bool bUsed)
            {
                if (!bFinished || !Mesh->IsRegistered() || !Mesh->GetStaticMesh() || It->IsConsumed() != bUsed ||
                    It->IsHidden() != bUsed || Mesh->ShouldRender() != (!bDressed && !bUsed) ||
                    Mesh->GetCollisionEnabled() != (bUsed ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryOnly) ||
                    Mesh->GetCollisionResponseToChannel(ECC_Visibility) != ECR_Block ||
                    Mesh->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Ignore) { return false; }
                bool bTrim = false;
                for (const auto* Part : Parts)
                {
                    if (!Part->ComponentHasTag(TEXT("BHCaseTrim"))) { continue; }
                    if (Part->ComponentHasTag(TEXT("BH_FL_StoreModel")) != bDressed ||
                        (bDressed && (Part->GetAttachParent() != Mesh || Part->GetGenerateOverlapEvents()))) { return false; }
                    if (!Part->IsRegistered() || Part->ShouldRender() == bUsed || !Finished(Part) ||
                        Part->GetCollisionEnabled() != ECollisionEnabled::NoCollision || Part->CanEverAffectNavigation()) { return false; }
                    bTrim = true;
                }
                return bTrim;
            };
            bool bValid = Matches(bConsumed);
            if (bFresh && bValid)
            {
                // Restore presentation only. Interaction would award items and write a real pickup record.
                It->RestoreConsumedState(true);
                bValid = Matches(true);
                It->RestoreConsumedState(false);
                bValid &= Matches(false);
            }
            if (!bValid)
            {
                UE_LOG(LogTemp, Display, TEXT("BH_TEST_SOLO_MENU phase=mismatch reason=supply id=%s consumed=%d finished=%d"),
                    *ID.ToString(), bConsumed, bFinished);
                return false;
            }
        }
        const bool bUnchanged = !bFresh || (ReadSlot(false, After) && Primary == After && ReadSlot(true, After) && Backup == After);
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_SOLO_MENU phase=supplies stage=%s placed=%d consumed=%d toggled=%d unchanged=%d"),
            Stage, Seen.Num(), Consumed, bFresh, bUnchanged);
        return Seen.Num() == Required.Num() && bUnchanged;
    }

    bool CheckGarrison(const TCHAR* Stage, const ABHCharacter& Player, const UBHSaveGame* Paid) const
    {
        // CaptureSaveState counts tracked units only. Include untracked level actors in this independent census.
        const auto Live = Player.GetOpenWorldOperationState();
        int32 Authored = 0, Dynamic = 0, Other = 0, Passive = 0, Inconsistent = 0;
        for (TActorIterator<ABHEnemySoldier> It(Player.GetWorld()); It; ++It)
        {
            if (It->GetCombatFaction() != EBHCombatFaction::Hostile || It->IsDead() || It->IsSurrendered()) { continue; }
            if (!It->IsOperationGarrisonActive() && It->IsHidden() && !It->GetActorEnableCollision() &&
                !It->CanBeDamaged() && !It->IsHostileTo(&Player))
            {
                ++Passive;
                continue;
            }
            if (!It->IsHostileTo(&Player) || It->IsHidden() || !It->GetActorEnableCollision() || !It->CanBeDamaged())
            {
                ++Inconsistent;
                continue;
            }
            if (It->ActorHasTag(TEXT("BH_Auto_AttackA_Garrison"))) { ++Authored; }
            else if (It->HasAnyFlags(RF_Transient)) { ++Dynamic; }
            else { ++Other; }
        }
        const int32 Physical = Authored + Dynamic + Other;
        const int32 Saved = IsValid(Paid) ? Paid->OpenWorldOperationState.LivingEnemyCount : INDEX_NONE;
        const FName Ammo(TEXT("FirstLightAmmoSupply"));
        const auto* Save = Game->GetSubsystem<UBHSaveSubsystem>();
        const bool bConsumed = IsValid(Save) && Save->IsWorldItemConsumed(Ammo);
        const auto Matches = [&](const UBHSaveGame& Data)
        {
            const auto& Disk = Data.OpenWorldOperationState;
            return Disk.bOperationActivated && Physical == Disk.LivingEnemyCount && Live.CurrentWave == Disk.CurrentWave &&
                Live.bWaitingForWave == Disk.bWaitingForWave && Live.bSecuringObjective == Disk.bSecuringObjective &&
                Live.bReturningToStaging == Disk.bReturningToStaging && Data.ConsumedWorldItemIDs.Contains(Ammo) == bConsumed;
        };
        // Withdraw and the subsequent deployment start with a full wave and the previously used ammo case.
        // A normal resume can instead be between waves or on the walk back with no hostiles remaining.
        const bool bOpening = Physical > 0 && Live.CurrentWave == 1 && !Live.bWaitingForWave && bConsumed;
        const bool bValid = IsValid(Save) && IsValid(Paid) && Matches(*Paid) && (Scenario == TEXT("FailedReport") || Matches(*Expected.Get())) &&
            (Scenario == TEXT("Resume") || bOpening) && !Inconsistent && Live.bOperationActivated && Physical == Live.LivingEnemyCount &&
            Player.GetAssignedWarSectorID() == TEXT("KoronaCrossroads") && Player.GetAssignedWarPriorityType() == EBHWarPriorityType::Attack;
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_SOLO_MENU phase=garrison case=%s stage=%s director=%d physical=%d authored=%d dynamic=%d other=%d passive=%d saved=%d wave=%d consumed=%d success=%d inconsistent=%d waiting=%d securing=%d returning=%d"),
            *Scenario, Stage, Live.LivingEnemyCount, Physical, Authored, Dynamic, Other, Passive, Saved, Live.CurrentWave, bConsumed, bValid,
            Inconsistent, Live.bWaitingForWave, Live.bSecuringObjective, Live.bReturningToStaging);
        return bValid;
    }

    bool CheckScene(const TCHAR* Stage, const ABHCharacter& Player) const
    {
        // Use the saved position to tell a completed campaign at the radio from one already back home.
        const FVector Position = Step == EStep::Resume ? Expected->PlayerTransform.GetLocation() : Player.GetActorLocation();
        const bool bPass = ABHFirstLightPass::ContainsPosition(Position, FVector(-17500, -4500, 40));
        const bool bBridge = ABHFirstLightBridge::ContainsPosition(Position, FVector(-4700, -1800, 40));
        const bool bDepot = ABHFirstLightDepot::ContainsPosition(Position, FVector(9000, 5500, 40));
        const bool bCorridor = FBox(FVector(-300, -1500, -100), FVector(8700, 1500, 900)).IsInsideOrOn(Position);
        if (bPickup && Step == EStep::Resume && (!bCorridor || !PickupRecorded(*Expected.Get()))) { return false; }
        const bool bAnySite = Step == EStep::Resume || Scenario == TEXT("FailedReport");
        if (bAnySite && !bCorridor && !bPass && !bBridge && !bDepot) { return true; }
        const auto* Required = bPass ? ABHFirstLightPass::StaticClass() : bBridge ? ABHFirstLightBridge::StaticClass() :
            bDepot ? ABHFirstLightDepot::StaticClass() : ABHFirstLightShelter::StaticClass();
        int32 Visible = 0, Skies = 0, Collision = 0, Navigation = 0, Staged = 0;
        bool bSite = false, bSky = false, bPost = false, bHaze = false, bStagedVisible = true;
        for (TActorIterator<ABHFirstLightSite> It(World.Get()); It; ++It)
        {
            const auto* Sky = It->FindComponentByClass<USkyAtmosphereComponent>();
            const bool bRegisteredSky = IsValid(Sky) && Sky->IsRegistered();
            Skies += bRegisteredSky;
            if (It->IsA<ABHFirstLightShelter>())
            {
                TInlineComponentArray<UPrimitiveComponent*> Pieces(*It);
                for (const auto* Piece : Pieces)
                {
                    Collision += Piece->GetCollisionEnabled() != ECollisionEnabled::NoCollision;
                    Navigation += Piece->CanEverAffectNavigation();
                    if (Piece->ComponentHasTag(TEXT("BHStagedSurvivor")))
                    {
                        ++Staged;
                        bStagedVisible &= Piece->IsRegistered() && Piece->ShouldRender();
                    }
                }
            }
            if (It->IsHidden()) { continue; }
            ++Visible;
            if (!It->IsA(Required)) { continue; }
            bSite = bCorridor ? It->GetOwner() == &Player : Player.IsOverlappingActor(*It);
            bSky = bRegisteredSky && Sky->ShouldRender();
            const auto* Grade = It->FindComponentByClass<UPostProcessComponent>();
            const auto* Fog = It->FindComponentByClass<UExponentialHeightFogComponent>();
            bPost = IsValid(Grade) && Grade->IsRegistered() && Grade->bEnabled && Grade->BlendWeight > 0;
            bHaze = IsValid(Fog) && Fog->IsRegistered() && Fog->ShouldRender() && Fog->FogDensity > 0;
        }
        for (TActorIterator<ANavMeshBoundsVolume> It(World.Get()); It; ++It)
        {
            Navigation += IsValid(Cast<ABHFirstLightShelter>(It->GetOwner()));
        }
        const auto* Move = Player.GetCharacterMovement();
        const auto* Ground = IsValid(Move) ? Cast<UStaticMeshComponent>(Move->CurrentFloor.HitResult.GetComponent()) : nullptr;
        const auto* Surface = IsValid(Ground) ? Ground->GetMaterial(0) : nullptr;
        const bool bFloor = IsValid(Surface) && IsValid(Surface->GetMaterial()) && !Surface->GetMaterial()->IsDefaultMaterial() &&
            Ground->ShouldRender() && Move->CurrentFloor.IsWalkableFloor() && IsValid(Ground->GetOwner()) &&
            (bCorridor ? Ground->GetOwner()->ActorHasTag(TEXT("BH_Auto_FirstLight")) : Ground->GetOwner()->IsA(Required));
        const int32 ExpectedStaged = bCorridor && Player.IsCampaignEpilogueAcknowledged() ? Player.GetOperationSupportRoster().Num() : 0;
        const bool bLocation = bAnySite || (Step == EStep::Report ? bPass : bCorridor);
        const bool bValid = bLocation && bSite && Visible == 1 && bSky && Skies == 1 && bHaze && (!bCorridor || (bFloor && bPost)) &&
            !Collision && !Navigation && Staged == ExpectedStaged && bStagedVisible;
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_SOLO_MENU phase=scene stage=%s site=%s visible=%d sky=%d post=%d haze=%d floor=%d collision=%d nav=%d staged=%d success=%d"),
            Stage, bPass ? TEXT("pass") : bBridge ? TEXT("bridge") : bDepot ? TEXT("depot") : TEXT("corridor"),
            Visible, Skies, bPost, bHaze, bFloor, Collision, Navigation, Staged, bValid);
        if (bValid && bCorridor && (Step == EStep::Fresh || Step == EStep::Resume || Scenario == TEXT("FailedReport"))) { return CheckSupplies(Stage); }
        return bValid;
    }

    static bool SameKit(const ABHCharacter& Player, const UBHSaveGame& Data, bool bCheckPosition = true)
    {
        const auto* H = Player.GetHealthComponent();
        const auto* I = Player.GetInjuryComponent();
        const auto* W = Player.GetWeaponComponent();
        const auto Location = Player.GetActorLocation();
        const auto Saved = Data.PlayerTransform.GetLocation();
        if (!IsValid(H) || !IsValid(I) || !IsValid(W) || H->IsDead() || !FMath::IsNearlyEqual(H->GetCurrentHealth(), Data.SavedHealth, 0.01f) ||
            !FMath::IsNearlyEqual(I->GetBodyArmorDurability(), Data.SavedBodyArmorDurability, 0.01f) ||
            !FMath::IsNearlyEqual(I->GetHelmetDurability(), Data.SavedHelmetDurability, 0.01f) ||
            I->GetFieldDressingCount() != Data.SavedFieldDressingCount || I->GetMedkitCount() != Data.SavedMedkitCount ||
            W->GetMagazineAmmo() != Data.SavedMagazineAmmo || W->GetReserveAmmo() != Data.SavedReserveAmmo ||
            Player.GetFragGrenadeCount() != Data.SavedFragGrenadeCount || Player.GetSmokeGrenadeCount() != Data.SavedSmokeGrenadeCount ||
            Player.GetEngineeringChargeCount() != Data.SavedEngineeringChargeCount ||
            Player.HasKeycard(TEXT("RedKeycard")) != Data.OwnedKeycardIDs.Contains(FName(TEXT("RedKeycard"))) ||
            Player.GetCollectedKeycardPersistenceIDs().Contains(FName(TEXT("FirstLightRedKeycard"))) !=
                Data.CollectedKeycardPersistenceIDs.Contains(FName(TEXT("FirstLightRedKeycard"))) ||
            (bCheckPosition && (FVector::Dist2D(Location, Saved) > 65 || FMath::Abs(Location.Z - Saved.Z) > 80)))
        {
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_SOLO_MENU phase=mismatch reason=loadout_or_position live=%s saved=%s health=%.2f/%.2f ammo=%d/%d"),
                *Location.ToCompactString(), *Saved.ToCompactString(), H ? H->GetCurrentHealth() : -1.f, Data.SavedHealth,
                W ? W->GetMagazineAmmo() : -1, Data.SavedMagazineAmmo);
            return false;
        }
        const auto Members = Player.GetOperationSupportRoster();
        TSet<FName> Seen;
        const auto RosterMismatch = [&]()
        {
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_SOLO_MENU phase=mismatch reason=roster live=%d saved=%d"),
                Members.Num(), Data.OperationSupportRoster.Num());
            const auto LogRoster = [](const TCHAR* Source, const auto& Roster)
            {
                for (const auto& Soldier : Roster)
                {
                    UE_LOG(LogTemp, Display, TEXT("BH_TEST_SOLO_MENU phase=roster source=%s id=%s role=%d incapacitated=%d health=%.2f magazine=%d reserve=%d grenades=%d"),
                        Source, *Soldier.MemberID.ToString(), static_cast<int32>(Soldier.Archetype), Soldier.bIncapacitated,
                        Soldier.Health, Soldier.MagazineAmmo, Soldier.ReserveAmmo, Soldier.FragGrenades);
                }
            };
            LogRoster(TEXT("live"), Members);
            LogRoster(TEXT("saved"), Data.OperationSupportRoster);
            return false;
        };
        if (Members.Num() != Data.OperationSupportRoster.Num()) { return RosterMismatch(); }
        for (const auto& Member : Members)
        {
            if (Member.MemberID.IsNone() || Seen.Contains(Member.MemberID) ||
                !Data.OperationSupportRoster.ContainsByPredicate([&](const auto& Other)
                {
                    return Member.MemberID == Other.MemberID && Member.Archetype == Other.Archetype &&
                        Member.bIncapacitated == Other.bIncapacitated && FMath::IsNearlyEqual(Member.Health, Other.Health, 0.01f) &&
                        Member.MagazineAmmo == Other.MagazineAmmo && Member.ReserveAmmo == Other.ReserveAmmo &&
                        Member.FragGrenades == Other.FragGrenades;
                })) { return RosterMismatch(); }
            Seen.Add(Member.MemberID);
        }
        return true;
    }

    static bool SameBalances(const UBHWarSubsystem& War, const UBHSaveGame& Data, FName Source = NAME_None, float Debit = 0.f)
    {
        if (Data.WarSectorStates.Num() != War.GetSectorStates().Num()) { return false; }
        for (const auto& Sector : Data.WarSectorStates)
        {
            const auto Live = War.GetSectorState(Sector.SectorID);
            const float Balance = Sector.Supply - (Source == Sector.SectorID ? Debit : 0.f);
            if (Live.SectorID != Sector.SectorID || Live.Owner != Sector.Owner ||
                !FMath::IsNearlyEqual(Live.Supply, Balance, 0.001f)) { return false; }
        }
        return true;
    }

    static bool SameCampaign(const UBHWarSubsystem& War, const UBHSaveGame& Data, FName Source = NAME_None, float Debit = 0.f)
    {
        const auto Progress = War.GetCampaignProgression();
        return War.GetTurnNumber() == Data.WarTurnNumber && SameBalances(War, Data, Source, Debit) &&
            FBHCampaignProgressionState::StaticStruct()->CompareScriptStruct(&Progress, &Data.CampaignProgression, 0);
    }

    bool Restored(const ABHCharacter& Player, const UBHWarSubsystem& War, const UBHSaveGame& Data) const
    {
        const bool bReport = (IsReport() && Step == EStep::Travel) || Step == EStep::VerifyFailure;
        const bool bFailed = bReport && (Scenario == TEXT("FailedReport") || Scenario == TEXT("Withdraw"));
        if (!SameKit(Player, Data) || !SameCampaign(War, Data) || War.GetCommittedOperationID() != Data.WarCommittedOperationID ||
            Player.IsCampaignEpilogueAcknowledged() != Data.bCampaignEpilogueAcknowledged ||
            Player.IsRuntimeWarOperation() != Data.bRuntimeWarOperation ||
            Player.IsMissionComplete() != (bReport && !bFailed) || Player.IsMissionFailed() != bFailed)
        {
            return false;
        }
        int32 Directors = 0;
        for (TActorIterator<ABHOpenWorldOperationDirector> It(Player.GetWorld()); It; ++It)
        {
            if (It->IsOperationInProgress() && It->IsOperationActivated()) { ++Directors; }
        }
        if (bReport)
        {
            return Directors == 0 && Data.bMissionComplete != bFailed && Data.bMissionFailed == bFailed &&
                Data.bRuntimeWarOperation && !Data.bOperationDebriefAcknowledged &&
                !Data.bCampaignEpilogueAcknowledged && !Player.IsOperationDebriefAcknowledged() && !War.HasCommittedOperation() &&
                Data.WarCommittedOperationID.IsNone() && Player.GetMissionCompleteMessage().ToString() == Data.OperationDebrief.ToString();
        }
        if (Data.WarCommittedOperationID.IsNone())
        {
            return Directors == 0 && !Player.IsRuntimeWarOperation() &&
                (!Data.bCampaignEpilogueAcknowledged || (War.GetCampaignOutcome() == EBHWarCampaignOutcome::FriendlyVictory &&
                    War.GetCampaignProgression().SuccessfulOperations == 7 && !War.HasCommittedOperation()));
        }
        const auto State = Player.GetOpenWorldOperationState();
        const auto& Disk = Data.OpenWorldOperationState;
        return Directors == 1 && State.bOperationActivated && State.OperationID == Disk.OperationID &&
            State.OperationID == Data.WarCommittedOperationID && Player.GetAssignedWarSectorID() == Data.AssignedWarSectorID &&
            Player.GetAssignedWarPriorityType() == Data.AssignedWarPriorityType &&
            Player.GetAssignedWarSupplySourceSectorID() == Data.AssignedWarSupplySourceSectorID &&
            Player.GetCurrentObjectiveID() == Data.CurrentObjectiveID && State.OperationVariationIndex == Disk.OperationVariationIndex &&
            State.CurrentWave == Disk.CurrentWave && State.LivingEnemyCount == Disk.LivingEnemyCount &&
            State.LivingAllyCount == Disk.LivingAllyCount && State.bPassResupplied == Disk.bPassResupplied &&
            State.bSecuringObjective == Disk.bSecuringObjective && State.ObjectiveSecureProgress >= Disk.ObjectiveSecureProgress;
    }

    void LogPlayer(const TCHAR* Stage, const ABHCharacter& Player, const UBHWarSubsystem& War) const
    {
        const auto Progress = War.GetCampaignProgression();
        const auto* W = Player.GetWeaponComponent();
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_SOLO_MENU phase=%s case=%s operation=%s sector=%s turn=%d operations=%d merit=%d support=%d health=%.2f magazine=%d reserve=%d keycard=%d victory=%d controls=1 grounded=1"),
            Stage, *Scenario, *War.GetCommittedOperationID().ToString(), *Player.GetAssignedWarSectorID().ToString(), War.GetTurnNumber(),
            Progress.CompletedOperations, Progress.CampaignMerit, Player.GetOperationSupportRoster().Num(),
            Player.GetHealthComponent()->GetCurrentHealth(), W->GetMagazineAmmo(), W->GetReserveAmmo(), Player.HasKeycard(TEXT("RedKeycard")),
            War.GetCampaignOutcome() == EBHWarCampaignOutcome::FriendlyVictory);
    }

    bool CheckFailure(const ABHCharacter& Player, const UBHWarSubsystem& War)
    {
        const auto* Saved = UBHSaveSubsystem::ReadPrimaryForTest(true);
        const auto* Widget = Screen<UBHMissionCompleteWidget>();
        const auto* Text = Widget ? Cast<UTextBlock>(Widget->GetWidgetFromName(TEXT("MissionCompleteText"))) : nullptr;
        const FString Body = Text ? Text->GetText().ToString() : FString();
        const auto Progress = War.GetCampaignProgression();
        const auto& Last = Progress.LastAfterAction;
        const bool bLive = Scenario == TEXT("Withdraw");
        const FName Order = bLive ? Expected->WarCommittedOperationID : Expected->CampaignProgression.LastAfterAction.OperationID;
        const auto Roster = Player.GetOperationSupportRoster();
        for (const auto& Member : Roster)
        {
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_SOLO_MENU phase=survivor case=%s id=%s health=%.2f magazine=%d reserve=%d grenades=%d"),
                *Scenario, *Member.MemberID.ToString(), Member.Health, Member.MagazineAmmo, Member.ReserveAmmo, Member.FragGrenades);
        }
        const auto Failed = [](const auto& Event)
        {
            return Event.SectorID == TEXT("KoronaCrossroads") && Event.EventType == TEXT("OperationFailed");
        };
        if (!Saved || !Text || !Text->IsVisible() || !Widget->HasKeyboardFocus() || Player.IsWarMapOpen() ||
            !Restored(Player, War, *Saved) || Body != Saved->OperationDebrief.ToString() || !Body.Contains(TEXT("MISSION FAILED")) ||
            !Body.Contains(TEXT("ASSAULT REPELLED")) || !Body.Contains(TEXT("withdrew before the assault")) ||
            !Body.Contains(TEXT("NEXT DEPLOYMENT // RETURNING SUPPORT 2")) || Body.Contains(TEXT("RECRUIT A FIELD FIRETEAM")) ||
            Order.IsNone() || Last.OperationID != Order || Last.SectorID != TEXT("KoronaCrossroads") ||
            Last.OperationType != EBHWarPriorityType::Attack || Last.bSucceeded || Last.FriendlyCasualties || Last.TotalScore != 40 ||
            Progress.CompletedOperations != 1 || Progress.SuccessfulOperations != 0 || Progress.CampaignMerit != Last.TotalScore ||
            War.GetTurnNumber() != Expected->WarTurnNumber + (bLive ? 1 : 0) || !SameBalances(War, *Expected.Get()) ||
            War.GetRecentWarEvents().FilterByPredicate(Failed).Num() != 1 || Saved->WarEventHistory.FilterByPredicate(Failed).Num() != 1 ||
            Roster.Num() != 2 || !SameKit(Player, *Expected.Get()) || !Saved->ConsumedWorldItemIDs.Contains(FName(TEXT("FirstLightAmmoSupply"))))
        {
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_SOLO_MENU phase=mismatch reason=failed_report order=%s expected=%s score=%d merit=%d support=%d failed=%d focus=%d text=%s"),
                *Last.OperationID.ToString(), *Order.ToString(), Last.TotalScore, Progress.CampaignMerit, Roster.Num(),
                Player.IsMissionFailed(), Widget && Widget->HasKeyboardFocus(), *Body.Replace(TEXT("\n"), TEXT(" | ")));
            return Finish(TEXT("failure_report_mismatch"));
        }
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_SOLO_MENU phase=failed case=%s operation=%s sector=KoronaCrossroads turn=%d operations=1 successful=0 merit=%d score=%d support=2 losses=0 committed=0 focus=1"),
            *Scenario, *Order.ToString(), War.GetTurnNumber(), Progress.CampaignMerit, Last.TotalScore);
        return Go(bLive ? EStep::End : EStep::Acknowledge);
    }

    bool CheckReport(const ABHCharacter& Player, const UBHWarSubsystem& War)
    {
        const auto* Widget = Screen<UBHMissionCompleteWidget>();
        const auto* Text = Widget ? Cast<UTextBlock>(Widget->GetWidgetFromName(TEXT("MissionCompleteText"))) : nullptr;
        const FString Copy = Expected->OperationDebrief.ToString();
        const bool bVictory = Scenario == TEXT("Victory");
        const auto Progress = War.GetCampaignProgression();
        const auto& Last = Progress.LastAfterAction;
        const int32 Support = Expected->OperationSupportRoster.Num();
        // ConfigureStrategicMissionPresentation clears the live assignment when victory leaves no priority.
        // The after-action record still identifies the completed North Pass assault.
        const bool bAssigned = bVictory
            ? War.GetPriorityType() == EBHWarPriorityType::None && War.GetPrioritySectorID().IsNone() &&
                Player.GetAssignedWarSectorID().IsNone() && Player.GetAssignedWarSupplySourceSectorID().IsNone() &&
                Player.GetAssignedWarPriorityType() == EBHWarPriorityType::None
            : Player.GetAssignedWarSectorID() == Last.SectorID && Player.GetAssignedWarPriorityType() == Last.OperationType;
        const bool bBody = Text && Text->IsVisible() && Text->GetText().ToString() == Copy;
        const bool bFocused = Widget && Widget->HasKeyboardFocus();
        const bool bKit = SameKit(Player, *Expected.Get());
        const bool bCampaign = SameCampaign(War, *Expected.Get());
        const bool bCollected = Player.GetCollectedKeycardPersistenceIDs().Contains(FName(TEXT("FirstLightRedKeycard")));
        if (!bBody || !bFocused ||
            !Player.IsMissionComplete() || Player.IsOperationDebriefAcknowledged() || Player.IsCampaignEpilogueAcknowledged() ||
            !bKit || !bCampaign || War.HasCommittedOperation() ||
            Progress.CompletedOperations != (bVictory ? 7 : 1) || Progress.SuccessfulOperations != Progress.CompletedOperations ||
            !Last.bSucceeded || Last.TotalScore <= 0 || Last.OperationID.IsNone() || Last.OperationType != EBHWarPriorityType::Attack ||
            Last.SectorID != FName(bVictory ? TEXT("NorthPass") : TEXT("KoronaCrossroads")) ||
            War.GetSectorState(Last.SectorID).Owner != EBHWarFaction::Friendly || War.IsCampaignResolved() != bVictory ||
            !bAssigned || Support + Last.FriendlyCasualties != 2 || !Player.HasKeycard(TEXT("RedKeycard")) || !bCollected)
        {
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_SOLO_MENU phase=mismatch reason=report body=%d focus=%d complete=%d acknowledged=%d epilogue=%d kit=%d campaign=%d committed=%d resolved=%d last=%s type=%d score=%d wins=%d assigned=%s assigned_type=%d support=%d losses=%d keycard=%d collected=%d"),
                bBody, bFocused, Player.IsMissionComplete(), Player.IsOperationDebriefAcknowledged(), Player.IsCampaignEpilogueAcknowledged(),
                bKit, bCampaign, War.HasCommittedOperation(), War.IsCampaignResolved(), *Last.SectorID.ToString(), static_cast<int32>(Last.OperationType),
                Last.TotalScore, Progress.SuccessfulOperations, *Player.GetAssignedWarSectorID().ToString(),
                static_cast<int32>(Player.GetAssignedWarPriorityType()), Support, Last.FriendlyCasualties, Player.HasKeycard(TEXT("RedKeycard")), bCollected);
            return Finish(TEXT("wrong_debrief"));
        }
        if (bVictory ? (!Copy.Contains(TEXT("CAMPAIGN VICTORY // KORONA LIBERATED")) || Copy.Contains(TEXT("NEXT DEPLOYMENT")) ||
                !Copy.Contains(FString::Printf(TEXT("FINAL ROSTER // SURVIVING SUPPORT %d"), Support))) :
            (Support != 2 || !Copy.Contains(TEXT("STAGING SHELTER // PLAYERS 1/1 // SUPPORT 2 HOME, 0 LOST")) ||
                !Copy.Contains(TEXT("NEXT DEPLOYMENT // RETURNING SUPPORT 2"))))
        {
            return Finish(TEXT("wrong_report_text"));
        }
        if (bVictory && !CheckScene(TEXT("debrief"), Player)) { return Finish(TEXT("wrong_victory_scene")); }
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_SOLO_MENU phase=debrief case=%s operation=%s sector=%s turn=%d operations=%d merit=%d support=%d victory=%d focus=1"),
            *Scenario, *Last.OperationID.ToString(), *Last.SectorID.ToString(), War.GetTurnNumber(), Progress.CompletedOperations,
            Progress.CampaignMerit, Support, bVictory);
        return Go(EStep::Acknowledge, TEXT("Debrief.png"));
    }

    bool CheckCommand(const ABHCharacter& Player, const APlayerController& PC, const UBHWarSubsystem& War)
    {
        const auto* Map = Screen<UBHWarMapWidget>();
        const auto* Saved = UBHSaveSubsystem::ReadPrimaryForTest(true);
        const bool bVictory = Scenario == TEXT("Victory");
        const FName Sector = War.GetPrioritySectorID();
        const auto Type = War.GetPriorityType();
        const bool bSavedAcknowledgement = Saved && Saved->bOperationDebriefAcknowledged != bVictory &&
            Saved->bCampaignEpilogueAcknowledged == bVictory && Saved->WarCommittedOperationID.IsNone();
        const bool bCampaign = SameCampaign(War, *Expected.Get());
        const bool bKit = SameKit(Player, *Expected.Get());
        const bool bSavedCampaign = Saved && SameCampaign(War, *Saved);
        const bool bSavedKit = Saved && SameKit(Player, *Saved);
        if (!Map || !Map->HasKeyboardFocus() || !Player.IsWarMapOpen() || !PC.IsMoveInputIgnored() || !PC.IsLookInputIgnored() ||
            Screen<UBHMissionCompleteWidget>() || Player.IsMissionComplete() || Player.IsMissionFailed() || Player.IsRuntimeWarOperation() ||
            Player.IsOperationDebriefAcknowledged() == bVictory || Player.IsCampaignEpilogueAcknowledged() != bVictory ||
            !bSavedAcknowledgement || War.HasCommittedOperation() || !bSavedCampaign || !bCampaign || !bKit || !bSavedKit)
        {
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_SOLO_MENU phase=mismatch reason=command map=%d focus=%d move_locked=%d look_locked=%d report=%d complete=%d runtime=%d acknowledged=%d epilogue=%d saved_ack=%d committed=%d campaign=%d saved_campaign=%d kit=%d saved_kit=%d"),
                Player.IsWarMapOpen(), Map && Map->HasKeyboardFocus(), PC.IsMoveInputIgnored(), PC.IsLookInputIgnored(),
                Screen<UBHMissionCompleteWidget>() != nullptr, Player.IsMissionComplete(), Player.IsRuntimeWarOperation(),
                Player.IsOperationDebriefAcknowledged(), Player.IsCampaignEpilogueAcknowledged(), bSavedAcknowledgement,
                War.HasCommittedOperation(), bCampaign, bSavedCampaign, bKit, bSavedKit);
            return Finish(TEXT("acknowledgement_mismatch"));
        }
        if (bVictory)
        {
            if (!Sector.IsNone() || Type != EBHWarPriorityType::None || War.GetCampaignOutcome() != EBHWarCampaignOutcome::FriendlyVictory ||
                War.GetRecentWarEvents().FilterByPredicate([](const auto& E) { return E.EventType == TEXT("CampaignVictory"); }).Num() != 1)
            {
                return Finish(TEXT("epilogue_mismatch"));
            }
        }
        else
        {
            SupplySource = War.GetOperationSupplySource(Sector, Type);
            Cost = War.GetOperationSupplyCost(Sector, Type);
            SupplyBefore = War.GetSectorState(SupplySource).Supply;
            const bool bOffer = Scenario == TEXT("FailedReport")
                ? !Sector.IsNone() && (Type == EBHWarPriorityType::Attack || Type == EBHWarPriorityType::Defend)
                : Sector == TEXT("KoronaCrossroads") && Type == EBHWarPriorityType::Defend;
            if (!bOffer || SupplySource.IsNone() || Cost <= 0.f || !War.CanFundOperation(Sector, Type))
            {
                return Finish(TEXT("wrong_combat_offer"));
            }
            NextSector = Sector;
            NextType = Type;
        }
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_SOLO_MENU phase=command case=%s sector=%s type=%d source=%s cost=%.2f supply=%.2f turn=%d merit=%d support=%d acknowledged=1"),
            *Scenario, *Sector.ToString(), static_cast<int32>(Type), *SupplySource.ToString(), Cost, SupplyBefore,
            War.GetTurnNumber(), War.GetCampaignProgression().CampaignMerit, Player.GetOperationSupportRoster().Num());
        return Go(bVictory ? EStep::End : EStep::Dispatch, TEXT("Command.png"));
    }

    bool Dispatch(const ABHCharacter& Player, const UBHWarSubsystem& War)
    {
        const auto* Map = Screen<UBHWarMapWidget>();
        if (!Map || !Map->HasKeyboardFocus() || !Player.IsWarMapOpen() || War.HasCommittedOperation() || !MenuKey())
        {
            return Finish(TEXT("defense_input_failed"));
        }
        if (!War.HasCommittedOperation() && Player.IsWarMapOpen() && !bConfirmed)
        {
            bConfirmed = true;
            return Go(EStep::Dispatch);
        }
        // Compare the handoff synchronously, before live support can expend rounds.
        NewOrder = War.GetCommittedOperationID();
        const auto* Paid = UBHSaveSubsystem::ReadPrimaryForTest(true);
        const float After = War.GetSectorState(SupplySource).Supply;
        if (Scenario == TEXT("FailedReport") && NextSector == TEXT("KoronaCrossroads") && NextType == EBHWarPriorityType::Attack &&
            !CheckGarrison(TEXT("next"), Player, Paid)) { return Finish(TEXT("wrong_retry_garrison")); }
        if (NewOrder.IsNone() || NewOrder == Expected->CampaignProgression.LastAfterAction.OperationID ||
            War.GetCommittedOperationSectorID() != NextSector || War.GetCommittedOperationType() != NextType ||
            War.GetCommittedOperationSupplySourceSectorID() != SupplySource || !FMath::IsNearlyEqual(After, SupplyBefore - Cost, 0.001f) ||
            !SameCampaign(War, *Expected.Get(), SupplySource, Cost) || !SameKit(Player, *Expected.Get(), false) ||
            !Paid || !Restored(Player, War, *Paid) || Player.GetLivingFieldSquadCount() != 0 || !Player.GetFieldSquadMemberStates().IsEmpty() ||
            (Scenario == TEXT("FailedReport") && !Paid->ConsumedWorldItemIDs.Contains(FName(TEXT("FirstLightAmmoSupply")))))
        {
            return Finish(TEXT("defense_handoff_mismatch"));
        }
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_SOLO_MENU phase=debit case=%s source=%s before=%.2f cost=%.2f after=%.2f saved=1"),
            *Scenario, *SupplySource.ToString(), SupplyBefore, Cost, After);
        return Go(EStep::Defense);
    }

    const TCHAR* CheckRestore(const ABHCharacter& Character, const UBHWarSubsystem& War) const
    {
        const auto* Primary = UBHSaveSubsystem::ReadPrimaryForTest(true);
        const auto& Disk = Expected->OpenWorldOperationState;
        const bool bKoronaResume = Scenario == TEXT("Resume") && !Expected->WarCommittedOperationID.IsNone() &&
            Disk.bOperationActivated && Disk.OperationVariationIndex == 0 && Expected->AssignedWarSectorID == TEXT("KoronaCrossroads") &&
            Expected->AssignedWarPriorityType == EBHWarPriorityType::Attack;
        if ((Scenario == TEXT("Withdraw") || bKoronaResume) &&
            !CheckGarrison(TEXT("resumed"), Character, Primary)) { return TEXT("wrong_restored_garrison"); }
        if (!IsValid(Primary) || Primary->SavedLevelName != Expected->SavedLevelName ||
            !Restored(Character, War, *Expected.Get()) || !Restored(Character, War, *Primary)) { return TEXT("restore_mismatch"); }
        return nullptr;
    }

    void ObserveResume(UBHSessionSubsystem& Session)
    {
        // The first world tick after Idle can already spend support ammunition.
        ReadyObserver.Reset(NewObject<UBHSaveLoadTestObserver>());
        const TWeakPtr<FSoloCampaignProbe> Weak = AsShared();
        ReadyObserver->OnSessionIdle = [Weak]()
        {
            const auto Probe = Weak.Pin();
            if (!Probe || Probe->Step != EStep::Travel || !Probe->Game.IsValid() || Probe->ReadyWorld.IsValid()) { return; }
            UWorld* Applied = Probe->Game->GetWorld();
            if (!IsMap(Applied, false) || Applied == Probe->World.Get() || Applied->GetGameInstance() != Probe->Game.Get()) { return; }
            auto* Local = Applied->GetFirstPlayerController();
            auto* Character = IsValid(Local) ? Cast<ABHCharacter>(Local->GetPawn()) : nullptr;
            const auto* War = Probe->Game->GetSubsystem<UBHWarSubsystem>();
            const auto* Save = Probe->Game->GetSubsystem<UBHSaveSubsystem>();
            Probe->ReadyWorld = Applied;
            Probe->ReadyPlayer = Character;
            Probe->ReadyFailure = IsValid(Character) && IsValid(War) && IsValid(Save) && Save->IsSoloCampaign()
                ? Probe->CheckRestore(*Character, *War) : TEXT("invalid_ready_context");
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_SOLO_MENU phase=handoff case=Resume player=%s success=%d"),
                *GetNameSafe(Character), Probe->ReadyFailure == nullptr);
        };
        Session.OnSessionStateChanged.AddDynamic(ReadyObserver.Get(), &UBHSaveLoadTestObserver::HandleSessionStateChanged);
    }

    bool Poll()
    {
        const double Time = FPlatformTime::Seconds();
        const double Elapsed = Time - Since;
        if (Time > Deadline || !Game.IsValid() || !FSlateApplication::IsInitialized()) { return Finish(TEXT("timeout_or_game_lost")); }
        auto* Current = Game->GetWorld();
        auto* Session = Game->GetSubsystem<UBHSessionSubsystem>();
        auto* Save = Game->GetSubsystem<UBHSaveSubsystem>();
        auto* War = Game->GetSubsystem<UBHWarSubsystem>();
        if (!IsValid(Session) || !IsValid(Save) || !IsValid(War) || Session->GetSessionState() == EBHSessionState::Error)
        {
            return Finish(TEXT("session_error"));
        }
        if (Step == EStep::Travel || Step == EStep::Returning)
        {
            if (Elapsed > 40) { return Finish(TEXT("travel_timeout")); }
            if (!IsValid(Current) || Current == World.Get() || !Current->HasBegunPlay()) { return true; }
            const bool bMenu = Step == EStep::Returning;
            if (!IsMap(Current, bMenu) || Current->GetGameInstance() != Game.Get()) { return Finish(TEXT("wrong_destination")); }
            if (Session->IsOpeningSoloCampaign()) { return true; }
            if (Session->GetSessionState() != EBHSessionState::Idle) { return Finish(TEXT("unexpected_travel_state")); }
            if (bMenu && Current->GetTimeSeconds() < 0.6f) { return true; }
            World = Current;
            if (bMenu) { return CheckMenu(*Save, *War); }
            if (!Save->IsSoloCampaign()) { return Finish(TEXT("solo_context_lost")); }
            if (!Expected.IsValid()) { return Go(EStep::Fresh); }
            auto* Local = Current->GetFirstPlayerController();
            auto* Character = IsValid(Local) ? Cast<ABHCharacter>(Local->GetPawn()) : nullptr;
            if (!IsValid(Character)) { return Finish(TEXT("restore_mismatch")); }
            if (ReadyObserver.IsValid())
            {
                StopObserving();
                if (ReadyFailure) { return Finish(ReadyFailure); }
                if (ReadyWorld.Get() != Current || ReadyPlayer.Get() != Character) { return Finish(TEXT("ready_context_changed")); }
            }
            else if (const TCHAR* Failure = CheckRestore(*Character, *War)) { return Finish(Failure); }
            return Go(IsReport() ? EStep::Report : EStep::Resume);
        }
        if (!IsValid(Current) || Current != World.Get() || Current->GetNetMode() != NM_Standalone ||
            Session->GetSessionState() != EBHSessionState::Idle || Session->IsOpeningSoloCampaign()) { return Finish(TEXT("unexpected_session")); }
        if (!Shot.IsEmpty())
        {
            if (FScreenshotRequest::IsScreenshotRequested() || IFileManager::Get().FileSize(*Shot) <= 0) { return true; }
            Shot.Reset();
        }
        if (Step == EStep::Menu) { return Elapsed < 1 || !Current->HasBegunPlay() || CheckMenu(*Save, *War); }
        if (Step == EStep::Enter)
        {
            if (Scenario == TEXT("Resume") && Expected.IsValid() && !Expected->WarCommittedOperationID.IsNone()) { ObserveResume(*Session); }
            const auto* Menu = Screen<UBHMainMenuWidget>();
            const auto* Button = Menu ? Cast<UButton>(Menu->GetWidgetFromName(TEXT("SoloCampaignButton"))) : nullptr;
            if (!Button || !Button->HasKeyboardFocus() || !Button->GetIsEnabled() || !MenuKey() ||
                !Session->IsOpeningSoloCampaign() || !Save->IsSoloCampaign()) { return Finish(TEXT("solo_enter_failed")); }
            return Go(EStep::Travel);
        }
        if (Step == EStep::Invalid)
        {
            if (Elapsed < 1) { return true; }
            TArray<uint8> Primary, Backup;
            if (!Screen<UBHMainMenuWidget>() || Save->IsSoloCampaign() || !ReadSlot(false, Primary) || !ReadSlot(true, Backup) ||
                Primary != InvalidPrimary || Backup != InvalidBackup) { return Finish(TEXT("invalid_slot_changed")); }
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_SOLO_MENU phase=invalid case=Invalid menu=1 disabled=1 unchanged=1"));
            return Finish(TEXT("solo_invalid"), true);
        }

        auto* PC = Current->GetFirstPlayerController();
        auto* Player = IsValid(PC) ? Cast<ABHCharacter>(PC->GetPawn()) : nullptr;
        if (!IsMap(Current, false) || !Save->IsSoloCampaign() || !Current->GetGameViewport() || !Current->GetGameViewport()->Viewport ||
            !IsValid(Player) || !PC->IsLocalController() || !IsValid(Player->GetHealthComponent()) || !IsValid(Player->GetWeaponComponent()) ||
            Player->GetHealthComponent()->IsDead() || Elapsed > 12) { return Finish(TEXT("player_not_ready")); }
        switch (Step)
        {
        case EStep::Fresh:
            if (Elapsed < 0.8 || !Playable(*Player, *PC)) { return true; }
            if (War->HasCommittedOperation() || War->IsCampaignResolved() || War->GetCampaignProgression().CampaignMerit ||
                War->GetCampaignProgression().CompletedOperations || Player->IsRuntimeWarOperation() ||
                !Player->GetOperationSupportRoster().IsEmpty()) { return Finish(TEXT("new_inherited_campaign")); }
            if (!CheckScene(TEXT("first_light"), *Player)) { return Finish(TEXT("wrong_opening_scene")); }
            LogPlayer(TEXT("first_light"), *Player, *War);
            return Go(EStep::Map, TEXT("FirstLight.png"));
        case EStep::Map:
            MapKey(true);
            return Go(EStep::Deploy);
        case EStep::Deploy:
        case EStep::Confirm:
        case EStep::Withdraw:
        {
            if (Elapsed < (Step == EStep::Deploy ? 0.35 : 0.2)) { return true; }
            if (Step == EStep::Deploy) { MapKey(false); }
            const auto* Map = Screen<UBHWarMapWidget>();
            if (!Map || !Player->IsWarMapOpen() || !Map->HasKeyboardFocus() || !PC->IsMoveInputIgnored() ||
                !PC->IsLookInputIgnored()) { return Finish(TEXT("deployment_input_failed")); }
            if (Scenario == TEXT("Withdraw"))
            {
                const auto* Paid = UBHSaveSubsystem::ReadPrimaryForTest(true);
                if (!Paid || !Restored(*Player, *War, *Paid) || !Restored(*Player, *War, *Expected.Get()) ||
                    War->GetCommittedOperationID().IsNone() ||
                    War->GetCommittedOperationSectorID() != TEXT("KoronaCrossroads") || War->GetCommittedOperationType() != EBHWarPriorityType::Attack ||
                    Expected->CampaignProgression.CompletedOperations || Expected->CampaignProgression.CampaignMerit ||
                    Expected->OperationSupportRoster.Num() != 2 || !Paid->ConsumedWorldItemIDs.Contains(FName(TEXT("FirstLightAmmoSupply"))) ||
                    !Expected->ConsumedWorldItemIDs.Contains(FName(TEXT("FirstLightAmmoSupply"))))
                {
                    return Finish(TEXT("withdrawal_order_changed"));
                }
                if (Step == EStep::Confirm)
                {
                    UE_LOG(LogTemp, Display, TEXT("BH_TEST_SOLO_MENU phase=confirm case=Withdraw operation=%s turn=%d support=2 unchanged=1"),
                        *War->GetCommittedOperationID().ToString(), War->GetTurnNumber());
                    return Go(EStep::Withdraw, TEXT("Confirm.png"));
                }
                if (!MenuKey(EKeys::BackSpace)) { return Finish(TEXT("withdrawal_input_failed")); }
                return Go(Step == EStep::Deploy ? EStep::Confirm : EStep::Report);
            }
            if (!MenuKey()) { return Finish(TEXT("deployment_input_failed")); }
            return Go(EStep::Order);
        }
        case EStep::Order:
        {
            if (Elapsed < 0.35 || !Playable(*Player, *PC)) { return true; }
            const auto State = Player->GetOpenWorldOperationState();
            NewOrder = War->GetCommittedOperationID();
            if (!Player->IsRuntimeWarOperation() || NewOrder.IsNone() || State.OperationID != NewOrder ||
                !State.bOperationActivated || State.OperationVariationIndex != 0 || State.LivingEnemyCount <= 0 ||
                Player->GetAssignedWarSectorID() != TEXT("KoronaCrossroads") || Player->GetAssignedWarPriorityType() != EBHWarPriorityType::Attack ||
                State.LivingAllyCount != 2 || War->GetCampaignProgression().CampaignMerit) { return Finish(TEXT("wrong_first_order")); }
            if (!CheckScene(TEXT("order"), *Player)) { return Finish(TEXT("wrong_order_scene")); }
            LogPlayer(TEXT("order"), *Player, *War);
            return Go(EStep::Leave, TEXT("Order.png"));
        }
        case EStep::Leave:
        {
            if (bPickup && !CheckPickup(*Player)) { return Finish(TEXT("pickup_failed")); }
            if (!Player->ReturnToMainMenu()) { return Finish(TEXT("return_rejected")); }
            // ReturnToMainMenu synchronously checkpoints before scheduling travel.
            const auto* Primary = UBHSaveSubsystem::ReadPrimaryForTest(true);
            if (!IsValid(Primary) || (bPickup && !PickupRecorded(*Primary)) ||
                !Restored(*Player, *War, *Primary)) { return Finish(TEXT("return_save_mismatch")); }
            return Go(EStep::Returning);
        }
        case EStep::Report:
            if (Elapsed < 0.5) { return true; }
            if (Scenario == TEXT("Withdraw") || Scenario == TEXT("FailedReport"))
            {
                return Go(EStep::VerifyFailure, TEXT("Failed.png"));
            }
            return CheckReport(*Player, *War);
        case EStep::VerifyFailure:
            return CheckFailure(*Player, *War);
        case EStep::Acknowledge:
        {
            const auto* Report = Screen<UBHMissionCompleteWidget>();
            if (!Report || !Report->HasKeyboardFocus() || !MenuKey()) { return Finish(TEXT("debrief_input_failed")); }
            return Go(EStep::Command);
        }
        case EStep::Command:
            return Elapsed < 0.45 || CheckCommand(*Player, *PC, *War);
        case EStep::Dispatch:
            return (bConfirmed && Elapsed < 0.2) || Dispatch(*Player, *War);
        case EStep::Defense:
        {
            if (Elapsed < 0.15 || (!Playable(*Player, *PC) && Elapsed < 1.5)) { return true; }
            const auto State = Player->GetOpenWorldOperationState();
            const bool bNext = Scenario == TEXT("FailedReport");
            if (!Playable(*Player, *PC) || !Player->IsRuntimeWarOperation() || Player->GetCurrentObjectiveID().IsNone() ||
                Player->GetAssignedWarSectorID() != NextSector || Player->GetAssignedWarPriorityType() != NextType ||
                Player->GetAssignedWarSupplySourceSectorID() != SupplySource || War->GetCommittedOperationID() != NewOrder ||
                !State.bOperationActivated || State.OperationID != NewOrder || State.CurrentWave != 1 || State.LivingAllyCount != 2 ||
                (bNext ? State.LivingEnemyCount <= 0 : State.LivingEnemyCount != 2 || State.DefenseWaveCount != 3) ||
                !SameCampaign(*War, *Expected.Get(), SupplySource, Cost))
            {
                return Finish(TEXT("defense_not_playable"));
            }
            const TCHAR* Stage = bNext ? TEXT("next") : TEXT("defense");
            if (!CheckScene(Stage, *Player)) { return Finish(TEXT("wrong_defense_scene")); }
            LogPlayer(Stage, *Player, *War);
            return Go(EStep::End, bNext ? TEXT("Next.png") : TEXT("Defense.png"));
        }
        case EStep::Resume:
            if (Elapsed < 0.25 || !Playable(*Player, *PC)) { return true; }
            if (Player->IsWarMapOpen() || Screen<UBHMainMenuWidget>() || War->GetCommittedOperationID() != Expected->WarCommittedOperationID)
            {
                return Finish(TEXT("restore_not_playable"));
            }
            if (!CheckScene(TEXT("resumed"), *Player)) { return Finish(TEXT("wrong_restored_scene")); }
            LogPlayer(TEXT("resumed"), *Player, *War);
            return Go(Scenario == TEXT("Withdraw") ? EStep::Map : EStep::End, TEXT("Resumed.png"));
        case EStep::End:
            if (Scenario == TEXT("Withdraw")) { return Finish(TEXT("solo_withdraw"), true); }
            if (Scenario == TEXT("FailedReport")) { return Finish(TEXT("solo_failedreport"), true); }
            if (Scenario == TEXT("WrongMap")) { return Finish(TEXT("solo_wrongmap"), true); }
            if (IsReport()) { return Finish(Scenario == TEXT("Victory") ? TEXT("solo_victory") : TEXT("solo_debrief"), true); }
            return Finish(Scenario == TEXT("New") ? TEXT("solo_new") : Scenario == TEXT("Backup") ? TEXT("solo_backup") : TEXT("solo_resume"), true);
        default: return Finish(TEXT("invalid_step"));
        }
    }
};

FAutoConsoleCommandWithWorld GSoloCampaignProbe(TEXT("BH.TestSoloCampaign"),
    TEXT("Use the real First Light menu with an isolated standalone test profile."),
    FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
    {
        const auto Probe = MakeShared<FSoloCampaignProbe>();
        if (!Probe->Isolated(World))
        {
            UE_LOG(LogTemp, Error, TEXT("BH_TEST_SOLO_MENU result=failure detail=unsafe_fixture"));
            return;
        }
        FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Probe](float) { return Probe->Poll(); }));
    }));
}
#endif
