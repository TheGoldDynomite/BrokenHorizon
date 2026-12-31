# Active playable slice - First Light co-op

Current focus on 2026-12-30 is [A1, Q3](Alpha_Roadmap.md). The
[Editor handoff](../EDITOR_HANDOFF.md) covers the two-player controls.
Attack A remains a separate operation with its own checks below.

## Working constraint

The user requires Unreal Editor / Play in Editor validation. Do not cook or
package the game unless the user explicitly asks. Compile the Editor target
only when changes require it. Existing release-only packaging gates remain
unproven and deferred; Editor evidence does not satisfy those gates.

## First Light with two players

Open `/Game/BrokenHorizon/Maps/L_FirstLight_Graybox`. In Play options
set Number of Players to 2 and select Play As Client. Start New Editor
Window (PIE). Keep the map closed until the opening mission is complete.

1. One player uses **F** on the red card in **01 / Admin**. Their partner
   uses **F** at **02 / Security**. Both players clear the door.
2. Defeat the three guards, reload with **R** and treat wounds with
   **H** or **J**. Move together along the outside of the compound to
   **04 / Rally**. The armored vehicle can still fire on this route.
3. Verify both players return to separate positions at staging with
   their own remaining kit. Compare the reports. Page Down and Page Up
   move the text if it overflows. The Continue hint stays visible.
4. Have one player press **Enter** and the other **M**. Both should see
   **Defend Korona Crossroads** on turn 1. Repeat as a listen server.
5. On the listen host, take that defense order on Route A with **Enter**.
   Confirm again if your kit triggers a warning. Both players arrive
   near the captured compound. Compare the two loadouts with staging.
6. Before closing to 6 m, choose **Esc > Restart Checkpoint** on the
   host. Stay connected. Walk the guest into the ring first and check
   both players see the counterattack. Leaving and joining again is a
   separate recovery path.
7. Cover the flanks at **03 / Comms**. Treat wounds during breaks
   between waves. When the last attack breaks, stay inside the hold
   area until **Staging Shelter** replaces the defense marker.
8. Return through the same Security door. Let the guest reach the
   shelter first and watch the player and support counts. Bring the
   host and surviving support in for the report. Press **M** on the
   guest and **Enter** on the host to compare the next order.

## Launch the separate Attack A operation from the title screen

Open `/Game/BrokenHorizon/Maps/L_MainMenu` and choose **Play > Standalone
Game** in the Unreal Editor. In the game this is the default map. No
Blueprint, asset or input changes are required.

1. Choose **Start Solo** or press **Enter**. In the field, press **M**
   to open Strategic Command. With **Attack Korona Crossroads** and
   **Route A** selected, press **Enter** to deploy with two followers.
2. Press **Esc** and select **Return to Command**. The game must save
   before leaving. Check the turn, operations and merit on the title.
3. Reopen the game and choose **Continue Solo**. Check the order,
   ammunition, squad, keycard and location. The multiplayer controls
   use separate saves. Do not select **Host New Campaign** to continue.
4. A backup notice means the primary could not be loaded. If neither
   file can be used, the solo action is disabled and both files stay
   in place. Hosting a game cannot clear them.

## Withdraw and retry in solo play

Use a test campaign for this check. Confirming withdrawal records
a loss. After deploying for the first assault, press **M**, then
**Backspace** once. The map should stay open with the order intact.
Press **Backspace** again within three seconds to withdraw. Read the
survivor count and their ammunition on the failed report.

Restart and choose **Continue Solo**. The report should still be
open. Press **Enter** for command and compare the staged support
and the first wave of the proposed assault. Deploy with **Enter**.
After the next save, restart and check the same squad, ammunition
and active wave. Only the new order costs supply.

## Player outcome and scope

Complete the first loop in Broken_Horizon_1.0_Roadmap.md: resistance-base
preparation, deployment roster, travel and reconnaissance, Attack A combat,
ammunition/casualty/vehicle consequences, return or withdrawal, debrief/save,
and a next deployment that reflects those consequences. Fix failures within
this loop before selecting another feature or expanding water-route content.
Do not count the separate four-objective First Light tutorial as this slice.

Preserve existing dirty documentation/configuration and water/lighting scripts.
No production-code defect is established by the initial read-only inspection.

## Evidence inspected

- Saved/Logs/Codex/validation-latest.json: September 6 00:10 PDT gate passed
  Project Doctor, incremental Editor build, and full BrokenHorizon automation;
  task review was skipped.
- Saved/Logs/Codex/AutomationReport-20260906-001026/index.json: 135 successes,
  6 successes with warnings, 0 failures, 0 not run, 0 in process. This was
  NullRHI automation, not a rendered or human-controlled playtest.
- The report includes operation snapshot compatibility/identity, field-squad
  readiness/debrief, save-game round-trip, and persistent-war tests. These
  support individual contracts; they do not prove the full player loop.
- Docs/Production/ModuleImplementationPlan.md records the FirstLightAttackA
  authored checkpoint and operation-gated first-wave formation.
- Source/BrokenHorizon/BHCharacter.cpp: ToggleWarMap opens deployment mode
  when no runtime war operation is active and the campaign is unresolved.
- Source/BrokenHorizon/Private/BHWarMapWidget.cpp: A/D selects operations;
  Enter deploys; a readiness warning can require another Enter; M/Esc closes
  the strategic map; Backspace requests and confirms withdrawal.
- Source/BrokenHorizon/Private/BHOpenWorldOperationDirector.cpp: the normal
  variant is deterministic from sector and operation type. An arbitrary
  Attack choice is not guaranteed to be Attack A. Do not force a fixture
  completion or silently relabel Attack B as accepted Attack A evidence.

## First user PIE pass

1. Open /Game/BrokenHorizon/Maps/L_FirstLight_Graybox in Unreal Editor.
   Use Play in Editor with one player for the initial control/route pass.
2. Press M (or the saved War Map binding). Before deployment, inspect available
   force/readiness, loadout/ammunition, supplies, staging, and the operation
   briefing. Select an Attack with A/D; Enter deploys. Confirm another Enter
   only if choosing to accept the displayed readiness warning.
3. Record the selected sector and route label. The target is ROUTE A /
   BASELINE APPROACH. If deployment is unavailable, another operation is
   already active, or only another variant is reached, report that exact
   state before resetting any save or using test-only commands.
4. Follow the operation through normal player movement and combat. Check
   whether staging, reconnaissance, cover, objectives, and return/extraction
   are understandable without developer directions. Report missing steps as
   defects rather than skipping them. Observe ammo and casualty/vehicle
   changes where they occur; do not create casualties merely to finish a test.
5. Complete the operation and inspect its debrief and checkpoint feedback.
   Confirm the outcome explains resource/territory consequences and local
   fireteam readiness. Continue and inspect the next deployment. It must
   reflect the resulting state and clear the completed operation presentation.
6. Report the first failed step, its visible message, and whether it occurs
   before deployment, during travel/combat, at debrief, or on continuation.
   If it passes, report the route and the before/after consequences observed.

## Remaining acceptance after the first pass

- Base preparation, travel/reconnaissance, tactical objective, and return
  work through physical input and remain understandable in the rendered game.
- A successful operation changes the next deployment as designed.
- Withdrawal produces the intended consequence and allows continued play.
- The normal checkpoint reload/Continue flow restores the observed result.
- A two-player listen-server PIE pass proves host/client objective and outcome
  convergence, owner-specific inventory/readiness, and no stale presentation.
- Only after those observations and any necessary fixes/review may this slice
  be called accepted. Source/automation, rendering, player controls, and
  multiplayer/persistence observations must be recorded separately.

No engine process, cook, package, source edit, or map mutation was started by
this selection pass. Read-only explorer: bh_code_explorer. Engine execution
remains unassigned until an actual validation run is needed.

## Door approach obstruction repair - 2026-09-06

User reported a large solid green rectangle beside the First Light door.
Fresh Editor inspection identified FirstLightWaterShoreWest: a 700 x 1000 x
80 cm terrain cube at (4300,300,80), overlapping the security door and reaching
120 cm above ground. The scoped repair lowered only its center Z to -41,
putting its top 1 cm below FL_Ground and avoiding a coplanar surface.
The shoreline generator now uses the same west-bank position.

Verified: read-only inspection, backed-up Editor mutation, save/unload/reload,
125-actor recorded identity/transform/mesh/material/collision preservation, and
read-only First Light keycard/door/guard/extraction contract PASS. Evidence:
Saved/Logs/BH-DoorShoreline-Inspect.log,
Saved/Logs/BH-DoorShoreline-Apply2.log,
Saved/FirstLightDoorShorelineRepair/20260906-135452-607429b6/report.json,
and Saved/Logs/BH-DoorShoreline-Contract.log.
The validator's nav-settings warning belongs to its separate L_Prototype
comparison, not the repaired First Light map.

Agents: bh_code_explorer, bh_cpp_implementer, bh_reviewer. No C++ rebuild,
cooking or packaging was needed. Editor commandlet execution is complete.
Pending player check: reopen First Light in Editor, collect the keycard, unlock
the security door and walk through; confirm the raised green block is gone.
This fixes one reported obstruction; Attack A acceptance remains pending.

## Door presentation and bleeding reload repair - 2026-09-06

User confirmed the raised green block is gone. Their next PIE findings were a
cube-shaped security door and bleeding repeatedly preventing reload completion.

The door now uses the small authored SM_FirstLightSecurityDoor asset: an 8 cm
steel leaf with panels, trim, a warning plate, hinges and lever handles on both
faces. Hardware bounds are 18 x 200 x 200 cm. Its pivot moved to the leaf edge
while retaining the opening footprint, keycard, persistence ID and opening
settings. One simple box collider is saved with the mesh. The generator uses
the same asset/hinge placement; the original prototype asset is unchanged.
Authoring uses full UnrealEditor with -nullrhi; the script rejects unsupported
apply environments before mutation. No cook or package was generated.

Periodic injury damage now carries a scoped ongoing-damage context. Character
and owning-client damage handling preserve reload for that damage, while direct
hits still interrupt. Health loss, feedback, original damage causer and death
remain active. Tests cover repeated bleed ticks completing a reload exactly
once, direct-hit interruption, owner-notification policy, nested damage context,
and lethal bleeding ending the reload.

Validation evidence:
- Editor C++ build and full Tools/Validate.ps1 -RequireTests -SkipReview passed.
  Saved/Logs/Codex/AutomationReport-20260906-073712/index.json contains 136
  successes, 9 successes with warnings, 0 failures/not-run/in-process (145 total).
  Three new warnings concern transient test-world rifle teardown without a world
  context; the other six warning cases predate this fix. No production failure
  was reported. Focused BleedingReload tests also passed independently.
- Saved/FirstLightSecurityDoor/20260906-144211-27c555bb/report.json verifies
  backed-up apply, map save/reload, 125 actors and unchanged unrelated inventory.
- Saved/FirstLightSecurityDoor/20260906-144301-d0740a07/report.json verifies the
  saved mesh in a fresh process, including bounds, materials and one collider.
  Saved/Logs/BH-SecurityDoor-SerializedInspect.log records route-contract PASS.
- Saved/Reports/DoorPresentation-After.png was visually inspected in the rendered
  Editor. The leaf, panels and hardware are visible; existing bright graybox
  lighting remains. This does not prove physical interaction or navigation.
- Saved/Logs/BH-DoorReload-FirstLightSmoke.log records First Light loaded for play
  and exited normally with no logged errors. This is unattended startup only.
- Scoped agents used: bh_code_explorer, bh_architect, bh_cpp_implementer,
  bh_test_engineer, bh_build_debugger and bh_reviewer. Final review found no
  supported blockers; coordinator owned engine execution.

Minimum next PIE checks: inspect the new door, collect the keycard, unlock it
and walk through. Fire some rounds, then reload while actively bleeding; the
reload should finish while health continues to drain. Physical-input and
listen-server host/client proof remain pending; local RPC implementation tests
do not prove network delivery. Attack A acceptance remains in progress.

## User acceptance and asset sourcing - 2026-09-06

User reports that the door and bleeding/reload fixes all work in their Editor
playtest. Record this as user-reported acceptance of the two reported defects;
it does not establish multiplayer or the complete Attack A loop.

Going forward, source existing FREE assets only instead of making custom
art assets by default. Present a short list of suitable assets, prices when
verifiable, visual fit, formats, integration needs and storage impact before
acquisition. Paid replacements are deferred until the user requests them later.
Check the applicable license and UE 5.8 import compatibility before integration.
Keep changes scoped to the current playable slice and test in Editor without
cooking or packaging. Existing gameplay code remains the integration owner.

Initial door candidates (research only; no download/purchase/import):
- Metal Door, Guadalupe Munoz, free FBX. Sparse listing; quality/materials and
  import readiness need inspection. https://www.fab.com/listings/3a42f5a7-65ef-44d0-8532-15dd4ee276e4
- Doors - Armored Door, Nick Abrams, Unreal Engine format, no Blueprints.
  Candidate to combine with the working native door interaction.
  https://www.fab.com/listings/19b7db02-8a5a-4d32-9d5b-c77c3c416fb2
- Bunker and Bay Doors, swizzle, Unreal Engine format, ten animated Blueprints
  and 41 static meshes. Broader future bunker/base use; more integration scope.
  https://www.fab.com/listings/c5ee7ffa-260a-4ba7-862a-55bd6068ff51

Paid listing pages did not expose selectable current prices to the research
reader; confirm exact license-tier price and download size before acquisition.

User clarified the current asset budget is zero: use free assets now and replace
them with paid assets later only if needed and explicitly authorized. Import
only the assets required for the current slice to limit disk usage. Keep art
references replaceable without rebuilding the working gameplay systems.

## Free door integration - 2026-09-06

The user downloaded the free Fab Metal Door. It is imported and applied locally
in First Light with its original proportions, the existing military material,
a saved box collider and a stationary side panel. Downloaded texture maps are
absent, so its preview's rust finish cannot be reproduced from the delivery.
See Docs/Production/FreeMetalDoor.md for provenance, reproduction and evidence.
The acquired assets are ignored by Git and the local map change remains
uncommitted: the GitHub repository is public and source redistribution rights
have not been established. Public scripts retain the authored fallback.
User subsequently confirmed "it all works good" after the requested Editor test of the imported door, keycard and passage. This closes the reported free-door replacement for single-player PIE. Multiplayer and the full Attack A loop remain separate pending acceptance gates.

## Attack A deployment and death recovery - 2026-09-06

Status: Code-complete; quick Editor/PIE validation remains.

Fresh source inspection found active-operation RespawnAfterDeath returned before
ClientCompleteFieldRespawn, leaving the owner death screen/HUD/input unrecovered.
The branch now invokes that existing owner recovery even when insertion fails,
clears the respawn timer and old velocity, restores movement/speed and preserves
the director and operation progress. No checkpoint reload is introduced.

Initial rapid insertion (400 m preference) and death redeployment (200 m
preference) now share BHOperationPlacement::TryFindGroundedInsertion. It queries
a bounded set of closer/angular fallback candidates with the actual character
capsule, requires nonpenetrating walkable support and destination clearance,
rejects pawn support, and leaves outputs unchanged on failure. Teleport success
is checked before notifications/activation; redeployment reports actual distance.

Evidence:
- BuildEditor-20260906-081303 compiled source but linking was blocked by the
  interactive Editor DLL lock. User saved/closed Editor; BuildEditor-20260906-081530
  then linked successfully. No compiler fix was required.
- Five real-physics placement tests passed without warnings in
  Saved/Logs/Codex/AutomationReport-20260906-081538/index.json: grounded query,
  missing floor/output preservation, penetration, steep slope, closer fallback.
- Full Tools/Validate.ps1 -RequireTests -SkipReview passed: report
  Saved/Logs/Codex/AutomationReport-20260906-081728/index.json contains 141
  successes, 9 successes with warnings, zero failures/not-run/in-process.
- Saved/Logs/BH-AttackInsertion-Grounded.log records actual character deployment
  of NorthPass Attack A, five initial hostiles, operation checkpoints and normal
  exit. A unique BHTestSaveSlotSuffix and UserDir isolated campaign writes.
  This fixture forces Attack variation A. Its anchorless First Light route
  bypasses initial rapid insertion, so it does not prove that branch or death
  recovery; actual collision tests provide the placement evidence.
- No rendered death recovery, physical controls after respawn, complete wave
  victory/debrief or multiplayer recovery is claimed. Existing owner RPC call
  was independently source-reviewed; it still needs interactive/network proof.
- Agents: bh_code_explorer, bh_architect, bh_cpp_implementer, bh_test_engineer,
  bh_reviewer and bh_build_debugger. Main thread owned engine execution.

Runtime fixture note: -DisablePython avoids unnecessary Python dependency
installation when using a fresh -UserDir. An initial baseline attempt was stopped
when startup began that setup; the successful isolated baseline and post-change
runs used -DisablePython. No cook or package was generated.

Next PIE check: open First Light, press M, select an Attack and deploy. Record
its route label. During the operation, after death and respawn, confirm the death
screen clears, HUD and movement/look/fire work again, the character is standing
on ground, and the same operation continues. Then continue the original full
Attack A acceptance steps through completion/debrief/next deployment.

## Reading the Korona route in standalone play

Start from the title screen as described above. Check the **KORONA /
STAGING** sign, two empty numbered bays and a sky beyond the shelter.
The bays show survivors only after the campaign is won and the squad
has come home. The following checks need no map or Blueprint edits.

1. Follow the dashed lines around the roadblock to **01 / ADMIN**.
   Look down inside the entrance at the yellow floor markings and
   press **F** for the red card.
2. Leave through the entrance and go around the building to **02 /
   SECURITY**. Aim at the door and press **F**. The prompt should
   sit below the crosshair and leave room for the squad order.
3. Walk through to **03 / COMMS**. The save point is to the left.
   Look for blue ammunition cases with yellow bands and olive medical
   cases with a white plus. Use an available case when low, save,
   then continue. A consumed case and its markings should stay gone.
4. During the return, follow **SECURITY** and then **ADMIN** back
   towards staging. Check that the doorway, cover and followers still
   behave as in the walkthrough below.

## Korona Crossroads approach - 2026-12-29

`Tools/TestAttackDeployment.ps1` reached the first-wave access card by
simulating normal controller and Slate input in a rendered Editor game.
It starts First Light with an isolated profile, opens the map with M and
uses Enter once. No operation fixture commits or chooses a route. The player
walks to the right of the center roadblock, fires, enters admin and collects
the red keycard with F. See `Docs/TEST_MATRIX.md` for pass criteria.

## Korona Crossroads security door and first contact - 2026-12-29

`Tools/TestAttackDeployment.ps1 -ThroughCombat` continues the same operation
through the security door. The rendered test confirms a rifle kill and a
wave-one checkpoint with four of the original five defenders remaining.

For the single-player PIE walkthrough on `L_FirstLight_Graybox`, choose
Attack Korona Crossroads on Route A. After collecting the card, leave
through the admin entrance, turn around the building and approach the door.
Press F once. Check that the HUD asks you to go through until you cross,
then switches to clearing the site. After a kill, check the hostile and
enemy loss counts.

## Korona Crossroads compound assault - 2026-12-29

In two consecutive rendered runs of
`Tools/TestAttackDeployment.ps1 -ThroughAssault`, both original followers
crossed on foot and the HUD reached wave 2/3 with two hostiles, five
losses and support 2/2. See
`Docs/PROJECT_STATE.md` for the captures and checkpoint logs.

For the remaining manual check, start a fresh solo PIE game on
`/Game/BrokenHorizon/Maps/L_FirstLight_Graybox`. Press M, select Attack
Korona Crossroads, Route A, and press Enter. Use F on the admin keycard
and again at security. Leave both soldiers on Follow and move about four
metres past the doorway. Watch them line up, walk through one at a time
and spread out. Clear the five defenders and check the reinforcement
count and support status. Also try Hold and resume Follow at the approach.
No Blueprint or map changes are required.

## Securing Korona Crossroads and returning to staging

Continue the solo PIE walkthrough above. Fight both reinforcement waves.
Move into the centre of the communications compound after the last
defender falls. Keep the area clear for eight seconds. The hold timer
should count down, then the destination should switch to STAGING SHELTER.

Turn back through security and follow the approach road around admin and
the central barrier. Bring the team into the shelter where the player
started. The operation should stay active until the player and surviving
support are back on foot. Check the returned count and losses at the top
of the debrief, the sector outcome and the after-action score. Press
Enter to continue and check the strategic map before the next deployment.
No new assets, input bindings or Blueprint connections are required.

The Western FOB is the strategic supply source. Its separate kit has no
walkable connection to the First Light corridor. The mission ends at the
playable field shelter. Check network play and the separate tutorial
independently.

## Returning to defend the captured compound

Continue the solo First Light run above. Load the checkpoint at the
debrief. Check the score, the returned support count and Korona's new
owner. Press Enter to open Strategic Command. The selected order should
read **Defend Korona Crossroads** with **Hold the captured compound**.
Check the staged soldiers and their remaining rounds under Field Readiness.

Press Enter to deploy. Confirm again if the map warns about the loadout.
The squad should start inside security facing the communications compound.
Check wave 1 of 3, two attackers and support 2/2. Load the deployment
checkpoint and compare the objective, health, armor, ammunition and
medical supplies. The Western FOB should have paid for the defense once.
No Blueprint, input or map edits are required.

## Holding Korona and returning to command

Continue the solo defense above. Cover both flanks, then watch the comms
corridor. The final pair splits between the corridor and a side lane.
During a break, check the next approach and countdown. Load the checkpoint
after the first wave and confirm the cleared wave stays clear.

If hostiles control the center for 20 seconds, the line falls. Move back
inside the marker to stop the breach. Once all three waves clear, stay
within 6.5 m for eight seconds. Check the green hold meter and the
**Counterattack repelled** report. Compare returning support, health and
rounds to the surviving soldiers. Restart the game, load the report, press
Enter and check that Strategic Command shows the same campaign totals.
The original compound guards should stay inactive. No Editor changes are
required.

## From Korona to South Bridge

In solo First Light, continue the second victory report with Enter.
Choose **Attack South Bridge** and check **Route B // East Bank Insertion**.
Compare your remaining rounds and the staged support count with the
debrief. Press Enter to deploy. If the map warns about low ammunition,
press Enter again only to accept the warning. Load the active checkpoint
and check that the order and staging supply are unchanged.

Face west from the east bank. Use the staggered road barriers for cover
or enter the screened walkway on the right. Both routes emerge by the
checkpoint. Between waves, look down at a blue box with yellow bands
and press **F** to recover up to 30 rounds. Medical packs have a white
cross. Use **H** to stop bleeding and **J** to apply a medkit.
Clear the west bank and both reaction waves, then stand
within 6.5 m of the objective for eight seconds. Check the result, supply
change and returning soldiers. Reload the report and press **Enter** to
return to Strategic Command. No map, input or Blueprint edits are needed.

## Hold the captured crossing

In solo First Light, continue from the South Bridge victory. Select
**Defend South Bridge** and confirm **Route B // Hold the West Bank**.
Check the staging cost and press **Enter**. You arrive beside the
checkpoint facing east with 20 seconds before contact.

Look down to the left at the green case with yellow bands. Check the
price, then press **F** once to resupply or keep that stock for later.
The case repairs armor, replenishes ammunition and field supplies,
and services nearby support who need it. Check the new balance and
use first aid for your own wounds. Reload to verify the same order,
remaining countdown, roster and kit. A used case stays closed.

Watch the road, then the covered walkway, then both. If overrun,
return to the checkpoint and clear the attackers before the countdown
ends. Hold the cleared west bank for eight seconds. Check the fourth
debrief, reload and press **Enter** for the next orders.

## Attack Eastern Logistics Depot

When command recommends the depot, check **Route B // Eastern Depot //
South Gate**. The receiving bays are 32 m ahead. Check the staging
cost, press **Enter** and confirm the readiness warning if shown.
The first guards are already on site.

At the gate, look left at the marked supply case. **F** spends the
displayed amount at the named staging sector. Reload and check that a
used case stays closed. Use **R** for a full magazine. **K** throws a
smoke grenade through the opening above the blue barrier. Give the
smoke time to form. It blocks visibility for both squads. Take the rail
spur on the left or freight lane on the right. Two guards cover the bay
entrances while the patrol can investigate noise. Clear the bays and
watch both rear alleys for reinforcements. Use **H** for bleeding and
**J** for wounds between waves. Secure the marked loading apron for
eight seconds and compare the fifth debrief before and after restart.

## Defend Eastern Logistics Depot

Open Strategic Command with **Enter** or **M**. Select **Defend Eastern
Logistics Depot** with **A** or **D** if another operation is highlighted.
Check the cost and press **Enter**. Confirm any readiness warning. Face
the south gate from inside the receiving bays. You have 20 seconds.
Look left and press **F** for the displayed price to service the squad,
or save that supply and let the case close when the fight starts.
Check your magazine with **R**, use **H** to stop bleeding and **J**
to treat wounds. Reload the game to check the remaining time and kit.

Cover the freight lane on your left, then the rail spur on your right.
Turn around for the third wave from both rear alleys. If command
reports a fourth wave, return to the bays facing the gate and cover
both lanes. Repel any breach and hold the cleared apron for eight
seconds. Check the sector, supply, merit and returning soldiers in
the sixth debrief. Restart and check them again before deploying.

## Attack North Pass and report the outcome

With Korona held and North Pass outside friendly control, open
Strategic Command. Use **A** or **D** until the lower panel shows
**Attack / North Pass** and **Route A // North Pass // Customs Post**.
The recommended defense can stay at the top of the map. Check the
staging sector and cost. Press **Enter** to deploy and confirm a
readiness warning if prompted.

At the first roadblock use **F** on the left case for supplies while
the guards are active. Walk around either end of the barrier. Use
**K** to cover the exposed gap outside the tall green screen. Move
around the outside edge and regroup behind the blue stack. Use the
gap between the stack and the booth. Check the far corners before
you cross to the mast.
Reload with **R** and treat bleeding with **H** before using **J**.

Check both sides of the mast for reinforcements. Hold the cleared
post for eight seconds. When **Link Ready** appears, the order
is saved. Aim at the blue radio and press **F**. If you hold all six
sectors, check the campaign outcome, final roster and merit. Press
**Enter** to acknowledge the report.

## Resume after a casualty

On solo South Bridge, Eastern Depot and North Pass operations, wait
for the death screen to clear. A successful redeployment restores
health and clears injuries. You keep the armor wear, ammunition,
dressings and medkits you had left. Check for **REDEPLOYED //
CHECKPOINT SAVED** before quitting.

If the squad was holding North Pass with the radio ready, you return
36 m from the mast. Load that save, walk around the roadblock and
return to the blue radio. You can transmit with **F** without another
hold, supply purchase or wave.

## Take the squad home

The final map shows the surviving squad members' roles, health,
magazines, reserve ammunition and grenades. Choose one of two actions.

- Press **M** or **Esc** to stay at the post. Walk around and press
  **M** when you are ready to return.
- Stand upright on solid ground and press **R** while viewing the
  final map to return to staging and save. This uses your Reload
  binding, by default the left face button on a controller.

If the arrival is blocked or the save fails, the map stays open at
the post. Read the message along the bottom and retry when clear.
On success look for **HOME // CAMPAIGN SAVED**. Your surviving squad
appears under the numbered bays at Korona. Their signs show their
remaining health. The figures are idle and the road is open.

Load again. Check the same roster on **M**, close the map and walk
forward. You should start at the shelter with the same wounds and
supplies. There is no second travel offer, victory or new order.
