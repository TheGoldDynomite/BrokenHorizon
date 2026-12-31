// Included inside FFirstLightCoopProbe. The core ticker survives travel; world-owned objects do not.
    enum class EDefense { Off, Orders, Deploy, Paid, Travel, Restored, Walk, CloseIn, Contact,
        Battle, Return, Passage, Shelter, Report, Acknowledge, NextOrders, Complete };
    EDefense Defense = EDefense::Off;
    TWeakObjectPtr<UNetConnection> DefenseConnection;
    TWeakObjectPtr<APlayerController> GuestController;
    TWeakObjectPtr<ABHCharacter> OriginalPlayer, OriginalPeer;
    bool bDefenseRebound = false;
    int32 LocalID = INDEX_NONE, PeerID = INDEX_NONE;
    const FName DefenseSector = TEXT("KoronaCrossroads");
    FName DefenseID, DefenseSource;
    FVector DefenseCenter = FVector::ZeroVector;
    float DefenseSupply = 0.f;
    double DefenseStart = 0, DeployedAt = 0;
    FString PeerFolder;

    struct FDefenseKit
    {
        float HP, Helmet, Vest;
        int32 Magazine, Reserve, Dressings, Medkits, Frags, Smoke, Charges, Rockets;
        EBHWeaponRole WeaponRole;
        bool operator==(const FDefenseKit&) const = default;
    } LocalKit{}, RemoteKit{};

    static FDefenseKit DefenseKit(const ABHCharacter& Pawn)
    {
        const auto* Weapon = Pawn.GetWeaponComponent();
        const auto* Injury = Pawn.GetInjuryComponent();
        return {Pawn.GetHealthComponent()->GetCurrentHealth(), Injury->GetHelmetDurability(), Injury->GetBodyArmorDurability(),
            Weapon->GetMagazineAmmo(), Weapon->GetReserveAmmo(), Injury->GetFieldDressingCount(), Injury->GetMedkitCount(),
            Pawn.GetFragGrenadeCount(), Pawn.GetSmokeGrenadeCount(), Pawn.GetEngineeringChargeCount(),
            Pawn.GetAntiVehicleRoundCount(), Weapon->GetWeaponRole()};
    }

    bool ArmDefense(const UBHWarSubsystem& War)
    {
        if (!Cleared(*Me.Get()) || !Me->HasKeycard(TEXT("RedKeycard")) || !Me->GetPlayerState() || !Peer->GetPlayerState() ||
            !Loopback(World.Get()) || !FirstTurn()) { return false; }
        RecoveryGame = World->GetGameInstance();
        SourceWorld = World;
        OriginalPlayer = Me;
        OriginalPeer = Peer;
        LocalID = Me->GetPlayerState()->GetPlayerId();
        PeerID = Peer->GetPlayerState()->GetPlayerId();
        auto* Driver = World->GetNetDriver();
        DefenseConnection = bA ? Driver->ClientConnections[0].Get() : Driver->ServerConnection.Get();
        PeerFolder = FPaths::GetPath(Folder) / (FPaths::GetCleanFilename(Folder).LeftChop(1) + (bA ? TEXT("B") : TEXT("A")));
        for (TActorIterator<ABHOperationSiteMarker> It(World.Get()); It; ++It)
        {
            if (It->GetOperationSitePersistenceID() == TEXT("FirstLightAttackA")) { DefenseCenter = It->GetActorLocation(); }
        }
        if (DefenseCenter.IsZero() || LocalID == PeerID || !DefenseConnection.IsValid()) { return false; }
        LocalKit = DefenseKit(*Me.Get());
        if (bA)
        {
            GuestController = Cast<APlayerController>(Peer->GetController());
            if (!GuestController.IsValid() || DefenseConnection->PlayerController != GuestController.Get() ||
                !IsValid(Peer->GetWeaponComponent()) || !IsValid(Peer->GetInjuryComponent())) { return false; }
            RemoteKit = DefenseKit(*Peer.Get());
            if (LocalKit.Magazine == RemoteKit.Magazine && LocalKit.Reserve == RemoteKit.Reserve)
            { return false; } // Identical rounds cannot reveal an accidental copy of the host's inventory.
        }
        DefenseSource = War.GetOperationSupplySource(DefenseSector, EBHWarPriorityType::Defend);
        const float Cost = War.GetOperationSupplyCost(DefenseSector, EBHWarPriorityType::Defend);
        const float Before = War.GetSectorState(DefenseSource).Supply;
        if (DefenseSource.IsNone() || !(Cost > 0 && Before >= Cost)) { return false; }
        DefenseSupply = Before - Cost;
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_COOP role=%s phase=defense_order player=%d peer=%d source=%s before=%.2f cost=%.2f turn=1 hp=%.2f ammo=%d reserve=%d dressings=%d medkits=%d"),
            *Role, LocalID, PeerID, *DefenseSource.ToString(), Before, Cost, LocalKit.HP,
            LocalKit.Magazine, LocalKit.Reserve, LocalKit.Dressings, LocalKit.Medkits);
        DefenseStart = NextLog = FPlatformTime::Seconds();
        Defense = EDefense::Orders;
        return true;
    }

    bool DefenseSaved() const
    {
        const auto* Save = UBHSaveSubsystem::ReadPrimaryForTest();
        if (!IsValid(Save)) { return false; }
        const auto& Op = Save->OpenWorldOperationState;
        const auto* Source = Save->WarSectorStates.FindByPredicate([this](const auto& Sector)
            { return Sector.SectorID == DefenseSource; });
        return Source && FMath::IsNearlyEqual(Source->Supply, DefenseSupply, 0.01f) &&
            Save->WarTurnNumber == 1 && Save->WarCommittedOperationID == DefenseID &&
            Save->CampaignProgression.CampaignMerit == Earned && Save->CampaignProgression.CompletedOperations == 1 &&
            Save->CampaignProgression.SuccessfulOperations == 1 && Save->CampaignProgression.LastAfterAction.OperationID == ResultID &&
            Save->bRuntimeWarOperation && Save->AssignedWarSectorID == DefenseSector &&
            Save->AssignedWarSupplySourceSectorID == DefenseSource && Save->AssignedWarPriorityType == EBHWarPriorityType::Defend &&
            Op.bHasSnapshot && Op.OperationID == DefenseID && Op.bDefendingCapturedCompound &&
            Op.OperationCenter.Equals(DefenseCenter, 1.0) && !Op.bOperationActivated && Op.CurrentWave == 0 && Op.LivingEnemyCount == 0 &&
            Save->SavedHealth == LocalKit.HP && Save->SavedMagazineAmmo == LocalKit.Magazine && Save->SavedReserveAmmo == LocalKit.Reserve &&
            Save->SavedFieldDressingCount == LocalKit.Dressings && Save->SavedMedkitCount == LocalKit.Medkits &&
            Save->OwnedKeycardIDs.Contains(TEXT("RedKeycard"));
    }

    bool DefenseActors(UWorld* Current, bool bRestored)
    {
        if (!Loopback(Current) || !Current->HasBegunPlay() || !Current->GetGameViewport() || !Current->GetGameViewport()->Viewport ||
            !DefenseConnection.IsValid() || Current->GetGameInstance() != RecoveryGame.Get()) { return false; }
        const auto* Driver = Current->GetNetDriver();
        if ((bA ? Driver->ClientConnections[0].Get() : Driver->ServerConnection.Get()) != DefenseConnection.Get()) { return false; }
        // Seamless travel may replace controllers. Only the original connection and game instance can supply replacements.
        const bool bRebind = Defense == EDefense::Travel && Current != SourceWorld.Get() && !bDefenseRebound;
        auto* LocalPC = RecoveryGame->GetFirstLocalPlayerController();
        APlayerController* ConnectedPC = DefenseConnection->PlayerController;
        if (!IsValid(LocalPC) || !LocalPC->IsLocalController() || LocalPC->HasAuthority() != bA || LocalPC->GetWorld() != Current ||
            !IsValid(ConnectedPC) || ConnectedPC->GetWorld() != Current || (bA ? ConnectedPC == LocalPC : ConnectedPC != LocalPC) ||
            (!bRebind && (Current != World.Get() || PC.Get() != LocalPC || (bA && GuestController.Get() != ConnectedPC)))) { return false; }
        const auto* State = Current->GetGameState<ABHWarGameState>();
        if (!IsValid(State) || State->PlayerArray.Num() != 2 || State->GetWarStateRevision() <= 0) { return false; }
        ABHCharacter* Local = Cast<ABHCharacter>(LocalPC->GetPawn());
        ABHCharacter* Remote = nullptr;
        for (TActorIterator<ABHCharacter> It(Current); It; ++It)
        {
            if (*It == Local || !It->GetPlayerState()) { continue; }
            if (Remote) { return false; }
            Remote = *It;
        }
        const auto Ready = [Current](const ABHCharacter* Pawn, int32 ID)
        {
            return IsValid(Pawn) && Pawn->GetWorld() == Current && IsValid(Pawn->GetPlayerState()) &&
                Pawn->GetPlayerState()->GetPlayerId() == ID && IsValid(Pawn->GetHealthComponent()) &&
                IsValid(Pawn->GetWeaponComponent()) && IsValid(Pawn->GetInjuryComponent()) &&
                IsValid(Pawn->GetCharacterMovement()) && IsValid(Pawn->GetCapsuleComponent());
        };
        if (!Ready(Local, LocalID) || !Ready(Remote, PeerID) || !Local->IsLocallyControlled() || Remote->IsLocallyControlled() ||
            Local->HasAuthority() != bA || Local->GetController() != LocalPC ||
            (bA && (ConnectedPC != Remote->GetController() || ConnectedPC->GetPawn() != Remote)) ||
            (!bRebind && (Me.Get() != Local || Peer.Get() != Remote)) ||
            (Local == OriginalPlayer.Get()) == bRestored || (Remote == OriginalPeer.Get()) == bRestored) { return false; }
        if (bRebind)
        {
            PC = LocalPC;
            if (bA) { GuestController = ConnectedPC; }
            bDefenseRebound = true;
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_COOP role=%s phase=defense_rebound pc=%s connected_pc=%s player=%d pawn=%s peer=%d peer_pawn=%s"),
                *Role, *GetNameSafe(LocalPC), *GetNameSafe(ConnectedPC), LocalID, *GetNameSafe(Local), PeerID, *GetNameSafe(Remote));
        }
        World = Current;
        Me = Local;
        Peer = Remote;
        return true;
    }

    bool DefenseReady(const UBHWarSubsystem& War, const ABHWarGameState& State, bool bContact, bool bLog) const
    {
        const auto Snapshot = State.GetActiveOperationSnapshot();
        const auto& Op = Snapshot.OperationState;
        const auto Progress = War.GetCampaignProgression();
        const auto Assigned = [&](const ABHCharacter& Pawn)
        {
            return Pawn.IsRuntimeWarOperation() && Pawn.GetAssignedWarSectorID() == DefenseSector &&
                Pawn.GetAssignedWarSupplySourceSectorID() == DefenseSource && Pawn.GetAssignedWarPriorityType() == EBHWarPriorityType::Defend &&
                Pawn.GetCurrentObjectiveID() == BHObjectiveIds::EliminateGuard && Pawn.HasKeycard(TEXT("RedKeycard"));
        };
        const bool bAssigned = Assigned(*Me.Get()) && (!bA || Assigned(*Peer.Get()));
        const bool bReport = Widget<UBHMissionCompleteWidget>() != nullptr;
        const bool bControls = !Me->IsWarMapOpen() && !bReport && Me->InputEnabled() &&
            !PC->IsMoveInputIgnored() && !PC->IsLookInputIgnored();
        const auto* Status = Widget<UBHCombatStatusWidget>();
        const bool bHUD = Status && Status->IsVisible() && Status->IsInViewport();
        const bool bWaypoint = bHUD && Status->HasOperationWaypointForTest(bContact);
        const double Distance = FVector::Dist2D(Me->GetActorLocation(), DefenseCenter);
        const double OtherDistance = FVector::Dist2D(Peer->GetActorLocation(), DefenseCenter);
        const bool bNear = Distance <= 1800 && OtherDistance <= 1800 && (bContact || (Distance > 600 && OtherDistance > 600)) &&
            FVector::Dist2D(Me->GetActorLocation(), Peer->GetActorLocation()) + 1.0 >=
                Me->GetCapsuleComponent()->GetScaledCapsuleRadius() + Peer->GetCapsuleComponent()->GetScaledCapsuleRadius();
        const bool bGround = Me->GetCharacterMovement()->IsMovingOnGround() && Peer->GetCharacterMovement()->IsMovingOnGround();
        const bool bKit = DefenseKit(*Me.Get()) == LocalKit && (!bA || DefenseKit(*Peer.Get()) == RemoteKit);
        int32 Directors = 0, Hostiles = 0;
        if (bA)
        {
            for (TActorIterator<ABHOpenWorldOperationDirector> It(World.Get()); It; ++It)
            {
                if (!It->IsOperationInProgress()) { continue; }
                if (!It->GetOperationCenter().Equals(DefenseCenter, 1.0) || It->IsOperationActivated() != bContact) { return false; }
                ++Directors;
            }
        }
        for (TActorIterator<ABHEnemySoldier> It(World.Get()); It; ++It)
        {
            if (!It->IsDead() && It->IsHostileTo(Me.Get()) && !It->IsHidden() && It->GetActorEnableCollision()) { ++Hostiles; }
        }
        const float Supply = War.GetSectorState(DefenseSource).Supply;
        const bool bPaid = !DefenseID.IsNone() && DefenseID != ResultID && War.GetCommittedOperationID() == DefenseID &&
            War.GetCommittedOperationSectorID() == DefenseSector && War.GetCommittedOperationType() == EBHWarPriorityType::Defend &&
            War.GetCommittedOperationSupplySourceSectorID() == DefenseSource && FMath::IsNearlyEqual(Supply, DefenseSupply, 0.01f) &&
            War.GetSectorState(DefenseSector).Owner == EBHWarFaction::Friendly && War.GetTurnNumber() == 1 &&
            State.GetReplicatedWarTurn() == 1 && Progress.CompletedOperations == 1 && Progress.SuccessfulOperations == 1 &&
            Progress.CampaignMerit == Earned && Progress.LastAfterAction.OperationID == ResultID;
        const bool bShared = Snapshot.OperationID == DefenseID && Op.OperationID == DefenseID && Op.bHasSnapshot &&
            Snapshot.SectorID == DefenseSector && Snapshot.SupplySourceSectorID == DefenseSource &&
            Snapshot.OperationType == EBHWarPriorityType::Defend && Snapshot.OperationCenter.Equals(DefenseCenter, 1.0) &&
            Op.OperationVariationIndex == 0 && Op.bDefendingCapturedCompound && Op.bOperationActivated == bContact &&
            Snapshot.Phase == (bContact ? EBHActiveOperationPhase::Combat : EBHActiveOperationPhase::Approach) &&
            Op.CurrentWave == int32(bContact) && Op.LivingEnemyCount == Hostiles && (bContact ? Hostiles > 0 : Hostiles == 0);
        if (bLog)
        {
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_COOP role=%s phase=defense_check step=%d paid=%d id=%s snapshot=%s state=%s shared=%d assigned=%d controls=%d grounded=%d distance=%.1f peer_distance=%.1f kit=%d directors=%d living=%d physical=%d supply=%.2f map=%d report=%d input=%d move_ignored=%d look_ignored=%d hud=%d waypoint=%d"),
                *Role, int32(Defense), bPaid, *DefenseID.ToString(), *Snapshot.OperationID.ToString(), *Op.OperationID.ToString(),
                bShared, bAssigned, bControls, bGround, Distance, OtherDistance, bKit, Directors, Op.LivingEnemyCount, Hostiles, Supply,
                Me->IsWarMapOpen(), bReport, Me->InputEnabled(), PC->IsMoveInputIgnored(), PC->IsLookInputIgnored(), bHUD, bWaypoint);
        }
        return bPaid && bShared && bAssigned && bControls && bWaypoint && bNear && bGround && (bContact || bKit) && (!bA || Directors == 1);
    }

    bool DefenseFrame(EDefense Next, const TCHAR* Image)
    {
        Defense = Next;
        return Go(EStep::Complete, Image);
    }

    bool PollDefense()
    {
        const double Now = FPlatformTime::Seconds();
        if (Now - DefenseStart > (bFinishDefense ? 240 : 75) || !RecoveryGame.IsValid() || !DefenseConnection.IsValid())
        { return Finish(TEXT("defense_timeout_or_disconnect")); }
        if (!Shot.IsEmpty())
        {
            if (FScreenshotRequest::IsScreenshotRequested() || !PadViewComplete(Shot)) { return true; }
            Shot.Reset();
        }
        if (!bA && Defense == EDefense::Paid) { Defense = EDefense::Travel; }
        if (Defense == EDefense::Contact && !bFinishDefense) { return Finish(TEXT("first_light_defense"), true); }
        UWorld* Current = RecoveryGame->GetWorld();
        const bool bSample = Now >= NextLog;
        if (bSample) { NextLog = Now + 2.0; }
        if (Defense == EDefense::Travel && Current == SourceWorld.Get()) { return true; }
        const bool bRestored = Defense >= EDefense::Travel;
        if (!IsValid(Current) || !DefenseActors(Current, bRestored))
        {
            if (bSample)
            {
                const auto* Observed = RecoveryGame->GetFirstLocalPlayerController();
                FString Pawns;
                if (IsValid(Current) && Current->HasBegunPlay())
                {
                    for (TActorIterator<ABHCharacter> It(Current); It; ++It)
                    {
                        const auto* PS = It->GetPlayerState();
                        Pawns += FString::Printf(TEXT(" %s(id=%d pc=%s)"), *GetNameSafe(*It),
                            IsValid(PS) ? PS->GetPlayerId() : INDEX_NONE, *GetNameSafe(It->GetController()));
                    }
                }
                UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_COOP role=%s phase=defense_rebind world=%s controller=%d connection=%d player=%d peer=%d pc=%s connected_pc=%s pawns=%s"),
                    *Role, *GetNameSafe(Current), PC.IsValid(), DefenseConnection.IsValid(), LocalID, PeerID,
                    *GetNameSafe(Observed), *GetNameSafe(DefenseConnection->PlayerController), *Pawns);
            }
            return Defense == EDefense::Travel || Finish(TEXT("defense_player_changed"));
        }
        const auto* War = RecoveryGame->GetSubsystem<UBHWarSubsystem>();
        auto* State = Current->GetGameState<ABHWarGameState>();
        if (!IsValid(War) || !IsValid(State)) { return Finish(TEXT("defense_missing_state")); }
        if (bFinishDefense && Defense >= EDefense::Restored)
        {
            if (Tap.IsValid() && World->GetTimeSeconds() >= ReleaseAt) { Key(Tap, false); Tap = FKey(); }
            if (Me->IsMissionFailed() || Me->IsPlayerIncapacitated() || Peer->IsPlayerIncapacitated() ||
                Me->GetHealthComponent()->IsDead() || Peer->GetHealthComponent()->IsDead())
            { return Finish(TEXT("defense_casualty_or_failure")); }
            if (Defense >= EDefense::Contact) { return FinishDefense(*War, *State, Now, bSample); }
        }
        if (Defense == EDefense::Orders)
        {
            if (!PadViewComplete(PeerFolder / TEXT("Command.png"))) { return true; }
            if (bA)
            {
                const auto* Saved = UBHSaveSubsystem::ReadPrimaryForTest();
                if (!IsValid(Saved) || !MatchesHost(*Saved, true) || !Peer->IsOperationDebriefAcknowledged())
                { return Finish(TEXT("defense_unacknowledged")); }
            }
            Defense = EDefense::Deploy;
        }
        if (Defense == EDefense::Deploy && bA && !War->HasCommittedOperation())
        {
            if (DeployedAt > 0 && Now - DeployedAt < 0.5) { return true; }
            const auto* Map = Widget<UBHWarMapWidget>();
            if (DeployedAt < 0 || !Map || !Map->HasKeyboardFocus() || !Me->IsWarMapOpen() ||
                !PressSlate(EKeys::Enter, 13, 13)) { return Finish(TEXT("defense_deploy_rejected")); }
            DeployedAt = DeployedAt == 0 ? Now : -1;
            return true;
        }
        if (Defense == EDefense::Deploy && DefenseID.IsNone()) { DefenseID = War->GetCommittedOperationID(); }
        if (!DefenseID.IsNone() && War->HasCommittedOperation() && War->GetCommittedOperationID() != DefenseID)
        { return Finish(TEXT("defense_order_changed")); }

        if (Defense == EDefense::Deploy || Defense == EDefense::Travel)
        {
            if (!DefenseReady(*War, *State, false, bSample)) { return true; }
            if (bA && !DefenseSaved()) { return Finish(TEXT("defense_primary_mismatch")); }
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_COOP role=%s phase=%s operation=%s player=%d peer=%d source=%s supply=%.2f turn=1 wave=0 living=0 grounded=1 continuity=1 hp=%.2f ammo=%d reserve=%d dressings=%d medkits=%d position=%s"),
                *Role, bRestored ? TEXT("defense_restored") : TEXT("defense"), *DefenseID.ToString(), LocalID, PeerID,
                *DefenseSource.ToString(), DefenseSupply, LocalKit.HP, LocalKit.Magazine, LocalKit.Reserve, LocalKit.Dressings,
                LocalKit.Medkits, *Me->GetActorLocation().ToCompactString());
            return bRestored ? DefenseFrame(EDefense::Restored, TEXT("DefenseRestored.png"))
                             : DefenseFrame(EDefense::Paid, TEXT("Defense.png"));
        }
        if (Defense == EDefense::Paid)
        {
            if (!PadViewComplete(PeerFolder / TEXT("Defense.png"))) { return true; }
            Defense = EDefense::Travel;
            const auto* Save = RecoveryGame->GetSubsystem<UBHSaveSubsystem>();
            if (!IsValid(Save) || !Save->HasValidSaveGame() || !DefenseSaved()) { return Finish(TEXT("defense_missing_save")); }
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_COOP role=A phase=restart operation=%s"), *DefenseID.ToString());
            return Me->RestartCheckpoint() || Finish(TEXT("defense_restart_rejected"));
        }
        if (Defense == EDefense::Restored)
        {
            if (!PadViewComplete(PeerFolder / TEXT("DefenseRestored.png"))) { return true; }
            if (bFinishDefense)
            {
                if (DefenseTreatment(Now, true)) { return true; }
                Marker = Widget<UBHHitMarkerWidget>();
                if (!Marker.IsValid()) { return Finish(TEXT("defense_no_marker")); }
                Marker->OnHitPresentedForTest.AddSP(AsShared(), &FFirstLightCoopProbe::HitPresented);
                Hits = Kills = 0;
                Target.Reset();
                Guards.Reset();
                InitialAmmo = Me->GetWeaponComponent()->GetMagazineAmmo() + Me->GetWeaponComponent()->GetReserveAmmo();
                for (TActorIterator<ABHDoor> It(Current); It; ++It)
                {
                    if (It->GetPersistenceID() == TEXT("FirstLightSecurityDoor")) { Gate = *It; }
                }
                if (!Gate.IsValid() || !Gate->IsUnlocked()) { return Finish(TEXT("defense_gate_not_restored")); }
            }
            FieldStart = Me->GetActorLocation();
            Defense = EDefense::Walk;
        }
        const FVector Position = Me->GetActorLocation();
        const FVector Toward = DefenseCenter - Position;
        const bool bWalking = Defense == EDefense::Walk;
        if (!bWalking && !PadViewComplete(PeerFolder / TEXT("DefenseWalk.png"))) { return true; }
        if (bWalking ? FVector::Dist2D(Position, FieldStart) < 35 : (!bA && Toward.Size2D() > 525))
        {
            FRotator Aim = Toward.Rotation();
            Aim.Pitch = 0;
            if (Turn((Aim - PC->GetControlRotation()).GetNormalized())) { Walk(EKeys::W); }
            return true;
        }
        Walk();
        if (bWalking)
        {
            if (Me->GetVelocity().Size2D() > 2 || !Me->GetCharacterMovement()->IsMovingOnGround()) { return true; }
            if (PC->IsMoveInputIgnored() || PC->IsLookInputIgnored() ||
                FVector::Dist2D(FieldStart, DefenseCenter) <= Toward.Size2D()) { return Finish(TEXT("defense_walk_invalid")); }
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_COOP role=%s phase=defense_walk distance_cm=%.1f grounded=1 controls=1"),
                *Role, FVector::Dist2D(Position, FieldStart));
            return DefenseFrame(EDefense::CloseIn, TEXT("DefenseWalk.png"));
        }
        if (!DefenseReady(*War, *State, true, bSample)) { return true; }
        const auto Op = State->GetActiveOperationSnapshot().OperationState;
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_COOP role=%s phase=defense_contact operation=%s wave=1 living=%d position=%s peer=%s"),
            *Role, *DefenseID.ToString(), Op.LivingEnemyCount, *Position.ToCompactString(), *Peer->GetActorLocation().ToCompactString());
        return DefenseFrame(EDefense::Contact, TEXT("DefenseContact.png"));
    }
