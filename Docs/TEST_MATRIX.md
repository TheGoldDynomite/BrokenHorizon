# Broken Horizon - Test Matrix

## Reload display

Run `Tools/Validate.ps1 -RequireTests` for
`BrokenHorizon.FirstLight.HUD.ReloadReadout`. It covers remapping, long
bindings, a controller label, both reload types, an empty magazine,
overheating, missing widgets and release of the weapon subscription.
The four-line check measures line breaks. Verify the actual bounds
with [the Security test](EDITOR_HANDOFF.md#check-the-reload-at-security).

## First Light audio and ammunition

- `BrokenHorizon.FirstLight.Audio.OptionalReferences` exercises an
  untagged start, absent component, empty references and invalid index.
  `ReloadTiming` checks three transients against the assault profile
  at both reload speeds.
- `BrokenHorizon.Gameplay.Weapon.AmmoPrediction` covers early and late
  updates, the last round, release, correction, reload and reserve.
  Run `Tools/Validate.ps1 -RequireTests`.
- Repeat the [two-player listening test](EDITOR_HANDOFF.md#listen-to-first-light).
  For each 30-round hold compare action count, muzzle reports, tails and
  displayed ammo. The post-empty press should click only for its owner.
  A dropped unreliable event on a remote connection remains a separate
  test. Compare the [local results](Production/FirstLight_Sound.md)
  with an unmodified base level and with two people on separate machines.

## Preview size and memory

- [Profile both windows](EDITOR_HANDOFF.md#profile-both-first-light-windows)
  with the saved window preference set to borderless. Confirm a smaller
  listen host stays at the requested size through startup, respawn and
  applying Settings. Test two separate client views on the editor server.
  Quality settings apply to the process.
- `Content/Python/validate_first_light_preview.py` checks the settled
  player count, local views and dimensions. A mismatched size should
  raise an error. The CSV reader checks complete headers, allows appended
  timing columns and counts only paired, positive memory samples.
  Compare the worst remaining memory per sample, not the difference
  between unrelated peaks. An editor capture cannot certify a release build.

## Contact warnings

- Run `Tools/Validate.ps1 -RequireTests`. The two tests under
  `BrokenHorizon.UI.Contacts` check screen and safe-area bounds, room for
  the boarding prompt and waypoint, four bearings and the steady accent.
- [Repeat the landing check](EDITOR_HANDOFF.md#check-the-warnings-at-the-landing)
  at both aspect ratios. Confirm the two alerts and prompt can be read
  together, that detonation removes the grenade row and that the partner
  keeps their own scale. Confirm that each player can tell where the
  threat is without relying on red or yellow.

## Patrol, smoke and rescue

- `.\Tools\Validate.ps1 -RequireTests` runs
  `BrokenHorizon.FirstLight.Patrol.TraverseAndSight` and
  `BrokenHorizon.FirstLight.Patrol.CoverAndContact`. They cover map and
  marker identity, pivot and ray alignment, blocked shots, traversal,
  physical cover, smoke, transfer to the standing partner, driver
  eligibility, armor direction and loss of contact after destruction.
- [Play checks](EDITOR_HANDOFF.md#check-the-patrol-at-rally) cover the two
  local network modes and the bare project. Compare the server, driver
  and observer after the target stops. A moving client can be between
  replicated frames. Record both player screens for a human run.
- An assisted run can prove a change in target, smoke consumption, aid,
  re-engagement and the destruction cue. It cannot establish difficulty
  or whether a new pair can identify and evade the threat without help.

## North lane and river

- Run `.\Tools\Validate.ps1 -RequireTests`. The two
  `BrokenHorizon.FirstLight.Landing` tests cover both upright legacy poses,
  unchanged valid saves, channel extents, three dry points and hull corners
  at four headings. Keep `PersistentWar.Logistics.FieldTransportTransfer`
  green for the shared delivery rules. `Multiplayer.FieldTransport.DriverMovement`
  checks movement, speed, occupant and cargo replication conditions.
  While aboard, inspect the driver on each peer where it is relevant.
  Its seat is 55 cm aft of the hull origin and 55 cm above it. A client
  must not simulate a fall. Verify walking and capsule collision on exit.
- In two-player PIE, open the Output Log Python field. Before collecting
  anything use `import first_light_landing as landing` and
  `print(landing.validate_play())`. Repeat after both players try the cache
  with `print(landing.validate_play(collected=True))`. For the stock graybox
  add `dressed=False` to each call. Run these at the original berth.
  Once aboard, stop in midstream and run `print(landing.validate_helm())`.
  Confirm agreement on position, control, movement mode and cargo.
- Follow the [bank test](EDITOR_HANDOFF.md#check-the-north-lane-and-the-boat).
  Check both humans under fire, a late join, a full inventory, partial
  collection and a cold resume separately. A tested crossing alone cannot
  close the saved delivery gate.

## Fixed stores at Comms

`Tools/Validate.ps1 -RequireTests` runs
[PlacedDefaults](../Source/BrokenHorizon/Private/Tests/BHFirstLightSupplyTests.cpp)
against the project helmet and medical classes in a temporary world.
It reproduces the 0/50 vest override on the helmet, the treatment prompt
on the medical pickup, another supply ID and a custom repair amount.
[The solo check](../Source/BrokenHorizon/Private/Tests/BHSoloCampaignSmokeTest.cpp)
also checks spent and available states with and without the fitted meshes.

Run the [PIE checks](EDITOR_HANDOFF.md#check-the-stores-at-comms) on the
local dressed level. Check cache replication, attachment owners, floor
contact, query channels, unspent models and disabled collision after use.
Check each of the four cover blocks on all sides at 28, 93 and 160 cm.
A separate computer and ordinary controller input still need a paired run.

## Report and deployment controls

`Tools/Validate.ps1 -RequireTests` runs
[`BrokenHorizon.UI.FirstLight`](../Source/BrokenHorizon/Private/Tests/BHCommandInputTests.cpp).
`ReportBindingPrompts` checks both devices, duplicates, scrolling keys
and a one-frame delay in layout. `CommandInputSafety` checks which buttons
repeat, overlapping bindings and the owner-only notification. Run
[the two-player check](EDITOR_HANDOFF.md#read-the-report-and-choose-an-order)
to verify actual input, order IDs, warning expiry and supply on both sides.

## Interrupted reloads

Run `Tools/Validate.ps1 -RequireTests`. The
[combat fixture](../Source/BrokenHorizon/Private/Tests/BHBleedingReloadAutomationTests.cpp)
runs `BrokenHorizon.Combat.Reload` with a real weapon and a controlled
timer. Check held and released aim during firing, a full stop followed
by another reload, and a dry trigger after an emergency discard.
`BrokenHorizon.Combat.BleedingReload` covers direct and ongoing damage.

[Two-window check](EDITOR_HANDOFF.md#interrupt-a-reload) covers the
animation and replication gap. Repeat with two people and recorded
audio. The automated checks do not grade sound or grip.

## Between orders in First Light

`Tools/Validate.ps1 -RequireTests` runs
`BrokenHorizon.Multiplayer.PersistentWar.StagedSupportReadout`.
[Test coverage](../Source/BrokenHorizon/Private/Tests/BHReplicationSnapshotRevisionTests.cpp)
includes absent and empty returns, two fighters, unknown counts and
overflow. Run the [in-editor checks](EDITOR_HANDOFF.md#check-orders-at-the-shelter)
for late joins, menu visibility, personal ammunition and scaling. Verify
the next-order preview after a defense with a different number of survivors.

## Title launch and save isolation

Run `Tools/Validate.ps1 -RequireTests`. The session suite includes
`BrokenHorizon.Multiplayer.Session.FirstLightPairProfile`. It checks
all six slot names, the seat limit, profile selection, rejection of a
second launch and recovery from a full server. See
[the tests](../Source/BrokenHorizon/Private/Tests/BHSessionAutomationTests.cpp).

Follow [Host First Light](EDITOR_HANDOFF.md#host-first-light) in PIE.
Start a guest search before the host starts. Retry with one open seat.
Try to join a full game, then let the guest leave and rejoin. Compare
IDs, inventory and the active objective. Exit as host. The guest must
land on Join Campaign. Verify that the other profiles stayed unchanged.

Use isolated test slots for recovery. On an opening save, check an
unreadable primary with a usable backup. Two bad files must disable the
host entry and leave both intact. Test each launch again after an editor
restart. A second machine and a human pair remain open.

## Guest connection recovery

`Tools/Validate.ps1 -RequireTests` runs
`BrokenHorizon.Multiplayer.Session.GuestRecovery`. It exercises a direct
guest, a joined guest, deliberate exit, wrong world or driver, duplicate
events, a build mismatch, retry and the transition back to a client world.
The test expects three specific network warning events. It opens no sockets.
[Live checks](Production/Alpha_Progress.md#losing-a-host-on-2026-12-31)
use a listener and a dedicated server in separate PIE runs. Repeat on two machines.

## Kit size and full reserves

Run `Tools/Validate.ps1 -RequireTests`. The editor test
`BrokenHorizon.UI.FieldKit.ScaleAndBindings` checks type size, safe
insets, objective clearance, prompt width and controller line breaks.
The [PIE checks](EDITOR_HANDOFF.md#compare-kit-and-action-labels) cover
a depleted dressing supply, treatment, a full ammunition reserve and
a fixed cache. Repeat with remapped keys, a controller and a live wound.

`BrokenHorizon.FirstLight.Supplies.CorridorDrops` also verifies a spent
store stays relevant to a nearby new viewer. Distant stores and consumed
drops keep their ordinary culling. In both PIE modes use
`first_light_drops.validate_stores()` before and after rejoining the
same world. Compare the guest and server directly.

## First Light field supplies

Run `Tools/Validate.ps1 -RequireTests`. The editor test
`BrokenHorizon.FirstLight.Supplies.CorridorDrops` checks the raised floor,
separate visibility traces, consumption, fallback art, repeated setup and
unchanged placement outside the route. It leaves authored supplies alone.

In the dressed map, [compare both screens](EDITOR_HANDOFF.md#inspect-the-comms-pickups)
in dedicated and listen PIE. The controlled pair passed one grant per tin
and recipient-only medical stock. Dedicated PIE also passed tap versus
hold, aim suppression, a connected restart with distinct supplies, fresh
wave drops and the return report. Repeat with physical devices. Include a
full reserve, the fixed cache nearby, a late join and a remote machine.

## Korona uniforms and weapons

Run `Tools/Validate.ps1 -RequireTests` and the [two-view inspection](EDITOR_HANDOFF.md#inspect-the-counterattack-in-play-mode).
The rendered inspection needs a dressed local level. It checks both factions,
one pose follower and one rifle per visible reinforcement, fitted socket and
transform, visibility, disabled collision, overlaps, navigation and replication.
It also checks that the dedicated world keeps the base mesh alone.

For a separate fallback check, temporarily remove the equipment tag on one
client's copy of the start before wave two. Newly spawned fighters on that
screen must retain visible original bodies. The other screen must keep its
uniforms. Restore the tag and end PIE without editing the level. Repeat with
human players and record any misidentification under fire.

## Return counts and text size

`BrokenHorizon.Save.OperationDebriefRoundTrip` covers the stored text.
The solo, attack and co-op smoke checks now expect separate player and
support counts on a new report. Run the [live return](EDITOR_HANDOFF.md)
with two casualties among support. Check 2/2 players, 0 home and
2 lost on both screens. Exercise each scale separately. Verify the
complete result by scrolling before opening the map. The scripted PIE
check covers the Slate keys, scroll limits and one acknowledgement
per player. The smoke fixtures still need their own runs.

## Korona connection ownership

Run `.\Tools\Validate.ps1 -RequireTests`.
`BrokenHorizon.Persistence.Load.DefenseKitConnection` exercises live
ownership, changed controller or connection, closed connection, wrong
order and ineligible primary in `BHSaveLoadAutomationTests.cpp`.
It cannot prove the remote pawn lasts past travel. Run the
[paired travel procedure](EDITOR_HANDOFF.md) on both network modes.

Compare every server and owner snapshot before and after each restart.
Require one cost, one applied request per restart, no legacy attackers
and separate personal inventories on surviving connections. Test hard
travel separately. Check that each returning remote starts fresh and
can finish the shared order. Split a timed turn-two finish from a
longer return that crosses the strategic tick. Record the report on
both screens and check the next map after Continue.

## First Light perimeter

`BrokenHorizon.FirstLight.Perimeter.OutsideLanes` covers all four edges
with physics sweeps, a jump, both outer lanes, the ferry, visibility,
camera, duplicate setup and an unrelated pad. Run the
[PIE check](EDITOR_HANDOFF.md) to verify the saved deck still matches
the expected footprint. Include a retreat near the south edge at
X 5000, Y −1500. Record any actor that spawns outside the playable
area separately from one that crosses an edge during play.

## Rally waits for a living team

Run the [casualty steps](EDITOR_HANDOFF.md) with a partner before
accepting the opening. Compare these outcomes with dedicated PIE.

| Setup | Expected result |
| --- | --- |
| Down or stabilized at 1 HP | No report. A dressing keeps the partner alive. A medkit brings them back at 35 HP. |
| Replacement while Rally is occupied | The server completes ReachExtraction once. Continue and deploy restore movement and aim for both players. |
| Both leave before recovery | Nothing completes until someone re-enters. |
| Guest treats an injury | A single medkit leaves the owner's stock. One server condition save and no rejected client save. |
| A wound is still bleeding when the report opens | Damage pauses until play resumes. |

Automated checks cover `FirstLight.Rally.CasualtyReadiness` and
`Combat.Injury.ReportPreservesWound`. Exercise the real overlap,
input and save paths in PIE in addition to those checks.

## First Light cover and the return path

On a locally dressed level also run the [drum test](EDITOR_HANDOFF.md#check-the-drums-outside-admin).
Use `validate_placements()` for the local assets and `validate()` for either
level. The additional test uses complex visibility traces and the native
player capsule. It checks all loaded copies and samples navigation on
the server. A live round and a movement attempt exercise the full input
and impact path.

In First Light PIE, after the server finishes building navigation, run
`import validate_first_light_cover as cover` and `print(cover.validate())`
in **Output Log > Python**. Both Comms blocks must stop pawns and affect
navigation. The south probe starts at the observed stall (5514, −380).
The north probe starts at (5780, 390). Each path to Security must be
complete and avoid both physical footprints. The script is read-only.

Then hold Korona and walk the pair home. Compare players and support on
both clients. Check 1/2, then 2/2 with no early report when support is
behind. Confirm the report appears when the last survivor arrives. Do
not treat path existence alone as proof of a successful squad return.

## First Light with two players

Run `Tools/TestFirstLightCoop.ps1 -EngineRoot <engine>` and repeat with
`-Topology Listen`. In the first run both players join a local dedicated
server. In the second, A must be the local authority with B as the only
remote. Both runs require loopback. Each uses two offscreen Editor
game views at 1280 × 720. B uses 150% application scale.
Repeat with `-MaxPlayerAHUDScale` to check the separate 150%
in-game HUD setting on A. B keeps the same application scale.
The probe in `BHFirstLightCoopSmokeTest.cpp` sends simulated inputs to
the game and the focused report. It does not award objectives, change
health or complete the route on the server. Retain both profiles in
`Saved/TestUsers` and the per-role logs and summary in `Saved/Logs/Codex`.

- Expect three active guards. A takes the card and B opens Security.
  Both enter, fire, reload and reach Rally. Check that the prompt is
  below the aiming point and all four objective texts fit their panels.
- Require one pickup for two players and exactly four ordered shared
  completions. Check one Korona turn, one result save, both returns,
  one acknowledgement per player and matching report text. Three guard
  losses should credit 4.5 supply. Check both ledgers, the recovery event
  and the on-screen report. The automation case
  `BrokenHorizon.PersistentWar.Logistics.BattlefieldRecovery` also
  measures the direct supply delta on a friendly sector.
- B scrolls to the end and back with the Continue hint pinned. A uses
  Enter and B uses M. Compare both players' health, equipment and the
  new defense priority after five seconds in command. Check retained
  images for clipping or unreadable prompts.
- In `Combat.png`, check that the Security notice, when shown, clears
  objectives and vitals. Both views must keep injury text readable.
  Require `phase=combat_prompt` with zeroes for open-door, transport
  and checkpoint hints. In `Command.png`, inspect the equipment counts, complete
  warning list or READY, then the next squad on a third line.
  Recheck the ready and wounded cases at 1280 by 720.
- At `Start.png` and `Extraction.png` check both players have one
  visible local corridor with sky, post-processing and the Security
  and Rally signs. Repeat at `Field.png` after each host restart.
  Look for `phase=scene` with one local owner and all four checks
  equal to 1. On B's 150% view, inspect the transport label beside
  the last objective at Rally and check the initial briefing for
  overlap. Neither player should see a black sky and raw grid walls.
- Separately run `Scripts/Test-BrokenHorizonFirstLightMultiplayer.ps1
  -EngineRoot <engine>`. The headless server drives its scripted route.
  Check the loot and HUD assertions, then the fresh client's four
  completed objectives and report. Check the campaign count after the
  join. This check does not exercise the rendered combat controls.
- Run `Tools/TestAttackDeployment.ps1 -ThroughAssault` to exercise the
  independent deployment. Expect three active opening guards and five
  inactive Attack A guards before the order. Expect five active after
  deployment. Confirm both soldiers cross and the player's shots
  consume ammunition, change health and trigger the hit indicator.
- Use `Tools/Validate.ps1 -RequireTests` for the full suite including
  `BrokenHorizon.Gameplay.Weapon.AmmoPrediction`. Physical player
  controls, audio and WAN behavior require separate acceptance.
- For Windows, run `Tools/PackageDevelopment.ps1`, make a separate local
  test copy of the Win64 Development archive and add
  `-PackageRoot <test-copy>` to both co-op runs. For Listen check both
  process paths point to the packaged runtime. For Dedicated check
  that both clients are packaged and the server is the Editor. Check
  `phase=pad_ready views=2` for each player. Both views of Rally must
  finish saving before either player enters the extraction zone.
  Repeat the two restart checks with the same test copy. A packaged
  dedicated server needs separate evidence.

## From First Light to the defense of Korona

Run `Tools/TestFirstLightCoop.ps1 -EngineRoot <engine> -Topology Listen -ContinueDefense`.
Optionally add `-Casualty`, `-MaxPlayerAHUDScale` or a Development
`-PackageRoot <test-copy>`. The server must be the playing host.

- After both reports, A uses the focused deployment panel. Check one
  supply charge, one operation ID, one director and two distinct kits.
- In `Defense.png` and `DefenseRestored.png`, check both views for the
  destination, orientation and teammate. There should be no live guards
  or active waves. Restart goes through the host's `RestartCheckpoint`.
- The probe in `BHFirstLightCoopDefense.inl` requires the same guest
  connection, player IDs and supplies with replacement pawns. Each player
  should walk toward the captured site in `DefenseWalk.png`.
- B enters the 6 m ring. Check `DefenseContact.png` and the summary's
  `defense` field. Both players must reach wave one on the same order.
  A new connection and a fresh host process are separate recovery cases.

## Hold Comms and regroup after the counterattack

Use `Tools/TestFirstLightCoop.ps1 -EngineRoot <engine> -Topology Listen -FinishDefense`.
The longer route includes the defense restart above. It exercises
weapon fire, treatment when needed, the wave interval, the final
hold and the physical return to staging. It reads the active operation
snapshot and uses the same input path as the opening encounter.

- Compare `DefenseWave2.png`, `DefenseHold.png` and `DefenseReturn.png`.
  Verify the hold completes after the last attackers are gone.
- Check `DefenseRegroup.png` on both views. B arrives first while A
  waits outside the shelter. The operation must still be active.
- Compare `DefenseReport.png` and `DefenseOrders.png`. Expect the same
  report, one campaign result for the defense, two successful missions
  in all, one result save and two acknowledgements. Confirm the new
  priority and earned merit agree. Inspect `returnToStaging` under
  `Saved/Logs/Codex/Coop_<id>.json`.

## First Light teammate aid and field respawn

Run `Tools/TestFirstLightCoop.ps1 -EngineRoot <engine> -Casualty` and
repeat with `-Topology Listen`. Include `-PackageRoot <test-copy>` to
use packaged clients. Keep the same isolated profiles and logs as the
route test. Check `scenario=RescueRoute` in the run summary.

- A must pick up the card through Interact and walk back to B. Both
  players must see a body on the other pawn. The authority applies one
  fatal health hit after both views have saved `Staged.png`.
- In `Down.png` and `Stabilize.png` check the visible casualty, positive
  countdown and dressing prompt. B aims at the animated torso and holds
  **F** in the isolated hold mode. The settled chest must stay within
  60 cm horizontally of the capsule before both holds. No supplies
  should be spent before release. Expect one dressing consumed, a
  stopped timer and 1 HP.
- In `Revive.png` the second hold should request a medkit. Check
  `Standing.png` and `Revived.png`. A has 35 HP, restored look and
  movement, and unchanged supplies. B has spent one medkit. The
  original input setting is restored when the probe finishes.
- The next fatal hit should start the two-second field respawn.
  Require a different grounded slot at staging, separate from the
  medic. After network corrections A must walk at least 35 cm.
  Check both `PostRecovery.png` views and one successful save.
  Everyone must retain RedKeycard and UnlockSecurityDoor on turn zero.
  No mission result or territory reward should have been issued.
- Wait at the shelter through a full strategic interval plus two
  seconds of server time. Both roles must log `phase=clock_held` with
  a zero accumulator and turn zero. The isolated automation case
  `BrokenHorizon.PersistentWar.FirstLight.StrategicClock` also checks
  a committed order runs the clock and clearing it preserves the
  existing balance. The server must never report an automatic turn
  during the opening.
- Continue with the same two players through the actual Security
  door, combat, extraction, debrief and Command checks above. Expect
  exactly two shelter returns after the field respawn. Count one
  Korona result and two acknowledgements. For a listen run, use
  the resulting ID for both restart checks below.

## First Light host restart and a new guest

Use a successful `Tools/TestFirstLightCoop.ps1 -Topology Listen` run.
The host profile contains an extra copy called `BeforeContinue.sav`.
The regular hosted slot reflects the choices made after the report.

1. Run `Tools/TestFirstLightCoop.ps1 -ResumeFrom Coop_<id> -Checkpoint Pending`.
   The host should finish loading before the guest connects. Both
   players should see the original report and four completed objectives.
   B uses M first. A waits for B's acknowledgement before pressing Enter.
2. Repeat with `-Checkpoint Acknowledged`. Both players should be able
   to move. Check that no one receives a new card objective, active
   report or extra reward. Both open command with M.
3. In each case check the host against its saved gear, then inspect
   the world on both ends. Preserve the stored strategic time on an
   older save and keep zero on a fresh run. The compound should have no active opening
   or reserve guards. The red card should be in both inventories.
   Its pickup should be gone and Security should be unlocked.
4. Require one completed attack, merit 94, one recovery event for 4.5
   supply, 54.5 supply at Korona and a defense order on turn one.
   Check the new host slot after both players reach command.
5. On both players close command with M and walk forward with W.
   Check that movement and look work, each player stays grounded,
   travels at least 35 cm and the weapon HUD returns. Inspect
   `Field.png` and the `phase=field` entries for both roles.

The guest is a new connection. Personal reconnect identity, WAN,
lobby discovery and the menu's Continue button are separate cases.

## Solo campaign from the main menu

Run `Tools/TestSoloCampaign.ps1` with the installed engine override.
The default New case starts on `L_MainMenu`, exercises the actual focused
button with Enter, opens Strategic Command with M, deploys the squad at
Korona, saves via Return to Command and continues in the same process.
The first menu and the return each receive a full simulation interval
plus one second. Neither the turn nor the accumulated time may change.

    .\Tools\TestSoloCampaign.ps1 -Case New
    .\Tools\TestSoloCampaign.ps1 -Case New -CheckPickup
    .\Tools\TestSoloCampaign.ps1 -Case Resume -SoloSource Solo_<new>
    .\Tools\TestSoloCampaign.ps1 -Case Backup -SoloSource Solo_<new>
    .\Tools\TestSoloCampaign.ps1 -Case WrongMap -SoloSource Solo_<new>
    .\Tools\TestSoloCampaign.ps1 -Case Invalid
    .\Tools\TestSoloCampaign.ps1 -Case Debrief -SoloSource Deployment_<first-report>
    .\Tools\TestSoloCampaign.ps1 -Case Victory -SoloSource Defense_<final-report>

Replace each placeholder with the profile's 32 hexadecimal digits.
Use the primary produced by `TestAttackDeployment.ps1 -ThroughDebrief`
for the first report and the North Pass profile containing `Victory.png`
for the final report. Add `-HostedSource Defense_<guid>` to supply a
different existing campaign or adjust `-Width` and `-Height` to check
another display. Add `-EngineRoot` if the associated engine is absent.

Every launch uses a fresh `Saved/TestUsers/Solo_<guid>` directory and a
matching slot suffix. Supply only test profile IDs. The script copies
a primary, never changes a source profile and checks both hosted files
by hash or by continued absence. Backup and WrongMap must repair the
primary without changing the valid backup bytes. Each menu checks
the center of every enabled button against the Slate hit-test grid.
Invalid must preserve both bad files and focus Settings. The native
probe compares checkpoint and live squad IDs, health, loadout, operation,
sector supply and progression. Resuming an order must never purchase it
a second time. See the PNGs in the profile and
`Saved/Logs/Codex/Solo_<guid>.log` for travel and checkpoint events.

On the First Light corridor the scene probe requires a walkable
original floor with a material, one visible site and sky, fog and
exposure. Detail must add no collision or navigation. It checks the
four persistent supply IDs and toggles their visible and consumed
presentation, with both slots unchanged. `-CheckPickup` additionally
calls the interaction interface directly on the placed ammunition
case twice, checks a single grant and saves through Return to Command.
Check the same reserve, hidden case and disabled trace after Continue.
Use its profile with `-Case Resume` for an independent process.
This probe bypasses aiming and range for the ammunition case.

Run Resume against saved operations at South Bridge, Eastern Depot
and North Pass. Each must load its own scene and never build the
Korona corridor first. A home checkpoint should restore the final
survivor count. See `phase=scene`, `phase=supplies` and `phase=pickup`
in the solo logs. A missing Nanite shader warning for the authored
red keycard fails this script.

### Withdrawal after deploying from the title screen

Start with the isolated profile from `-Case New -CheckPickup`.
Use the profile printed by each command as the input for the next.

    .\Tools\TestSoloCampaign.ps1 -Case Withdraw -SoloSource Solo_<new>
    .\Tools\TestSoloCampaign.ps1 -Case FailedReport -SoloSource Solo_<withdraw>
    .\Tools\TestSoloCampaign.ps1 -Case Resume -SoloSource Solo_<failedreport>

The first Backspace on the active map must leave the order, both
soldiers, ammunition, turn and supply intact. Check `Confirm.png`.
Pressing Backspace again within three seconds should record one
failure, clear the commitment and save the report. Compare
`Failed.png` before and after restarting. Both soldiers should
return, with no recruitment request for an empty fireteam.

The report must survive reopening without a second result. Check
`Command.png` and `Next.png` for the replacement assignment and
`Resumed.png` for its playable restart. Count one charge for that
new order and none for restoring it. The original ammunition case
must stay consumed.

### Active Attack A saved during combat

    .\Tools\TestSoloCampaign.ps1 -Case Resume -SoloSource Deployment_<checkpoint>

Use a current `TestAttackDeployment.ps1 -ThroughCombat` checkpoint
after the first kill and a `-ThroughAssault` checkpoint with the next
wave active. Also check a save on the return walk before the debrief.
Use only an isolated copy of that primary if preserving a backup.
The `phase=garrison` line must show matching `physical`, `director`
and `saved` counts, including zero on return. Require `other=0`
and `inconsistent=0`. The original level guards must stay passive
while the saved wave is in charge. Compare both soldiers against
the records on disk. Old count-only profiles cannot prove identity.

For a committed solo resume, require `phase=handoff` with `success=1`
before `BH_SOLO_READY`. The test listens for the session's transition to
Idle after applying the save. Both disk comparisons happen there, before
the next AI shot. On the next poll, require the same world and pawn.
`phase=roster` logs each soldier's saved and live values on a mismatch.

## Deployment briefing and operation routes

    .\Tools\RunTests.ps1 -TestFilter BrokenHorizon.Missions.OperationVariation

`Private/Tests/BHOperationDestinationTests.cpp` covers the fixed campaign
Attack A/B choices, authored site precedence, fallback offsets, activation
radius, noncombat sector destinations and effective force counts. The existing
selection contract also runs under this filter.

For a rendered check, open `/Game/BrokenHorizon/Maps/L_FirstLight_Graybox`
in the Editor. Start a fresh solo campaign, press M and use A/D to select
Attack Korona Crossroads. At 1280x720 and 1920x1080, check Route A, the
distance to the objective, activation on deployment and both lines of controls.
Compare the distance from the same position. Press Enter and confirm the active
operation uses the baseline approach. Check that a recon order shows no attack
route. No Blueprint changes are required.

For the startup notification, run First Light at both resolutions with
`-game -RenderOffscreen -BHTestRenderedUIReview=BRIEFING` and a fresh
`-UserDir`. The transport waypoint must clear the briefing title. Search the
log for `ValidateLineLayout` and ensure there are no matches. The review mode
uses a sample North Pass message independent of the campaign selection.

## Korona Crossroads Attack A through game input

    .\Tools\BuildEditor.ps1
    .\Tools\TestAttackDeployment.ps1

Use the same optional `-EngineRoot` on both commands. This separate rendered
check runs First Light with a fresh `Saved/TestUsers/Deployment_<guid>`
directory and matching save suffix. The development command
`BH.TestAttackDeployment` sends M to the player controller and Enter to the
focused Slate widget. It uses D and W to pass the roadblock, fires, then
uses A and W to enter admin and F to pick up the red keycard.
It requires the default campaign selection, a single active director,
restored controls, grounded movement to within 50 m, spent ammunition, the
inventory and pickup IDs, and the same operation. The script checks the single
supply charge, authored garrison and first-wave checkpoint. Inspect
`Deployment.png`, `Combat.png`, `Keycard.png` and `Access.png` in
that test directory.
Check for the sector name, remaining metres and the change from finding the
keycard to using it at security.

    .\Tools\TestAttackDeployment.ps1 -ThroughCombat

The extended run repeats the approach, backs out of admin and walks around
the building. It requires a locked `FirstLightSecurityDoor`, interaction
with F, a visible swing, a grounded crossing and a lethal shot on a live
defender in the authored garrison. The player must spend ammo, see a hit
marker and bring the target's health to zero. The operation must report a
loss caused by that player's equipped rifle and save a subsequent checkpoint
with fewer hostiles. The log also records the support soldiers' positions.
The native probe records damage from the equipped rifle on the
targeted soldier before the magazine is decremented. It then checks
ammo spent, health lost and the local hit marker. An unconfirmed
impact logs `phase=unconfirmed` and cannot satisfy the test.
Each `phase=prompt` entry checks ownership, visibility and action text
with the current key bindings. The text must fit below the reticle
and above the subtitles. Breach runs require all three transitions
from pickup through locked to open.
Inspect `Locked.png` for the keycard prompt, `Door.png` for the doorway
instruction and `Engagement.png` for the combat instruction and loss count.
Both tests stop during wave one. Physical input, mission completion and the
debrief still require the separate PIE walkthrough.

    .\Tools\TestAttackDeployment.ps1 -ThroughAssault

The compound assault includes the combat check. It records the three living
tutorial guards before deployment and verifies that they are hidden,
non-colliding, immune to damage and unavailable as targets at deployment
and in wave two. The initial active hostile count must match the deployed
garrison. The test tracks the two original support actors from before
the unlock. Each soldier's full capsule width
must fit within the loaded door's closed bounds when crossing its plane.
The first soldier must reach walkable ground 2 m beyond the door before the
second crosses. Inspect `phase=squad_crossing` and `event=inside` in the
deployment log. The probe uses normal fire, movement, reload and medical
inputs to finish the first wave. It requires a saved wave-one wait with
zero hostiles followed by a saved wave two with live reinforcements.
Inspect `Assault.png` in the same isolated profile for the new wave and
the live HUD. This run ends at the start of wave two.

`BrokenHorizon.Gameplay.Interaction.DoorPassage` runs with
`Tools/Validate.ps1 -RequireTests` in a transient world. It checks the
closed and swinging door, the fully open passage center, exclusive access,
renewal and release after an interrupted reservation expires.

`BrokenHorizon.Gameplay.Interaction.DoorEvasion` checks the
Admin limit, threshold clearance, both grenade directions and
unsafe projected paths. In a rendered assault, compare
`BH_AI_GRENADE_EVADE` with `BH_AI_GRENADE_WALL_RUN` and
`phase=squad` positions for the same follower before the explosion.
Only a clipped retreat through the lane should turn, and only
after clearing the open leaf. A run with no grenade at the
door cannot prove this branch. Do not assume a soldier is immune
to damage after choosing a viable escape.

    .\Tools\TestAttackDeployment.ps1 -ThroughDebrief

The longer run uses C for cover and recall orders, moves through the
entrance under fire and changes position near grenades. A follower
crossing before the order to advance fails the run.
It includes the assault route and checks a live third wave after a
saved wave-two wait. It requires the full objective hold, a return
checkpoint with both survivors, a walk back to the deployment shelter
and a single Korona Crossroads victory. The final check compares the
terminal operation, the campaign after-action report, the original two
support actors, the player's mission state and the visible debrief widget.
The probe then requests a normal checkpoint load. The new world must
display the same report with unchanged campaign results and no active
operation director. Before and after reload, the sector must be friendly
with no committed operation. Inspect `Securing.png`, `Return.png`, `Debrief.png`
and `Restored.png` in the isolated profile. The test stops before
acknowledging the debrief.

`BrokenHorizon.Save.OperationDebriefRoundTrip` exercises the return flag
and multiline report through Unreal's in-memory save serializer. The
rendered run uses a fresh profile and reloads the terminal checkpoint
within the same game process.

    .\Tools\TestAttackDeployment.ps1 -ThroughContinuation

This extends the debrief run with Enter on the restored report and Enter
on the recommended order. The same two support IDs, roles, health, rounds
and grenades must survive the handoff. Check player health, armor, ammunition,
medical supplies, grenades, charges and the admin keycard at each
`phase=inventory` entry. The campaign must
retain the after-action record, merit, completed mission counts, war turn,
priority and friendly control of Korona. The new order must have a distinct
ID, a live objective, player control, one director and two support soldiers.
The new defense and the resumed order must both start on wave one at
the captured compound. The player and both soldiers must stand on walkable
ground within 18 m of its center. Two live attackers must be inside the
perimeter with the old guards inactive. The second checkpoint load must
resume that order at the same cost.
The log must show two successful loads, two orders, two supply charges
and one victory. Inspect `Command.png`, `Next.png` and `Resumed.png`.

The runner also copies just the active save to a new isolated profile and
starts a second game process. It checks the previous successful attack and
the committed defense at startup, loads the checkpoint and compares the
order, objective, campaign totals, player inventory and both soldiers with
the first process. Inspect the paired `.Cold.log` and the new profile's
`Cold.png`. A new commitment, charge or victory fails the restart test.

The automated checks `BrokenHorizon.Save.ReturningSupportRoundTrip`,
`BrokenHorizon.Save.OperationTurnProgress` and
`BrokenHorizon.Missions.ReturningSupportLimits` cover separate rosters,
the long-assault clock transition, sector adaptation, and support caps.

## Korona counterattack through the second report

    .\Tools\TestAttackDeployment.ps1 -ThroughContinuation
    .\Tools\TestCounterattack.ps1 -FromDeployment Deployment_<guid>

Replace `Deployment_<guid>` with the first command's primary log name
without `.log`. Both commands accept `-EngineRoot`. The second command
copies only the active checkpoint into a new `Saved/TestUsers/Defense_<guid>`
profile. Each process writes to `Saved/Logs/Codex`. No player slot is used.
These two runners pass `-ARDiscoverThreads=1 -ARGatherThreads=1` to
reduce parallel scanning of uncached assets in each fresh profile.
Startup errors, missing evidence and duplicate charges still fail the run.

`BH.TestCounterattack` loads the paid defense, moves and fires through
player input and checks the rifle hit and casualty log. Require three
waves of two attackers, a reload during the first break and the eight-second
hold inside 650 cm. The probe compares the live survivors with the report,
then reloads the report. The runner copies just the result save to another
new profile and presses Enter after a cold load. Compare the operation ID,
war turn, supplies, score, player health, armor, ammunition, consumables,
keycard, support records, one casualty summary and one victory across
all four observations. Original compound guards must remain
inactive. Inspect `Defense.png`, `Waiting.png`, `Reinforcements.png`,
`Hold.png`, `Report.png`, `RestoredReport.png`, `ColdReport.png` and
`Orders.png`. Combat can kill the player or support. A player death fails
the run. Dead support must be absent from the returning roster.

`BrokenHorizon.Missions.Counterattack` covers the live and direct casualty
paths, restored enemy source, repeated reports, wave directions, breach
urgency and final hold.

## Solo South Bridge continuation

    .\Tools\TestSouthBridge.ps1 -FromDefense Defense_<guid>

Use the main defense profile with a saved second victory and both soldiers
alive. The runner accepts `-EngineRoot` and uses two new isolated profiles.
It loads only the primary result, opens command and deploys to South Bridge.
Require one new operation ID and a single Western FOB debit. Compare health,
armor, rounds, consumables, keycard and each returning soldier across the
handoff, a checkpoint load and a fresh game process. The second process
must resume without another debit. Check for two support soldiers and
four live hostiles on Route B.

Inspect `ColdReport.png`, `Orders.png`, `Bridge.png`, `Paid.png`,
`Resume.png` and `Crossing.png` under the logged profiles. Require
complete navigation paths along the road and walkway and continuous,
grounded movement across the deck. Inspect the actual screenshot at
1280x720 for waypoint readability and the campaign log width.

Add `-ThroughAssault` to follow the second route from the same paid order.
For a focused rerun use `-FromPaid Defense_<guid>` with the profile
containing `Paid.png`. Each process starts in a fresh directory containing
only the designated primary checkpoint. Neither route changes the source.

Require a physical walkway crossing, a confirmed rifle kill, one or more
original soldiers on the west bank and a matching crossing trace for
every returning soldier. Check four guards, two pairs of reinforcements,
two breaks, a real ammo pickup with a reserve increase between waves and
eight seconds on the objective. Check `Pickup.png` and, if medical stock
was recovered, `Medical.png`. The run should apply one casualty summary,
one victory and one result checkpoint. Check `Wave2.png`, `Wave3.png`,
`Secure.png` and `BridgeReport.png`. After a fresh process, compare the
same operation, totals, supplies, roster and player inventory before and
after Enter. Check `ColdBridgeReport.png` and `BridgeOrders.png`.
Real weapons and damage remain enabled. A failed assault is a failed run.

## Solo west bank defense

    .\Tools\TestBridgeDefense.ps1 -FromBridge Defense_<guid>

Supply the unacknowledged third victory from the walkway run. Check one
or two original survivors. The wrapper accepts `-EngineRoot` and uses
isolated profiles. In `Orders.png`, check the west bank and cost from
Korona. Compare `Prepare.png` and `Paid.png` before and after loading.
Verify two deployed support, zero hostiles and one crate. Confirm the
price in `Station.png` matches the debit. Compare the kit, station use,
balances and saved clock in `Refit.png` and the next process's
`Resume.png`. A cold load must not repeat either charge.

Use `-SkipRefit` with `-FromBridge` to leave the crate alone. Check
`Skip.png` at wave one, with no supply spent and no active station.
Use `-FromRefit Defense_<guid>` with the profile containing `Refit.png`
for the last two processes only. Require all three approaches, nine
enemies accounted for, a rifle kill and the full eight-second hold.
Compare `Report.png` and `ColdReport.png` for the fourth result, roster,
equipment, strategic turn, merit and balances. Check `NextOrders.png`.
The test must reject duplicate rewards and unexpected casualties.
For a focused restart check, run
`Tools/TestBridgeDefense.ps1 -FromDefenseReport Defense_<guid>` with
the profile containing the unacknowledged fourth victory. For these
fixtures command must recommend attacking Eastern Logistics Depot
after the sweep was broken. `SweepPriorityAfterVictory` also checks
manual defense, other sectors, breakthrough threats and the next turn.

The automation case `BrokenHorizon.Missions.Counterattack.BridgeDefense`
covers the phase cues, spawn formations and save round trip. The rendered
checks run separately from `Tools/Validate.ps1 -RequireTests`.

## Solo Eastern Logistics Depot assault

    .\Tools\TestEasternDepot.ps1 -FromBridgeDefense Defense_<guid>

Use the unacknowledged fourth victory profile from the west bank.
The script accepts `-EngineRoot` and copies saves into isolated profiles.
Compare `Fourth.png` and `Orders.png` against the fourth result and
the attack from Dovren Village. In `Deploy.png` and `Paid.png` check
the gate, two returning support and four defenders. Use the price in
`Station.png` to verify the separate charge after **F**. Compare
`Refit.png` with the next process's `Resume.png`, including support
IDs and equipment, player inventory, both balances and crate state.

Use `-FromRefit Defense_<guid>` with the profile containing `Refit.png`
for just the fight and restart. Require paths down both lanes, the
right lane in `Approach.png` and `Flank.png`, a live rifle kill, four
guards, two pairs of reinforcements and an eight-second hold. Check
`Wave2.png`, `Wave3.png`, `Hold.png` and `Report.png`. Below 80 health
on resume, the player treats the injury at the gate, uses **K** and
waits for cover. Check `Smoke.png` and the `smoke` and `rally` log
lines for one grenade consumed and the guard's sight line blocked.
The test waits for support inside the smoke and checks clear shots
from both the camera and muzzle. The fifth report must retain zero
smoke grenades in this case. A fresh process
must match the fifth report and open command without applying a second
counteroffensive, casualty charge or reward. Check `ColdReport.png` and
`NextOrders.png`. Use `-FromDepotReport Defense_<guid>` to check an
existing unacknowledged fifth result alone.

`BrokenHorizon.Missions.EasternDepot` covers placement, checkpoint
round trips, one counteroffensive across a load and subsequent supply
transactions, and the fully secured campaign outcome.

## Solo defense of the receiving bays

    .\Tools\TestDepotDefense.ps1 -FromDepot Defense_<guid>

Use a fifth victory with the original unacknowledged `Report.png`.
Exercise both outcomes of the depot assault. With North Pass still
neutral, expect the counteroffensive with four waves of two. With
the pass lost during the assault, expect three waves of two. Compare
`Fifth.png` and `Orders.png`. Check both soldiers, the player kit
and the debit of ten from the depot itself. `Prepare.png` and
`Paid.png` must both show preparation in front of the warehouse with
no live enemy. Check that **F** charges the displayed amount once.

Use `-SkipRefit` with `-FromDepot` to check wave one closes the case
and leaves the balance intact. Use `-FromRefit Defense_<guid>` with
the paid `Refit.png` profile to replay combat. Compare `Resume.png`
and the time remaining, station, campaign turn, local weather, both
balances, injuries, equipment and roster. Expect the freight lane,
rail spur and rear alleys, then both gate lanes for a fourth wave.
Check the rifle hit and eight-second hold. Compare the sixth report
with `ColdReport.png` and look for `NextOrders.png`. Use
`-FromDefenseReport Defense_<guid>` to reopen the report alone.
All modes use fresh test profiles and accept `-EngineRoot`.

## North Pass and the campaign epilogue

    .\Tools\TestNorthPass.ps1 -FromDepotDefense Defense_<guid>

Start with the sixth `Report.png` from the receiving bays, with two
returning soldiers and the South Bridge defense recommended. Only
the primary isolated checkpoint is copied to each fresh process.
Use the default Standard plan. The six stages check the following.

1. Select Attack North Pass with **D**. Compare the roster and player
   kit across the order, the ten-supply debit and a reload. Use **F**
   for the separate supply case and check the named staging sector.
2. Reload the paid order. Check both footpaths and verify the blue
   stacks break the sentries' sight lines to both regrouping points.
   Use the right flank, engage visible enemies and hold the post
   for eight seconds. Require a saved, active order with a usable
   radio and no result. The player must still have the keycard.
3. Restore the held post. Check the order, casualties, player inventory,
   remaining ammunition, kit and supply. Look at the radio, press **F**
   and require exactly one seventh result and campaign victory.
4. Restore the victory, its score and final roster. Require six friendly
   sectors, one victory event, no active order and no new priority.
   Acknowledge the result to open the post-campaign map.
5. Restart after acknowledgement. Check free movement at the post,
   the saved kit and squad, and the absence of a second debrief or radio.
   Open **M** and press **R** with the shelter obstructed. After clearing
   the obstruction, refuse checkpoint writes for one attempt. Both
   attempts must leave the map open and the player at the post with
   identical primary save bytes. Retry normally and require one saved
   return on the original floor with the same six sector balances, merit,
   kit, support IDs and ammunition. Inspect `FreeRoam.png`, `ReturnMap.png`,
   `Blocked.png`, `SaveRefused.png` and `Home.png`.
6. Restore the shelter in a new process. Check the sky, lighting, floor
   and one idle mesh for each surviving ID. Press **R** on the final map
   again and require no travel or save change. Close **M** and walk at
   least one metre on the road. Inspect `ColdHome.png`, `HomeMap.png`
   and `Walk.png`.

Each stage saves frames below `Saved/TestUsers/Defense_<guid>`.
Use `-FromRefit`, `-FromRadio`, `-FromVictory`, `-FromEpilogue` or
`-FromHome` with the previous stage's profile to repeat the remaining
stages. Check the
`BH_TEST_NORTH_PASS` records in `Saved/Logs/Codex/Defense_<guid>.log`.
Editor coverage under `BrokenHorizon.Missions.NorthPass` checks placement,
spawn retries and the pre-transmission checkpoint. Also repeat the
original Attack A recovery below for a fresh campaign.

### Death while holding the radio post

    .\Tools\TestNorthPass.ps1 -FromRadio Defense_<guid> -ThroughRecovery

Use a held-post checkpoint before transmission. Prefer a wounded
operator with worn armor and a partly depleted medical kit. The
same switch can start earlier with `-FromDepotDefense` or `-FromRefit`.
The original six-stage route remains the default.

- Apply lethal damage at the radio. Require a real death, disabled
  controls and the ordinary respawn timer. Check `Death.png`.
- Check one rapid return to the 36 m insertion with full health,
  no wounds, enabled input and a walkable floor. Compare the saved
  position and heading, armor, medical supplies, ammo, keycard,
  grenade counts, squad, supply, casualties and held order. Inspect
  `Recovered.png`. The test must never request the checkpoint.
- Copy only that primary save to a new process. Check the same
  insertion with the same kit. Walk around the screen without
  throwing another smoke grenade. Inspect `RadioRestored.png` and
  `ReturnLane.png`. Require the post to stay ready without starting
  another wave. Press **F** at the radio and finish the normal
  victory and return checks.

## NorthPass Attack A respawn

After building the Development Editor, run this standalone check separately
from the automation suite. Both scripts accept an optional `-EngineRoot`.

    .\Tools\BuildEditor.ps1
    .\Tools\TestAttackRespawn.ps1

The runner starts First Light with NullRHI, a fresh `Saved/TestUsers/Attack_*`
directory and a matching checkpoint suffix. It forces NorthPass Attack A and
invokes `BH.TestAttackRespawn` from `Private/Tests/BHAttackRespawnSmokeTest.cpp`.
The probe applies lethal damage, checks input suppression and waits for normal
respawn. The pawn, controller, operation ID and director must survive. Movement
and look must be enabled on a walkable floor. The runner also requires a logged
rapid redeployment between death and recovery, so recovering in place fails.

Inspect `Saved/Logs/Codex/Attack_*.log` for the sequence. A process timeout,
missing result or unsuccessful recovery fails the command. Rendered HUD, real
input, normal map selection and remote clients still require separate checks.

## Commands

Run PowerShell scripts with the existing Windows policy bypass form:

    powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\Tools\ProjectDoctor.ps1
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\Tools\BuildEditor.ps1
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\Tools\RunTests.ps1 -TestFilter BrokenHorizon
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\Tools\Validate.ps1 -RequireTests

RunTests.ps1 launches UnrealEditor-Cmd with NullRHI by default, exports an
automation report under Saved/Logs/Codex, and distinguishes Passed, Failed,
TimedOut, and NoTests. When Unreal returns no usable process exit code but the
report exists, the report's test states are authoritative. Validate.ps1 runs
Project Doctor, the incremental editor build, tests, and ReviewChanges.ps1.
The full validation gate, including review, passed on 2026-12-29.

## Current automation inventory

The runtime module contains 168 `IMPLEMENT_SIMPLE_AUTOMATION_TEST`
registrations in 25 files under `Source/BrokenHorizon/Private/Tests`.
The latest counterattack report recorded 159 clean passes, nine passes
with warnings and zero failures or skipped tests. See
`Saved/Logs/Codex/AutomationReport-20261229-224902/index.json`.

### Historical baseline

The pre-test-addition baseline report on 2026-08-14 discovered all 101 tests.
The exported report had 100 successes, one success with warning, zero failures,
and zero tests not run. The warning is the expected logged out-of-order
objective completion inside OrderedSequence, not a failed assertion.

The post-addition objective filter discovered FailureState,
OrderedSequence, and RuntimeRestore. It reported one success, two
successes-with-warnings, zero failures, and zero tests not run.

The post-change full filter then discovered 103 tests and reported 101
successes, two successes-with-warnings, zero failures, and zero tests not run.
The report is Saved/Logs/Codex/AutomationReport-20260814-023959. The runner
now rejects missing or incomplete exported summaries rather than certifying a
run from a null process exit code or partial report.
The final Validate -RequireTests -SkipReview run repeated the same 103-test
result in Saved/Logs/Codex/AutomationReport-20260814-032009. The default
Validate -RequireTests run reached ReviewChanges, which reported the dirty
checkout's pre-existing tracked and untracked whitespace findings and zero
generated paths.

The two expected warning-bearing tests in the final report are:

- `BrokenHorizon.Gameplay.Objectives.FailureState` (`FailureState`):
  `LogTemp: Ignored objective completion for FailureState_First; the expected objective is None.`
  This is the intentional post-failure completion rejection assertion.
- `BrokenHorizon.Gameplay.Objectives.OrderedSequence` (`OrderedSequence`):
  `LogTemp: Ignored objective completion for UnlockSecurityDoor; the expected objective is FindRedKeycard.`
  This is the intentional out-of-order completion rejection assertion.

Both warnings are expected evidence of rejected invalid transitions, not test
failures, and should not be suppressed merely to make the report quiet.

## Coverage matrix

| Area | Candidate behavior | Current evidence | Status | Test or gap |
|---|---|---|---|---|
| Interaction | Non-interactable actor is never dispatched through Execute_* | ABHCharacter prompt and ExecuteInteraction guard source | Source verified; direct deterministic test missing | Private trace/dispatch seam; do not add a test-only public API |
| Interaction | Invalid target is rejected before interface dispatch | IsValid checks in ABHCharacter::ExecuteInteraction and ServerInteract | Source verified; authority/trace delivery pending | Requires world-backed or small reusable predicate test |
| Door | Unlocked door toggles open/closed | ABHDoor source and First Light route harness | Integration/manual only | No direct deterministic actor test; transform/tick needs PIE |
| Door | Locked door rejects missing keycard | ABHDoor::Interact_Implementation source | Source verified; behavior test missing | Requires authority character/world and breaching-charge policy |
| Door | Locked door rejects wrong keycard | ABHDoor::Interact_Implementation source | Source verified; behavior test missing | Same world/policy gap |
| Door/keycard | Correct keycard unlocks and advances objective | ABHKeycard, ABHDoor, CompleteSharedObjective source; First Light route | Integration/manual only | PersistenceID and player-controlled actor fixture required |
| Objectives | Ordered current-only completion and final completion | FBHObjectiveSequenceTest | Passed | BrokenHorizon.Gameplay.Objectives.OrderedSequence |
| Objectives | FailMission is terminal and rejects later completion | UBHObjectiveComponent::FailMission and new focused test | Passed | BrokenHorizon.Gameplay.Objectives.FailureState |
| Objectives | Runtime restore filters invalid/duplicate IDs and restores first incomplete | UBHObjectiveComponent::RestoreRuntimeMissionState and new focused test | Passed | BrokenHorizon.Gameplay.Objectives.RuntimeRestore |
| Weapons | Magazine/reserve/reload invariants | Existing source and tests | Passed | BrokenHorizon.Gameplay.Combat.MagazineReloads; PersistentWar.WeaponStatePersistence |
| Weapons | Reload interruption presentation | Existing source/test | Passed | BrokenHorizon.Gameplay.Combat.ReloadInterruptionPresentation |
| Startup | Editor target launches without fatal initialization error | Project Doctor and editor build | Build passed; runtime smoke pending | Use task-specific UnrealEditor log and inspect markers |
| First Light | Production keycard/door/guard/extraction route | ABHWarGameState::RunFirstLightPlayableRouteTest and Scripts/Validate-BrokenHorizon.ps1 | Integration smoke/manual | NullRHI does not prove visuals or interaction feel |
| Blueprint/content | Widget/input/mission assignments, map actors, nav, materials/audio | Asset tree only | Pending Editor/PIE | See EDITOR_HANDOFF.md |
| Multiplayer | Authority, travel, reconnect, client HUD convergence | Existing source/contract tests | Partial | Requires two-client and soak evidence |

## Safe test rules

- Keep tests deterministic, independent of map order, timing races, and final
  art.
- Do not mutate disk or global settings.
- Prefer transient state components and pure rules.
- Do not instantiate a production Blueprint or use reflection to set private
  actor state solely to make a test pass.
- Treat property replication flags as contract checks, not as proof of network
  delivery.
- Keep First Light route and PIE tests separate from unit/state tests.

## Explicit gaps

The interaction and door/keycard candidates cannot be safely expanded into
direct unit coverage with the current public APIs. The exact missing seams are
the authoritative camera trace/dispatch predicate, actor authority/world
ownership, player-controlled iteration, stable map PersistenceID values, and
door transform/tick behavior. Documenting those gaps is preferable to faking
coverage. Objective failure and runtime-restore coverage now use the existing
transient component API; further interaction coverage should wait for a
production-owned predicate or world-fixture seam rather than adding test-only
public APIs.
