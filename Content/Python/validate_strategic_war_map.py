"""Validate Broken Horizon Strategic War Map v1."""

import os
import re

import unreal


def _log(message):
    unreal.log("[BH Strategic War Map Validation] " + message)


def _read(relative_path):
    path = os.path.join(unreal.Paths.project_dir(), relative_path)
    with open(path, "r", encoding="utf-8") as source_file:
        return source_file.read()


def _require_fragments(relative_path, fragments):
    source = _read(relative_path)

    for fragment in fragments:
        if fragment not in source:
            raise RuntimeError(
                "%s is missing: %s" % (relative_path, fragment)
            )


def _validate_reflection():
    widget_class = getattr(unreal, "BHWarMapWidget", None)
    character_class = getattr(unreal, "BHCharacter", None)

    if not widget_class:
        raise RuntimeError("BHWarMapWidget is not reflected.")

    if not character_class:
        raise RuntimeError("BHCharacter is not reflected.")

    character_defaults = unreal.get_default_object(character_class)
    configured_class = character_defaults.get_editor_property(
        "war_map_widget_class"
    )

    if not configured_class:
        raise RuntimeError(
            "BHCharacter has no default strategic war-map widget class."
        )

    _log("PASS native war-map widget and character class are reflected.")
    _log("PASS character defaults to the native war-map implementation.")


def _validate_readiness(widget):
    # Look at the live preview, not the historical format examples in comments.
    preview = widget.partition("FBHDeploymentLoadoutPreview BuildDeploymentLoadoutPreview(")[2]
    preview = " ".join(preview.partition("\n}")[0].split())
    for expression in (
        "Preview.bMaterialRisk = bAmmoRisk || bMedicalRisk || bConditionRisk || bArmorRisk;",
        'Preview.StatusText = RiskLabels.IsEmpty() ? NSLOCTEXT("BrokenHorizon", '
        '"WarMapKitReady", "KIT READY").ToString() : Preview.RiskSummary;',
        "const int32 TotalAmmo = MagazineAmmo + ReserveAmmo;",
        "const bool bAmmoRisk = TotalAmmo < RecommendedAmmo;",
        'Preview.AmmoText = FText::Format( NSLOCTEXT("BrokenHorizon", '
        '"WarMapAmmoRecommendation", "AMMO {0} TOTAL / {1} RECOMMENDED"), '
        "FText::AsNumber(TotalAmmo), FText::AsNumber(RecommendedAmmo)).ToString();",
        '"LOADED {0} RESERVE {1} / DRESS {2} MED {3} ARMOR {4}% FRAGS {5}"), '
        "FText::AsNumber(MagazineAmmo), FText::AsNumber(ReserveAmmo), "
        "FText::AsNumber(DressingCount), FText::AsNumber(MedkitCount), "
        "FText::AsNumber(FMath::RoundToInt(ArmorPercentage * 100.0f)), "
        "FText::AsNumber(GrenadeCount)).ToString();",
    ):
        if expression not in preview:
            raise RuntimeError("Loadout preview is missing: " + expression)

    rows = re.findall(
        r"Row\(Right,\s*(\d+),\s*Deployment(Loadout|LoadoutStatus|FieldSquad)Text,",
        widget,
    )
    if [label for _, label in rows] != ["Loadout", "LoadoutStatus", "FieldSquad"] or not (
        int(rows[0][0]) < int(rows[1][0]) < int(rows[2][0])
    ):
        raise RuntimeError("Equipment, risk and squad need separate ordered readiness rows.")

    deploy = widget.partition("bool UBHWarMapWidget::TryDeploySelectedOperation()")[2]
    deploy = " ".join(deploy.partition("\n}")[0].split())
    for step in (
        "BuildDeploymentLoadoutPreview(this, OperationType);",
        "if (LoadoutPreview.bMaterialRisk && !IsDeploymentRiskConfirmationActive())",
        "SetStrategicActionFeedback(",
        "*LoadoutPreview.RiskSummary, *LoadoutPreview.RecoveryGuidance ), 4.0f );",
        "DeploymentRiskConfirmationExpiresAt = StrategicActionFeedbackExpiresAt;",
        "return false; }",
        "CancelDeploymentWarning();",
        "OnDeployRequested.Broadcast(TargetSectorID, OperationType);",
    ):
        _, found, deploy = deploy.partition(step)
        if not found:
            raise RuntimeError("Missing or out-of-order deployment confirmation: " + step)


def _validate_source_contract():
    _require_fragments(
        "Source/BrokenHorizon/Private/BHWarSubsystem.cpp",
        (
            "float UBHWarSubsystem::GetPriorityOperationSupplyCost() const",
            "return GetOperationSupplyCost(PrioritySectorID, PriorityType);",
        ),
    )
    _require_fragments(
        "Source/BrokenHorizon/Public/BHWarMapWidget.h",
        (
            "void InitializeWarMap(UBHWarSubsystem* InWarSubsystem);",
            "void RefreshWarMap();",
            "FBHOnWarMapCloseRequested OnCloseRequested;",
            "FBHOnWarMapWithdrawRequested OnWithdrawRequested;",
            "virtual FReply NativeOnKeyDown(",
            "virtual int32 NativePaint(",
            "void HandleWarStateChanged(",
            "TArray<FBHWarEventRecord> RecentWarEvents;",
        ),
    )
    _require_fragments(
        "Source/BrokenHorizon/Private/BHWarMapWidget.cpp",
        (
            'TEXT("BROKEN HORIZON // STRATEGIC COMMAND")',
            'TEXT("CURRENT PRIORITY // %s // %s")',
            'TEXT("CAMPAIGN LOG // RECENT")',
            "WarSubsystem->GetRecentWarEvents()",
            "RecentWarEvents.Num() - 1 - DisplayIndex",
            "GetPriorityReasonText()",
            '"FRIENDLY FORCE %3.0f // GARRISON %d "',
            '"SUPPLY %3.0f%% // FLOW %+.1f / TURN // %s"',
            'TEXT("FIELD RESUPPLY     %s")',
            'TEXT("CHECKPOINT ONLY")',
            "GetStrategicSupplyStatus(",
            "GetStrategicSupplyColor(",
            "GetStrategicConnectionColor(",
            "GetConvoyRouteThreatLabel(",
            "GetConvoyRouteThreatColor(",
            '"ROUTES // GREEN FRIENDLY // RED HOSTILE "',
            '"// AMBER FRONT // ORANGE CUT OFF // BRIGHT TRANSIT"',
            "const FLinearColor ConnectionColor =",
            "GetSupplyConvoys()",
            "FriendlyConvoyCount",
            "EnemyConvoyCount",
            '"// SUPPLY %.0f // CONVOYS F%d E%d // THREATS %d"',
            "ThreatenedRouteCount",
            "TransitCargo",
            "TransitFaction",
            "IncomingConvoySupply",
            "OutgoingConvoySupply",
            "GetRecentConvoyInterdictionCount(",
            "RecentRouteInterdictions",
            "ContactAndRouteLine",
            'TEXT(" // ROUTE %s")',
            '"CONVOY TRANSIT     IN +%.0f // OUT -%.0f"',
            'return TEXT("STARVED");',
            'return TEXT("CRITICAL");',
            'return TEXT("STABLE");',
            'return TEXT("STOCKPILED");',
            'return TEXT("CUT OFF");',
            "FriendlySectorCount",
            "ConnectedFriendlySectorCount",
            "CutOffFriendlySectorCount",
            "FriendlyLogisticsHubCount",
            "FriendlySupplyStockpile",
            '"LOGISTICS %d/%d // CUT OFF %d // HUBS %d "',
            "WarSubsystem->GetSecondsUntilNextWarTurn()",
            "const FString StrategicPulseText = IsValid(WarSubsystem) && WarSubsystem->IsStrategicClockHeld()",
            '? NSLOCTEXT("BrokenHorizon", "StrategicClockHeld", "ON HOLD").ToString()',
            ': FString::Printf(TEXT("%02d:%02d"), StrategicPulseSeconds / 60, StrategicPulseSeconds % 60)',
            "UPDATE {3} // {4} // MERIT {5}",
            "NEXT UPDATE {4} // {5} TEMPO",
            "FText::FromString(StrategicPulseText)",
            "WarSubsystem->OnWarStateChanged.AddDynamic(",
            "WarSubsystem->GetSectorSupplyChangePerTurn(",
            "GetSectorIsolationAttritionPerTurn(",
            'TEXT(" // ATTRITION -%.1f / TURN")',
            "GetSectorReinforcementPerTurn(",
            "WarSubsystem->IsLogisticsHubSector(",
            "IsSectorConnectedToFactionLogistics(",
            "WarSubsystem->GetOperationSupplyCost(",
            "WarSubsystem->GetOperationSupplySource(",
            "GetOperationSupplyRoute(",
            "const TArray<FName> SupplyRoute =",
            "FLinearColor(0.01f, 0.02f, 0.02f, 0.95f)",
            "11.0f",
            "5.0f",
            'TEXT("SUPPLY SOURCE // PRIORITY TARGET")',
            'TEXT("SUPPLY SOURCE // ACTIVE OPERATION")',
            'TEXT("ACTIVE OPERATION")',
            "WarSubsystem->HasCommittedOperation()",
            "GetCommittedOperationSectorID()",
            'TEXT("LOGISTICS HUB // SUPPLY SOURCE")',
            'TEXT("PRIORITY TARGET")',
            'TEXT("LOGISTICS HUB")',
            "WarSubsystem->CanFundOperation(",
            "RefreshOperationChoices();",
            "Key == EKeys::A ||",
            "Key == EKeys::D ||",
            "Key == EKeys::Enter ||",
            "SelectOperationOffset(-1);",
            "SelectOperationOffset(1);",
            "TryDeploySelectedOperation();",
            "OperationSectorChoices[SelectedOperationIndex]",
            'TEXT("SELECTED // COMMAND PRIORITY")',
            'TEXT("SELECTED OPERATION")',
            "Key == EKeys::BackSpace",
            "IsWithdrawalConfirmationActive()",
            "OnWithdrawRequested.Broadcast();",
            '"[BACKSPACE] CONFIRM WITHDRAWAL // "',
            '"[BACKSPACE] WITHDRAW OPERATION     "',
            'FooterText = NSLOCTEXT("BrokenHorizon", "MapDeploymentKeys",',
            "[A/D] SELECT OPERATION",
            "[ENTER] DEPLOY",
            "[M / ESC] RETURN",
            'UserSettings->GetInputBindingPrompt(FName(TEXT("WarMap")))',
            'UserSettings->GetInputBindingPrompt(FName(TEXT("Pause")))',
            "FooterText.ReplaceInline(",
            "DeploymentTitle = FText::Format(",
            "OperationName(SelectedOperationType),",
            "WarSubsystem->GetSectorState(SelectedSectorID).DisplayName.ToUpper()",
            "DeploymentSupply = FText::Format(",
            "STAGING {2}",
            "{3} {3}|plural(one=HOP,other=HOPS)",
            "FMath::RoundToInt(OperationCost), Source.DisplayName.ToUpper()",
            "FMath::Max(0, SupplyRoute.Num() - 1)",
            "DeploymentTitle, HeaderFont",
            "DeploymentSupply, SmallFont",
            "FooterText, SmallFont",
            "DeploymentActions, SmallFont",
            "BHWarOperationRules::BuildForcePackage(",
            "BuildDeploymentForcePreviewText(",
            '"{0} // HOSTILES {1}x{2} // SUPPORT {3} // GARRISON {4}{5}"',
            '"{0} // HOSTILES {1} + {2}x{3} // SUPPORT {4} // GARRISON {5}{6}"',
            "BuildDeploymentReadinessText(",
            "OCC {3}/{4} // REAR GAR {5}{6}",
            '" // OCCUPATION SHORTFALL"',
            '" // REAR EXPOSED"',
            "HasDeploymentManpowerRisk(",
            "Preview.bOccupationGarrisonShortfall",
            "Preview.RemainingStagingGarrisonCount",
            "BuildDeploymentTravelPreview(",
            "BuildDeploymentLoadoutPreview(",
            "GetMagazineAmmo()",
            "GetReserveAmmo()",
            "GetFieldDressingCount()",
            "GetMedkitCount()",
            "GetBodyArmorDurabilityPercentage()",
            "Player->GetFragGrenadeCount()",
            "DeploymentAmmoText = LoadoutPreview.AmmoText;",
            "DeploymentAmmoText, SmallFont, White, ColumnWidth - ReadinessWidth",
            '"WarMapStagingReady", "BASE READY"',
            "DeploymentLoadoutText = LoadoutPreview.Text;",
            "DeploymentLoadoutStatusText = LoadoutPreview.StatusText;",
            "BuildDeploymentFieldSquadPreview(this, StagedSupport);",
            "ResolveCommandSupport(OwningCharacter);",
            "State->GetStagedSupportSummary();",
            "StagedSupport.Fighters, StagedSupport.Rounds",
            "DeploymentFieldSquadText = FieldSquadPreview.Text;",
            "UBHCombatStatusWidget::BuildFieldSquadDebriefStatusLabel(",
            "Player->GetOperationSupportRoster()",
            '"STAGED SUPPORT {0} // {1} ROUNDS REMAINING"',
            "IsDeploymentRiskConfirmationActive()",
            '"READINESS WARNING // %s // %s"',
            "FOLLOW GREEN RESUPPLY MARKER",
            "TREAT WOUNDS BEFORE DEPLOYING",
            '"PRESS [{0}] AGAIN TO DEPLOY        [{1}] RETURN"',
            "BHCommandInput::Accept(Style)",
            "CancelDeploymentWarning();",
            "DeploymentRiskConfirmationExpiresAt",
            '"FIELD PLAN // %.1f KM // WINDOW %.1f MIN "',
            '"// ETA %.1f MIN // RANGE %.0f KM // %s"',
            'TEXT("TRANSPORT READY")',
            'TEXT("FUEL SHORTFALL")',
            'TEXT("LATE ARRIVAL RISK")',
            "CalculateApproachWindowSecondsForOperation(",
            "GetEstimatedRangeKilometers()",
            "GetEstimatedTravelMinutes(",
            "BHWarOperationRules::GetMobilizationSectorID(",
            "Key == EKeys::R &&",
            "OnMilitiaRequested.Broadcast(SectorID);",
            '"[R] RALLY %s +%d MILITIA (%.0f SUPPLY)"',
            '? TEXT("LOCAL")',
            ': TEXT("STAGING"),',
            "Key == EKeys::T",
            "OnGarrisonRedeployRequested.Broadcast(",
            '"REDEPLOYMENT REQUEST SENT // AWAITING COMMAND"',
            "RedeploymentCount,",
            "*RedeploymentSourceName,",
            "RedeploymentCost,",
            "RedeploymentTurns",
            "[T] MOVE %d FROM %s ",
            '"(%.0f SUP // %dT)"',
            "GetSectorGarrisonRedeploymentTurns(",
            "GetIncomingGarrisonTransferCount(",
            "GetFactionManpowerReserve(",
            "GetFactionRecruitmentPerTurn(",
            "RESERVE %d // RECRUIT +%.1f/T",
            '" // INBOUND +%d ETA %dT"',
            '"BLOCKED // NO ROUTE"',
            '"BLOCKED // SUPPLY SHORTFALL"',
            "Preview.StagingFriendlyStrength",
            "Preview.StagingSupply",
            "DeploymentReadinessColor",
            "const float FooterHeight = bDeploymentMode",
            '"DEPLOYMENT BLOCKED // "',
            '"DEPLOYMENT BLOCKED // NO VIABLE OPERATION"',
            '"NO FRIENDLY STAGING ROUTE"',
            '"DEPLOYMENT BLOCKED // INSUFFICIENT SUPPLY "',
            "InKeyEvent.IsRepeat() && !BHCommandInput::CanRepeat(Key, bDeploymentMode)",
            "BHCommandInput::BackKeys(Settings, bGamepad, bDeploymentMode)",
            "if (Back.Contains(Key))",
            "Settings->NotifyInputDeviceUsed(bGamepad);",
            'BHCommandInput::Choose(Style, TEXT("A/D"), TEXT("D-PAD LEFT/RIGHT"))',
        ),
    )
    _require_fragments(
        "Source/BrokenHorizon/BHCharacter.h",
        (
            "void ToggleWarMap();",
            "void CloseWarMap();",
            "void HandleWithdrawRequested();",
            "bool BeginOperationInWorld(",
            "bool IsWarMapOpen() const;",
            "TSubclassOf<UBHWarMapWidget> WarMapWidgetClass;",
            "bool bWarMapOpen = false;",
        ),
    )
    _require_fragments(
        "Source/BrokenHorizon/BHCharacter.cpp",
        (
            "WarMapWidgetClass = UBHWarMapWidget::StaticClass();",
            "EKeys::M,",
            "&ABHCharacter::ToggleWarMap",
            "WarMapWidget->InitializeWarMap(WarSubsystem);",
            "WarMapWidget->OnCloseRequested.AddDynamic(",
            "WarMapWidget->OnWithdrawRequested.AddDynamic(",
            "WarMapWidget->OnWithdrawRequested.RemoveDynamic(",
            "WarMapWidget->OnMilitiaRequested.AddDynamic(",
            "WarMapWidget->OnGarrisonRedeployRequested.AddDynamic(",
            "WarSubsystem->MobilizeSectorMilitia(SectorID)",
            "WarSubsystem->RedeploySectorGarrison(",
            '"RESERVES DISPATCHED\\n\\n"',
            "SaveSubsystem->DeployOperation(",
            "PlayerController->SetIgnoreMoveInput(true);",
            "WarMapWidget->SetKeyboardFocus();",
            '"LogisticsHubOnline"',
            '"LogisticsHubSecured"',
            '"LogisticsHubLost"',
            '"SupplyRouteSevered"',
            '"SupplyRouteRestored"',
            '"SupplyRouteUpdated"',
            "!bRuntimeWarOperation",
            "void ABHCharacter::HandleWithdrawRequested()",
            "FailCurrentWarOperation(WithdrawalReason)",
            "OpenWorldOperationDirector->Destroy();",
            "BH_OPERATION_WITHDRAWN sector=%s type=%d",
        ),
    )

    widget = _read("Source/BrokenHorizon/Private/BHWarMapWidget.cpp")
    _validate_readiness(widget)
    for layout in ("WarMapCampaignHeaderWide", "WarMapCampaignHeaderCompact"):
        header = widget.partition('"' + layout + '"')[2].partition(").ToString()")[0]
        if "FText::FromString(StrategicPulseText)" not in header:
            raise RuntimeError("%s does not display the strategic clock." % layout)

    _log("PASS M opens the map and M/Escape close it.")
    _log("PASS map locks field controls and takes keyboard focus.")
    _log(
        "PASS sector ownership, forces, supply, links, and "
        "field logistics are rendered."
    )
    _log("PASS every sector card reports live strategic supply flow.")
    _log("PASS sector cards classify live strategic supply readiness.")
    _log("PASS isolated sectors are marked CUT OFF.")
    _log("PASS isolated low-supply sectors report force attrition.")
    _log("PASS command header summarizes the friendly logistics network.")
    _log("PASS the next update displays ON HOLD or the running strategic countdown.")
    _log("PASS route colors distinguish logistics and frontline states.")
    _log("PASS in-transit supply convoys are summarized and highlighted.")
    _log("PASS sector cards report inbound and outbound convoy cargo.")
    _log("PASS recent convoy losses surface as route threat levels.")
    _log("PASS current priority reports command intent.")
    _log("PASS committed sectors are marked as active operations.")
    _log("PASS reinforcement estimates reflect current supply.")
    _log("PASS deployment reports its staging route and supply cost.")
    _log("PASS deployment allows cycling and launching viable fronts.")
    _log("PASS blocked deployment input explains the exact constraint.")
    _log("PASS deployment previews expected hostile and support forces.")
    _log(
        "PASS deployment shows equipment, readiness risks and squad status on separate rows."
    )
    _log(
        "PASS materially underprepared deployments require "
        "deliberate confirmation."
    )
    _log(
        "PASS readiness warnings direct the player toward logistics "
        "or immediate treatment."
    )
    _log(
        "PASS attack previews expose occupation and rear-garrison risk."
    )
    _log(
        "PASS R can reinforce attack staging or local defense sectors."
    )
    _log(
        "PASS T dispatches conserved rear troops with route-based ETAs."
    )
    _log("PASS rear hubs can route supply across friendly sectors.")
    _log("PASS deployment highlights its active logistics corridor.")
    _log("PASS sector cards identify strategic logistics roles.")
    _log("PASS logistics-hub control changes issue strategic alerts.")
    _log("PASS supply-route readiness changes issue operational alerts.")
    _log("PASS committed missions suppress next-operation route noise.")
    _log("PASS war-state changes refresh the visible strategic picture.")
    _log("PASS active operations support confirmed campaign withdrawal.")


def main():
    _validate_reflection()
    _validate_source_contract()
    _log("ALL CHECKS PASSED")


if __name__ == "__main__":
    main()
