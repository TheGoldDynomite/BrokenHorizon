// Included inside FFirstLightCoopProbe. The optional second mission uses the post-travel players and HUD.
    int32 LiveWave = 0, WaitWave = 0;
    double NextAction = 0, FirstHold = -1;
    float HoldProgress = 0;
    bool bHoldView = false, bDoorPressed = false, bReturnCrossed = false;

    bool DefenseTreatment(double Now, bool bSafe)
    {
        const auto* Injury = Me->GetInjuryComponent();
        const auto* Weapon = Me->GetWeaponComponent();
        if (Tap.IsValid() || Weapon->IsReloading() || Injury->IsMedkitTreatmentActive()) { return true; }
        if (Now < NextAction) { return bSafe; }
        const bool bDress = Injury->IsBleeding() && Injury->GetFieldDressingCount() > 0;
        const bool bHeal = bSafe && !Injury->IsBleeding() && Me->GetHealthComponent()->GetHealthPercentage() < 0.82f &&
            Injury->GetMedkitCount() > 0;
        const bool bReload = Weapon->GetMagazineAmmo() < (bSafe ? 16 : 1) && Weapon->GetReserveAmmo() > 0;
        if (!bDress && !bHeal && !bReload) { return false; }
        Press(bDress ? EKeys::H : bHeal ? EKeys::J : EKeys::R);
        NextAction = Now + 0.85;
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_COOP role=%s phase=defense_action input=%s hp=%.2f ammo=%d"),
            *Role, *Tap.ToString(), Me->GetHealthComponent()->GetCurrentHealth(), Weapon->GetMagazineAmmo());
        return true;
    }

    bool DefenseBattle(const FBHActiveOperationSnapshot& Snapshot, double Now)
    {
        const auto& Op = Snapshot.OperationState;
        const int32 Wave = Op.CurrentWave;
        const int32 Resolved = Op.EnemyCasualties + Op.EnemyRoutedCount;
        const auto* Weapon = Me->GetWeaponComponent();
        const int32 Spent = InitialAmmo - Weapon->GetMagazineAmmo() - Weapon->GetReserveAmmo();
        if (Op.DefenseWaveCount < 2 || Op.DefenseEnemiesPerWave <= 0 || Wave < LiveWave || Wave > Op.DefenseWaveCount)
        { return Finish(TEXT("invalid_defense_package")); }
        if (Wave != LiveWave)
        {
            if (Wave != LiveWave + 1 || WaitWave != LiveWave || Op.LivingEnemyCount <= 0 ||
                Op.LivingEnemyCount + Resolved != Wave * Op.DefenseEnemiesPerWave)
            { return Finish(TEXT("missed_defense_wave")); }
            LiveWave = Wave;
            Defense = EDefense::Battle;
            Leg = 0;
            Route.Reset();
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_COOP role=%s phase=defense_wave wave=%d living=%d waves=%d per_wave=%d"),
                *Role, Wave, Op.LivingEnemyCount, Op.DefenseWaveCount, Op.DefenseEnemiesPerWave);
            if (Wave == 2) { return DefenseFrame(EDefense::Battle, TEXT("DefenseWave2.png")); }
        }

        const bool bClear = Op.LivingEnemyCount == 0;
        const FVector Here = Me->GetActorLocation();
        if (bClear && (Op.bWaitingForWave || Op.bSecuringObjective))
        {
            Fire(false);
            Target.Reset();
            if (Resolved != Wave * Op.DefenseEnemiesPerWave) { return Finish(TEXT("defense_accounting")); }
            if (Op.bWaitingForWave && WaitWave != Wave)
            {
                WaitWave = Wave;
                UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_COOP role=%s phase=defense_wait wave=%d living=0 losses=%d routed=%d hits=%d spent=%d"),
                    *Role, Wave, Op.EnemyCasualties, Op.EnemyRoutedCount, Hits, Spent);
            }
            if (Op.bSecuringObjective)
            {
                if (Wave != Op.DefenseWaveCount || Op.ObjectiveSecureProgress < HoldProgress || Snapshot.SecureSecondsRequired < 8.f)
                { return Finish(TEXT("defense_hold_lost")); }
                HoldProgress = Op.ObjectiveSecureProgress;
                if (HoldProgress > 0 && FirstHold < 0) { FirstHold = World->GetTimeSeconds() - HoldProgress; }
                if (Op.bReturningToStaging)
                {
                    Walk();
                    if (!bHoldView || (Hits > 0 && Spent <= 0) || HoldProgress < Snapshot.SecureSecondsRequired || FirstHold < 0 ||
                        World->GetTimeSeconds() - FirstHold < Snapshot.SecureSecondsRequired - 0.65 ||
                        Snapshot.PlayersReturning != 2 || Snapshot.PlayersAtStaging != 0 ||
                        !Gate.IsValid() || !Gate->IsUnlocked()) { return Finish(TEXT("invalid_return_trigger")); }
                    UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_COOP role=%s phase=defense_return players=%d staged=%d support=%d progress=%.2f losses=%d routed=%d spent=%d hits=%d kills=%d"),
                        *Role, Snapshot.PlayersReturning, Snapshot.PlayersAtStaging, Snapshot.SupportAtStaging,
                        HoldProgress, Op.EnemyCasualties, Op.EnemyRoutedCount, Spent, Hits, Kills);
                    Leg = 0;
                    Route.Reset();
                    return DefenseFrame(EDefense::Return, TEXT("DefenseReturn.png"));
                }
                if (!bHoldView && HoldProgress >= 2.f && FVector::Dist2D(Here, DefenseCenter) < 650 &&
                    Me->GetCharacterMovement()->IsMovingOnGround())
                {
                    bHoldView = true;
                    UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_COOP role=%s phase=defense_hold wave=%d progress=%.2f required=%.2f"),
                        *Role, Wave, HoldProgress, Snapshot.SecureSecondsRequired);
                    return DefenseFrame(EDefense::Battle, TEXT("DefenseHold.png"));
                }
            }
        }

        Guards.Reset();
        if (!bClear)
        {
            for (TActorIterator<ABHEnemySoldier> It(World.Get()); It; ++It)
            {
                if (!It->IsDead() && !It->IsHidden() && It->GetActorEnableCollision() && It->IsHostileTo(Me.Get()))
                { Guards.Add(*It); }
            }
        }
        FRotator Error = FRotator::ZeroRotator;
        auto* Visible = Sight(Error);
        if (Visible && Weapon->GetMagazineAmmo() > 0 && !Weapon->IsReloading() && !Tap.IsValid() &&
            !Me->GetInjuryComponent()->IsMedkitTreatmentActive())
        {
            Walk();
            Fire(Turn(Error) && (!bFiring || Target.Get() == Visible));
            Target = Visible;
            return true;
        }
        Fire(false);
        Target.Reset();

        // B anchors the line. A searches around the east end of the comms walls for hidden flankers.
        const FVector2D Post = bA ? FVector2D(6140, 108) : FVector2D(5810, -108);
        if (bA && FMath::Abs(Here.Y) > 175 && (bClear || Wave > 1))
        {
            Move({7160, 0});
            return true;
        }
        if (DefenseTreatment(Now, bClear && FVector::Dist2D(Here, DefenseCenter) < 650)) { Walk(); return true; }
        if (bA && !bClear && Wave == 1 && !Guards.IsEmpty())
        {
            if (Route.IsEmpty())
            {
                const double Side = Guards[0]->GetActorLocation().Y < 0 ? -1 : 1;
                Route = {{6910, 95}, {7160, 95}, {7160, Side * 680}, {7160, -Side * 680}};
            }
            if (Follow()) { Leg = 2; }
        }
        else { Move(Post); }
        return true;
    }

    bool DefenseHome(const FBHActiveOperationSnapshot& Snapshot)
    {
        const FVector Here = Me->GetActorLocation();
        if (!Gate.IsValid() || !Gate->IsUnlocked() || !Snapshot.OperationState.bReturningToStaging ||
            Snapshot.PlayersReturning != 2 || Snapshot.PlayersAtStaging > 1 || Widget<UBHMissionCompleteWidget>())
        { return Finish(TEXT("early_defense_report_or_return_lost")); }
        if (Defense == EDefense::Return)
        {
            // B leads. Keep A out of the narrow opening until the lead player has cleared it.
            if (bA && Peer->GetActorLocation().X > 3900) { return true; }
            if (Leg == 0 && Move({4670, Lane}, 12)) { ++Leg; }
            if (Leg == 1 && Move({4390, Lane}, 8)) { ++Leg; }
            if (Leg < 2 || !Turn((FRotator(0, 180, 0) - PC->GetControlRotation()).GetNormalized())) { return true; }
            if (!Gate->IsOpen() && !bA && !bDoorPressed && Prompt(Gate.Get()))
            {
                Press(EKeys::F);
                bDoorPressed = true;
            }
            FTransform Passage;
            if (!Gate->GetOpenPassage(Passage)) { return true; }
            Lane = Passage.GetLocation().Y;
            LastX = Here.X;
            Defense = EDefense::Passage;
        }
        if (Defense == EDefense::Passage)
        {
            if (!Gate->IsOpen()) { return Finish(TEXT("defense_door_closed")); }
            if (LastX > Gate->GetActorLocation().X && Here.X <= Gate->GetActorLocation().X)
            {
                bReturnCrossed = FMath::Abs(Here.Y - Lane) + Me->GetCapsuleComponent()->GetScaledCapsuleRadius() <= Aperture;
            }
            LastX = Here.X;
            if (Here.X > 3910) { Walk(EKeys::W); return true; }
            Walk();
            if (!bReturnCrossed || !Me->GetCharacterMovement()->IsMovingOnGround()) { return Finish(TEXT("defense_bad_crossing")); }
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_COOP role=%s phase=defense_crossing x=%.1f y=%.1f grounded=1 open=1"),
                *Role, Here.X, Here.Y);
            Route = {{3890, 890}, {1540, 890}, {1540, 240}, {1170, 240}, {1170, 0}, {1030, 0}};
            if (!bA) { Route.Add({120, 0}); }
            Leg = 0;
            Defense = EDefense::Shelter;
            return true;
        }
        if (!Follow() || Snapshot.PlayersAtStaging != 1) { return true; }
        const FVector Home = Snapshot.StagingLocation;
        if ((FVector::Dist2D(Here, Home) <= 450) == bA || (FVector::Dist2D(Peer->GetActorLocation(), Home) <= 450) != bA)
        { return true; }
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_COOP role=%s phase=defense_regroup players=2 staged=1 report=0 support=%d"),
            *Role, Snapshot.SupportAtStaging);
        return DefenseFrame(EDefense::Report, TEXT("DefenseRegroup.png"));
    }

    bool DefenseOutcome(const UBHWarSubsystem& War, const ABHWarGameState& State)
    {
        if (!PadViewComplete(PeerFolder / TEXT("DefenseRegroup.png"))) { return true; }
        const auto Progress = War.GetCampaignProgression();
        const auto& Last = Progress.LastAfterAction;
        const int32 TurnNumber = War.GetTurnNumber();
        if (Defense == EDefense::Report)
        {
            if (bA && !Me->IsMissionComplete() && Me->GetActorLocation().X > 320) { Move({300, 0}); return true; }
            Walk();
            const auto* Report = Widget<UBHMissionCompleteWidget>();
            const FString Text = Label(Report, TEXT("MissionCompleteText"));
            if (!Me->IsMissionComplete() || !Report || !Report->HasKeyboardFocus() || Text.IsEmpty() ||
                !PC->IsMoveInputIgnored() || !PC->IsLookInputIgnored() || Text != Me->GetMissionCompleteMessage().ToString())
            { return true; }
            const auto Snapshot = State.GetActiveOperationSnapshot();
            const auto& Final = Snapshot.OperationState;
            if (Snapshot.Phase != EBHActiveOperationPhase::DebriefSuccess || Snapshot.OperationID != DefenseID ||
                Final.OperationID != DefenseID || !Final.bReturningToStaging || Snapshot.PlayersReturning != 2 ||
                Snapshot.PlayersAtStaging != 2 || Snapshot.SupportAtStaging != Final.LivingAllyCount ||
                Final.EnemyCasualties != Last.EnemyCasualties || Final.EnemyRoutedCount != Last.EnemyRouted ||
                Final.FriendlySupportCasualties != Last.FriendlyCasualties) { return true; }
            if (!Text.Contains(TEXT("COUNTERATTACK REPELLED")) || !Text.Contains(TEXT("MISSION COMPLETE")) ||
                !Text.Contains(FString::Printf(TEXT("STAGING SHELTER // PLAYERS 2/2 // SUPPORT %d HOME, %d LOST"),
                    Snapshot.SupportAtStaging, Last.FriendlyCasualties)) ||
                !Text.Contains(FString::Printf(TEXT("HOSTILE LOSSES %d //"), Last.EnemyCasualties)) ||
                !Text.Contains(FString::Printf(TEXT("SCORE +%d // MERIT %d"), Last.TotalScore, Progress.CampaignMerit)))
            { return Finish(TEXT("defense_report_content")); }
            OriginalReport = Text;
            StagedKit = ReadKit();
        }
        if (!AtShelter() || TurnNumber != 2 || State.GetReplicatedWarTurn() != TurnNumber || War.HasCommittedOperation() ||
            Progress.CompletedOperations != 2 || Progress.SuccessfulOperations != 2 || Last.OperationID != DefenseID ||
            Last.SectorID != DefenseSector || Last.OperationType != EBHWarPriorityType::Defend || !Last.bSucceeded ||
            Last.TotalScore <= 0 || Progress.CampaignMerit != Earned + Last.TotalScore ||
            War.GetSectorState(DefenseSector).Owner != EBHWarFaction::Friendly || !(ReadKit() == StagedKit)) { return true; }
        if (Defense == EDefense::Report)
        {
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_COOP role=%s phase=defense_report operation=%s turn=%d hash=%08X completed=2 successful=2 merit=%d losses=%d routed=%d"),
                *Role, *DefenseID.ToString(), TurnNumber, FCrc::StrCrc32(*OriginalReport), Progress.CampaignMerit,
                Last.EnemyCasualties, Last.EnemyRouted);
            return DefenseFrame(EDefense::Acknowledge, TEXT("DefenseReport.png"));
        }
        if (Defense == EDefense::Acknowledge)
        {
            if (!PadViewComplete(PeerFolder / TEXT("DefenseReport.png")) || (bA && !Peer->IsOperationDebriefAcknowledged())) { return true; }
            const auto* Report = Widget<UBHMissionCompleteWidget>();
            if (!Report || !Report->HasKeyboardFocus() || Label(Report, TEXT("MissionCompleteText")) != OriginalReport ||
                !PressSlate(bA ? EKeys::Enter : EKeys::M, bA ? 13 : 77, bA ? 13 : 77)) { return Finish(TEXT("defense_continue_failed")); }
            Defense = EDefense::NextOrders;
            return true;
        }
        const auto* Map = Widget<UBHWarMapWidget>();
        if (!Map || !Map->IsVisible() || !Map->HasKeyboardFocus() || !Me->IsWarMapOpen() || Widget<UBHMissionCompleteWidget>() ||
            !Cleared(*Me.Get()) || War.GetPrioritySectorID().IsNone() || War.GetPriorityType() == EBHWarPriorityType::None)
        { return true; }
        if (Defense == EDefense::Complete)
        {
            if (!PadViewComplete(PeerFolder / TEXT("DefenseOrders.png"))) { return true; }
            return Finish(TEXT("first_light_return"), true);
        }
        if (bA)
        {
            const auto* Saved = UBHSaveSubsystem::ReadPrimaryForTest();
            if (!IsValid(Saved) || Saved->WarTurnNumber != TurnNumber || !Saved->WarCommittedOperationID.IsNone() ||
                Saved->CampaignProgression.LastAfterAction.OperationID != DefenseID ||
                Saved->CampaignProgression.CampaignMerit != Progress.CampaignMerit || !Saved->bOperationDebriefAcknowledged ||
                !Saved->OperationDebrief.IsEmpty()) { return Finish(TEXT("defense_ack_not_saved")); }
        }
        UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_COOP role=%s phase=defense_orders turn=%d sector=%s type=%d merit=%d"),
            *Role, TurnNumber, *War.GetPrioritySectorID().ToString(), int32(War.GetPriorityType()), Progress.CampaignMerit);
        return DefenseFrame(EDefense::Complete, TEXT("DefenseOrders.png"));
    }

    bool FinishDefense(const UBHWarSubsystem& War, const ABHWarGameState& State, double Now, bool bSample)
    {
        const auto Snapshot = State.GetActiveOperationSnapshot();
        const auto& Op = Snapshot.OperationState;
        if (bSample)
        {
            UE_LOG(LogTemp, Display, TEXT("BH_TEST_FIRST_LIGHT_COOP role=%s phase=defense_status step=%d leg=%d wave=%d living=%d hold=%.2f returning=%d staged=%d/%d support=%d/%d hp=%.1f ammo=%d hits=%d here=%s peer=%s turn=%d report=%d"),
                *Role, int32(Defense), Leg, Op.CurrentWave, Op.LivingEnemyCount, Op.ObjectiveSecureProgress, Op.bReturningToStaging,
                Snapshot.PlayersAtStaging, Snapshot.PlayersReturning, Snapshot.SupportAtStaging, Op.LivingAllyCount,
                Me->GetHealthComponent()->GetCurrentHealth(), Me->GetWeaponComponent()->GetMagazineAmmo(), Hits,
                *Me->GetActorLocation().ToCompactString(), *Peer->GetActorLocation().ToCompactString(), War.GetTurnNumber(),
                Widget<UBHMissionCompleteWidget>() != nullptr);
        }
        if (Defense >= EDefense::Report) { return DefenseOutcome(War, State); }
        if (War.GetCommittedOperationID() != DefenseID || Snapshot.OperationID != DefenseID || Op.OperationID != DefenseID ||
            !Op.bDefendingCapturedCompound || !Op.bOperationActivated || War.GetTurnNumber() != 1 ||
            War.GetCampaignProgression().CompletedOperations != 1) { return Finish(TEXT("defense_order_lost")); }
        return Defense >= EDefense::Return ? DefenseHome(Snapshot) : DefenseBattle(Snapshot, Now);
    }
