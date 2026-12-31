#if WITH_DEV_AUTOMATION_TESTS

#include "BHAmmoHUDWidget.h"
#include "BHCharacter.h"
#include "BHCheckpoint.h"
#include "BHCombatStatusWidget.h"
#include "BHDoor.h"
#include "BHEnemySoldier.h"
#include "BHFieldTransport.h"
#include "BHFirstLightShelter.h"
#include "BHHealthComponent.h"
#include "BHHitMarkerWidget.h"
#include "BHInjuryComponent.h"
#include "BHInteractable.h"
#include "BHInteractionPromptWidget.h"
#include "BHKeycard.h"
#include "BHMissionCompleteWidget.h"
#include "BHMissionData.h"
#include "BHObjectiveComponent.h"
#include "BHObjectiveWidget.h"
#include "BHOpenWorldOperationDirector.h"
#include "BHOperationSiteMarker.h"
#include "BHRifle.h"
#include "BHSaveGame.h"
#include "BHSaveSubsystem.h"
#include "BHUserSettingsSubsystem.h"
#include "BHWarGameState.h"
#include "BHWarMapWidget.h"
#include "BHWarSubsystem.h"
#include "BHWeaponComponent.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CapsuleComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/ScrollBox.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/TextBlock.h"
#include "Components/TextRenderComponent.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/NetConnection.h"
#include "Engine/NetDriver.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "HighResScreenshot.h"
#include "Input/Events.h"
#include "InputKeyEventArgs.h"
#include "Math/Box2D.h"
#include "Misc/CommandLine.h"
#include "Misc/Crc.h"
#include "Misc/Guid.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Serialization/Archive.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
// The two participants coordinate through shared objectives and their teammate's position.
struct FFirstLightCoopProbe : TSharedFromThis<FFirstLightCoopProbe>
{
    enum class EStep { Ready, Start, Card, Collect, Rally, Door, Open, Cross, Fight,
        Reload, Regroup, Extract, Pad, Report, Command, Done, Safe, Complete,
        CloseMap, WalkField, SettleField, FieldCapture, Aid };
    EStep Step = EStep::Ready;
    FString Role, Folder, Shot, PeerPadView;
    bool bA = false, bListen = false, bFiring = false, bSpent = false, bReloadRequested = false;
    bool bReloadedSinceShot = false, bRetriedEmpty = false;
    int32 InitialAmmo = 0, ReloadAmmo = 0, Reserve = 0, Hits = 0, Kills = 0, Completed = -1, Leg = 0;
    double Start = FPlatformTime::Seconds(), Since = Start, NextLog = 0, NextHeal = 0;
    double Lane = 0, Aperture = 0, LastX = 0, ClearedAt = 0;
    bool bPassedLeaf = false, bStartSceneChecked = false;
    TWeakObjectPtr<UWorld> World;
    TWeakObjectPtr<APlayerController> PC;
    TWeakObjectPtr<ABHCharacter> Me, Peer;
    TWeakObjectPtr<ABHDoor> Gate;
    TWeakObjectPtr<ABHKeycard> Card;
    TWeakObjectPtr<UBHHitMarkerWidget> Marker;
    TWeakObjectPtr<ABHEnemySoldier> Target;
    TArray<TWeakObjectPtr<ABHEnemySoldier>> Guards;
    TArray<FVector2D> Route;
    FKey Walking, Tap;
    double ReleaseAt = 0;
    double CommandStart = 0;
    struct FKit
    {
        float Health, PeerHealth;
        int32 Ammo, ReserveAmmo, Dressings, Medkits;
        bool operator==(const FKit&) const = default;
    } StagedKit{};
    int32 Earned = 0;
    FName ResultID;
    int32 LayoutCount = 0;
    uint64 ObjectiveFrame = 0, FirstShotFrame = 0;
    double ObjectiveSince = 0, ScrollSince = 0;
    enum class EScroll { Initial, PageDown, PageUp, End, Captured, Home };
    EScroll ScrollStep = EScroll::Initial;
    FBox2f FooterBounds = FBox2f(ForceInit);
    FString OriginalReport;
    float Extent = 0, PageOffset = 0, Bottom = 0;
    bool bRecovery = false, bAcknowledged = false, bHostReady = false;
    bool bContinueDefense = false, bFinishDefense = false, bAmmoSeparated = false;
    TWeakObjectPtr<UGameInstance> RecoveryGame;
    TWeakObjectPtr<UWorld> SourceWorld;
    TStrongObjectPtr<UBHSaveGame> Expected;
    float ExpectedAccumulator = 0.f;
    double StableSince = 0;
    FVector FieldStart = FVector::ZeroVector;

    enum class EAid { Stage, Down, Dress, Revive, Walk, Fatal, Respawn, Redeploy, Complete };
    EAid Aid = EAid::Stage;
    bool bCasualty = false, bDedicated = false, bRestoreTap = false, bClockChecked = false;
    bool bPromptCaptured = false, bReleased = false, bWalkInput = false;
    bool bDownCaptured = false, bStandingCaptured = false;
    FVector DeathPosition = FVector::ZeroVector;
    FString AidProfiles;
    double PressAt = 0, DeadAt = 0, AidSince = 0;
    int32 AidHits = 0, InitialDressings = 0, InitialMedkits = 0;
    TWeakObjectPtr<UBHUserSettingsSubsystem> MedicSettings;

    bool Isolated(bool bRestart = false, bool bTestAid = false)
    {
        const TCHAR* Args = FCommandLine::Get();
        FGuid ID;
        FString Suffix;
        bRecovery = bRestart;
        bContinueDefense = FParse::Param(Args, TEXT("BHContinueDefense"));
        bFinishDefense = FParse::Param(Args, TEXT("BHFinishDefense"));
        if (bFinishDefense && !bContinueDefense) { return false; }
        bAcknowledged = FParse::Param(Args, TEXT("BHRecoveryAcknowledged"));
        if (!FParse::Value(Args, TEXT("BHFirstLightRole="), Role)) { return false; }
        bCasualty = bTestAid;
        bDedicated = bCasualty && Role == TEXT("Host");
        const bool bServer = FParse::Param(Args, TEXT("server"));
        const bool bGame = FParse::Param(Args, TEXT("game"));
        const bool bNull = FParse::Param(Args, TEXT("NullRHI"));
        if (bDedicated ? (!bServer || !bNull || bGame) :
            ((Role != TEXT("A") && Role != TEXT("B")) || !bGame || !FParse::Param(Args, TEXT("RenderOffscreen")) || bNull || bServer))
        { return false; }
        if (!FParse::Param(Args, TEXT("unattended")) ||
            !FParse::Value(Args, TEXT("BHTestSaveSlotSuffix="), Suffix) || (bAcknowledged && !bRecovery) ||
            !FParse::Value(Args, TEXT("UserDir="), Folder) || FPaths::IsRelative(Folder)) { return false; }
        bA = Role == TEXT("A");
        const FString Prefix = bRecovery ? TEXT("Recovery_") : TEXT("Coop_");
        const FString Ending = bRecovery ? FString(bA ? TEXT("_Host") : TEXT("_Client")) : TEXT("_") + Role;
        if (Suffix.Len() != Prefix.Len() + 32 + Ending.Len() || !Suffix.StartsWith(Prefix) || !Suffix.EndsWith(Ending) ||
            !FGuid::ParseExact(Suffix.Mid(Prefix.Len(), 32), EGuidFormats::Digits, ID) || !ID.IsValid()) { return false; }
        const bool bListenRequested = FParse::Param(Args, TEXT("BHFirstLightListen"));
        bool bListenMap = false, bLocalBind = false, bHostMap = false, bAidCommand = false;
        bool bMaxHudScale = false;
        FString Token, ClientProfiles;
        while (FParse::Token(Args, Token, false))
        {
            if (Token.StartsWith(TEXT("-BHFirstLightClientProfiles")))
            {
                if (!bDedicated || !ClientProfiles.IsEmpty() ||
                    !FParse::Value(FCommandLine::Get(), TEXT("-BHFirstLightClientProfiles="), ClientProfiles)) { return false; }
                FPaths::NormalizeDirectoryName(ClientProfiles);
                if (FPaths::IsRelative(ClientProfiles) || !ClientProfiles.EndsWith(TEXT("/BrokenHorizon/Saved/TestUsers")) ||
                    ClientProfiles.Mid(1, 2) != TEXT(":/") || ClientProfiles.Contains(TEXT("/../")) ||
                    ClientProfiles.Contains(TEXT("/./"))) { return false; }
                const FString Package = FPaths::GetPath(FPaths::GetPath(ClientProfiles));
                if (IFileManager::Get().FileSize(*(Package / TEXT("Binaries/Win64/BrokenHorizon.exe"))) <= 0) { return false; }
            }
            if (Token == TEXT("/Game/BrokenHorizon/Maps/L_FirstLight_Graybox?listen")) { bListenMap = true; }
            if (Token == TEXT("/Game/BrokenHorizon/Maps/L_FirstLight_Graybox")) { bHostMap = true; }
            if (Token == TEXT("-ExecCmds=BH.TestFirstLightCasualty")) { bAidCommand = true; }
            if (Token == TEXT("-BHFirstLightListen")) { bListen = true; }
            if ((bListenRequested || bCasualty) && (Token.StartsWith(TEXT("-multihome=")) || Token.StartsWith(TEXT("/multihome="))))
            {
                if (bLocalBind || Token != TEXT("-multihome=127.0.0.1")) { return false; }
                bLocalBind = true;
            }
            if (Token.Equals(TEXT("-BHTestHUDScale=1.5"), ESearchCase::CaseSensitive))
            {
                if (!Role.Equals(TEXT("A"), ESearchCase::CaseSensitive) || bServer || bMaxHudScale) { return false; }
                bMaxHudScale = true;
                continue;
            }
            if ((Token.StartsWith(TEXT("-BHTest")) || Token.StartsWith(TEXT("/BHTest")) || Token.StartsWith(TEXT("BHTest"))) &&
                Token != TEXT("-BHTestSaveSlotSuffix=") + Suffix) { return false; }
        }
        if (bListenRequested != bListen || bListenMap != bListen || (bListen && (!bA || !bLocalBind)) ||
            (bRecovery && bA != bListen)) { return false; }
        if (bContinueDefense && (bRecovery || bDedicated || bListen != bA)) { return false; }
        FPaths::NormalizeDirectoryName(Folder);
        const FString Profile = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("Saved/TestUsers") / Suffix);
        FString Saved = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir());
        FPaths::NormalizeDirectoryName(Saved);
        TArray<FString> Frames;
        IFileManager::Get().FindFiles(Frames, *(Folder / TEXT("*.png")), true, false);
        if (!FPaths::IsSamePath(Profile, Folder) || !FPaths::IsSamePath(Saved, Profile / TEXT("Saved")) || !Frames.IsEmpty())
        { return false; }
        if (bCasualty)
        {
            if (!bAidCommand || !bLocalBind || bHostMap != bDedicated || bRecovery) { return false; }
            // The editor server only reads the two packaged peers' frame barriers. Its own UserDir stays isolated.
            AidProfiles = (ClientProfiles.IsEmpty() ? FPaths::GetPath(Profile) : ClientProfiles) / Suffix.LeftChop(Role.Len());
            if (IFileManager::Get().FileExists(*((AidProfiles + TEXT("B")) / TEXT("Standing.png")))) { return false; }
            for (const TCHAR* Player : {TEXT("A"), TEXT("B")})
            {
                if (IFileManager::Get().FileExists(*((AidProfiles + Player) / TEXT("Staged.png"))) ||
                    IFileManager::Get().FileExists(*((AidProfiles + Player) / TEXT("Revived.png")))) { return false; }
            }
        }
        if (!bRecovery && !bDedicated)
        {
            const FString PeerProfile = Suffix.LeftChop(1) + (bA ? TEXT("B") : TEXT("A"));
            PeerPadView = FPaths::GetPath(Profile) / PeerProfile / TEXT("Extraction.png");
            if (IFileManager::Get().FileExists(*PeerPadView)) { return false; }
        }
        return true;
    }

    // The other process may still be writing its frame when the file first appears.
    static bool PadViewComplete(const FString& Path)
    {
        static constexpr uint8 EndChunk[] = {0, 0, 0, 0, 'I', 'E', 'N', 'D', 0xae, 0x42, 0x60, 0x82};
        constexpr int64 Length = sizeof(EndChunk);
        if (IFileManager::Get().FileSize(*Path) < Length) { return false; }
        TUniquePtr<FArchive> Reader(IFileManager::Get().CreateFileReader(*Path));
        if (!Reader || Reader->TotalSize() < Length) { return false; }
        uint8 Tail[Length];
        Reader->Seek(Reader->TotalSize() - Length);
        Reader->Serialize(Tail, Length);
        return !Reader->IsError() && FMemory::Memcmp(Tail, EndChunk, Length) == 0;
    }

    bool Loopback(UWorld* W, bool bBeforeJoin = false) const
    {
        if (!IsValid(W) || W->WorldType != EWorldType::Game ||
            W->GetNetMode() != (bDedicated ? NM_DedicatedServer : bListen ? NM_ListenServer : NM_Client) ||
            W->GetOutermost()->GetName() != TEXT("/Game/BrokenHorizon/Maps/L_FirstLight_Graybox")) { return false; }
        auto* Driver = W->GetNetDriver();
        if (!IsValid(Driver)) { return false; }
        if (bDedicated)
        {
            if (Driver->ClientConnections.Num() != 2) { return false; }
            for (const auto& Remote : Driver->ClientConnections)
            {
                if (!IsValid(Remote) || Remote->GetConnectionState() != USOCK_Open ||
                    Remote->LowLevelGetRemoteAddress(false) != TEXT("127.0.0.1") || !IsValid(Remote->PlayerController)) { return false; }
            }
            return true;
        }
        if (bBeforeJoin && bRecovery && bListen) { return Driver->ClientConnections.IsEmpty(); }
        if (bListen && Driver->ClientConnections.Num() != 1) { return false; }
        auto* Connection = bListen ? Driver->ClientConnections[0].Get() : Driver->ServerConnection.Get();
        return IsValid(Connection) && Connection->GetConnectionState() == USOCK_Open &&
            Connection->LowLevelGetRemoteAddress(false) == TEXT("127.0.0.1");
    }

    void Key(FKey Input, bool bDown) const
    {
        PC->InputKey(FInputKeyEventArgs::CreateSimulated(Input, bDown ? IE_Pressed : IE_Released,
            bDown ? 1.f : 0.f, -1, FInputDeviceId::CreateFromInternalId(0), false, World->GetGameViewport()->Viewport));
    }

    void Press(FKey Input)
    {
        Tap = Input;
        ReleaseAt = World->GetTimeSeconds() + 0.12;
        Key(Input, true);
    }

    void Walk(FKey Direction = FKey())
    {
        if (Walking == Direction) { return; }
        if (Walking.IsValid()) { Key(Walking, false); }
        Walking = Direction;
        if (Walking.IsValid()) { Key(Walking, true); }
    }

    void Fire(bool bDown)
    {
        if (bDown) { bReloadedSinceShot = false; }
        if (bDown != bFiring) { Key(EKeys::LeftMouseButton, bDown); bFiring = bDown; }
    }

    bool Finish(const TCHAR* Detail, bool bSuccess = false)
    {
        if (Marker.IsValid()) { Marker->OnHitPresentedForTest.RemoveAll(this); }
        if (bRestoreTap && !SetMedicHold(false)) { bSuccess = false; Detail = TEXT("settings_restore_failed"); }
        if (PC.IsValid() && Loopback(World.Get()) && World->GetGameViewport() && World->GetGameViewport()->Viewport)
        {
            Walk();
            Fire(false);
            if (Tap.IsValid()) { Key(Tap, false); }
        }
        UE_LOG(LogTemp, Display, TEXT("%s role=%s result=%s detail=%s step=%d position=%s"),
            bCasualty ? TEXT("BH_TEST_FIRST_LIGHT_CASUALTY") : bRecovery ? TEXT("BH_TEST_FIRST_LIGHT_RECOVERY") : TEXT("BH_TEST_FIRST_LIGHT_COOP"),
            *Role, bSuccess ? TEXT("success") : TEXT("failure"), Detail, static_cast<int32>(Step),
            Me.IsValid() ? *Me->GetActorLocation().ToCompactString() : TEXT("none"));
        return false; // The runner keeps both connections alive until it receives both results.
    }

    bool Go(EStep Next, const TCHAR* Frame = nullptr)
    {
        Step = Next;
        Since = World->GetTimeSeconds();
        if (Frame)
        {
            Shot = Folder / Frame;
            FScreenshotRequest::RequestScreenshot(Shot, true, false);
        }
        return true;
    }

    template<class T> T* Widget() const
    {
        TArray<UUserWidget*> Widgets;
        UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World.Get(), Widgets, T::StaticClass(), true);
        return Widgets.Num() == 1 && Widgets[0]->GetOwningPlayer() == PC.Get() ? Cast<T>(Widgets[0]) : nullptr;
    }

    static FString Label(const UUserWidget* Owner, FName Name)
    {
        const auto* Text = Owner && Owner->IsVisible() ? Cast<UTextBlock>(Owner->GetWidgetFromName(Name)) : nullptr;
        return Text && Text->IsVisible() ? Text->GetText().ToString() : FString();
    }

    static FBox2f Bounds(const FGeometry& Geometry)
    {
        return FBox2f(Geometry.GetAbsolutePositionAtCoordinates(FVector2f::ZeroVector),
            Geometry.GetAbsolutePositionAtCoordinates(FVector2f(1, 1)));
    }

    FBox2f ScreenBounds() const
    {
        auto Geometry = UWidgetLayoutLibrary::GetPlayerScreenWidgetGeometry(PC.Get());
        if (Geometry.GetLocalSize().Y <= 0) { Geometry = UWidgetLayoutLibrary::GetViewportWidgetGeometry(World.Get()); }
        return Bounds(Geometry);
    }

    static FBox2f TextBounds(const UTextBlock& Text)
    {
        const auto& Geometry = Text.GetTickSpaceGeometry();
        FVector2f Size = Geometry.GetLocalSize();
        // Fixed canvas slots may be smaller than the wrapped lines painted into them.
        Size.Y = FMath::Max(Size.Y, static_cast<float>(Text.GetDesiredSize().Y));
        return FBox2f(Geometry.LocalToAbsolute(FVector2f::ZeroVector), Geometry.LocalToAbsolute(Size));
    }

    bool ObjectiveFits(bool bLastAttempt)
    {
        auto* Hud = Widget<UBHObjectiveWidget>();
        const auto* Text = Hud ? Cast<UTextBlock>(Hud->GetWidgetFromName(TEXT("ObjectiveText"))) : nullptr;
        if (!Text || !Hud->WidgetTree || !Hud->IsVisible() || !Text->IsVisible()) { return false; }
        const FBox2f Lines = TextBounds(*Text);
        bool bContained = false;
        float PanelBottom = 0;
        Hud->WidgetTree->ForEachWidget([&](UWidget* Child)
        {
            const auto* Panel = Cast<UBorder>(Child);
            if (!Panel || !Panel->IsVisible() || Panel->GetBrushColor().A <= 0) { return; }
            const FBox2f PanelBounds = Bounds(Panel->GetTickSpaceGeometry());
            PanelBottom = FMath::Max(PanelBottom, PanelBounds.Max.Y);
            bContained |= PanelBounds.ExpandBy(2.f).IsInside(Lines);
        });
        bContained &= Lines.GetArea() > 0 && ScreenBounds().ExpandBy(2.f).IsInside(Lines);
        if (bContained || bLastAttempt)
        {
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_COOP role=%s phase=objective_layout completed=%d bottom=%.1f panel=%.1f contained=%d"),
                *Role, Completed, Lines.Max.Y, PanelBottom, bContained);
        }
        return bContained;
    }

    bool Prompt(AActor* Subject, bool bCheckBounds = false) const
    {
        if (!IsValid(Subject) || !Subject->GetClass()->ImplementsInterface(UBHInteractable::StaticClass())) { return false; }
        const auto* Door = Cast<ABHDoor>(Subject);
        const FText Action = Door && Door->CanBeBreached() && Door->CanUnlockWithKeycard(*Me.Get())
            ? NSLOCTEXT("BrokenHorizon", "KeycardOpenDoorPrompt", "Press [F] to use keycard")
            : IBHInteractable::Execute_GetInteractionText(Subject);
        const auto* Settings = World->GetGameInstance()->GetSubsystem<UBHUserSettingsSubsystem>();
        const auto* PromptWidget = Widget<UBHInteractionPromptWidget>();
        const FString Actual = Label(PromptWidget, TEXT("NativeInteractionPromptText"));
        if (Actual.IsEmpty() || Actual != (Settings ? Settings->ResolveLegacyInputPrompts(Action) : Action).ToString()) { return false; }
        if (!bCheckBounds) { return true; }
        return PromptBelowReticle(*PromptWidget);
    }

    bool PromptBelowReticle(const UBHInteractionPromptWidget& PromptWidget) const
    {
        const auto* Text = Cast<UTextBlock>(PromptWidget.GetWidgetFromName(TEXT("NativeInteractionPromptText")));
        if (!Text) { return false; }
        const FBox2f Screen = ScreenBounds(), Line = TextBounds(*Text);
        const float Height = FMath::Max(1.f, Screen.GetSize().Y);
        const float Top = (Line.Min.Y - Screen.Min.Y) / Height;
        const float Base = (Line.Max.Y - Screen.Min.Y) / Height;
        const bool bBelow = Line.GetArea() > 0 && Top > 0.5f && Base < 0.77f && Screen.IsInside(Line);
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_COOP role=%s phase=prompt_layout top=%.3f bottom=%.3f below=%d"),
            *Role, Top, Base, bBelow);
        return bBelow;
    }

    bool ObserveObjective()
    {
        const FName Order[] = {BHObjectiveIds::FindRedKeycard, BHObjectiveIds::UnlockSecurityDoor,
            BHObjectiveIds::EliminateGuard, BHObjectiveIds::ReachExtraction, NAME_None};
        const auto IDs = Me->GetCompletedObjectiveIDs();
        const int32 Count = IDs.Num();
        if (Count == Completed) { return true; }
        if (Count != Completed + 1 || Count > 4 || Me->GetCurrentObjectiveID() != Order[Count]) { return false; }
        for (int32 Index = 0; Index < Count; ++Index) { if (!IDs.Contains(Order[Index])) { return false; } }
        if (Count > 0 && !Me->HasKeycard(TEXT("RedKeycard"))) { return false; }
        if (Count < 4)
        {
            const auto* Objective = Me->FindComponentByClass<UBHObjectiveComponent>();
            const auto Text = Label(Widget<UBHObjectiveWidget>(), TEXT("ObjectiveText"));
            if (!Objective || Text.IsEmpty() || Objective->GetCurrentObjectiveText().IsEmpty() ||
                !Text.Contains(Objective->GetCurrentObjectiveText().ToString())) { return false; }
        }
        Completed = Count;
        ObjectiveFrame = GFrameCounter;
        ObjectiveSince = World->GetTimeSeconds();
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_COOP role=%s phase=objective current=%s completed=%d"),
            *Role, *Order[Count].ToString(), Count);
        return true;
    }

    void HitPresented(bool bLethal)
    {
        if ((Step == EStep::Fight || (bFinishDefense && Defense == EDefense::Battle)) && Marker.IsValid() && Marker->IsVisible())
        {
            ++Hits;
            if (bLethal) { ++Kills; }
        }
    }

    bool CanTapInteract() const
    {
        const auto* Settings = World->GetGameInstance()->GetSubsystem<UBHUserSettingsSubsystem>();
        return IsValid(Settings) && Settings->GetInputBinding(TEXT("Interact"), false) == EKeys::F &&
            !Settings->IsHoldInteractionEnabled();
    }

    bool Begin()
    {
        for (const FWorldContext& Context : GEngine->GetWorldContexts())
        {
            if (Loopback(Context.World())) { World = Context.World(); break; }
        }
        if (!Loopback(World.Get()) || !World->HasBegunPlay() || !World->GetGameViewport() || !World->GetGameViewport()->Viewport) { return true; }
        if (!IsValid(World->GetGameInstance())) { return true; }
        PC = World->GetGameInstance()->GetFirstLocalPlayerController();
        if (!PC.IsValid() || !PC->IsLocalController() || PC->HasAuthority() != bListen) { return true; }
        Me = PC.IsValid() ? Cast<ABHCharacter>(PC->GetPawn()) : nullptr;
        const auto* State = World->GetGameState<ABHWarGameState>();
        const bool bSample = World->GetTimeSeconds() >= NextLog;
        if (bSample)
        {
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_COOP role=%s phase=joining players=%d pawn=%s objective=%s hud=%d"),
                *Role, State ? State->PlayerArray.Num() : 0, *GetNameSafe(Me.Get()),
                Me.IsValid() ? *Me->GetCurrentObjectiveID().ToString() : TEXT("none"),
                PC.IsValid() && !Label(Widget<UBHObjectiveWidget>(), TEXT("ObjectiveText")).IsEmpty());
            NextLog = World->GetTimeSeconds() + 3;
        }
        if (!Me.IsValid() || !Me->IsLocallyControlled() || !Me->GetPlayerState() || !State || State->PlayerArray.Num() != 2 ||
            State->GetWarStateRevision() <= 0 || !Me->GetCharacterMovement()->IsMovingOnGround() ||
            PC->IsMoveInputIgnored() || PC->IsLookInputIgnored() || !IsValid(Me->GetWeaponComponent())) { return true; }
        for (TActorIterator<ABHCharacter> It(World.Get()); It; ++It)
        {
            if (*It != Me.Get() && It->GetPlayerState()) { Peer = *It; }
        }
        if (!Peer.IsValid() || Me->HasAuthority() != bListen || Peer->IsLocallyControlled()) { return true; }
        if (bListen)
        {
            const APlayerController* Remote = World->GetNetDriver()->ClientConnections[0]->PlayerController;
            if (!IsValid(Remote) || Remote->IsLocalController() || Remote->GetPawn() != Peer.Get()) { return true; }
        }
        if (!ObserveObjective() || Completed != 0) { return true; }
        if (bCasualty && !CanTapInteract()) { return Finish(TEXT("wrong_initial_binding")); }
        for (TActorIterator<ABHKeycard> It(World.Get()); It; ++It)
        {
            if (It->GetPersistenceID() == TEXT("FirstLightRedKeycard")) { Card = *It; }
        }
        for (TActorIterator<ABHDoor> It(World.Get()); It; ++It)
        {
            if (It->GetPersistenceID() == TEXT("FirstLightSecurityDoor")) { Gate = *It; }
        }
        Marker = Widget<UBHHitMarkerWidget>();
        if (!Marker.IsValid() || !Card.IsValid() || !Gate.IsValid() || Gate->IsUnlocked()) { return true; }

        Guards.Reset();
        int32 Placed = 0, Inactive = 0, Active = 0;
        for (TActorIterator<ABHEnemySoldier> It(World.Get()); It; ++It)
        {
            if (It->ActorHasTag(TEXT("BH_Auto_AttackA_Garrison")))
            {
                ++Placed;
                if (!It->IsDead() && !It->IsOperationGarrisonActive() && It->IsHidden() &&
                    !It->GetActorEnableCollision() && !It->CanBeDamaged() && !It->IsHostileTo(Me.Get())) { ++Inactive; }
            }
            if (It->IsDead() || !It->IsHostileTo(Me.Get())) { continue; }
            ++Active;
            if (It->IsFirstLightRouteGuard() && !It->IsHidden() && It->CanBeDamaged() && It->GetActorEnableCollision())
            {
                Guards.Add(*It);
            }
        }
        if (Guards.Num() != 3 || Active != 3 || Placed != 5 || Inactive != 5)
        {
            if (bSample)
            {
                UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_COOP role=%s phase=guards active=%d tutorial=%d placed=%d inactive=%d"),
                    *Role, Active, Guards.Num(), Placed, Inactive);
            }
            return true;
        }
        const FBox Opening = Gate->GetComponentsBoundingBox(false);
        if (!Opening.IsValid || Opening.GetSize().Y <= 0) { return Finish(TEXT("invalid_aperture")); }
        Lane = Opening.GetCenter().Y;
        Aperture = Opening.GetExtent().Y;
        Marker->OnHitPresentedForTest.AddSP(AsShared(), &FFirstLightCoopProbe::HitPresented);
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_COOP role=%s phase=network mode=%s authority=%d local=1 loopback=1 peers=1"),
            *Role, bListen ? TEXT("listen") : TEXT("client"), Me->HasAuthority());
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_COOP role=%s phase=ready players=2 guards=%d inactive=%d id=%d position=%s lane=%.1f"),
            *Role, Guards.Num(), Inactive, Me->GetPlayerState()->GetPlayerId(), *Me->GetActorLocation().ToCompactString(), Lane);
        return Go(EStep::Start, TEXT("Start.png"));
    }

    bool Turn(const FRotator& Error) const
    {
        PC->AddYawInput(0.4f * FMath::Clamp(Error.Yaw, -12.0, 12.0));
        PC->AddPitchInput(-0.4f * FMath::Clamp(Error.Pitch, -12.0, 12.0));
        return FMath::Abs(Error.Yaw) < 1.5 && FMath::Abs(Error.Pitch) < 1.5;
    }

    // Keep the compass aligned while walking. Settle at corners before changing axes.
    bool Move(const FVector2D& Goal, double Tolerance = 28.0)
    {
        const auto Delta = Goal - FVector2D(Me->GetActorLocation());
        const auto Velocity = Me->GetVelocity();
        if (Delta.GetAbsMax() <= Tolerance || !Turn((FRotator::ZeroRotator - PC->GetControlRotation()).GetNormalized()))
        {
            Walk();
            return Delta.GetAbsMax() <= Tolerance && Velocity.SizeSquared2D() < 4 && Me->GetCharacterMovement()->IsMovingOnGround();
        }
        const bool bForward = FMath::Abs(Delta.X) > FMath::Abs(Delta.Y);
        const double Gap = bForward ? Delta.X : Delta.Y;
        const double Speed = bForward ? Velocity.X : Velocity.Y;
        if (Speed * Gap > 0 && FMath::Abs(Gap) < Tolerance + FMath::Abs(Speed) * 0.05) { Walk(); }
        else { Walk(bForward ? (Gap > 0 ? EKeys::W : EKeys::S) : (Gap > 0 ? EKeys::D : EKeys::A)); }
        return false;
    }

    bool Follow()
    {
        if (!Route.IsValidIndex(Leg)) { return true; }
        if (Move(Route[Leg])) { ++Leg; }
        return false;
    }

    ABHEnemySoldier* Sight(FRotator& Error) const
    {
        FVector Eye;
        FRotator View;
        PC->GetPlayerViewPoint(Eye, View);
        FCollisionQueryParams Query(SCENE_QUERY_STAT(BHCoopSight), true, Me.Get());
        const auto* Rifle = Me->GetWeaponComponent()->GetEquippedRifle();
        if (IsValid(Rifle)) { Query.AddIgnoredActor(Rifle); }
        ABHEnemySoldier* Best = nullptr;
        double Range = BIG_NUMBER;
        for (const auto& Ref : Guards)
        {
            auto* Guard = Ref.Get();
            if (!Guard || Guard->IsDead() || !Guard->IsHostileTo(Me.Get())) { continue; }
            const FVector Body = Guard->GetActorLocation();
            const FVector Ally = Peer->GetActorLocation() + Peer->GetVelocity() * 0.12;
            const FVector Direction = (Body - Eye).GetSafeNormal2D();
            const double Along = FVector::DotProduct(Ally - Eye, Direction);
            if (Along > 0 && Along < FVector::Dist2D(Eye, Body) + 80 &&
                FVector::Dist2D(Ally, Eye + Direction * Along) < 90 + 0.06 * Along) { continue; }
            for (double Z : {30.0, 55.0, 0.0})
            {
                const FVector Aim = Body + FVector(0, 0, Z) - Eye;
                FHitResult Hit;
                World->LineTraceSingleByChannel(Hit, Eye, Eye + Aim + Aim.GetSafeNormal() * 45, ECC_Visibility, Query);
                if (Hit.GetActor() != Guard) { continue; }
                if (Target.Get() == Guard || Aim.SizeSquared() < Range)
                {
                    Error = (Aim.Rotation() - View).GetNormalized();
                    if (Target.Get() == Guard) { return Guard; }
                    Best = Guard;
                    Range = Aim.SizeSquared();
                }
                break;
            }
        }
        return Best;
    }

    bool CombatPromptClear() const
    {
        if (!World.IsValid() || !PC.IsValid()) { return false; }
        const auto* Hud = Widget<UBHInteractionPromptWidget>();
        if (!Gate.IsValid() || !Hud || !Hud->GetWidgetFromName(TEXT("NativeInteractionPromptText"))) { return false; }
        const FString Text = Label(Hud, TEXT("NativeInteractionPromptText"));
        // Compare the actual rendered, remapped actions. Aid and other legitimate interactions stay available.
        const bool bCloseDoor = !Text.IsEmpty() && Gate->IsOpen() && Prompt(Gate.Get());
        bool bTransport = false, bCheckpoint = false;
        if (!Text.IsEmpty())
        {
            for (TActorIterator<ABHFieldTransport> It(World.Get()); It; ++It)
            {
                if (Prompt(*It)) { bTransport = true; break; }
            }
            for (TActorIterator<ABHCheckpoint> It(World.Get()); It; ++It)
            {
                if (Prompt(*It)) { bCheckpoint = true; break; }
            }
        }
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_COOP role=%s phase=combat_prompt visible=%d close_door=%d transport=%d checkpoint=%d text=%s"),
            *Role, !Text.IsEmpty(), bCloseDoor, bTransport, bCheckpoint, *Text);
        return !bCloseDoor && !bTransport && !bCheckpoint;
    }

    bool Fight(double Now, const UBHWeaponComponent& Weapon)
    {
        const int32 Magazine = Weapon.GetMagazineAmmo();
        if (!bSpent && Magazine < InitialAmmo)
        {
            bSpent = true;
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_COOP role=%s phase=fire before=%d after=%d hits=%d"),
                *Role, InitialAmmo, Magazine, Hits);
            FirstShotFrame = GFrameCounter;
            Since = Now;
        }
        // Keep aiming and firing while the character tick refreshes the prompt after the first shot.
        if (FirstShotFrame && GFrameCounter > FirstShotFrame && Weapon.HasFiredWithin(0.4f))
        {
            FirstShotFrame = 0;
            if (!CombatPromptClear()) { return Finish(TEXT("combat_prompt_obstructed")); }
            Shot = Folder / TEXT("Combat.png");
            FScreenshotRequest::RequestScreenshot(Shot, true, false);
        }
        if (Completed == 3)
        {
            if (ClearedAt == 0) { ClearedAt = Now; }
            Fire(false);
            Walk();
            const auto* Injury = Me->GetInjuryComponent();
            if (Tap.IsValid() || Weapon.IsReloading() || Injury->IsMedkitTreatmentActive() || Now < NextHeal) { return true; }
            const bool bDress = Injury->IsBleeding() && Injury->GetFieldDressingCount() > 0;
            if (bDress || (Me->GetHealthComponent()->GetHealthPercentage() < 0.75f && Injury->GetMedkitCount() > 0))
            {
                Press(bDress ? EKeys::H : EKeys::J);
                NextHeal = Now + 1.0;
                UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_COOP role=%s phase=treat input=%s hp=%.1f"),
                    *Role, *Tap.ToString(), Me->GetHealthComponent()->GetCurrentHealth());
                return true;
            }
            if (!bSpent || Hits == 0) { return Now - ClearedAt < 2.0 || Finish(TEXT("no_confirmed_local_hit")); }
            if (FirstShotFrame) { return Finish(TEXT("no_live_combat_prompt_sample")); }
            for (const auto& Ref : Guards) { if (Ref.IsValid() && !Ref->IsDead()) { return true; } }
            // The continuation must detect a host kit copied to the guest. Break an accidental
            // tie with a real trigger tap at the empty ground, before the ordinary tactical reload.
            if (bContinueDefense && bA && !bAmmoSeparated)
            {
                const auto* OtherWeapon = Peer->GetWeaponComponent();
                if (!IsValid(OtherWeapon)) { return Finish(TEXT("missing_guest_weapon")); }
                if (Now - ClearedAt < 0.35) { return true; }
                if (Magazine + Weapon.GetReserveAmmo() == OtherWeapon->GetMagazineAmmo() + OtherWeapon->GetReserveAmmo())
                {
                    if (Magazine < 3) { return Finish(TEXT("insufficient_distinct_ammo")); }
                    const FRotator Down(-70, (Me->GetActorLocation() - Peer->GetActorLocation()).Rotation().Yaw, 0);
                    if (!Turn((Down - PC->GetControlRotation()).GetNormalized())) { return true; }
                    Press(EKeys::LeftMouseButton);
                    bAmmoSeparated = true;
                    return true;
                }
                bAmmoSeparated = true;
            }
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_COOP role=%s phase=cleared guards=0 hits=%d lethal=%d"), *Role, Hits, Kills);
            return Go(EStep::Reload);
        }
        if (Weapon.IsReloading() || Magazine <= 0)
        {
            Fire(false);
            // Recheck after release reconciles any shots that only the local client predicted.
            return Weapon.GetMagazineAmmo() > 0 || Go(EStep::Reload);
        }
        // B steps clear for A, who can engage directly down the road.
        if (!bA && Leg == 0 && Me->GetActorLocation().Y > -150.0)
        {
            Follow();
            return true;
        }
        FRotator Error = FRotator::ZeroRotator;
        auto* Visible = Sight(Error);
        if (Visible)
        {
            Walk();
            const bool bAimed = Turn(Error);
            // Since resets at the first observed shot. Cover A's entry with a short opening burst.
            const bool bCoverPause = !bA && bSpent && Hits >= 2 && Now - Since < 0.85;
            Fire(!bCoverPause && bAimed && (!bFiring || Target.Get() == Visible));
            Target = Visible;
            return true;
        }
        Fire(false);
        Target.Reset();
        if (Now >= NextHeal && !Tap.IsValid() && Me->GetInjuryComponent()->IsBleeding() &&
            Me->GetInjuryComponent()->GetFieldDressingCount() > 0)
        {
            Press(EKeys::H);
            NextHeal = Now + 2;
        }
        if (Follow()) { Leg = Route.Num() - 2; }
        return true;
    }

    bool FirstTurn() const
    {
        const auto* War = World->GetGameInstance()->GetSubsystem<UBHWarSubsystem>();
        const auto* State = World->GetGameState<ABHWarGameState>();
        return War && State && War->GetTurnNumber() == 1 && State->GetReplicatedWarTurn() == 1 &&
            War->IsStrategicClockHeld() && War->GetSimulationAccumulator() == ExpectedAccumulator;
    }

    bool CheckScene(const TCHAR* Stage) const
    {
        const FText RallyLabel = NSLOCTEXT("BrokenHorizon", "RallySign", "04  /  RALLY");
        const FText SecurityLabel = NSLOCTEXT("BrokenHorizon", "SecurityEntry", "02  /  SECURITY");
        int32 Count = 0, Local = 0, Hidden = 0, Skies = 0, Grades = 0, Rally = 0, Security = 0;
        FString OwnerName = TEXT("None");
        for (TActorIterator<ABHFirstLightShelter> It(World.Get()); It; ++It)
        {
            ++Count;
            OwnerName = GetNameSafe(It->GetOwner());
            Local += It->GetOwner() == Me.Get();
            if (It->IsHidden()) { ++Hidden; continue; }
            const auto* Sky = It->FindComponentByClass<USkyAtmosphereComponent>();
            const auto* Grade = It->FindComponentByClass<UPostProcessComponent>();
            Skies += IsValid(Sky) && Sky->IsRegistered() && Sky->ShouldRender();
            Grades += IsValid(Grade) && Grade->IsRegistered() && Grade->bEnabled && Grade->BlendWeight > 0;
            TInlineComponentArray<UTextRenderComponent*> Signs(*It);
            for (const auto* Sign : Signs)
            {
                if (!Sign->IsRegistered() || !Sign->ShouldRender()) { continue; }
                Rally += Sign->Text.EqualTo(RallyLabel);
                Security += Sign->Text.EqualTo(SecurityLabel);
            }
        }
        UE_LOG(LogTemp, Display, TEXT("%s role=%s phase=scene stage=%s count=%d owner=%s local=%d hidden=%d visible=%d sky=%d post=%d rally=%d security=%d"),
            bRecovery ? TEXT("BH_TEST_FIRST_LIGHT_RECOVERY") : TEXT("BH_TEST_FIRST_LIGHT_COOP"),
            *Role, Stage, Count, *OwnerName, Local, Hidden, Count - Hidden, Skies, Grades, Rally, Security);
        return Count == 1 && Local == 1 && Hidden == 0 && Skies == 1 && Grades == 1 && Rally == 1 && Security == 1;
    }

    bool AtShelter() const
    {
        const auto Staged = [](const ABHCharacter* Pawn)
        {
            const FVector Position = Pawn->GetActorLocation();
            return FMath::Abs(Position.X) < 450 && FMath::Abs(Position.Y) < 330 &&
                Pawn->GetPlayerState() && !Pawn->IsPlayerIncapacitated() && !Pawn->GetHealthComponent()->IsDead() &&
                Pawn->GetHealthComponent()->GetCurrentHealth() > 0;
        };
        const double Separation = Me->GetCapsuleComponent()->GetScaledCapsuleRadius() +
            Peer->GetCapsuleComponent()->GetScaledCapsuleRadius();
        return Staged(Me.Get()) && Staged(Peer.Get()) && Me->GetPlayerState() != Peer->GetPlayerState() &&
            FVector::Dist2D(Me->GetActorLocation(), Peer->GetActorLocation()) + 1.0 >= Separation;
    }

    FKit ReadKit() const
    {
        const auto* Weapon = Me->GetWeaponComponent();
        const auto* Injury = Me->GetInjuryComponent();
        return {Me->GetHealthComponent()->GetCurrentHealth(), Peer->GetHealthComponent()->GetCurrentHealth(),
            Weapon->GetMagazineAmmo(), Weapon->GetReserveAmmo(), Injury->GetFieldDressingCount(), Injury->GetMedkitCount()};
    }

    void LogStaging(const TCHAR* Phase) const
    {
        const FKit Kit = ReadKit();
        const auto* War = World->GetGameInstance()->GetSubsystem<UBHWarSubsystem>();
        const auto Progress = War->GetCampaignProgression();
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_COOP role=%s phase=%s hp=%.2f ammo=%d reserve=%d dressings=%d medkits=%d peer_hp=%.2f position=%s peer=%s score=%d merit=%d priority=%s type=%d elapsed=%.2f"),
            *Role, Phase, Kit.Health, Kit.Ammo, Kit.ReserveAmmo, Kit.Dressings, Kit.Medkits, Kit.PeerHealth,
            *Me->GetActorLocation().ToCompactString(), *Peer->GetActorLocation().ToCompactString(), Progress.LastAfterAction.TotalScore,
            Progress.CampaignMerit, *War->GetPrioritySectorID().ToString(), static_cast<int32>(War->GetPriorityType()),
            CommandStart > 0 ? FPlatformTime::Seconds() - CommandStart : 0.0);
    }

    bool CheckResult(const UBHWarSubsystem& War, const FString* ReportText = nullptr) const
    {
        const auto Progress = War.GetCampaignProgression();
        const auto& Last = Progress.LastAfterAction;
        if (!FirstTurn() || Progress.CompletedOperations != 1 || Progress.SuccessfulOperations != 1 ||
            Last.OperationID.IsNone() || Last.SectorID != TEXT("KoronaCrossroads") || Last.OperationType != EBHWarPriorityType::Attack ||
            !Last.bSucceeded || Last.EnemyCasualties != 3 || Last.FriendlyCasualties != 0 || Last.RecoveredMateriel != 4.5f ||
            Last.TotalScore <= 0 || Progress.CampaignMerit != Last.TotalScore) { return false; }
        if (!ReportText && (Last.OperationID != ResultID || Last.TotalScore != Earned)) { return false; }
        if (!ReportText && !bRecovery) { return true; }
        const FString Amount = FText::AsNumber(Last.RecoveredMateriel).ToString();
        int32 Events = 0;
        for (const auto& Event : War.GetRecentWarEvents())
        {
            if (Event.EventType != TEXT("BattlefieldMaterielRecovered") || Event.SectorID != Last.SectorID) { continue; }
            if (Event.TurnNumber != War.GetTurnNumber() ||
                !Event.Summary.Contains(FString::Printf(TEXT("recovered %s supply"), *Amount))) { return false; }
            ++Events;
        }
        if (!ReportText) { return Events == 1; }
        TArray<FString> Words;
        ReportText->ParseIntoArrayWS(Words);
        const FString Body = FString::Join(Words, TEXT(" "));
        if (Events != 1 || !Body.Contains(FString::Printf(TEXT("BATTLEFIELD RECOVERY +%s SUPPLY"), *Amount)) ||
            !Body.Contains(TEXT("MISSION COMPLETE")) || !Body.Contains(TEXT("AFTER ACTION")) ||
            !Body.Contains(TEXT("HOSTILE LOSSES 3 //")) || !Body.Contains(TEXT("WAR TURN 1 //")) ||
            !Body.Contains(FString::Printf(TEXT("SCORE +%d // MERIT %d "), Last.TotalScore, Progress.CampaignMerit))) { return false; }
        if (!bRecovery)
        {
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_COOP role=%s phase=recovery losses=%d recovered=%.1f events=%d ledger=1 report=1"),
                *Role, Last.EnemyCasualties, Last.RecoveredMateriel, Events);
        }
        return true;
    }

    static bool PressSlate(const FKey& Button, uint32 Code, uint32 Character = 0)
    {
        const FKeyEvent Input(Button, FModifierKeysState(), 0u, false, Code, Character);
        const bool bDown = FSlateApplication::Get().ProcessKeyDownEvent(Input);
        FSlateApplication::Get().ProcessKeyUpEvent(Input);
        return bDown;
    }

    bool ScrollReport(const UBHMissionCompleteWidget& Report, double Now)
    {
        // Slate applies the requested scroll offset during layout. Sample the painted text on a later frame.
        if (Now - ScrollSince < 0.35) { return true; }
        const auto* Backdrop = Cast<UBorder>(Report.GetWidgetFromName(TEXT("NativeDebriefBackdrop")));
        const auto* Scroll = Cast<UScrollBox>(Report.GetWidgetFromName(TEXT("NativeDebriefScroll")));
        const auto* Text = Cast<UTextBlock>(Report.GetWidgetFromName(TEXT("MissionCompleteText")));
        const auto* Footer = Cast<UTextBlock>(Report.GetWidgetFromName(TEXT("NativeDebriefContinue")));
        if (!IsValid(Backdrop) || !Backdrop->IsVisible() || !Scroll || !Scroll->IsVisible() ||
            !Footer || !Footer->IsVisible() || Footer->GetText().IsEmpty() ||
            !Text || !Text->IsVisible() || Text->GetText().ToString() != OriginalReport ||
            Me->GetMissionCompleteMessage().ToString() != OriginalReport) { return Finish(TEXT("report_changed")); }
        const FBox2f Panel = Bounds(Scroll->GetTickSpaceGeometry()), Body = TextBounds(*Text), Hint = TextBounds(*Footer);
        const FBox2f Screen = ScreenBounds(), Frame = Bounds(Backdrop->GetTickSpaceGeometry());
        const float Offset = Scroll->GetScrollOffset(), MaxOffset = Scroll->GetScrollOffsetOfEnd();
        if (ScrollStep == EScroll::Initial) { FooterBounds = Hint; Extent = MaxOffset; }
        if (Body.GetArea() <= 0 || Panel.GetArea() <= 0 || Hint.GetArea() <= 0 || Hint.Min.Y < Panel.Max.Y - 1.f ||
            Frame.GetArea() <= 0 || !Screen.ExpandBy(2.f).IsInside(Frame) || !Screen.ExpandBy(2.f).IsInside(Panel) ||
            !Screen.ExpandBy(2.f).IsInside(Hint) || !Hint.Min.Equals(FooterBounds.Min, 1.f) ||
            !Hint.Max.Equals(FooterBounds.Max, 1.f) || !FMath::IsNearlyEqual(MaxOffset, Extent, 1.f))
        {
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_COOP role=%s phase=report_layout step=%d screen=%s..%s backdrop=%s..%s scroll=%s..%s body=%s..%s footer=%s..%s expected_footer=%s..%s offset=%.2f extent=%.2f expected_extent=%.2f"),
                *Role, int32(ScrollStep), *Screen.Min.ToString(), *Screen.Max.ToString(), *Frame.Min.ToString(), *Frame.Max.ToString(),
                *Panel.Min.ToString(), *Panel.Max.ToString(), *Body.Min.ToString(), *Body.Max.ToString(), *Hint.Min.ToString(),
                *Hint.Max.ToString(), *FooterBounds.Min.ToString(), *FooterBounds.Max.ToString(), Offset, MaxOffset, Extent);
            return Finish(TEXT("report_layout"));
        }

        auto ScrollKey = [&](EScroll Next, const FKey& Button, uint32 Code)
        {
            ScrollStep = Next;
            ScrollSince = Now;
            return PressSlate(Button, Code) || Finish(TEXT("scroll_unhandled"));
        };
        const bool bTop = FMath::Abs(Offset) <= 1.f && Body.Min.Y >= Panel.Min.Y - 2.f;
        switch (ScrollStep)
        {
        case EScroll::Initial:
            if (!bTop) { return Finish(TEXT("report_start")); }
            if (Extent > 1.f) { return ScrollKey(EScroll::PageDown, EKeys::PageDown, 34); }
            if (!Panel.ExpandBy(2.f).IsInside(Body)) { return Finish(TEXT("report_overflow")); }
            break;
        case EScroll::PageDown:
            if (Offset <= 0 || Body.Min.Y >= Panel.Min.Y) { return Finish(TEXT("report_page_down")); }
            PageOffset = Offset;
            return ScrollKey(EScroll::PageUp, EKeys::PageUp, 33);
        case EScroll::PageUp:
            if (Offset >= PageOffset || !bTop) { return Finish(TEXT("report_page_up")); }
            return ScrollKey(EScroll::End, EKeys::End, 35);
        case EScroll::End:
            if (!FMath::IsNearlyEqual(Offset, Extent, 1.f) || Body.Max.Y > Panel.Max.Y + 2.f ||
                Body.Min.Y >= Panel.Min.Y) { return Finish(TEXT("report_end")); }
            Bottom = Offset;
            ScrollStep = EScroll::Captured;
            return Go(EStep::Command, TEXT("DebriefEnd.png"));
        case EScroll::Captured:
            return ScrollKey(EScroll::Home, EKeys::Home, 36);
        case EScroll::Home:
            if (!bTop) { return Finish(TEXT("report_home")); }
            break;
        }
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_COOP role=%s phase=scroll extent=%.2f exercised=%d bottom=%.2f top=%.2f footer=1 focus=1"),
            *Role, Extent, Extent > 1.f, Bottom, Offset);
        if (!PressSlate(bA ? EKeys::Enter : EKeys::M, bA ? 13 : 77, bA ? 13 : 77)) { return Finish(TEXT("continue_unhandled")); }
        return Go(EStep::Done);
    }

    static bool Cleared(const ABHCharacter& Pawn)
    {
        return Pawn.GetCurrentObjectiveID().IsNone() && Pawn.GetCompletedObjectiveIDs().IsEmpty() &&
            !Pawn.IsMissionComplete() && !Pawn.IsMissionFailed();
    }

    bool MatchesHost(const UBHSaveGame& Save, bool bAck) const
    {
        const auto& Progress = Save.CampaignProgression;
        const auto& Last = Progress.LastAfterAction;
        const auto* Weapon = Me->GetWeaponComponent();
        const auto* Injury = Me->GetInjuryComponent();
        const auto* Sector = Save.WarSectorStates.FindByPredicate([](const FBHWarSectorState& Item)
            { return Item.SectorID == TEXT("KoronaCrossroads"); });
        return Save.WarTurnNumber == 1 && Save.WarSimulationAccumulator == ExpectedAccumulator && Save.WarCommittedOperationID.IsNone() &&
            Progress.CompletedOperations == 1 && Progress.SuccessfulOperations == 1 && Progress.CampaignMerit == Earned &&
            Last.OperationID == ResultID && Last.TotalScore == Earned && Last.EnemyCasualties == 3 && Last.RecoveredMateriel == 4.5f &&
            Sector && Sector->Owner == EBHWarFaction::Friendly && Sector->Supply == 54.5f &&
            Save.bOperationDebriefAcknowledged == bAck && Save.OperationDebrief.IsEmpty() == bAck &&
            Save.OwnedKeycardIDs.Contains(TEXT("RedKeycard")) && Save.CollectedKeycardPersistenceIDs.Contains(TEXT("FirstLightRedKeycard")) &&
            Save.UnlockedDoorPersistenceIDs.Contains(TEXT("FirstLightSecurityDoor")) &&
            Me->GetCollectedKeycardPersistenceIDs().Contains(TEXT("FirstLightRedKeycard")) &&
            FMath::IsNearlyEqual(Save.SavedHealth, Me->GetHealthComponent()->GetCurrentHealth()) &&
            Save.SavedWeaponRole == Weapon->GetWeaponRole() && Save.SavedMagazineAmmo == Weapon->GetMagazineAmmo() &&
            Save.SavedReserveAmmo == Weapon->GetReserveAmmo() && Save.SavedMedkitCount == Injury->GetMedkitCount() &&
            Save.SavedFieldDressingCount == Injury->GetFieldDressingCount() &&
            Save.SavedHelmetDurability == Injury->GetHelmetDurability() && Save.SavedBodyArmorDurability == Injury->GetBodyArmorDurability() &&
            Save.SavedFragGrenadeCount == Me->GetFragGrenadeCount() && Save.SavedSmokeGrenadeCount == Me->GetSmokeGrenadeCount() &&
            Save.SavedEngineeringChargeCount == Me->GetEngineeringChargeCount() && Save.SavedAntiVehicleRoundCount == Me->GetAntiVehicleRoundCount();
    }

    bool RestoredScene(const UBHWarSubsystem& War, bool bLog)
    {
        int32 Opening = 0, ActiveOpening = 0, Placed = 0, ActivePlaced = 0, Pickups = 0;
        for (TActorIterator<ABHEnemySoldier> It(World.Get()); It; ++It)
        {
            if (!It->IsFirstLightCompoundGuard()) { continue; }
            const bool bOpening = It->IsFirstLightRouteGuard();
            ++(bOpening ? Opening : Placed);
            if (It->IsOperationGarrisonActive() || !It->IsHidden() || It->GetActorEnableCollision() || It->CanBeDamaged())
            {
                ++(bOpening ? ActiveOpening : ActivePlaced);
            }
        }
        for (TActorIterator<ABHKeycard> It(World.Get()); It; ++It)
        {
            if (It->GetPersistenceID() == TEXT("FirstLightRedKeycard")) { ++Pickups; }
        }
        for (TActorIterator<ABHDoor> It(World.Get()); It; ++It)
        {
            if (It->GetPersistenceID() == TEXT("FirstLightSecurityDoor")) { Gate = *It; }
        }
        const bool bUnlocked = Gate.IsValid() && Gate->IsUnlocked();
        const auto Sector = War.GetSectorState(TEXT("KoronaCrossroads"));
        if (bLog)
        {
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_RECOVERY role=%s phase=world authority=%d opening=%d active_opening=%d reserve=%d active_reserve=%d unlocked=%d pickups=%d card=%d current=%s completed=%d supply=%.2f turn=%d report=%d hp=%.2f ammo=%d reserve_ammo=%d"),
                *Role, Me->HasAuthority(), Opening, ActiveOpening, Placed, ActivePlaced, bUnlocked, Pickups,
                Me->HasKeycard(TEXT("RedKeycard")), *Me->GetCurrentObjectiveID().ToString(), Me->GetCompletedObjectiveIDs().Num(),
                Sector.Supply, War.GetTurnNumber(), Widget<UBHMissionCompleteWidget>() != nullptr,
                Me->GetHealthComponent()->GetCurrentHealth(), Me->GetWeaponComponent()->GetMagazineAmmo(), Me->GetWeaponComponent()->GetReserveAmmo());
        }
        return ActiveOpening == 0 && ActivePlaced == 0 && bUnlocked && Pickups == 0 &&
            Sector.Owner == EBHWarFaction::Friendly && Sector.Supply == 54.5f;
    }

    // Load once on the listen host before the runner starts B. Reacquire the local pawn after ServerTravel.
    bool BeginRecovery()
    {
        const bool bAlone = bA && !bHostReady;
        const double Now = FPlatformTime::Seconds();
        if (Now - Start > 100) { return Finish(TEXT("recovery_timeout")); }
        for (const FWorldContext& Context : GEngine->GetWorldContexts())
        {
            if (Loopback(Context.World(), bAlone)) { World = Context.World(); break; }
        }
        if (!Loopback(World.Get(), bAlone) || !World->HasBegunPlay() || !World->GetGameViewport() ||
            !World->GetGameViewport()->Viewport || !IsValid(World->GetGameInstance())) { return true; }
        auto* Game = World->GetGameInstance();
        if (Expected.IsValid() && (World == SourceWorld || Game != RecoveryGame.Get())) { return true; }
        PC = Game->GetFirstLocalPlayerController();
        Me = PC.IsValid() ? Cast<ABHCharacter>(PC->GetPawn()) : nullptr;
        const auto* State = World->GetGameState<ABHWarGameState>();
        const auto* War = Game->GetSubsystem<UBHWarSubsystem>();
        if (!Me.IsValid() || !Me->IsLocallyControlled() || Me->HasAuthority() != bA || !Me->GetPlayerState() ||
            !State || !War || !IsValid(Me->GetHealthComponent()) || !IsValid(Me->GetWeaponComponent()) ||
            !IsValid(Me->GetInjuryComponent())) { return true; }
        if (bA && !Expected.IsValid())
        {
            auto* Save = Game->GetSubsystem<UBHSaveSubsystem>();
            Expected.Reset(UBHSaveSubsystem::ReadPrimaryForTest());
            if (!Save || Save->IsSoloCampaign() || !Expected.IsValid() || Expected->SavedLevelName != TEXT("L_FirstLight_Graybox") ||
                Expected->bOperationDebriefAcknowledged != bAcknowledged || Expected->OperationDebrief.IsEmpty() != bAcknowledged)
            { return Finish(TEXT("wrong_host_primary")); }
            ExpectedAccumulator = Expected->WarSimulationAccumulator;
            RecoveryGame = Game;
            SourceWorld = World;
            return Save->LoadProgress() || Finish(TEXT("load_rejected"));
        }
        if (!bAlone)
        {
            if (State->PlayerArray.Num() != 2) { return true; }
            for (TActorIterator<ABHCharacter> It(World.Get()); It; ++It)
            {
                if (*It != Me.Get() && It->GetPlayerState()) { Peer = *It; }
            }
            if (!Peer.IsValid() || Peer->IsLocallyControlled() || !IsValid(Peer->GetHealthComponent())) { return true; }
            if (bA)
            {
                const APlayerController* Remote = World->GetNetDriver()->ClientConnections[0]->PlayerController;
                if (!IsValid(Remote) || Remote->IsLocalController() || Remote->GetPawn() != Peer.Get()) { return true; }
            }
        }
        if (StableSince == 0)
        {
            // Earlier reports can carry banked time. The guest starts from the first applied turn-one snapshot.
            if (!bA)
            {
                if (State->GetWarStateRevision() <= 0 || State->GetReplicatedWarTurn() != 1 || War->GetTurnNumber() != 1)
                { return true; }
                ExpectedAccumulator = War->GetSimulationAccumulator();
            }
            StableSince = Now;
        }
        const double Elapsed = Now - StableSince;
        const bool bSample = Now >= NextLog;
        if (bSample) { NextLog = Now + 2; }
        const bool bScene = RestoredScene(*War, bSample);
        Earned = 94;
        ResultID = TEXT("FirstLightExtraction");
        const auto* Report = Widget<UBHMissionCompleteWidget>();
        const auto* Hud = Widget<UBHAmmoHUDWidget>();
        const FString Body = Label(Report, TEXT("MissionCompleteText"));
        const bool bKit = !bA || (MatchesHost(*Expected.Get(), bAcknowledged) &&
            Me->IsOperationDebriefAcknowledged() == bAcknowledged && Body == Expected->OperationDebrief.ToString());
        const bool bResult = CheckResult(*War) && !War->HasCommittedOperation() && Me->HasKeycard(TEXT("RedKeycard"));
        const bool bView = bAcknowledged
            ? !Report && Cleared(*Me.Get()) && Hud && Hud->IsVisible() && !PC->IsMoveInputIgnored() && !PC->IsLookInputIgnored()
            : Report && Report->HasKeyboardFocus() && PC->IsMoveInputIgnored() && PC->IsLookInputIgnored() &&
                Me->HasCompletedFirstLight() && Me->GetCompletedObjectiveIDs().Num() == 4 &&
                !Body.IsEmpty() && Body == Me->GetMissionCompleteMessage().ToString() && CheckResult(*War, &Body);
        // Let the guest replicate before failing a scene mismatch so both sides record the same world.
        if (bSample)
        {
            const FString Message = Me->GetMissionCompleteMessage().ToString();
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_RECOVERY role=%s phase=checking alone=%d ack=%d kit=%d award=%d view=%d scene=%d hud=%d focus=%d guest_objective=%s move_ignored=%d look_ignored=%d body_hash=%08X message_hash=%08X first_light=%d complete=%d matches=%d report_valid=%d"),
                *Role, bAlone, bAcknowledged, bKit, bResult, bView, bScene, Hud && Hud->IsVisible(),
                Report && Report->HasKeyboardFocus(), Peer.IsValid() ? *Peer->GetCurrentObjectiveID().ToString() : TEXT("absent"),
                PC->IsMoveInputIgnored(), PC->IsLookInputIgnored(), Body.IsEmpty() ? 0u : FCrc::StrCrc32(*Body),
                Message.IsEmpty() ? 0u : FCrc::StrCrc32(*Message), Me->HasCompletedFirstLight(), Me->IsMissionComplete(),
                Body == Message, !Body.IsEmpty() && CheckResult(*War, &Body));
        }
        if (Elapsed < 0.8 || !bKit || !bResult || !bView || (!bAlone && (!bScene || !AtShelter())))
        {
            if (Elapsed < 12) { return true; }
            return Finish(!bKit ? TEXT("host_save_mismatch") : !bResult ? TEXT("award_or_keycard") :
                !bView ? TEXT("wrong_presentation_or_objective") : !bScene ? TEXT("compound_not_restored") : TEXT("not_staged"));
        }
        const uint32 Hash = Body.IsEmpty() ? 0u : FCrc::StrCrc32(*Body);
        if (bAlone)
        {
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_RECOVERY role=A phase=restored ack=%d turn=1 merit=%d hp=%.2f ammo=%d reserve=%d card=1 hash=%08X"),
                bAcknowledged, Earned, Me->GetHealthComponent()->GetCurrentHealth(), Me->GetWeaponComponent()->GetMagazineAmmo(),
                Me->GetWeaponComponent()->GetReserveAmmo(), Hash);
            bHostReady = true;
            StableSince = NextLog = 0;
            return true;
        }
        RestoredScene(*War, true);
        StagedKit = ReadKit();
        OriginalReport = Body;
        if (bAcknowledged)
        {
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_RECOVERY role=%s phase=roam report=0 turn=1"), *Role);
        }
        else
        {
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_RECOVERY role=%s phase=report completed=4 turn=1 hash=%08X"), *Role, Hash);
        }
        return Go(EStep::Command, bAcknowledged ? TEXT("Roam.png") : TEXT("Report.png"));
    }

    bool SetMedicHold(bool bHold)
    {
        auto* Settings = MedicSettings.Get();
        return Settings && Settings->ApplyInputModeSettings(Settings->IsToggleAimEnabled(), Settings->IsToggleSprintEnabled(),
            Settings->IsToggleCrouchEnabled(), Settings->IsToggleProneEnabled(), Settings->IsToggleLeanEnabled(), bHold) &&
            Settings->IsHoldInteractionEnabled() == bHold;
    }

    bool BothCaptured(const TCHAR* Frame) const
    {
        return PadViewComplete((AidProfiles + TEXT("A")) / Frame) && PadViewComplete((AidProfiles + TEXT("B")) / Frame);
    }

    // A returns from Admin to stand east of B. On a headless server identify them by
    // their actual positions, never by connection order or simulated possession.
    bool BeginDedicatedAid()
    {
        for (const FWorldContext& Context : GEngine->GetWorldContexts())
        {
            if (Loopback(Context.World())) { World = Context.World(); break; }
        }
        if (!Loopback(World.Get()) || !BothCaptured(TEXT("Staged.png"))) { return true; }
        for (const auto& Remote : World->GetNetDriver()->ClientConnections)
        {
            auto* Pawn = Cast<ABHCharacter>(Remote->PlayerController->GetPawn());
            if (!IsValid(Pawn)) { return true; }
            if (Pawn->GetActorLocation().X > 100) { Me = Pawn; } else { Peer = Pawn; }
        }
        if (!Me.IsValid() || !Peer.IsValid() || Me == Peer) { return Finish(TEXT("staging_roles")); }
        for (TActorIterator<ABHDoor> It(World.Get()); It; ++It)
        {
            if (It->GetPersistenceID() == TEXT("FirstLightSecurityDoor")) { Gate = *It; }
        }
        return Go(EStep::Aid);
    }

    bool PeerVisible() const
    {
        const auto* Body = Peer->GetMesh();
        return !Peer->IsHidden() && IsValid(Body) && Body->GetSkeletalMeshAsset() && !Body->bOnlyOwnerSee &&
            Body->IsRegistered() && Body->ShouldRender();
    }

    FName AidTorsoBone() const
    {
        const auto* Body = Peer->GetMesh();
        if (IsValid(Body))
        {
            for (const FName Bone : {FName(TEXT("spine_03")), FName(TEXT("chest")), FName(TEXT("pelvis"))})
            {
                if (Body->DoesSocketExist(Bone)) { return Bone; }
            }
        }
        return NAME_None;
    }

    bool FacePeer() const
    {
        FVector Eye;
        FRotator View;
        PC->GetPlayerViewPoint(Eye, View);
        FVector Point = Peer->GetActorLocation() + FVector(0, 0, 30);
        if (Peer->IsPlayerIncapacitated())
        {
            const FName Bone = AidTorsoBone();
            if (Bone.IsNone()) { return false; }
            Point = Peer->GetMesh()->GetSocketLocation(Bone);
        }
        const FRotator Aim = (Point - Eye).Rotation();
        return Turn((Aim - View).GetNormalized());
    }

    bool CheckStandingPose() const
    {
        const auto* Body = Peer->GetMesh();
        const auto* Weapon = Peer->GetWeaponComponent();
        const auto* Rifle = IsValid(Weapon) ? Weapon->GetEquippedRifle() : nullptr;
        const auto Right = Body->GetSocketTransform(TEXT("hand_r"), RTS_World);
        const bool bIK = Body->DoesSocketExist(TEXT("ik_hand_gun"));
        const auto Muzzle = IsValid(Rifle) ? Rifle->GetPresentationMuzzleTransform() : FTransform::Identity;
        const double ForwardDot = IsValid(Rifle) ? FVector::DotProduct(Peer->GetActorForwardVector(),
            (Muzzle.GetLocation() - Rifle->GetActorLocation()).GetSafeNormal()) : -1.0;
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_CASUALTY role=B phase=standing actor=%s rotation=%s scale=%s hand_r=%s hand_l=%s hand_r_rot=%s ik_hand_gun_rot=%s rifle=%s socket=%s origin=%s muzzle=%s muzzle_rot=%s forward_dot=%.3f"),
            *Peer->GetActorLocation().ToCompactString(), *Peer->GetActorRotation().ToCompactString(),
            *Peer->GetActorScale3D().ToCompactString(), *Right.GetLocation().ToCompactString(),
            *Body->GetSocketLocation(TEXT("hand_l")).ToCompactString(), *Right.Rotator().ToCompactString(),
            bIK ? *Body->GetSocketRotation(TEXT("ik_hand_gun")).ToCompactString() : TEXT("missing"),
            *GetNameSafe(Rifle), IsValid(Rifle) ? *Rifle->GetAttachParentSocketName().ToString() : TEXT("missing"),
            IsValid(Rifle) ? *Rifle->GetActorLocation().ToCompactString() : TEXT("missing"),
            IsValid(Rifle) ? *Muzzle.GetLocation().ToCompactString() : TEXT("missing"),
            IsValid(Rifle) ? *Muzzle.Rotator().ToCompactString() : TEXT("missing"), ForwardDot);
        return ForwardDot > 0.9;
    }

    bool HoldForAid(bool bRevive, double Now)
    {
        const auto* PromptWidget = Widget<UBHInteractionPromptWidget>();
        const FString Text = Label(PromptWidget, TEXT("NativeInteractionPromptText"));
        const bool bMatches = Text.Contains(bRevive ? TEXT("Hold [F] to revive teammate") : TEXT("Hold [F] to stabilize teammate")) &&
            Text.Contains(bRevive ? TEXT("1 medkit") : TEXT("1 field dressing"));
        if (PressAt == 0)
        {
            const bool bFacing = FacePeer();
            if (!bRevive && !bDownCaptured && Now - AidSince < 1.65) { return true; }
            if (!PeerVisible()) { return Finish(TEXT("casualty_not_visible")); }
            const FName Bone = AidTorsoBone();
            if (Bone != TEXT("spine_03")) { return Finish(TEXT("casualty_spine_missing")); }
            const FVector Spine = Peer->GetMesh()->GetSocketLocation(Bone);
            const double Distance = FVector::Dist2D(Spine, Peer->GetActorLocation());
            const bool bDrifted = !(Distance <= 60.0);
            const bool bReady = bFacing && bMatches && bPromptCaptured && Now - Since >= 0.25;
            if (bDrifted || (bFacing && !bDownCaptured) || bReady)
            {
                UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_CASUALTY role=B phase=%s bone=%s spine=%s prompt=%d distance_cm=%.1f action=%s"),
                    bDownCaptured ? TEXT("aid_pose") : TEXT("down_pose"), *Bone.ToString(), *Spine.ToCompactString(),
                    bMatches, Distance, bRevive ? TEXT("revive") : TEXT("stabilize"));
            }
            if (bDrifted) { return Finish(TEXT("casualty_spine_drift")); }
            if (!bFacing) { return true; }
            if (!bRevive && !bDownCaptured)
            {
                bDownCaptured = true;
                return Go(EStep::Aid, TEXT("Down.png"));
            }
            if (!bMatches) { return true; }
            if (!bPromptCaptured)
            {
                bPromptCaptured = true;
                return Go(EStep::Aid, bRevive ? TEXT("Revive.png") : TEXT("Stabilize.png"));
            }
            if (!bReady) { return true; }
            if (!PromptBelowReticle(*PromptWidget)) { return Finish(TEXT("aid_prompt_layout")); }
            Key(EKeys::F, true);
            PressAt = Now;
            return true;
        }
        const auto* Injury = Me->GetInjuryComponent();
        if (!bMatches || !Peer->IsPlayerIncapacitated() || Peer->IsPlayerCasualtyStabilized() != bRevive ||
            Injury->GetFieldDressingCount() != InitialDressings - int32(bRevive) || Injury->GetMedkitCount() != InitialMedkits)
        {
            const FName Bone = AidTorsoBone();
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_CASUALTY role=B phase=aid_interrupted action=%s held=%.2f prompt=%d dressings=%d medkits=%d down=%d stable=%d spine=%s text=%s"),
                bRevive ? TEXT("revive") : TEXT("stabilize"), Now - PressAt, bMatches,
                Injury->GetFieldDressingCount(), Injury->GetMedkitCount(), Peer->IsPlayerIncapacitated(),
                Peer->IsPlayerCasualtyStabilized(), Bone.IsNone() ? TEXT("missing") :
                    *Peer->GetMesh()->GetSocketLocation(Bone).ToCompactString(), *Text);
            return Finish(TEXT("aid_changed_before_release"));
        }
        if (Now - PressAt < 0.55) { return true; }
        Key(EKeys::F, false);
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_CASUALTY role=B phase=aid action=%s held=%.2f key=F prompt=1 text=%s"),
            bRevive ? TEXT("revive") : TEXT("stabilize"), Now - PressAt, *Text);
        PressAt = 0;
        bReleased = true;
        return true;
    }

    bool PollAid()
    {
        if (!bCasualty || !Loopback(World.Get()) || !Gate.IsValid() || Gate->IsUnlocked() ||
            !Me.IsValid() || !Peer.IsValid() || !IsValid(World->GetGameInstance()) ||
            (!bDedicated && (!PC.IsValid() || PC->GetPawn() != Me.Get() || !Me->IsLocallyControlled() ||
                !World->GetGameViewport() || !World->GetGameViewport()->Viewport))) { return Finish(TEXT("aid_connection")); }
        const bool bAuthority = bDedicated || bListen;
        const bool bMedic = !bA && !bDedicated;
        ABHCharacter* Patient = bMedic ? Peer.Get() : Me.Get();
        ABHCharacter* Medic = bMedic ? Me.Get() : Peer.Get();
        auto* Health = Patient->GetHealthComponent();
        const auto* Supplies = Medic->GetInjuryComponent();
        const auto* War = World->GetGameInstance()->GetSubsystem<UBHWarSubsystem>();
        const auto* State = World->GetGameState<ABHWarGameState>();
        if (!State || State->PlayerArray.Num() != 2 || !War || !IsValid(Health) || !IsValid(Supplies) ||
            !IsValid(Me->GetWeaponComponent()) || !IsValid(Me->GetInjuryComponent()) || !IsValid(Medic->GetHealthComponent()) ||
            Patient->HasAuthority() != bAuthority || (bAuthority && (!Patient->IsPlayerControlled() || !Medic->IsPlayerControlled())) ||
            Medic->IsPlayerIncapacitated() || Medic->GetHealthComponent()->IsDead()) { return Finish(TEXT("aid_roster")); }
        const double Now = World->GetTimeSeconds();
        auto Advance = [&](EAid Next, const TCHAR* Image = nullptr)
        {
            Aid = Next;
            AidSince = Now;
            bPromptCaptured = bReleased = bWalkInput = false;
            return Go(EStep::Aid, bDedicated ? nullptr : Image);
        };
        if (!Shot.IsEmpty())
        {
            if (FScreenshotRequest::IsScreenshotRequested() || !PadViewComplete(Shot)) { return true; }
            Shot.Reset();
        }
        const auto HasObjective = [](const ABHCharacter& Pawn)
        {
            return Pawn.HasKeycard(TEXT("RedKeycard")) && Pawn.GetCurrentObjectiveID() == BHObjectiveIds::UnlockSecurityDoor &&
                Pawn.GetCompletedObjectiveIDs().Num() == 1 && Pawn.IsObjectiveCompleted(BHObjectiveIds::FindRedKeycard);
        };
        if (!HasObjective(*Me.Get()) || (bAuthority && !HasObjective(*Peer.Get())) || War->GetTurnNumber() != 0 ||
            State->GetReplicatedWarTurn() != 0 || War->HasCommittedOperation()) { return Finish(TEXT("aid_shared_state")); }
        const FVector Position = Patient->GetActorLocation();
        const float HP = Health->GetCurrentHealth();
        const bool bDown = Patient->IsPlayerIncapacitated(), bStable = Patient->IsPlayerCasualtyStabilized();
        const bool bGround = Patient->GetCharacterMovement()->IsMovingOnGround();
        const float Countdown = Patient->GetPlayerBleedOutSecondsRemaining();
        const int32 Dressings = Supplies->GetFieldDressingCount(), Medkits = Supplies->GetMedkitCount();
        const double Age = Now - AidSince;
        if (Now >= NextLog)
        {
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_CASUALTY role=%s phase=checking step=%d hp=%.1f down=%d stable=%d seconds=%.1f position=%s move_locked=%d look_locked=%d prompt=%s"),
                *Role, int32(Aid), HP, bDown, bStable, Countdown, *Position.ToCompactString(),
                PC.IsValid() && PC->IsMoveInputIgnored(), PC.IsValid() && PC->IsLookInputIgnored(),
                bMedic ? *Label(Widget<UBHInteractionPromptWidget>(), TEXT("NativeInteractionPromptText")) : TEXT("-"));
            NextLog = Now + 2;
        }
        if (Aid != EAid::Stage && Age > 18) { return Finish(TEXT("aid_phase_timeout")); }
        if (Aid == EAid::Stage)
        {
            if (Position.X < 120 || Position.X > 210 || FMath::Abs(Position.Y - Medic->GetActorLocation().Y) > 50 ||
                !AtShelter() || !bGround || Patient->GetVelocity().Size2D() > 2) { return true; }
            if (!bDedicated)
            {
                if (!FacePeer()) { return true; }
                if (!PeerVisible()) { return Finish(TEXT("peer_not_visible")); }
                UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_CASUALTY role=%s phase=peer visible=1 mesh=%s"),
                    *Role, *GetNameSafe(Peer->GetMesh()));
            }
            if (bMedic)
            {
                MedicSettings = World->GetGameInstance()->GetSubsystem<UBHUserSettingsSubsystem>();
                if (!MedicSettings.IsValid() || MedicSettings->GetInputBinding(TEXT("Interact"), false) != EKeys::F)
                { return Finish(TEXT("wrong_interact_binding")); }
                bRestoreTap = !MedicSettings->IsHoldInteractionEnabled();
                if (bRestoreTap && !SetMedicHold(true)) { return Finish(TEXT("cannot_enable_hold")); }
            }
            StagedKit = ReadKit();
            InitialDressings = Dressings;
            InitialMedkits = Medkits;
            if ((bAuthority || bMedic) && (Dressings < 1 || Medkits < 1)) { return Finish(TEXT("aid_missing_stock")); }
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_CASUALTY role=%s phase=network mode=%s authority=%d"),
                *Role, bDedicated ? TEXT("dedicated") : bListen ? TEXT("listen") : TEXT("client"), bAuthority);
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_CASUALTY role=%s phase=staged patient=%s medic=%s dressings=%d medkits=%d objective=UnlockSecurityDoor card=1 turn=0"),
                *Role, *Position.ToCompactString(), *Medic->GetActorLocation().ToCompactString(), Dressings, Medkits);
            return Advance(EAid::Down, TEXT("Staged.png"));
        }

        // Only the two damage events are injected. Wait for evidence from both isolated views.
        if (bAuthority && ((Aid == EAid::Down && AidHits == 0) || (Aid == EAid::Fatal && AidHits == 1)))
        {
            if (!BothCaptured(AidHits ? TEXT("Revived.png") : TEXT("Staged.png"))) { return true; }
            if (!AtShelter() || !bGround || bDown || Health->IsDead() || (AidHits && HP != 35.f))
            { return Finish(TEXT("invalid_damage_target")); }
            ++AidHits;
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_CASUALTY role=%s phase=hit index=%d hp=%.1f"), *Role, AidHits, HP);
            if (Health->ApplyDamage(Health->GetMaxHealth() + 1.f, nullptr) <= 0) { return Finish(TEXT("damage_rejected")); }
            return true;
        }
        if (Aid == EAid::Down)
        {
            if (!bDown || bStable || HP != 1.f || Health->IsDead() || (bA && !PC->IsMoveInputIgnored())) { return true; }
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_CASUALTY role=%s phase=down hp=%.1f seconds=%.2f stabilized=0"), *Role, HP, Countdown);
            if (bMedic && !(Countdown > 0.f && Countdown <= 45.5f)) { return Finish(TEXT("invalid_bleedout_countdown")); }
            return Advance(EAid::Dress);
        }
        if (Aid == EAid::Dress || Aid == EAid::Revive)
        {
            if (bMedic && !bReleased)
            {
                if (Aid == EAid::Dress && !(Countdown > 0.f && Countdown <= 45.5f)) { return Finish(TEXT("invalid_bleedout_countdown")); }
                return HoldForAid(Aid == EAid::Revive, Now);
            }
            if (Aid == EAid::Dress)
            {
                if (!bStable || HP != 1.f || Countdown != 0 ||
                    ((bAuthority || bMedic) && (Dressings != InitialDressings - 1 || Medkits != InitialMedkits))) { return true; }
                UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_CASUALTY role=%s phase=stabilized hp=%.1f seconds=%.1f dressings=%d medkits=%d"),
                    *Role, HP, Countdown, Dressings, Medkits);
                return Advance(EAid::Revive);
            }
            if (bDown || HP != 35.f || !bGround || ((bAuthority || bMedic) &&
                (Dressings != InitialDressings - 1 || Medkits != InitialMedkits - 1))) { return true; }
            if (bRestoreTap && !SetMedicHold(false)) { return Finish(TEXT("settings_restore_failed")); }
            bRestoreTap = false;
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_CASUALTY role=%s phase=revived hp=%.1f dressings=%d medkits=%d"),
                *Role, HP, Dressings, Medkits);
            FieldStart = Position;
            return Advance(EAid::Walk);
        }
        const FKit Current = ReadKit();
        if ((bMedic ? Current.Health != StagedKit.Health : Current.PeerHealth != StagedKit.PeerHealth) ||
            Current.Ammo != StagedKit.Ammo || Current.ReserveAmmo != StagedKit.ReserveAmmo ||
            Current.Dressings != StagedKit.Dressings - int32(bMedic) || Current.Medkits != StagedKit.Medkits - int32(bMedic) ||
            ((bAuthority || bMedic) && (Dressings != InitialDressings - 1 || Medkits != InitialMedkits - 1)))
        { return Finish(TEXT("aid_kit_changed")); }
        if (Aid == EAid::Fatal)
        {
            if (bDown) { return Finish(TEXT("repeat_incapacitation")); }
            if (!Health->IsDead() || HP != 0) { return true; }
            DeadAt = Now;
            DeathPosition = Position;
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_CASUALTY role=%s phase=dead hp=0 position=%s"), *Role, *Position.ToCompactString());
            return Advance(EAid::Respawn);
        }
        if (Aid == EAid::Respawn)
        {
            if (Health->IsDead() || bDown || HP != Health->GetMaxHealth() || !bGround) { return true; }
            if (bAuthority && (AidHits != 2 || Now - DeadAt < 1.8)) { return Finish(TEXT("early_respawn")); }
            // The replacement must reach a PlayerStart shelter slot, not just regain health.
            // Health and the authoritative position can arrive in different replication updates.
            const double Moved = FVector::Dist2D(Position, DeathPosition);
            const double Separation = FVector::Dist2D(Position, Medic->GetActorLocation());
            const double SlotX = FMath::Clamp(FMath::GridSnap(Position.X, 120.0), 0.0, 240.0);
            const double SlotY = FMath::Clamp(FMath::GridSnap(Position.Y, 105.0), -210.0, 210.0);
            if (!AtShelter() || Moved < 50.0 || FMath::Abs(Position.X - SlotX) > 12 ||
                FMath::Abs(Position.Y - SlotY) > 12 || FMath::Abs(Position.Z - 97.0) > 16)
            {
                if (Age < 5) { return true; }
                UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_CASUALTY role=%s phase=bad_arrival dead=%s position=%s moved_cm=%.1f separation_cm=%.1f"),
                    *Role, *DeathPosition.ToCompactString(), *Position.ToCompactString(), Moved, Separation);
                return Finish(TEXT("not_redeployed_to_shelter"));
            }
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_CASUALTY role=%s phase=respawn hp=%.1f elapsed=%.2f position=%s moved_cm=%.1f separation_cm=%.1f grounded=1"),
                *Role, HP, Now - DeadAt, *Position.ToCompactString(), Moved, Separation);
            FieldStart = Position;
            return Advance(EAid::Redeploy);
        }
        const double Distance = FVector::Dist2D(Position, FieldStart);
        const bool bRevived = Aid == EAid::Walk;
        const double Minimum = bRevived ? 50.0 : 35.0;
        if (!bGround || bDown || HP != (bRevived ? 35.f : Health->GetMaxHealth())) { return true; }
        if (!AtShelter()) { return Finish(TEXT("shelter_separation_lost")); }
        if (bRevived && bMedic && !bStandingCaptured)
        {
            if (Age < 0.6 || !FacePeer()) { return true; }
            if (!PeerVisible()) { return Finish(TEXT("revived_peer_not_visible")); }
            if (!CheckStandingPose()) { return Finish(TEXT("rifle_not_forward")); }
            bStandingCaptured = true;
            return Go(EStep::Aid, TEXT("Standing.png"));
        }
        if (bA)
        {
            const auto* Hud = Widget<UBHAmmoHUDWidget>();
            if (!Hud || !Hud->IsVisible() || PC->IsMoveInputIgnored() || PC->IsLookInputIgnored() || Age < 0.6) { return true; }
            if (bRevived && !PadViewComplete((AidProfiles + TEXT("B")) / TEXT("Standing.png"))) { return true; }
            if (!Turn((FRotator(0, bRevived ? 8 : 0, 0) - PC->GetControlRotation()).GetNormalized())) { return true; }
            if (Aid != EAid::Complete && !bWalkInput)
            {
                if (Distance > 5) { return Finish(TEXT("moved_before_walk")); }
                Walk(EKeys::W);
                bWalkInput = true;
                return true;
            }
            if (Distance < Minimum) { return true; }
            Walk();
        }
        if (Distance < Minimum || Patient->GetVelocity().Size2D() > 2) { return true; }
        if (bRevived)
        {
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_CASUALTY role=%s phase=walk distance_cm=%.1f grounded=1 controls_checked=%d"), *Role, Distance, bA);
            return Advance(EAid::Fatal, TEXT("Revived.png"));
        }
        if (Aid == EAid::Redeploy) { return Advance(EAid::Complete, TEXT("PostRecovery.png")); }
        if (Age < 1.0 || !BothCaptured(TEXT("PostRecovery.png"))) { return true; }
        if (FVector::Dist2D(Position, DeathPosition) < 35 || Distance > 150) { return Finish(TEXT("respawn_correction")); }
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_CASUALTY role=%s phase=recovered distance_cm=%.1f grounded=1 objective=UnlockSecurityDoor card=1 turn=0 position=%s separation_cm=%.1f"),
            *Role, Distance, *Position.ToCompactString(), FVector::Dist2D(Position, Medic->GetActorLocation()));
        if (bDedicated) { return Finish(TEXT("first_light_casualty"), true); }
        if (Walking.IsValid() || Tap.IsValid() || PressAt != 0 || bRestoreTap || !CanTapInteract() ||
            PC->IsMoveInputIgnored() || PC->IsLookInputIgnored()) { return Finish(TEXT("aid_input_not_restored")); }
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_CASUALTY role=%s result=success detail=first_light_casualty"), *Role);
        // Keep the same player, objective history and hit marker subscription for the door and combat.
        bCasualty = false;
        Leg = 0;
        return Go(EStep::Start);
    }

#include "BHFirstLightCoopDefense.inl"
#include "BHFirstLightCoopReturn.inl"

    bool Poll()
    {
        if (Defense != EDefense::Off) { return PollDefense(); }
        const double Deadline = bCasualty || Aid == EAid::Complete ? 270.0 : 165.0;
        if (FPlatformTime::Seconds() - Start > Deadline) { return Finish(TEXT("deadline")); }
        if (bDedicated && Step == EStep::Ready) { return BeginDedicatedAid(); }
        if (Step == EStep::Aid) { return PollAid(); }
        if (Step == EStep::Ready)
        {
            if (bRecovery) { return BeginRecovery(); }
            if (FPlatformTime::Seconds() - Start > 60) { return Finish(TEXT("client_not_ready")); }
            return Begin();
        }
        if (!Loopback(World.Get()) || !PC.IsValid() || !Me.IsValid() || !Peer.IsValid() || !Gate.IsValid() ||
            PC->GetPawn() != Me.Get() || !Me->IsLocallyControlled() || !World->GetGameViewport() ||
            !World->GetGameViewport()->Viewport || !IsValid(Me->GetInjuryComponent()) ||
            !IsValid(Me->GetWeaponComponent()) || !IsValid(Me->GetHealthComponent())) { return Finish(TEXT("connection_or_player_lost")); }
        const auto* War = World->GetGameInstance()->GetSubsystem<UBHWarSubsystem>();
        if (!IsValid(War) || !IsValid(Peer->GetHealthComponent())) { return Finish(TEXT("missing_peer_or_campaign")); }
        if (Me->GetHealthComponent()->IsDead() || Peer->GetHealthComponent()->IsDead() || Me->IsMissionFailed() ||
            Me->IsPlayerIncapacitated() || Peer->IsPlayerIncapacitated()) { return Finish(TEXT("casualty_or_failure")); }
        if (Step >= EStep::Command && (!AtShelter() || !(ReadKit() == StagedKit) || !CheckResult(*War)))
        {
            LogStaging(TEXT("staging_mismatch"));
            return Finish(TEXT("staging_changed"));
        }
        if (bRecovery && (!Me->HasKeycard(TEXT("RedKeycard")) ||
            (bAcknowledged && (!Cleared(*Me.Get()) || Widget<UBHMissionCompleteWidget>()))))
        { return Finish(TEXT("replayed_or_lost_card")); }
        const double Now = World->GetTimeSeconds();
        const double Elapsed = Now - Since;
        if (Step == EStep::Start && Aid == EAid::Complete && !bClockChecked)
        {
            // Wait through a real server interval, then start the usual door-route deadlines.
            const auto* State = World->GetGameState<ABHWarGameState>();
            if (!IsValid(State) || !AtShelter() || Gate->IsUnlocked() || !Me->HasKeycard(TEXT("RedKeycard")) ||
                Me->GetCurrentObjectiveID() != BHObjectiveIds::UnlockSecurityDoor) { return Finish(TEXT("clock_staging_lost")); }
            const double ServerTime = State->GetServerWorldTimeSeconds();
            const float Interval = War->GetCurrentSimulationIntervalSeconds();
            if (Elapsed > 140.0 || !(Interval > 0.f)) { return Finish(TEXT("clock_wait_timeout")); }
            if (!(ServerTime > Interval + 2.0)) { return true; }
            if (!War->IsStrategicClockHeld() || War->GetSimulationAccumulator() != 0.f ||
                War->GetTurnNumber() != 0 || State->GetReplicatedWarTurn() != 0)
            {
                UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_COOP role=%s phase=clock_changed held=%d accumulator=%.3f turn=%d replicated=%d"),
                    *Role, War->IsStrategicClockHeld(), War->GetSimulationAccumulator(), War->GetTurnNumber(), State->GetReplicatedWarTurn());
                return Finish(TEXT("clock_advanced"));
            }
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_COOP role=%s phase=clock_held elapsed=%.2f interval=%.2f accumulator=%.2f turn=%d"),
                *Role, ServerTime, Interval, War->GetSimulationAccumulator(), War->GetTurnNumber());
            bClockChecked = true;
            return Go(EStep::Start);
        }
        const FVector Here = Me->GetActorLocation();
        const FVector Other = Peer->GetActorLocation();
        const auto* Weapon = Me->GetWeaponComponent();
        const double Side = bA ? 1.0 : -1.0;
        if (Tap.IsValid() && Now >= ReleaseAt) { Key(Tap, false); Tap = FKey(); }
        if (Now >= NextLog)
        {
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_COOP role=%s phase=position step=%d leg=%d x=%.1f y=%.1f peer=%s hp=%.1f ammo=%d hits=%d objective=%s"),
                *Role, static_cast<int32>(Step), Leg, Here.X, Here.Y, *Other.ToCompactString(),
                Me->GetHealthComponent()->GetCurrentHealth(), Weapon->GetMagazineAmmo(), Hits, *Me->GetCurrentObjectiveID().ToString());
            if (Step >= EStep::Report)
            {
                const auto* Report = Widget<UBHMissionCompleteWidget>();
                const FString Body = Label(Report, TEXT("MissionCompleteText"));
                const auto Progress = War->GetCampaignProgression();
                UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_COOP role=%s phase=pending shelter=%d report=%d focus=%d matches=%d completed=%d won=%d losses=%d score=%d merit=%d turn=%d map=%d priority=%s type=%d recovered=%.1f"),
                    *Role, AtShelter(), !Body.IsEmpty(), Report && Report->HasKeyboardFocus(), Body == Me->GetMissionCompleteMessage().ToString(),
                    Progress.CompletedOperations, Progress.SuccessfulOperations, Progress.LastAfterAction.EnemyCasualties,
                    Progress.LastAfterAction.TotalScore, Progress.CampaignMerit, War->GetTurnNumber(), Me->IsWarMapOpen(),
                    *War->GetPrioritySectorID().ToString(), static_cast<int32>(War->GetPriorityType()), Progress.LastAfterAction.RecoveredMateriel);
            }
            NextLog = Now + 2;
        }
        const bool bWaitingForA = !bA && (Step == EStep::Start || (Step == EStep::Rally && !Route.IsValidIndex(Leg)));
        if (Elapsed > (Step == EStep::Fight ? 45.0 : bWaitingForA ? 36.0 : 26.0)) { return Finish(TEXT("phase_timeout")); }
        if (!Shot.IsEmpty())
        {
            if (FScreenshotRequest::IsScreenshotRequested() || IFileManager::Get().FileSize(*Shot) <= 0) { return true; }
            Shot.Reset();
        }
        if (!bRecovery && Step < EStep::Command)
        {
            if (!ObserveObjective()) { return true; }
            if (Completed > LayoutCount) { return Finish(TEXT("objective_layout_skipped")); }
            if (Completed == LayoutCount && Completed < 4 && GFrameCounter >= ObjectiveFrame + 3 && Now - ObjectiveSince >= 0.25)
            {
                const bool bLastAttempt = Now - ObjectiveSince >= 1.5;
                if (ObjectiveFits(bLastAttempt)) { ++LayoutCount; }
                else if (bLastAttempt) { return Finish(TEXT("objective_overflow")); }
            }
        }
        switch (Step)
        {
        case EStep::Start:
            if (Elapsed < 0.4) { return true; }
            if (!bStartSceneChecked)
            {
                if (!CheckScene(TEXT("start"))) { return Finish(TEXT("invalid_start_scene")); }
                bStartSceneChecked = true;
            }
            if (Aid == EAid::Complete)
            {
                // B exits on the north side first. A follows the same gap between cover and the road barrier.
                if (Elapsed < 1.0 || (bA && Other.X < 1050)) { return true; }
                if (bA)
                {
                    Route = {{450, Here.Y}, {450, 230}, {1220, 230}, {1220, 910}, {3860, 910}, {3860, 355}};
                    return Go(EStep::Rally);
                }
            }
            else if (!bA && Other.X < 650) { return true; }
            else if (bA)
            {
                // The second spawn is usually beside A. Pass it before strafing; leave clearance from shelter cover at Y=-200.
                const bool bBlocked = Other.X > Here.X && Other.X < 450 && FMath::Abs(Other.Y - Here.Y) < 68;
                const double ExitY = bBlocked ? (Other.Y > Here.Y ? -105.0 : 105.0) : Here.Y;
                if (bBlocked) { Route.Add({Here.X, ExitY}); }
                Route.Append({{450, ExitY}, {450, 230}, {1220, 230}, {2030, 230}, {2030, 0}, {2300, 0}});
                return Go(EStep::Card);
            }
            if (bCasualty) { return Go(EStep::Rally); }
            Route = {{0, 230}, {1220, 230}, {1220, 910}, {3890, 910}, {3890, Lane}, {3990, Lane}};
            return Go(EStep::Rally);
        case EStep::Card:
            if (!Follow() || !Prompt(Card.Get())) { return true; }
            return Go(EStep::Collect, TEXT("Keycard.png"));
        case EStep::Collect:
            if (Elapsed < 0.3) { return true; }
            if (!Prompt(Card.Get(), true)) { return Finish(TEXT("card_focus_lost")); }
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_COOP role=%s phase=prompt target=keycard visible=1 input=F"), *Role);
            Press(EKeys::F);
            if (bCasualty)
            {
                Route = {{2040, 0}, {2040, 230}, {1220, 230}, {450, 230}, {450, Other.Y}, {160, Other.Y}};
                Leg = 0;
                return Go(EStep::Rally);
            }
            Route = {{2040, 0}, {2040, 900}, {3860, 900}, {3860, 355}};
            Leg = 0;
            return Go(EStep::Rally);
        case EStep::Rally:
            if ((bA && Completed < 1) || !Follow() || Completed < 1) { return true; }
            if (bCasualty) { return Go(EStep::Aid); }
            if (bA) { return Go(EStep::Open); }
            if (!Move({3990, Lane}, 8) || Other.X < 3750 || FMath::Abs(Other.Y - Lane) > 20) { return true; }
            if (Gate->IsUnlocked() || !Prompt(Gate.Get())) { return true; }
            return Go(EStep::Door, TEXT("Door.png"));
        case EStep::Door:
            if (Elapsed < 0.35) { return true; }
            if (Gate->IsUnlocked() || !Prompt(Gate.Get(), true)) { return Finish(TEXT("door_focus_lost")); }
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_COOP role=%s phase=prompt target=door visible=1 input=F"), *Role);
            Press(EKeys::F);
            return Go(EStep::Open);
        case EStep::Open:
        {
            FTransform Passage;
            // Stack behind B before the unlock, then follow through as soon as the leaf swings clear.
            if (bA && !Move({3840, Lane}, 8)) { return true; }
            if (Completed != 2 || !Gate->GetOpenPassage(Passage) || (bA && Other.X < 4100)) { return true; }
            LastX = Here.X;
            Walk(EKeys::W);
            return Go(EStep::Cross);
        }
        case EStep::Cross:
            if (!Gate->IsOpen() || !Gate->IsUnlocked()) { return Finish(TEXT("door_closed")); }
            if (LastX < Gate->GetActorLocation().X && Here.X >= Gate->GetActorLocation().X)
            {
                bPassedLeaf = FMath::Abs(Here.Y - Lane) + Me->GetCapsuleComponent()->GetScaledCapsuleRadius() <= Aperture;
            }
            LastX = Here.X;
            if (Here.X < (bA ? 4690 : 4510)) { return true; }
            Walk();
            if (!bPassedLeaf || !Me->GetCharacterMovement()->IsMovingOnGround()) { return Finish(TEXT("invalid_crossing")); }
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_COOP role=%s phase=crossing x=%.1f y=%.1f grounded=1 open=1"), *Role, Here.X, Here.Y);
            InitialAmmo = Weapon->GetMagazineAmmo();
            Leg = 0;
            Route = {{4560, Side * 685}, {7180, Side * 685}, {7180, Side * 110}, {7180, Side * 685}};
            return Go(EStep::Fight);
        case EStep::Fight:
            return Fight(Now, *Weapon);
        case EStep::Reload:
            if (!bReloadedSinceShot && !bReloadRequested)
            {
                if (Elapsed < 0.4 || Tap.IsValid() || Weapon->IsFiring()) { return true; }
                if (ClearedAt == 0 && Weapon->GetMagazineAmmo() > 0) { return Go(EStep::Fight); }
                ReloadAmmo = Weapon->GetMagazineAmmo();
                Reserve = Weapon->GetReserveAmmo();
                if (!Weapon->IsReloading()) { Press(EKeys::R); }
                bReloadRequested = true;
                Since = Now;
                return true;
            }
            if (bReloadRequested)
            {
                if (Weapon->IsReloading() || Tap.IsValid()) { return true; }
                const int32 After = Weapon->GetMagazineAmmo(), Remaining = Weapon->GetReserveAmmo();
                if (After == ReloadAmmo && Remaining == Reserve)
                {
                    if (Elapsed < 4) { return true; }
                    if (!bRetriedEmpty && ReloadAmmo == 0 && Reserve > 0)
                    {
                        // Damage can interrupt a real empty reload. Retry once, outside the double-tap window.
                        bRetriedEmpty = true;
                        bReloadRequested = false;
                        return Go(EStep::Reload);
                    }
                }
                const bool bEmergency = Weapon->GetReloadType() == EBHReloadType::Emergency;
                const bool bBalanced = After > ReloadAmmo && Remaining < Reserve && After + Remaining == ReloadAmmo + Reserve &&
                    bEmergency == (ReloadAmmo == 0);
                UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_COOP role=%s phase=%s before=%d after=%d reserve_before=%d reserve_after=%d emergency=%d"),
                    *Role, bBalanced ? TEXT("reload") : TEXT("invalid_reload"), ReloadAmmo, After, Reserve, Remaining, bEmergency);
                if (!bBalanced) { return Finish(TEXT("invalid_reload")); }
                bReloadRequested = false;
                bReloadedSinceShot = true;
                if (ClearedAt == 0) { return Go(EStep::Fight); }
            }
            // The compound is closed on the east. Double back to its west edge, then round the outer wall and pad.
            Leg = 0;
            Route.Reset();
            if (Here.X > 6800) { Route.Add({7180, Side * 685}); }
            if (Here.X > 4630) { Route.Add({4560, Here.X > 5100 ? Side * 685 : Here.Y}); }
            Route.Append({{4560, Side * 1110}, {6800, Side * 1110}});
            return Go(EStep::Regroup);
        case EStep::Regroup:
            if (!Follow() || Other.X < 6700 || FMath::Abs(Other.Y) < 980) { return true; }
            // Both are behind the compound walls. Round the pad together to limit exposure to the armored threat.
            Leg = 0;
            Route = {{8590, Side * 1110}, {8590, Side * 135}};
            return Go(EStep::Extract);
        case EStep::Extract:
            if (!Follow() || !Turn((FRotator(0, 180, 0) - PC->GetControlRotation()).GetNormalized()) ||
                Other.X < 8320 || FMath::Abs(Other.Y) > 190) { return true; }
            if (Completed != 3 || !Me->GetCharacterMovement()->IsMovingOnGround()) { return Finish(TEXT("invalid_pad")); }
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_COOP role=%s phase=pad x=%.1f y=%.1f peer=%s grounded=1"), *Role, Here.X, Here.Y, *Other.ToCompactString());
            return Go(EStep::Pad, TEXT("Extraction.png"));
        case EStep::Pad:
            if (Elapsed < 0.65) { return true; }
            // Advancing can finish extraction for both players while the other is still turning.
            if (!PeerPadView.IsEmpty())
            {
                if (!PadViewComplete(PeerPadView) || !PadViewComplete(Folder / TEXT("Extraction.png"))) { return true; }
                if (!CheckScene(TEXT("extraction"))) { return Finish(TEXT("invalid_extraction_scene")); }
                PeerPadView.Reset();
                UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_COOP role=%s phase=pad_ready views=2"), *Role);
            }
            if (Completed < 4 && Here.X > 8000) { Walk(EKeys::W); return true; }
            Walk();
            return Go(EStep::Report);
        case EStep::Report:
        {
            const auto* Report = Widget<UBHMissionCompleteWidget>();
            const FString Text = Label(Report, TEXT("MissionCompleteText"));
            const auto* Hud = Widget<UBHObjectiveWidget>();
            if (Completed != 4 || !Me->IsMissionComplete() || !Report || !Report->HasKeyboardFocus() ||
                !PC->IsMoveInputIgnored() || !PC->IsLookInputIgnored() || (Hud && Hud->IsVisible()) ||
                Text != Me->GetMissionCompleteMessage().ToString() || !AtShelter() || !CheckResult(*War, &Text)) { return true; }
            StagedKit = ReadKit();
            OriginalReport = Text;
            const auto Last = War->GetCampaignProgression().LastAfterAction;
            Earned = Last.TotalScore;
            ResultID = Last.OperationID;
            LogStaging(TEXT("staging"));
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_COOP role=%s phase=debrief turn=1 hash=%08X completed=4"),
                *Role, FCrc::StrCrc32(*Text));
            return Go(EStep::Command, TEXT("Debrief.png"));
        }
        case EStep::Command:
        {
            if (Elapsed < 1.0) { return true; }
            if (bRecovery && bAcknowledged)
            {
                Press(EKeys::M);
                return Go(EStep::Done);
            }
            const auto* Report = Widget<UBHMissionCompleteWidget>();
            if (!Report || !Report->HasKeyboardFocus() || !FirstTurn()) { return Finish(TEXT("lost_debrief")); }
            // Leave the host's pending report up until B's real Continue has been processed by authority.
            if (bRecovery && bA && (!Peer->IsOperationDebriefAcknowledged() || !Cleared(*Peer.Get())))
            { return Elapsed < 20 || Finish(TEXT("guest_continue_missing")); }
            return ScrollReport(*Report, Now);
        }
        case EStep::Done:
        case EStep::Safe:
        {
            const auto* Map = Widget<UBHWarMapWidget>();
            if (!Map || !Map->IsVisible() || !Map->HasKeyboardFocus() || !Me->IsWarMapOpen() ||
                Widget<UBHMissionCompleteWidget>() || War->GetPrioritySectorID() != TEXT("KoronaCrossroads") ||
                War->GetPriorityType() != EBHWarPriorityType::Defend || War->HasCommittedOperation())
            {
                return Step == EStep::Done || Finish(TEXT("command_changed"));
            }
            if (Step == EStep::Done)
            {
                CommandStart = FPlatformTime::Seconds();
                return Go(EStep::Safe);
            }
            if (Elapsed < 5.1 || FPlatformTime::Seconds() - CommandStart < 5.1) { return true; }
            if (bRecovery)
            {
                if (!Cleared(*Me.Get()) || !RestoredScene(*War, true)) { return Finish(TEXT("command_world_changed")); }
                if (bA)
                {
                    const auto* Saved = UBHSaveSubsystem::ReadPrimaryForTest();
                    if (!IsValid(Saved) || !MatchesHost(*Saved, true) || !Cleared(*Peer.Get()) ||
                        !Peer->HasKeycard(TEXT("RedKeycard"))) { return Finish(TEXT("acknowledgement_not_saved")); }
                }
                UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_RECOVERY role=%s phase=command turn=1 completed=1 successful=1 merit=%d recovered=4.5"),
                    *Role, Earned);
                return Go(EStep::Complete, TEXT("Command.png"));
            }
            LogStaging(TEXT("safe"));
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_COOP role=%s phase=command turn=1 key=%s"),
                *Role, bA ? TEXT("Enter") : TEXT("M"));
            if (bContinueDefense && !ArmDefense(*War)) { return Finish(TEXT("invalid_defense_order")); }
            return Go(EStep::Complete, TEXT("Command.png"));
        }
        case EStep::Complete:
            if (bRecovery)
            {
                const auto* Map = Widget<UBHWarMapWidget>();
                if (!Map || !Map->HasKeyboardFocus() || !Me->IsWarMapOpen()) { return Finish(TEXT("lost_command_focus")); }
                if (!PressSlate(EKeys::M, 77, 77)) { return Finish(TEXT("close_map_unhandled")); }
                return Go(EStep::CloseMap);
            }
            return FirstTurn() ? Finish(TEXT("first_light_coop"), true) : Finish(TEXT("command_turn_changed"));
        case EStep::CloseMap:
        case EStep::WalkField:
        case EStep::SettleField:
        case EStep::FieldCapture:
        {
            const auto* Hud = Widget<UBHAmmoHUDWidget>();
            if (!Cleared(*Me.Get()) || Widget<UBHMissionCompleteWidget>() || War->HasCommittedOperation())
            { return Finish(TEXT("field_mission_changed")); }
            if (Me->IsWarMapOpen() || Widget<UBHWarMapWidget>() || PC->IsMoveInputIgnored() || PC->IsLookInputIgnored() ||
                !Hud || !Hud->IsVisible() || !Me->GetCharacterMovement()->IsMovingOnGround())
            {
                if (Step == EStep::CloseMap && Elapsed < 1.0) { return true; }
                UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_RECOVERY role=%s phase=blocked map=%d move_ignored=%d look_ignored=%d hud=%d grounded=%d"),
                    *Role, Me->IsWarMapOpen(), PC->IsMoveInputIgnored(), PC->IsLookInputIgnored(),
                    Hud && Hud->IsVisible(), Me->GetCharacterMovement()->IsMovingOnGround());
                return Finish(TEXT("field_controls_blocked"));
            }
            if (Step == EStep::CloseMap)
            {
                FieldStart = Here;
                Walk(EKeys::W);
                return Go(EStep::WalkField);
            }
            const double Distance = FVector::Dist2D(FieldStart, Here);
            if (Step == EStep::WalkField)
            {
                if (Distance < 35.0) { return Elapsed < 2.0 || Finish(TEXT("field_no_movement")); }
                Walk();
                return Go(EStep::SettleField);
            }
            if (Distance < 35.0) { return Finish(TEXT("field_movement_reverted")); }
            if (Step == EStep::SettleField)
            {
                if (Elapsed < 0.8 || Me->GetVelocity().Size2D() > 1.0) { return true; }
                return Go(EStep::FieldCapture, TEXT("Field.png"));
            }
            if (!CheckScene(TEXT("field"))) { return Finish(TEXT("invalid_field_scene")); }
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_RECOVERY role=%s phase=field controls=1 grounded=1 distance_cm=%.1f hud=1 turn=1 merit=%d"),
                *Role, Distance, Earned);
            return Finish(bAcknowledged ? TEXT("first_light_acknowledged") : TEXT("first_light_restored"), true);
        }
        default: return Finish(TEXT("invalid_step"));
        }
    }
};

FAutoConsoleCommand GFirstLightCoopProbe(TEXT("BH.TestFirstLightCoop"),
    TEXT("Exercise First Light from a rendered isolated loopback client or listen host."),
    FConsoleCommandDelegate::CreateLambda([]()
    {
        const auto Probe = MakeShared<FFirstLightCoopProbe>();
        if (!Probe->Isolated())
        {
            UE_LOG(LogTemp, Error, TEXT("BH_TEST_FIRST_LIGHT_COOP role=%s result=failure detail=unsafe_fixture"), *Probe->Role);
            return;
        }
        FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Probe](float) { return Probe->Poll(); }));
    }));

FAutoConsoleCommand GFirstLightRecoveryProbe(TEXT("BH.TestFirstLightRecovery"),
    TEXT("Restore a completed First Light listen checkpoint and observe a fresh loopback join."),
    FConsoleCommandDelegate::CreateLambda([]()
    {
        const auto Probe = MakeShared<FFirstLightCoopProbe>();
        if (!Probe->Isolated(true))
        {
            UE_LOG(LogTemp, Error, TEXT("BH_TEST_FIRST_LIGHT_RECOVERY role=%s result=failure detail=unsafe_fixture"), *Probe->Role);
            return;
        }
        FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Probe](float) { return Probe->Poll(); }));
    }));

FAutoConsoleCommand GFirstLightCasualtyProbe(TEXT("BH.TestFirstLightCasualty"),
    TEXT("Exercise First Light teammate aid and field respawn in an isolated loopback fixture."),
    FConsoleCommandDelegate::CreateLambda([]()
    {
        const auto Probe = MakeShared<FFirstLightCoopProbe>();
        if (!Probe->Isolated(false, true))
        {
            UE_LOG(LogTemp, Error, TEXT("BH_TEST_FIRST_LIGHT_CASUALTY role=%s result=failure detail=unsafe_fixture"), *Probe->Role);
            return;
        }
        FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Probe](float) { return Probe->Poll(); }));
    }));
}
#endif
