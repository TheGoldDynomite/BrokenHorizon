# Alpha progress

## The first packaged return with the new field kit

**1 January 2027.** Both players returned after the rescue and defense
in the [first 0.0.3 run](FirstLight_003.md). The initial 80 supplies
became 70 after a single charge. The host had two dressings and one
medkit after the restart. The guest had one dressing and no medkits.
Both reached turn two with 191 merit. The large defense messages
collided with the lower HUD. Keep both roles in the next check.

Reloads now show the kept or dropped count by the ammunition. The
two-player editor check showed 29 and 27 rounds retained. On the next
double taps, each player dropped 28 rounds. Damage removed the active
key hint. Two people still need to test timing under fire.

## Hearing the last round

**31 December 2026.** A guest holding the trigger used 30 rounds but
heard 29 reports. After correction, both views received 30 each in
all eight [repeat runs](FirstLight_Sound.md). The same input on an
empty magazine gave one click to the shooter. A hit or a new trigger
press stopped the staged magazine sounds. Security now names **01
Admin** when the card is missing. The release and closing latch are
distinct, with the latter timed to the returning door.

Two people still need to identify the sounds in play. The
reduced-volume check also exposed a reload tutorial across the sight
line. Keep the retained or dropped count visible near the ammunition
while the player checks the next angle.

## Two windows on one GPU

**31 December 2026.** The game applied a desktop resolution to the
listen host at startup. Both players now keep their requested preview
sizes through startup and Settings. A 1280 × 720 pair at Epic avoided
the video memory overruns seen with the oversized host. A crossing with
all three guards active still had two frames over 50 ms. [Review all ten
runs](FirstLight_Preview.md) before choosing a target for the alpha.

## Reading the landing

**31 December 2026.** The boat prompt could cover the armor warning at
150% HUD scale. The new warning sits beneath health and stamina. It
has its own arrow, so the direction remains readable when the larger
world chevron falls behind a prompt. The [sight picture](FirstLight/82-Patrol-Sight.png)
stayed clear at both 100% and 150%.

| Local view at 150% with reduced motion | Grenade | Patrol | Boat |
| --- | --- | --- | --- |
| [Client at 1280 × 720](FirstLight/83-Landing-Warnings.png) | 2 m, 1.2 s | 5 m | 15 supplies |
| [Listen host at 3434 × 1402](FirstLight/84-Host-Warnings.png) | 3 m, 0.9 s | 5 m | 15 supplies |

Both pairs ran in UE 5.9 on one PC. For repeatable views, the script
placed the players, paused guard movement and extended the interval
between patrol shots in PIE. An existing guard threw a live grenade.
The smaller view retained the armor row after the countdown cleared.
High contrast at 75% kept the label visible. A smoke throw left the
shooter at zero and the partner at one on the server and both clients.

The ultrawide window showed a memory warning behind the objective.
A later **stat unit** capture in the same session showed a 337.51 ms
frame and 331.10 ms GPU time. That single sample needs a longer run.
See `HUDAccess.json` and `HUDHost.json` under `Saved/AlphaPlan-20261231`.
[Check with two players](../EDITOR_HANDOFF.md#check-the-warnings-at-the-landing)
before signing off on readability.

## Under fire at Rally

**31 December 2026.** A [parked vehicle](FirstLight/77-Patrol.png)
now guards the approach to the landing. The serialized placeholder
was upside down and overlapped the north pile. The fitted model stays
inside the pad and out of the extraction trigger. Its fixed support
stays on the roof while the gun tracks a target. On destruction the [gun settles below the firing arc](FirstLight/81-Lowered.png).
There is no drivable enemy vehicle or separate gunner in this slice.

Two scripted PIE runs on one machine exercised different roles. Starting
positions and the injury were staged. Smoke, Interact and movement used
the game's own input actions. The final hit against the vehicle was
applied on the server to isolate warning cleanup.

- On the editor server a casualty at 1 HP lost the contact. The rescuer
  drew fire and used smoke. The cloud broke contact on both clients.
  Two Interact presses spent one dressing, then one medkit. Both views
  and the server agreed on [35 HP after aid](FirstLight/78-Smoke-Rescue.png)
  and the rescuer retained two dressings and one medkit. The exposed
  fighter took another hit after the cloud dispersed, then returned
  to staging on the second loss. Smoke buys time to move.
- A client at the helm saw the range change from 8 m to
  [16 m](FirstLight/79-Contact.png), then [the alert cleared](FirstLight/80-No-Contact.png).
  The listen host also passed on foot, in the boat and after destruction.
  The boat retained 15 supplies. After stopping, the listen guest's bore
  direction was within 0.002° of the server target. The warning and both
  target references cleared. Network latency still needs a separate test.
- Both network modes passed seven vehicle blockers, five unobstructed
  crossings, four sight hits and one clear ray above the gun in each
  world. The existing checks passed 31 cover impacts, 21 body sweeps
  and ten navigation routes. The north barrier check now starts in the
  walking gap because the old starting point is inside the front wheel.

[Run the checks](../EDITOR_HANDOFF.md#check-the-patrol-at-rally).
The local evidence is in `Saved/AlphaPlan-20261231` under
`PatrolPreviewChecks.json`, `RallyAid.json` and `HostContact.json`.
Keep human recognition, audio, difficulty and frame pacing open.

## The north lane and the river

**31 December 2026.** The outside lane looked dry but six water volumes
covered the same ground. At 52.5 m along the route the server capped a
walking player at 221.8 cm/s. A boat stood on its stern nearby. Two
ammo pickups shared one location and persistence ID.

The [new bank](FirstLight/74-Riverbank.png) starts beyond Rally. At
38.5 and 52.5 m the server recorded 369.6 cm/s for both players, with
no water overlap. Walking directly down either lane from 38.5 m met
the original Security walls. We then started after Security at 43.5 m
and held the forward action in both lanes. The pair reached 72.2 m
and 64.1 m. The player carrying the extra ammunition had a slightly
lower speed cap. These isolated starts bypassed the locked door.

The [salvage tin](FirstLight/73-Salvage.png) beside
Comms now supplies 30 rounds in total. With both players reaching for
it in the listen session, the host went from 90 to 120 in reserve. In
the dedicated session the guest took it. The partner stayed at 90 in
each case. Both tried the empty space again without gaining ammunition.

The [driver’s view](FirstLight/75-Helm.png) follows the launch across
the channel. Previously the guest saw the boat stay still while the
server moved it. A second check caught a hidden character falling below
the hull. We checked the seat relative to the boat on every peer where
the character was present.

| Test in PIE | Result |
| --- | --- |
| Listen host driving with guest watching | Both saw the launch leave the west bank and reach the [east quay](FirstLight/76-Quay.png). |
| Guest driving on a dedicated PIE server | Both clients and the server agreed at rest. The pilot could stop, leave the deck and board again. |
| Both runs | Midstream exit failed safely. At each bank the player regained walking and collision. The return left 15 supplies aboard for Eastern Depot. |

Across 151 dedicated samples and 100 listen samples the camera kept
its 85 cm setback. The observer differed from the server by up to
12.7 cm in the dedicated run and 124.4 cm in one listen sample.
Both settled to the same position. Check frame time and the observer's
view on a separate PC before accepting movement quality.

In a separate listen test we left the armored threat active. The
distance read 10 m at the bank, 18 m underway and 24 m at the stop.
The driver took damage and the hull dropped to 92.8%. The readout
tracked the new position after possession changed.

The two round trips used staged starts, disabled enemies and injected actions.
The original collision checks still passed in each world, including
31 impacts, 21 body sweeps, four boundaries, ten paths and both routes
around Comms. An actual recipient, credit after reload, two machines and
a full human run under fire are still open.

## Restocking at Comms

**31 December 2026.** The [Comms turn](FirstLight/70-Comms.png) now has
tarped freight, steel lockers and switchboards with cases filling the
open shelves. From each of three heights the server and both clients
hit the original four blockers on all four faces. All 48 probes per
world passed. The two route tests, ten navigation paths, four boundary
tests, 31 impact checks and 21 pawn sweeps also passed.

- In staged sessions with an isolated save, one player took 30 rounds
  and the other gained one medkit and two dressings. Both peers lost
  the used prompts. [The medical prompt](FirstLight/71-Field-Medicine.png)
  describes restocking.
- An initial attempt with 31.5 helmet durability exposed a map override.
  That pickup offered 50 vest points. After restoring the Blueprint
  values, the helmet returned to 45. A second trial on a dedicated
  server repaired the helmet and the other player's vest independently.
- In a listen replay after reopening, the [host used N](FirstLight/72-Replace-Helmet.png)
  with the guest still on F. The helmet returned from 31.5 to 45 while
  the same player's vest stayed at 97.5. The guest's plate restored
  their vest to 100. We restored F afterward.
- Both modes showed the empty, stored and empty card cache states.
  A partner with a card could not take a duplicate in the listen test.

These checks used staged positions, isolated test enemies and injected
input actions. They cover the interaction paths. Separate hardware,
human perception of cover, physical controls and packaging remain open.
The test records are `FieldGearListen.json`, `FieldGearDedicated.json`
and `FieldGearReloaded.json` under `Saved/AlphaPlan-20261231/`.

## Choosing the next order

**31 December 2026.** Two local PIE windows used Host First Light and Join
Campaign. We hosted from the second window to capture the guest directly.
The guest took the card. The host opened Security. They took different
lanes to Rally and got the same 94-merit report. The host had 30/62
rounds, two dressings and one medkit. The guest had 30/87, three and two.

- At 1280 × 720 and 150% HUD, the [guest report](FirstLight/68-Guest-Controls.png)
  showed the remapped left shoulder. N opened Command for the host. The
  old M did nothing. Prompts followed the device even while reading.
- We repeated the body temporarily in both widgets to force overflow.
  Page Down and D-pad Down were also bound to War Map. They scrolled to
  831.4 and 96 Slate units respectively. Neither dismissed the report.
  After restoring the original text, the host's combined footer changed
  on 59 of 59 frame transitions before the fix. It changed on zero of 59
  after the fix. The guest was stable over the same 60 frames.
- An early guest request showed [why the team was waiting](FirstLight/69-Wait-For-Report.png).
  Western FOB stayed at 80 through the host's Continue. A new guest
  press gave both players one common order, 70 supply and the original
  personal kits. The host owns the save.
- In a separate turn-two resume the host had 19 rounds. Held confirmation
  and repeated R, T and H made no order or purchase. Switching to North
  Pass cleared the prior warning. Binding War Map to R closed Command
  without rallying troops. A fresh confirmation moved supply from 70 to 60.

These were injected Enhanced Input and Slate events. Use
[real devices](../EDITOR_HANDOFF.md#read-the-report-and-choose-an-order)
to check physical repeat, feel and timing. Local records are in
`Saved/AlphaPlan-20261231` under `CommandTransition.json`,
`EarlyGuestAndReport.json` and `ReportAndCommand.json`.

## Checking the drums outside Admin

**31 December 2026.** We staged the shooter at the same point and fired
toward [the near drum](FirstLight/67-Approach-Drums.png). The pallet behind
it used to take the impact. Walking straight ahead put the player two
centimetres from the middle of the drum.

| Run | First impact in level coordinates, cm | Distance from the drum center after walking |
| --- | --- | ---: |
| Original | 929, 680, 28 | 2 cm |
| Preview | 925, 740, 55 | 64 cm |
| Saved, listen pair | 926, 740, 52 on both screens | 64 cm |
| Saved, two clients and editor server | 925, 740, 53 on both screens | 64 cm |

On the saved level [the probes](../EDITOR_HANDOFF.md#check-the-drums-outside-admin)
passed in all five worlds across both runs. The server paths detoured
around the drums and the crate by Comms. Both approaches to Admin and
both outside lanes to Rally remained open.

After the staged shot the second client walked back. The pair used
injected controls for the rest of the opening. The first lock attempt
kept the card and both charges. The second client opened Security after
the first took the card. At Comms the second player went down. One
dressing and one medkit from the first player restored the second to
35 HP. They cleared the three guards and split up. We recorded positions
on opposite lanes at −11.1 m and +11.1 m from the center. Both received the
turn-one report. They arrived at the shelter at 46 and 80 HP, with 30
loaded each and 86 and 64 spare. Timer and human control checks remain open.

## Rifle handling under interruption

**31 December 2026.** A guest opened Command while the magazine was moving.
The weapon reported the reload had stopped. The magazine still moved
for nine more samples on the guest and eight on the host. In a second
run, holding aim and firing during a reload left the rifle at the hip.

After the fix we sampled the magazine, bolt, aim and ammunition in both
worlds. Eleven runs produced 1,310 paired samples at about 25 samples per
second. In each run the magazine was at rest on the first sample out of
reload. Firing still moved the bolt. The host saw the guest's shot and
the guest saw the host's shot.

| Guest action | Loaded | Spare | Observation |
| --- | ---: | ---: | --- |
| Fire once, reload, open Command | 29 | 90 | Both views stopped. |
| Fire, reload, fire with aim held | 27 | 90 | Aim returned until release. |
| Fire and finish a normal reload | 30 | 86 | Four rounds transferred. |
| Fire, reload, release aim and fire | 28 | 86 | Rifle stayed at the hip. |
| Fire, reload, take one point of damage | 27 | 86 | Health fell to 99. No refill. |
| Fire, then double-tap reload | 30 | 56 | Both views switched to the faster action. The 26 remaining rounds were discarded. |
| Fire, reload, pause | 29 | 56 | Only the guest had a menu. |

This used Enhanced Input in two PIE windows. We gave the host 60 reserve
rounds on the test copy for the reverse checks and applied one point of
damage to each shooter on the server. The host completed a fast reload
from 16 and 60 to 30 and 30. The guest's observer copy had no access to
the host's ammo counts. [Repeat with real controls and audio](../EDITOR_HANDOFF.md#interrupt-a-reload).

## Orders at the shelter

**31 December 2026.** The guest's Command panel used to show an empty
squad after a successful defense. The host saw both returning fighters.
We resumed the same turn-two save twice and swapped the hosting window
to record each screen at 1280 × 720. The pair still had 191 merit.

| Screen | Loaded | Reserve | Total | Defense recommendation | Support |
| --- | ---: | ---: | ---: | ---: | --- |
| [Host](FirstLight/65-Host-Order.png) | 19 | 0 | 19, low | 90 | 2 fighters, 138 rounds |
| [New guest](FirstLight/66-Guest-Order.png) | 30 | 90 | 120, ready | 90 | 2 fighters, 138 rounds |

The reminder disappeared when the host walked out of staging or paused.
The guest still had it. The map hid it for each user until they closed
Command. A live HUD change originally pushed the final line below the
panel. After the fix its three lines fit at 75%, 100% and 150%. The
[combined prompt](FirstLight/64-Shelter-Orders.png) shows the guest's
N and View bindings. These checks used injected input and prompt modes.
Real devices and two people remain to be tested.

## From the title to turn two on 2026-12-31

The [new campaign view](FirstLight/60-First-Light-LAN.png) is a live
1280 × 720 window. The 3434 × 1402 check also kept the controls clear of
the partner's face. With three profiles, the [title](FirstLight/61-Resume-First-Light.png)
showed Solo at Admin, the pair at Comms and Host Continue enabled.

### Join, leave and recover

The three-window run used UE's LAN search with a test tag unique to this
editor. Menu callbacks drove Host and Join. Searching before launch
showed a retry instruction. Once the host resumed, the same guest found
the game. A third window tried the local address directly. It stayed on
the menu and reported a full campaign. The pair kept playing.

The guest walked, fired and reloaded. The host saw 30 loaded and 89 spare.
After leaving voluntarily the guest saw Ready. A new connection received
30 and 90. The host still had no smoke. Ending the game put the guest on
[Join Campaign](FirstLight/62-Join-First-Light.png). Swapping which
window hosted worked again. The solo and shared file hashes matched
their pre-test values. In separate fixtures a damaged primary recovered
from backup and two invalid files stayed intact with hosting disabled.

### A fresh pair with uneven supplies

The following run used ordinary gameplay actions driven by scripts.
The script aimed, injected movement and actions and sent report keys.
No player teleports, forced kills or injected gear were used in this run.
It does not measure how quickly two people can understand the game.

| Step | Result |
| --- | --- |
| Security | Early refusal left the card and two charges intact. The guest took the card. The host opened the door. |
| Comms | The host died, returned with 15 rounds loaded and 90 spare and walked back from the shelter. The guest was down. One dressing stabilized the guest at 1 HP. One medkit restored movement at 35 HP. |
| Rally | They cleared three guards and took opposite lanes. Both had 82 HP. The host had 30 loaded and two spare, the guest 30 and 68. One medkit remained on the host and none on the guest. Both read turn one and 94 merit. |
| Defense | One supply charge reduced Western FOB from 80 to 70. The connected restart kept both kits and the order. Both views counted four attackers defeated in two waves and eight seconds held. |
| Return | The guest reached staging first. Both views counted one of two. Both players and both support fighters made it back. The shared report showed 191 merit, two returning support fighters and 138 rounds between those fighters. |

The host returned to the [title](FirstLight/63-Defended-Korona.png).
A different editor process opened the pair's saved game. Both windows
showed turn two, 53% local support, 45% enemy response and the same
10-supply defense at Korona. The host had 82 HP and 19 rounds with no
reserve. A fresh guest had 100 HP and the starting kit. Neither had a
report blocking movement. Both opened Command with the map action.

This run exposed the missing reminder and ambiguous ammunition labels.
See [the repeat](#orders-at-the-shelter) for the corrected views.

### Replaying the same defense checkpoint

The staged code and original tracked map ran in a separate UE 5.9
project without the local scenery or follow-up mission changes. The
pair repelled four attackers, returned with two support fighters and
earned 191 merit. The host saved from Command. On the next join,
three guards reappeared. The guest was told to find the red card,
which had already been collected.

The successful defense had replaced the capture as the latest report.
[BHOperationRoute](../../Source/BrokenHorizon/Private/BHOperationDestination.cpp)
now recognizes the completed defense at a friendly Korona. Save restore
can remove the opening guards and a new pawn can join the host between
orders. The listen host remains the save owner.

Repeat by resuming that turn-two save in a fresh process and joining
from the title. Both clients should have an unlocked door, no card, no
opening hostiles and no active mission. The same files passed after
the fix. The host had 64 HP and 30 loaded plus 71 reserve. The guest
had 100 HP and 30 plus 90. Both saw 53% support, 45% response and
another defense order. The corrected resume logged no network failure.

## Losing a host on 2026-12-31

Previously a direct guest saw Ready when the host left. The
[720p guest view](FirstLight/59-Host-Loss.png) now explains how to rejoin
and what happens to the kit. In the listen run, the host saved one
checkpoint and saw the idle menu. The guest had Join Campaign enabled,
with user and keyboard focus. Voluntary departure did not display a warning.

For a repeatable interruption, the test reopened the map on the dedicated
PIE server alone. Each of the two clients got one message. Both rejoined
over loopback with new player IDs. A second interruption and return worked
again. Both sessions reported In Session after each return. Each forced
drop produced the expected Unreal FailureReceived and ConnectionLost events.
This exercise did not search other computers or test recovery over the internet.

## Using the kit under pressure on 2026-12-31

The same client is looking at the Admin card in the first five views.
The [100% view](FirstLight/53-Kit-100.png) and [150% view](FirstLight/54-Kit-150.png)
show how the kit scales. When [out of dressings](FirstLight/55-No-Dressings.png),
the first instruction points to a pouch. With two left, the
[80% safe area](FirstLight/56-Kit-Safe-Area.png) keeps the left shoulder
button on one line. The warning clears the card prompt. [Treatment](FirstLight/57-Medkit-Progress.png)
shows 57% without recoloring the inventory.

These are staged status-widget values on one of two connected clients.
The controller setting tests labels. The first player's health remained at 100 HP.
Actual controller input and timed treatment still need a human run.

For a separate gameplay check the server filled one player's reserve.
At [30/180](FirstLight/58-Reserve-Full.png) the player tried the tin.
No stock changed. The partner gained 30 from that tin and another 30
from the fixed store, reaching 150. The first player stayed at 180.
The players were positioned by script and used their normal interactions.

One diagnostic misread a Y coordinate of 187.4808 cm on the server and
187.5 cm on the peers as a one-centimetre discrepancy. The revised check
compares coordinates within 0.051 cm per axis. It passed on the live
items and rejected missing, duplicated, shifted and altered samples.

During the ammo check, the guest had 1.5 HP left. The script injected
the guest's medkit action. It spent one medkit and restored 45 HP. The server and guest
both showed treatment in progress. The guest then used Return to Menu
and rejoined the same local server. The new pawn had starting supplies
and could see the spent fixed cache. Trying it gave nothing, yet the
client still showed the pickup action.

After the fix, both a dedicated server and a listen host kept the spent
store hidden, with collision off, through a fresh connection. The first
player kept 180 rounds in reserve. The guest left with 120 and started
again at 90, with a new identity. Security remained open, the card
remained gone and Rally was current. Four fixed stores and six drops
matched. The checkpoint and backup hashes did not change.

These runs used the local PIE address to rejoin. They do not establish
LAN discovery, automatic reconnect or personal equipment recovery.
Local evidence is in `Saved/AlphaPlan-20261231/KitValidated.json`,
`CacheReturnDedicatedCheck.json` and `CacheReturnListenCheck.json`.

## Recovering a limited kit at Comms on 2026-12-31

In dedicated and listen PIE, each opening guard left two separate objects
on the raised concrete. Both players used the same tin at once. One reserve
rose from 90 to 120. The other stayed at 90. Only the second player took
the pouch, going from three dressings and two medkits to five and three.
Consumed items stopped responding. The server and both views agreed on
every remaining item.

The dedicated pair also tried a [remapped key](FirstLight/49-Ammunition-Remap.png),
[aiming](FirstLight/50-Clear-Sight.png), a shot and [holding the button](FirstLight/52-Hold-Controller.png).
The hint cleared within 61 ms of the scripted shot and returned by 469 ms.
A tap in hold mode gave nothing. A sustained action added another 30 rounds.
The controller label was forced for inspection. A physical controller and
the [medical readout at 150%](FirstLight/51-Pouch-150.png) still need review.

These were controlled checks. The script positioned players, applied
damage to the three opening guards and disabled the armored threat.
For the dedicated run it also placed the pair at Rally. A connected
defense restart kept the order and both kits at 29/150 and 30/90.
No opening drops remained. Four attackers left eight fresh items.
Both players returned on foot. The two identical reports showed two
players and two support fighters home, four enemy losses and 191 merit.
Both maps showed turn three with no active order.

Evidence is local in `Saved/AlphaPlan-20261231/SupplyDedicatedProof.json`
and `SupplyListenProof.json`. The [replay steps](../EDITOR_HANDOFF.md#inspect-the-comms-pickups)
cover the human check.

## Losing North Pass while holding Korona on 2026-12-31

A listen host and one guest started at the shelter. Scripted movement,
aiming and actions took them through the opening without moving pawns
by hand or supplying damage. A premature use of Security spent no charge.
The partner took the card. Both reached Rally at 82 HP. The host spent
ten supply at Western FOB and requested Restart Checkpoint once. The
same order returned with reserve ammunition of 63 and 90 respectively.

A grenade downed the host. The replacement entered 50 metres from Comms.
The partner held the point and came back through Security. The server and
guest both counted one player home before the second entered. Both reports
showed **2/2 players, zero support home, two lost**, four enemy losses and
+81 merit for a total of 175. The guest used M and the host used Enter on
both reports through virtual Slate input. Each screen returned to command.

The war advanced during the trip back. North Pass fell on turn two. On
turn three Korona stayed friendly, local support rose from 46% to 54%
and the resistance recovered five supply. [The resulting map](FirstLight/47-Korona-Turn-Three.png)
shows three friendly sectors and three enemy sectors. Both windows had
the same turn and no active order. Use a real pair to measure play time.

### Telling support apart from the attackers

The first wave on both screens in both network modes had two support
fighters and two attackers with one rifle and one uniform each. A separate
dedicated run used staged positions and damage for [the attackers](FirstLight/45-Comms-Reinforcements.png)
and [the scout](FirstLight/46-Support-Scout.png). The server had no extra
parts. Temporarily removing the start tag on just one client left the
next two opponents visible in their original gear there. The second client
still fitted them. The test restored the tag and normal speed. Slowed
PIE produced saved-move warnings, and an editor-only diagnostic queried
the editor world during play. Neither repeated in the full listen run.

Local evidence under `Saved/AlphaPlan-20261231` includes
`DedicatedFieldOutfits.json`, `ListenFieldOutfits.json`,
`ListenFieldProof.json` and `FieldOutfitLogs.json`. The listen host was
3434 × 1402 after travel, the guest 1280 × 720. Both used 55% scene
resolution for the playthrough. The captures verify appearance and game
state. They cannot establish identification speed or a frame-rate budget.

## Who reached the shelter on 2026-12-31

The listen run below exposed a misleading zero on the report. Two
dedicated PIE clients repeated a controlled two-loss case. Scripted
damage and positioning isolated the result. The server and both clients
went from 1/2 to 2/2 players home. Each report showed **PLAYERS 2/2 //
SUPPORT 0 HOME, 2 LOST**, four hostile losses, +81 merit and turn two.

- [100% scale](FirstLight/42-Return-Counts.png) fits the full result.
- [150% scale](FirstLight/43-Return-Large.png) keeps the return count
  and scroll controls visible. Body and footer sizes went from 24/20
  to 36/30 in the selected window. The other stayed at 24/20.
- [End of report](FirstLight/44-Return-Scroll.png) shows remaining
  support and the fixed Continue prompt after Page Down.

These are Unreal window captures with a 1280 × 720 play area.
Changing the setting in the local game instance refreshed the open
report. The two clients swapped scales. Unreal's virtual Slate users
sent Page Up and Page Down on one client and Home and End on the other.
M opened one map while the partner still had the report. Enter opened
the second map. Both showed turn two and no active order.

Use M to return from the map in PIE. Escape ended the editor test.
The field readiness panel showed bleeding when health loss resumed
after Continue. Check that the team sees this before it plans another
order. Local evidence is `Saved/AlphaPlan-20261231/ScaleAndCounts.json`.
Physical keys and player comprehension remain open.

## Restarting the same paid defense on 2026-12-31

**Dedicated PIE, connected.** The two original connections survived
ten consecutive checkpoint restarts with seamless travel enabled.
The first kept 87 HP, one medkit and one smoke. The second kept
100 HP, two medkits and no smoke. Each had 30/90 rounds, three
dressings and two fragmentation grenades. Both kept their positions,
input and objective. Western FOB paid 10 once, leaving 70.
The saved Korona order was identical in all three worlds.

After restart ten, scripted movement and weapon input took both players
through two waves of two, the eight-second hold, Security and the return
past 1/2 to 2/2. Two fighters came home with 147 rounds and at least
70 HP. Both reports showed turn two, +97 merit for a total of 191,
+6 recovered supply and no support losses. The players had 30/74 and
30/75 rounds. Both continued to the map with the order cleared.

**Listen server, connected.** The guest committed the order. Ten
seamless restarts preserved 100 HP, two medkits and no smoke on the
host and 87 HP, one medkit and one smoke on the guest. The host had
needed a replacement in the staged opening. After the last restart,
the guest led. Both support fighters died. The team held eight seconds,
used Security, dressed the guest's wound and went from 1/2 to 2/2 at
staging. Both reports matched on turn two with +81 merit, total 175,
+5 recovered supply, four hostile losses and no returning support.
Both maps cleared the paid order. The heading said “Squad returned 0”
despite two players arriving. Separate the two counts in the report.
See `ListenTenReturn.json`. Screen percentage for these local tests
was 55 on the listen server and 75 on the dedicated setup.

**Dedicated PIE, interrupted.** With seamless travel disabled the server
listened again on 17777. Both remote connections changed. They had
fresh stock, one at the saved deployment and one at the shelter.
The second walked through Security and joined the first. There were
no extra attackers on load. The return saved both fighters and resolved
the same paid order once. It crossed the 180-second strategic tick and
ended on turn three. Keep this out of the timed turn-two sample.
The log recorded two movement buffer warnings during this run.

**Listen server, interrupted.** The host committed the order and kept
87 HP and one medkit on hard travel. The guest had spent a smoke.
A new guest connection started at the shelter with fresh stock, opened
Security and arrived back near the host at Comms. This check ended
before contact. See `HardReconnectListen.json` for kit and order data.

**Scope of the checks.** The opening setup used scripted positioning
and damage to reach the restart case with different supplies. The
post-restart defense used player input. This exercises the network
path on one machine. Two separate human players, packet loss, cold
relaunch and host loss still need evidence. Local captures are
`DedicatedTenReturn.json` and `HardReconnect.json` in
`Saved/AlphaPlan-20261231`. The earlier failures below are historical.

## The outside lanes and checkpoint travel on 2026-12-31

**Listen host.** With `net.AllowPIESeamlessTravel 1`, both players
kept the same operation and positions across ten consecutive restarts.
The host kept 100 HP, two medkits and zero smoke. The guest kept
87 HP, one medkit and one smoke. Only one supply charge appeared.
The setup used scripted damage and input with screen percentage at 55.
An attacker then ran off the south edge at low health. Its fall left
wave one active. See `Saved/AlphaPlan-20261231/ListenSeamlessTen.json`.

**Movement repair.** Three 34 cm radius capsules, two players and one
guard, each stopped 35.5 cm inside the four boundaries. The server
and two clients kept four edges and two clear Comms paths after
the map reloaded. The physics test separately checked the ferry and
visibility channels. A full ferry crossing remains a distinct check.

**Dedicated server.** With seamless travel enabled, the same order
survived but both players appeared at the shelter with default kits.
Two extra enemies started three metres beyond the west edge. After
repositioning the pair for the combat check, they repelled four
attackers, held eight seconds, reopened Security and returned with one
support survivor. The long run reached turn three. Exclude it from the
turn-two gate. Evidence is in `Saved/AlphaPlan-20261231/Perimeter.json`.
The editor's original play settings, travel switch and screen percentage
were restored.

## Rally waits for a casualty on 2026-12-31

Three staged checks used a dedicated editor server and two clients.
The fixture placed players, removed the vehicle threat and applied
damage. Interaction, treatment, the Rally overlap, respawn and map
actions ran through the game. Use these checks for recovery behavior.
They cannot establish how long a new pair takes to clear the site.

| Run | What happened |
| --- | --- |
| A. Revive | The [wait notice](FirstLight/40-Rally-Wait.png) held the pair at Rally. The first F stabilized the casualty at 1 HP. The [second F](FirstLight/41-Rally-Revive.png) returned them at 35 HP. The helper spent one dressing and one medkit. |
| B. Leave | The survivor left the zone. A second lethal hit brought a replacement to the shelter. No report appeared until someone re-entered Rally. |
| C. Stay | The survivor stayed inside. The replacement arrived, the reports matched and the team paid once, from 80 to 70 supply. All four controller checks allowed movement and aim. The guest moved, used J and went from 42 to 87 HP with one kit left. Both screens agreed with authority. |

Test C then hit a separate issue. Restart Checkpoint on the connected
server returned true, but the new world had no players and the request
ended in `player_timeout`. The clients kept sending packets to port
17777 without a response. Retain this as a failed restart until retested.
Local evidence is in `Saved/AlphaPlan-20261231/RallyRecovery.json`.

## Returned with the squad on 2026-12-31

Two fresh dedicated PIE clients completed the route on the corrected
navigation. Each needed one replacement at Security. They kept access,
cleared Comms, took opposite lanes and compared identical turn-one reports.
The test used Enhanced Input, scripted view rotation and the bound report
and map actions. It did not overwrite navigation, health or positions.

| Check | Recorded result |
| --- | --- |
| Deploy | Both retained 64 and 82 HP, with 30/64 and 30/75 rounds respectively. Western FOB supplied one order for 10, leaving 70. |
| [Counterattack](FirstLight/37-Second-Wave.png) | The second player entered first. Each wave sent two attackers. Four were lost, none routed and both support fighters survived an eight-second hold. |
| [Regroup](FirstLight/38-Regroup.png) | Both clients and the server read 1/2 players. At 2/2 players and 0/2 support, neither client had a report. The pair waited for the supporting fighters. |
| [Report](FirstLight/39-Defense-Report.png) | The reports matched in full at 2/2 players and 2/2 support. Turn two, +97 score, 191 merit, six supply recovered, 142 support rounds and 80 HP on the weaker fighter. The players retained 30/55 and 30/61 rounds. |

After acknowledgement, both clients saw Defend Korona again. Neither
had a committed order. Local evidence is in
`Saved/AlphaPlan-20261231/CoverReturn.json`. This run had no connected
restart and cannot settle human pacing or the listen-host test.

## From Admin to the counterattack on 2026-12-31

These were two rendered clients on one editor server. The test drove
movement, use, fire, treatment, reload and sprint with Enhanced Input.
The report and map used their bound widget actions. A human keyboard,
controller and a second machine remain untested in these runs.

| Check | Result |
| --- | --- |
| Early use and role swap | The [refusal](FirstLight/34-Security-Locked.png) spent no charge. Either player could collect the [card](FirstLight/33-Admin-Card.png). The other could [open Security](FirstLight/35-Security-Open.png) even after a replacement arrived. |
| Comms and Rally | Both loaded 30/77 after the firefight in the reversed run. One used two medkits. Both paths led to [the same report](FirstLight/36-Korona-Captured.png) with 94 merit, three enemy losses and 4.5 recovered supply. |
| Dead partner at Rally | In a separate run an armored hit downed a player. Victory left one at zero HP outside the shelter. Both opened the map but deployment rolled back. Retest with a casualty and a replacement. |
| Medical authority | Self-treatment healed and spent stock on the server. A client also attempted to save and logged a rejection. Check that only the server completes treatment and saves. |
| Return under observation | Defend spent 10 supply once. The guest triggered combat. Two waves lost four attackers and the eight-second hold completed. Both clients read 1/2 and then 2/2 at staging. Support remained at 0/2. |
| Navigation experiment | The server path crossed solid south cover. Enabling navigation on just the two cover blocks in that PIE world freed both survivors. They walked home. Both reports showed 191 merit on turn three because an active-order turn had elapsed. Repeat without intervention before accepting turn two. |

## Resistance kit and compound on 2026-12-31

The [30-listing register and inspection](FirstLight_Fab.md) cover the saved
level, optional equipment and current pictures. The inspector found 125
originals and 519 additions after restart. The editor build and 179 tests
passed, nine with warnings. See the [project state](../PROJECT_STATE.md).

Both co-op modes showed the fitted partner model and rifle on both screens.
In each, a staged casualty recovered through two guest interactions. The
ultrawide listen preview exceeded the graphics memory budget. The [timeline](outputs/01a2c9e4-a366-75c1-bb80-f716339aee5e/Broken_Horizon_Alpha_Timeline.xlsx)
records the result separately from human acceptance. A full run, role swap
and measurements on the intended build are still due.

## Saved First Light visuals on 2026-12-30

The [art handoff](FirstLight_Fab.md) records the four Quixel imports,
125 preserved actors, additions, screenshots and the two local hosting
previews. The keycard Nanite usage fix survived an editor restart.
The [current project state](../PROJECT_STATE.md) records the final
179-test run, its nine warning passes and the remaining defects.

The [two-player roadmap](Alpha_Roadmap.md) now budgets 20 hours per
week. Start with the smoke counter, then the Western FOB readout.
Two people still need to complete First Light, the defense and the
return on this presentation. The prior scripted results below remain
separate from that test.

## First Light campaign evidence on 2026-12-30

**Pre-alpha.** The [Alpha Roadmap](Alpha_Roadmap.md) sets the order
toward G5. The [manifest](Alpha_Manifest.md) remains a draft. GDD-12
requires multiple clients to complete First Light with shared state
before expanding the region. The immediate priorities are A0 scope
agreement and A1 proof of the two-player First Light mission.

Three checks link the current work to the design.

- [GDD-02](../GDD_Modules/GDD-02_Multiplayer_and_Campaign_Loop.docx)
  puts the shared result and campaign save on the host. A reconnect
  also needs to restore the correct player without duplicating gear.
- [GDD-06](../GDD_Modules/GDD-06_Missions_and_First_Light.docx)
  calls for two readable approaches, medical supplies, field respawn,
  regrouping and extraction. Its 15–25 minute pacing target needs a
  first-time squad. The automated route cannot measure that experience.
- [GDD-12](../GDD_Modules/GDD-12_Production_Roadmap.docx) requires
  synchronized objectives, combat, field respawn and saved progress
  across at least two clients at G1. G2 adds joining and reconnecting,
  both server paths, presentation, accessibility and performance.
  G5 requires the complete campaign in supported multiplayer modes.

| Current evidence | Limits for alpha |
| --- | --- |
| Start Solo and Continue Solo use a separate save pair. A squad can take and defend Korona, South Bridge and Eastern Depot, then transmit at North Pass and return to the shelter. | The seven-operation path exercises Attack and Defense in a solo campaign. Regional development ran ahead of A1. A connected co-op campaign, Raid and Resupply still need player acceptance. |
| The squad can withdraw, reopen a failed report and pay for one replacement order. On restart the same soldiers, ammunition and spent supplies carry forward. Wave checks counted five, four, two and zero actual enemies at distinct checkpoints. | This is scripted, rendered Q4 evidence. The opening mission and a deployed Attack A use separate enemies and progression. |
| Two rendered players on a dedicated server and on a player host took the card, opened the door, fought and extracted. Both received the same report, opened Strategic Command and kept their individual health and remaining kit. A separate fresh connection received the pending report. | A1 Q3 still needs two people to check actual controls, sound and feel. These runs used Unreal input events and isolated test profiles on one machine. No WAN, account identity or full inventory recovery on reconnect is implied. |
| On both a player host and a dedicated Editor server, one player took the card, was stabilized, revived at 35 HP and returned to the shelter after a second hit. Both players crossed Security and extracted in each run. | The test applied two controlled hits before the door. The medic used simulated Interact inputs. The mannequin and rifle stance still need an art and usability review. |
| Both players reached 122 seconds on turn zero. North Pass stayed neutral and only the victory at Rally advanced the campaign. Strategic Command displayed **UPDATE ON HOLD**. | The GDD-02 rule covers uncommitted First Light play and selecting orders here. Active deployments still have a timed strategic simulation. Moving those updates to operation and travel milestones needs separate logistics and combat tests. |
| A dedicated pair continued to orders after extraction at 150% in-game HUD scale on one client and 150% application scale on the other. Both reports fitted their screens. | The first client could read the whole report at once. The second scrolled to the end and back. The test used simulated input. |
| A player host ordered a defense, restarted the paid checkpoint and moved alongside the same guest. The guest started the first wave. Both retained their own wounds, ammunition, armor and field supplies. The pair fought two waves, held Comms and led two soldiers home through Security in the Editor and in Win64 Development. | The report waited for the second player and the surviving soldiers. The same primary save and original connection are required for guest equipment recovery. A new connection or host relaunch still needs separate player identity. |
| Both players received 191 total merit, turn 2 and the same order to counter a sweep at Korona. The private Windows route included rescue and field replacement before the assault. | One player host and one guest on this machine used test profiles and simulated input. The first cook omitted the mannequin mesh. The new package included it and passed the rescue. |
| The UE 5.9.0 Editor override passed `Validate.ps1 -RequireTests` in `AutomationReport-20261230-174904` with 179 successes including nine with warnings. | The project still targets 5.8. Performance, server distribution and remote reliability remain open. The lighting map edit was not performed. |

See [Project State](../PROJECT_STATE.md) for per-run results and
[Active Playable Slice](ActivePlayableSlice.md) for the player steps.
In `Deployment_489acafef04745e49e7fd21195fc4f13`, both soldiers
returned and deployed for defense. A new process matched their
individual health, ammunition and identities. Active solo saves are
now checked at session readiness before followers can spend another
round. Other combat attempts ended with actual casualties.

In `Deployment_35b4a3873c4345c89335e67affd999e2` only the three
opening guards were active before deployment. The five Attack A
guards were inactive until the operation started.
`Coop_3e1769da5c0b4aaf85562d3555779b76` confirmed one Korona
victory, one turn and one result checkpoint for two players. The
150% application scale client scrolled the report to the end and back.
`FirstLightOneResult-20261230-141037-d951e472` checked a new connection
before acknowledgement. In the player-hosted run
`Coop_433eac75f1af40e8980da4e6859f4ed9` and the dedicated repeat
`Coop_568c9021e62c4e23a8ec407fe77f1c75`, both players saw the same
4.5 recovery in the event and the report.

Two new hosts loaded copies of the player-hosted checkpoint. In
`Recovery_d121c1947e764460b8bf6a02ee1c1e3e` the guest and host
each read the saved report and continued in that order. In
`Recovery_dced0e8c2fed4f4a904c737ba525e860` the report was already
cleared. Neither player got another card objective. Both could leave
command, walk at staging and keep the same turn, reward and secured
compound. The new guest received shared progress and a fresh kit.
Only the host's kit was restored from disk. The initial view still
shows a short exposure change. Two-person input, sound and lighting
review remain open.

The same gameplay checks passed on a private Win64 Development
build using a packaged player host and, separately, two packaged
clients connected to an Editor server. The packaged player host
also recovered both checkpoints. A fresh guest previously had no
sky or route signs when local input setup preceded player state.
The corrected guest view retained the signs and sky at spawn, at
Rally and after each restart. At 150% scale the vehicle label
cleared the objective list and stayed hidden during the briefing.
See [Project State](../PROJECT_STATE.md) for the run IDs. Visual
acceptance, remote play and server distribution remain open.

The rescue route passed in `Coop_c4bfde31d7534291a56b6b97d1bee44d`
on an Editor server and `Coop_f15ee578a74f470988d9576a08a46150`
on a player host. All four views produced the same report. The
new saves and a pair made before the clock change passed both
restart paths. The older saves kept their distinct 98.1606 and
101.8231 seconds of strategic time. Each host kept their own gear.
A new guest has no returning-player identity in this test.

## Earlier record on 2026-09-07

The active slice at that checkpoint was transport death ownership handoff and emergency disembarkation.
Previous source slice: bounded Q5 water geometry synchronization and read-only corridor inventory.
Status: **Code-complete; quick Editor/PIE validation remains**. Full A1/G2/Q5/alpha acceptance remains open.
Continue commit: `23ce431bee47cf9bf5b26b6d3592c30fd2520c68`; pushed and remote SHA verified.
Recovery commit: `71dd1ac875eac6015a47d4aa59cf03a598982180`; pushed and remote SHA verified.
Intermittent First Light reload reliability remains open.
Performance commit: `ae20a5238db84418836419dff2aa06a3776be118`; pushed and remote SHA verified.
Topology commit: `1df892b9e9c2b85929ae29cb586fdf3191790e96`; pushed and remote SHA verified.
Prior Q2 commit: `58d2380f524dff9812e204d42222d2d0d97f11b9`; pushed to
`origin/codex/first-light-acceptance` and remote SHA verified.
Physical input and full-alpha gates remain separate from this slice.

A1 development has explicitly resumed. [Alpha Roadmap](Alpha_Roadmap.md) owns the
G5 alpha order and gates; Q2 and the bounded topology matrix are verified.
The validated topology delivery is tracked by active development-branch history. A0/A1/G2 remain
open. The earlier 127-test suite and Readability package below are prior-checkpoint proof,
separate from the completed bounded session-recovery proof.

Q1 lighting remains approval-blocked: automatic approval review rejected the normal
escalated map-save launch after resumption, before any process started. Explicit
map-edit approval has been requested; the map is unchanged and script unexecuted.
Earlier Computer Use initialization, retry, and clean-reset third attempt all failed before
game input with `windows sandbox failed: helper_unknown_error: apply deny-read ACLs`.
No custom input workaround was used. Windows capture and discrete input now work as recorded below; full actual controls/human feel remain open;
automated source, rendered, and packaged checks can proceed. Current Q2 proof and remaining gates are below.

Draft scope artifact: [Alpha Manifest](Alpha_Manifest.md) combines content candidates
and proposed support coverage. Draft commit `4470616664ee517c117c0d7d5c6671ac80ab8715`
was pushed and its remote SHA verified. The working-scope question is unanswered;
A0 and all candidate decisions remain unaccepted.

## Windows manual testing and transport death finding - 2026-09-07

### Delivered transport death ownership fix

- User authorized coordinator implementation/testing with the existing architect
  providing independent review after named-agent creation exhausted its runtime
  capacity. The coordinator remained the sole writer and engine execution owner.
- Authority returns possession from the transport to the exact driver before
  casualty/death presentation and repeats cleanup before active-operation respawn.
  Emergency disembarkation cannot be held up by ordinary blocked-exit policy.
  Driver visibility/collision, occupancy, owner, and cached transport inputs are
  restored/cleared consistently. Character input toggles use the engine-supported
  pawn-local form. Ordinary disembarkation and reflected APIs are unchanged.
- Passenger damage is applied before driver damage because lethal driver callbacks
  can synchronously disembark the squad and clear the occupant pointer. The same hit
  still damages surviving passengers and retains them in the squad roster.
- Changed production files: `Source/BrokenHorizon/BHCharacter.cpp` and
  `Source/BrokenHorizon/Private/BHFieldTransport.cpp`. Five real-possession tests in
  `Source/BrokenHorizon/Private/Tests/BHTransportDeathAutomationTests.cpp` cover
  direct driver death, transport damage callbacks, blocked emergency exit,
  passenger damage, and on-foot death. They include a second controller to catch
  incorrect player-zero handoffs and make no expected-error exemptions.
- Build passed: `Saved/Logs/Codex/BuildEditor-20260907-065304.log`.
  Final `Tools/Validate.ps1 -RequireTests -SkipReview` passed with an up-to-date
  build and 155 tests: 146 successes, nine prior-test warning-successes, zero
  failed/not-run/in-process. All five new tests passed without warnings:
  `Saved/Logs/Codex/AutomationReport-20260907-065319/index.json`.
  Earlier fixture failures and their corrections are retained in reports 064601
  and 065206; the final test uses a real game mode for pawn damage and opposing
  collision slabs to establish blocked exits. Final independent architect review
  found no blocking issue in the three source/test files.
- Windows retest used isolated UserDir and checkpoint suffix, normal visible
  Editor game PID 24312, and the same diagnostic boarding command. Native log
  confirms boarding at 13:55:16.528 UTC, grenade damage, death presentation at
  13:55:24.238, and standalone reload at 13:55:26.237. The previous pawn-controller
  input error is absent. A real mouse click after respawn fired (29/90 ammunition).
  Evidence: `Saved/ManualTesting/TransportDeathFix-20260907/Game.log`,
  `01-boarded.png`, `02-damage.png` (post-reload view), and
  `03-post-respawn-fire.png`. The diagnostic bypasses natural boarding; no natural
  crossing or delivery pass is claimed. Alt+F4 closed the owned session cleanly.
- **Remaining quick runtime acceptance:** remote-driver casualty/death presentation
  and possession convergence, plus active-operation death/redeployment. The
  transient tests prove authoritative handoff, and the visible run proves local
  standalone reload/firing; neither proves remote RPC ordering. Existing lighting,
  widget-root warnings, natural corridor, and broader A1/G2/Q5 gates remain open.

- Current Editor target passed, up to date:
  `Saved/Logs/Codex/BuildEditor-20260907-062646.log`.
- First Light ran with isolated `-UserDir=Saved/ManualTesting/Slice-20260907/User`
  (absolute path supplied at launch) and `-BHTestSaveSlotSuffix=ManualSlice20260907`.
  Hidden launch PID 13328 reached gameplay but exposed no targetable window.
  Relaunching the same fixture with normal window visibility as PID 29340 resolved
  capture/control; no engine or project source change was needed.
- Windows Computer Use physically opened/closed the strategic map with M, fired
  with a mouse click (30/90 -> 29/90 ammunition), and reloaded with R (30/89).
  Screenshots `01-map-key.png`, `02-fire.png`, and `03-reload.png` are under
  `Saved/ManualTesting/Slice-20260907`. Black sky and overbright surfaces remain
  visible. The strategic map footer also clips at the right edge in this 1280x720
  capture; this is a recorded presentation finding, not a completed repair.
- A W tap and 30 repeated W taps produced no visible approach. The documented
  Windows API exposes discrete key presses but no sustained key-hold option.
  This observation does not isolate a gameplay movement defect. Natural traversal,
  boarding, crossing, delivery, and multiplayer acceptance remain open.
- A separately identified diagnostic `BHTestBoardFirstLightWatercraft` command
  succeeded and showed the driver HUD with 15 supply for Eastern Logistics Depot.
  `05-boat-inspection.png` records that view. It bypasses approach/boarding and is
  not natural corridor proof. No synthetic delivery command was used.
- AI grenades killed the occupied character. `VisibleGame.log:2013` records
  `DisableInput can only be specified on a Pawn for its Controller` at
  13:33:11.885 UTC. Read-only explorer/architect traced native death handling
  passing the transport controller to the unpossessed character. The ordinary
  two-second standalone respawn timer subsequently reloaded First Light; the log
  error is not established as the cause of that reload. `06-boat-view.png` is
  actually the post-reload startup view and must not be cited as a boat capture.
- Original bounded source handoff: return exact driver possession before death/casualty
  presentation; make emergency transport exit independent of ordinary safe-exit
  failure; preserve same-hit passenger damage across synchronous driver cleanup;
  use pawn-local input toggles and retain grounded active-operation respawn.
  The planned production scope was `BHCharacter.cpp` and `BHFieldTransport.cpp`, plus
  a real-possession regression test. The required writer spawn initially returned
  `agent thread limit reached` after read-only
  handoffs. The authorized coordinator implementation above now supersedes this
  earlier pending-work record.
- Manual run log and detailed evidence: `Saved/ManualTesting/Slice-20260907/VisibleGame.log`
  and `Evidence.md`. Alt+F4 closed the owned visible game cleanly at 13:33:56 UTC;
  both owned game PIDs were verified absent. No unrelated interactive process or
  binary asset was changed. No new full-suite, network, persistence, or Q5 pass
  is claimed from these checks.

## Current Q5 water geometry correction

- Authored finite extents (minimum 100) and effective finite surface height now
  synchronize during construction and post-registration. Actual assigned-mesh bounds
  determine the XY footprint and offset center. The correction preserves .02 Z scale,
  rotation, actor identities, profiles, and authored raw property values.
- The six actual water actors authored 4200/900/120 extents, but previously had volume
  5000/1600/120 and cube visual half-extents 2500/800. They now have volume
  4200/900/120, mesh half-extents 4200/900/1, and mesh scale 84/18/.02.
- Read-only schema-2 inventory completed with no read errors:
  pre-fix `Saved/Reports/FirstLightLogistics-20260906-063557-20a92ab8.json`;
  post-fix `Saved/Reports/FirstLightLogistics-20260906-065922-f3d5a0a2.json`.
  Inventory completion does not establish uniqueness, passability, or raw cargo/fuel/
  hull availability: transport getters clamp values and
  `rawTransportPropertyCoverageComplete=false` remains explicit.
  First Light map bytes were unchanged, SHA256:
  `46CABE0BEA1711C4CA7C7543F22014BE1FF311C36F046D9C9990C058FF22978C`.
- Editor build passed after correcting test `TestNotNull` access with `.Get()`:
  `Saved/Logs/Codex/BuildEditor-20260905-235810.log`.
  Three targeted water tests passed with zero warnings/failures/not-run/in-process:
  `Saved/Logs/Codex/AutomationReport-20260905-235822/index.json`.
- Ordinary Editor game geometry passed after genuine BeginPlay:
  `Saved/Automation/Q5Runtime/20260906-000049-b1f493e1/Summary.json`.
  `geometryVerified=true`: 12 actor samples, 120 values, 14 query events at
  9.612/10.156 seconds after BeginPlay. Numeric geometry is not rendered inspection.
- Fresh package passed, exit 0, wrapper 98.91 seconds:
  `Saved/Logs/Codex/PackageDevelopment-20260906-000733.log`;
  archive `Builds/Alpha-Development-20260906-WaterGeometry/Windows`.
  Inner executable SHA256:
  `CEC16733D7D65AEF38970A8570095CCBC388F8D10142E7C7DB1BCCBD96927A0A`.
  Packaged geometry passed:
  `Saved/Automation/Q5Runtime/20260906-000924-14930a12/Summary.json`;
  12 actor samples, 120 values, 14 query events at .264/.678 seconds after BeginPlay.
  A raw signed-zero comparison was corrected only in the Saved verifier; the earlier
  attempt is retained. No production change was required for that verifier correction.
- Final `Tools/Validate.ps1 -RequireTests -SkipReview` passed: Project Doctor zero
  errors/warnings; up-to-date build .84 seconds:
  `Saved/Logs/Codex/BuildEditor-20260906-001025.log`.
  Full automation passed 141 tests (135 successes/six reviewed prior warning-successes),
  zero failed/not-run/in-process:
  `Saved/Logs/Codex/AutomationReport-20260906-001026/index.json`.
  Scoped review cleared all four source/test/probe files with no supported blocker.
  Execution is released. Delivery is identified by the containing scoped commit;
  this record does not invent a new SHA or assert a push before delivery.
- **Minimum Editor/PIE handoff:** open First Light, select the water volume, frame it
  from above, and compare the visual footprint with the volume outline. Inspect once
  in Simulate, then stop without saving. No new Blueprint connections or asset writes
  are required. Geometry is verified; rendered appearance, crossing, delivery, and
  full Q5 acceptance are not. The G5 Alpha goal remains active.

## Verified bounded A1 Continue restoration

- `LoadProgress` retains its Blueprint boolean request-acceptance signature. Native
  request identity and completion distinguish acceptance from actual `ApplySaveData`.
  Continue prepares and protects the checkpoint before initial host travel; session
  success waits for Applied. Failure returns an actionable menu with its retained reason.
- The save owner rejects all writes while pending or failed. Actual successful apply
  or a successful explicit New Game reset releases protection. Cancellation, deinit,
  and reentrant protection were reviewed. This is not a partial-apply rollback guarantee.
- Editor build passed in 4.76 seconds:
  `Saved/Logs/Codex/BuildEditor-20260905-230025.log`.
  Persistence.Load passed five tests (four successes/one warning-success):
  `Saved/Logs/Codex/AutomationReport-20260905-230039/index.json`.
  Session passed seven (four successes/three warning-successes):
  `Saved/Logs/Codex/AutomationReport-20260905-230110/index.json`.
  Parser checks passed 74/74:
  `Saved/Automation/ContinueRecoveryParser/20260905-224441-7689ba1c/Summary.json`.
- Editor and packaged Continue fixtures each passed 13 ordered phases:
  `Saved/Automation/ContinueRecovery/20260905-230152-57442eef/BH-A1-ContinueRecovery-Editor-20260905-2301-Summary.json` and
  `Saved/Automation/ContinueRecovery/20260905-230730-6537aef7/BH-A1-ContinueRecovery-Packaged-20260905-2307-Summary.json`.
  An intentional duplicate runtime door ID triggered real pre-apply validation
  failure. Actual bound Continue events exercised failure-menu recovery and retry
  in the same process. Health 73, ammo 17/91, Red keycard, UnlockSecurityDoor objective,
  turn 37, supply 63, and consumed-item tracking were restored after negative controls
  of turn 9, supply 11, and zero consumed tracking.
- Full, character, resource, item, and central save writes were blocked while pending
  and failed; Delete during actual mutation was rejected. Primary and backup bytes
  stayed identical before, through failure, and after recovery within each run.
  Coordinator independently checked the actual packaged files. Editor slot SHA256:
  `94644B4D5BBE3658E8B8A6306ABA3218078C9A20D390074C0D268A32576D5B35`;
  packaged slot SHA256:
  `CE430F81422A950F113EDF9F6076D5AE5249CF8CEA3C83E79EEF6457E1F847D8`.
  These are per-run preservation checks, not cross-runtime byte identity.
- Fresh package passed (exit 0; UAT 103.87 seconds, wrapper 104.88 seconds):
  `Saved/Logs/Codex/PackageDevelopment-20260905-230532.log`;
  archive `Builds/Alpha-Development-20260905-ContinueRecovery/Windows`.
  Executable SHA256:
  `4C4FD0C09A8E8D8996495FB5C13B73D76D0982F81A2F66EAD834DF38C1BBF4E6`.
- Packaged SessionRecovery regression passed real same-machine LAN host loss,
  actionable menu with the actual specific reason retained, and same-PID/GameInstance
  direct Join retry with a new connection:
  `Saved/Automation/SessionRecovery/20260905-230755-660138a0/BH-A1-SessionRecovery-Continue-20260905-2307-Summary.json`.
  Focused Editor HostRecovery, TransportPersistence, and ServerTravel passed:
  `Saved/Logs/BH-A1-Continue-HostRecovery-20260905-2309-20260905-230939-Summary.json`.
  Only required scenario flags count as proof; optional default-true fields do not.
- Final `Tools/Validate.ps1 -RequireTests -SkipReview` passed. Project Doctor had
  zero errors/warnings; up-to-date build took 0.87 seconds:
  `Saved/Logs/Codex/BuildEditor-20260905-231112.log`.
  Full automation passed 138 tests (132 successes/six warning-successes), zero
  failed/not-run/in-process:
  `Saved/Logs/Codex/AutomationReport-20260905-231113/index.json`.
  Warnings include scoped failure guards and one reviewed nonblocking rifle-fixture
  cleanup-order warning. Cumulative scoped review is clear; ten source/runner inputs
  remained unchanged through final validation. All native processes stopped;
  execution ownership was released. Delivery is tracked by scoped development-branch
  history; this evidence record does not assert a new commit or push before delivery.
- **Proof limits:** NullRHI and actual bound `UButton` events prove the automated route,
  not physical input or pixels. Consumed tracking is not physical pickup/removal;
  the pre-apply fault is not partial rollback; same-machine LAN is not internet proof.
  Minimum manual check: physically activate ordinary Continue on a real checkpoint
  and inspect restored HUD/state/presentation. Automated failure/retry is already
  proven; error presentation can be reviewed in a controlled fixture when available,
  without requiring user asset corruption. Broader natural two-player play remains open.
  A0 draft scope, Q1 denied map-save approval, dedicated-engine and performance gates,
  and the earlier unexplained First Light reload crash remain open. This update does
  not establish that the earlier crash is unrelated or resolved.

## Remaining Q5 corridor findings

**Historical startup sample.** The [December river test](#the-north-lane-and-the-river)
updates the runtime counts, boat orientation and crossing. The original
map data remains available for comparison. A receiving station is still due.

The inventory is now complete within its recorded schema. Six overlapping water
actors share the same WaterID due to generator name/label mismatch. The real boat's
90-degree pitch persists at normal startup; native movement uses its forward vector
before snapping Z. No authored receiving stations were found; no stations were
observed during the startup samples at 3.199/3.760 seconds after BeginPlay:
`Saved/Automation/Q5Runtime/20260905-234202-1b5594cc/Summary.json`.
That observation does not prove permanent runtime absence. Duplicate actors, boat
orientation, and the eventual receiving facility remain separate content/approval
work. The prior helper's synthetic station and teleport prove transfer integration,
not authored reachability, crossing, or destination supply delta. Do not infer natural
controls or full Q5 acceptance. Q1 map approval, A0 draft scope, remote/physical-input,
dedicated-engine/performance gates, and the earlier unexplained First Light
`EXCEPTION_ILLEGAL_INSTRUCTION` reload crash remain open and unresolved.

## Verified bounded A1 session recovery

- **Implemented source scope:** recover rejected travel and owned asynchronous
  failures through existing API/Error state; reset pending intent and clean the old
  named session before LAN Join retry. Four-file review is clear; inputs are frozen.
- Editor build passed in 28.83 seconds:
  `Saved/Logs/Codex/BuildEditor-20260905-214100.log`.
  Six targeted tests passed (four successes, two warning-successes; zero
  failed/not-run/in-process):
  `Saved/Logs/Codex/AutomationReport-20260905-214147/index.json`.
  These are five new registered tests plus Contract. Warnings are the scoped tests'
  expected travel/network-failure messages, independently checked by the coordinator.
- Actual-AST runner parser checks passed 59/59:
  `Saved/Automation/SessionRecoveryParser/20260905-214529-8b509158/Summary.json`.
  Frozen runner SHA256:
  `EEBCFD615C5FB0A6EE3C7132BC5324CDF5EA7F179C4E38EA47E1CA2475855710`.
- Editor fixture passed; coordinator read the entire summary:
  `Saved/Automation/SessionRecovery/20260905-214812-15bec943/BH-A1-SessionRecovery-Editor-20260905-2147-Summary.json`.
  Same-machine LAN discovery succeeded at port 8791; local reports retain both
  resolved connect strings. No-match Join reached Error with actionable
  buttons; actual `ServerTravel(false)` retained the named session, then the same
  host retried through New Game. Host New Game/LAN Join succeeded before real owned
  host termination caused ConnectionTimeout (about 60 seconds). Client recovered
  to Error/nonpending with retained named session and actionable menu. Its new
  widget showed ACTION FAILED and generic Host/Join instructions, not the original
  specific failure detail. Restarted
  host plus direct Join retry succeeded without hidden Leave.
- Client PID `23220` and GameInstance `54590:4560` persisted across recovery;
  connection identity changed `59211:5934` -> `55617:8883`. Each host had two
  participants/one remote; cleanup-error array was empty.
- The fixture exercised actual enabled, visible, bound `UButton.OnClicked` events,
  not ProcessEvent or physical clicks. Host used configured `L_BrokenHorizon_World`
  and menu `L_MainMenu`; no map asset edit. No new pixels, Continue/save-restoration,
  or internet acceptance is claimed. Save completion remains a separate gate.
- Fresh SessionRecovery package passed (exit 0, 98.73 seconds):
  `Saved/Logs/Codex/PackageDevelopment-20260905-215056.log`;
  archive `Builds/Alpha-Development-20260905-SessionRecovery/Windows`; executable SHA256
  `5BCCD322394F764AF4F8F2C61C9E8DBD5207A9B37AE7C69A7EA1FF39FCF5EBE6`.
  Packaged recovery passed:
  `Saved/Automation/SessionRecovery/20260905-215311-afd8140d/BH-A1-SessionRecovery-Packaged-20260905-2153-Summary.json`.
- **Unresolved regression:** SameProcessReconnect crashed in the retained client
  during the second First Light load:
  `Saved/Logs/Codex/BH-A1-SessionRecovery-Reconnect-20260905-2155-20260905-215522-1501fd76-Summary.json`.
  Crash artifacts: `Saved/Crashes/UECC-Windows-4CFC9FFE4C1A258EE88FD5AF3C9DA6AD_0000`.
  The matching `-RetainedClient.log`, line 1694, records
  `EXCEPTION_ILLEGAL_INSTRUCTION`. This remains an **open intermittent First Light
  reload reliability finding**. No supported cause or hardware attribution exists.
  A passing retry does not resolve the first failure.
- The exact unchanged SameProcessReconnect retry passed all 18 assertions;
  coordinator audited:
  `Saved/Logs/Codex/BH-A1-SessionRecovery-Reconnect-20260905-2155-20260905-220141-2f759b98-Summary.json`.
  Client PID `18252`, GameInstance `54590:4560`, and WarSubsystem `54720:26691`
  were retained; connection changed `57532:24486` -> `61442:27709`, revision
  `4097` -> `2`, and host/client converged. Cleanup-error array was empty.
- Final `Tools/Validate.ps1 -RequireTests -SkipReview` passed; coordinator independently
  read build/test evidence. Up-to-date Editor build completed in 0.89 seconds:
  `Saved/Logs/Codex/BuildEditor-20260905-220251.log`.
  Full automation: 128 successes plus four warning-successes (132 total), zero
  failed/not-run/in-process:
  `Saved/Logs/Codex/AutomationReport-20260905-220252/index.json`.
  No owned engine/build/game processes remain. Final scoped review found no supported
  blocking defect in the unchanged four files. The first failure occurred after eight
  assertions; the unchanged retry passed all 18. The reviewer cannot conclude that
  the crash is unrelated or resolved. The 132-test gate closes bounded recovery
  validation while the intermittent map-reload reliability finding remains open.
- Recovery is Verified within this bounded scope; delivery is tracked by scoped
  commit history on the active development branch. Full A1/G2 and the intermittent
  reload finding remain open. Continue restoration was the next source task at this checkpoint; its later
  bounded evidence is recorded above. Physical-input acceptance remains separate. A successful unchanged retry does not close reload reliability.

Packaged dedicated-server distribution has an external requirement: the architect
verified installed UE 5.8 supports Editor/Game configurations only (`BaseEngine.ini`
3996-4007), and UBT rejects a Server target (1395-1403). It requires an approved
server-capable source/custom engine installation. No Server build was attempted and
no engine metadata workaround was applied. Existing hybrid proof remains valid.
Q1 map approval, unanswered A0 scope, and actual Computer Use acceptance remain open.

## Verified performance runner and measured budget failures

- Script scope is `Scripts/Test-BrokenHorizonPerformance.ps1`; frozen SHA256:
  `F1961CA66E8E46EB27B8544C7250329512003C9EDB876ACA5E204F36AA1D97BC`.
- Actual-AST/real-CSV parser checks passed 45/45, including negative cases:
  `Saved/Automation/PerformanceBaseline/20260905-210053-c62984e1/Summary.json`.
- Same local hardware: i9-14900K / RTX5060Ti, driver 616.64, Windows 11/D3D12.
  Observed settings were stable and identical across all three runs: 1920x1080,
  all quality groups 3, screen percentage 100%, VSync 0, MaxFPS 0. Requested viewport
  and caps matched; quality groups 3 were observed defaults, not explicitly requested.
  First Light traversal used eight steps/two loops. Runs use unique UserDirs and
  owned CSVs; boot capture/180-frame prefix does not establish cache warmth.

| Run | Capture / sample boundary | Frame p95 / p99 | GPU p95 / p99 | Other observations | Budget result |
| --- | --- | --- | --- | --- | --- |
| Editor compatibility | Valid; 1800 numeric frames, 180-frame prefix; diagnostic rows 175/1795 (one eligible excluded); 1619 measured, other exclusions 0 | 9.063 / 9.718 ms | 7.610 / 7.904 ms | Render-thread p95 9.044 ms; peak RAM 3226.3 MB; peak VRAM 3051.6 MB (42.8% runtime budget); no >33 ms frame hitches | Failed three unchanged provisional budgets; overall false, exit 1 |
| Packaged first | Valid; 1800 numeric, 180-prefix, one eligible diagnostic exclusion, 1619 measured | 8.503 / 9.127 ms | 7.766 / 8.176 ms | Render-thread p95 8.481 ms; peak RAM 1699.5 MB; VRAM 3084.1 MB (43.3% runtime budget) | Failed primitives p95 1,009,635 > 1,000,000; overall false, script exit 1 |
| Packaged repeat, same configuration | Valid; 1800 numeric, 180-prefix, one eligible diagnostic exclusion, 1619 measured | 8.530 / 9.192 ms | 7.760 / 8.133 ms | Render-thread p95 8.527 ms; peak RAM 1642.6 MB; VRAM 3097.3 MB (43.5% runtime budget) | Failed primitives p95 1,001,301 > 1,000,000; overall false, script exit 1 |

Editor report (independently read by coordinator):
`Saved/Automation/Performance/20260905-210216-f3bc8f88/BH-A1-Perf-Editor-20260905-2057-Summary.json`.
Capture validity and budget acceptance are separate: primitives p95 1,065,869 exceeds
1,000,000; pending-stream p95 0.062 exceeds 0; pending-stream frames 6.92% exceeds 5%.
Final texture percentage was 100; owned-runtime cleanup completed.

Packaged reports (both independently audited by coordinator):
`Saved/Automation/Performance/20260905-210331-688f86b3/BH-A1-Perf-Packaged-First-20260905-2103-Summary.json`
and
`Saved/Automation/Performance/20260905-210431-11e9298a/BH-A1-Perf-Packaged-Repeat-20260905-2104-Summary.json`.
Both use the FirstLightTopology Windows archive and actual executable SHA256
`CCF9E88A5ED65F7373BAB7D5551F6FFF592560CAB670261AF268F017F5589F45`.
Both have pending-stream p95 0 and pending-frame percentage 4.32% (pass), final
texture percentage 100, no >33 ms frame hitches, and completed owned cleanup.
Their script exit 1 is solely a primitives-budget failure. Native process exit -1
from an owned cleanup stop is distinct from that script result.

Earlier failures are preserved: a prelaunch queryFrames PowerShell-precedence error
(no game launched), and a real footer-parse failure under
`Saved/Automation/Performance/20260905-205554-f0f6817d`. Both were corrected,
tested, and reviewed. Offline recovery of the old CSV is not a full-run pass.

The runner is Verified for bounded measurement; all three overall budget failures
remain recorded. Frozen-hash final review and 45 parser cases, including real CSV,
are clear. Final `Tools/Validate.ps1 -RequireTests -SkipReview` passed (exit 0):
Doctor zero errors/warnings; up-to-date Editor build in 0.96 seconds:
`Saved/Logs/Codex/BuildEditor-20260905-210539.log`.
Automation passed 125 successes plus two warning-successes (127 total), zero
failed/not-run/in-process:
`Saved/Logs/Codex/AutomationReport-20260905-210540/index.json`.
The coordinator independently read all three performance JSONs and final build/test
evidence. Script SHA256 remained unchanged; all sessions terminated, no owned
engine/build processes remain, and execution was released.

No C++/asset or new-package change was made in this slice. No overall performance
acceptance, FPS promise, or comparison with incompatible August runs is claimed.
A1/S07 performance acceptance, A0 scope, Q1 map approval, and actual controls remain open.

Exact measurements used these commands from the repository root:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\Scripts\Test-BrokenHorizonPerformance.ps1 -Rendered -RenderOffscreen -Traversal -CaptureFrames 1800 -WarmupFrames 180 -LogPrefix BH-A1-Perf-Editor-20260905-2057
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\Scripts\Test-BrokenHorizonPerformance.ps1 -Rendered -RenderOffscreen -Traversal -CaptureFrames 1800 -WarmupFrames 180 -LogPrefix BH-A1-Perf-Packaged-First-20260905-2103 -Runtime Packaged -PackageRoot Builds/Alpha-Development-20260905-FirstLightTopology/Windows
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\Scripts\Test-BrokenHorizonPerformance.ps1 -Rendered -RenderOffscreen -Traversal -CaptureFrames 1800 -WarmupFrames 180 -LogPrefix BH-A1-Perf-Packaged-Repeat-20260905-2104 -Runtime Packaged -PackageRoot Builds/Alpha-Development-20260905-FirstLightTopology/Windows
```

## Verified A1 First Light topology coverage

- **Delivered behavior:** direct-loopback First Light objective, loot, ammo, and
  fresh-remote rejoin proof across the preserved Editor default, hybrid Editor
  dedicated server with packaged remotes, and fully packaged listen configuration.
- Four source/tooling files include guarded nonshipping diagnostics in
  `BHWeaponComponent.cpp`; no new gameplay API, RPC, or asset change was introduced.
- Final validation passed: Project Doctor zero errors/warnings, Editor build
  `Saved/Logs/Codex/BuildEditor-20260905-201540.log`, and 127 tests (125 successes,
  two expected-warning successes, zero failed/not-run/in-process):
  `Saved/Logs/Codex/AutomationReport-20260905-201542/index.json`.
- Fresh package passed in 98.86 seconds:
  `Saved/Logs/Codex/PackageDevelopment-20260905-201649.log`;
  archive `Builds/Alpha-Development-20260905-FirstLightTopology/Windows`.
- Positive reports under `Saved/Logs`:
  `BH-A1-FirstLight-Editor-20260905-200942-76e70e9e-Summary.json`,
  `BH-A1-FirstLight-Hybrid-20260905-201943-70c3f786-Summary.json`, and
  `BH-A1-FirstLight-Listen-20260905-202144-6912d1ac-Summary.json`.
  Each records four objectives/two completed players and exact GUID convergence
  after fresh remote rejoin: six spawned minus one consumed equals five remaining.
- Default/hybrid selected remote ID 256 and observed real `OnRep` after the server
  transaction, with synchronous actual HUD-widget text `30 / 180`. Listen selected
  local-authority Host and its actual local HUD; no remote `OnRep` proof is claimed
  for that selected listen observer. The coordinator independently inspected all
  summaries and the raw hybrid owner/OnRep/HUD block.
- Fresh packaged standalone omitted ExpectedPlayers, completed four objectives for
  one player, and exited normally with code 0:
  `Saved/Reports/BH-A1-Packaged-FirstLightTopology-20260905-202304-Summary.json`.
- Eight negative cases passed expected reason/no-route assertions:
  `Saved/Automation/FirstLightTopology/Negatives/20260905-201145-1600c1e1/Summary.json`.
  All cleanup-error arrays are empty; no owned live processes remain and execution
  was released. Final scoped source review is clear.
- **Evidence limits:** NullRHI, same-machine direct-loopback functional/widget state.
  No new rendered pixels, physical input, session-menu/debrief flow, remote internet,
  or packaged dedicated-server executable proof. Optional inventory-transfer and
  weapon-role modes were not rerun. Prior Q2 visual proof remains separate below.
- **Open gates:** unanswered scope question/A0, full A1/G2, actual controls,
  performance, content, and Q1 explicit map approval remain open. A passing bounded
  matrix does not accept proposed support promises.

## Verified Q2 delivery and evidence

- Opt-in live probes demonstrate that the actual four vitals bindings remain grouped
  and the 150% right-edge overflow is fixed. Safe-area settings initialize before
  Slate construction; actual 80% bounds were checked.
- Strategic and field status stack below vitals. Long field context wraps and grows
  its background height; the transport label avoids the vitals block.
- Evidence chain under `Saved/Reports` (each prefix has `-Summary.json`):
  `BH-Q2-LiveVitals-20260905-112720`,
  `BH-Q2-GroupedVitals-20260905-113551`,
  `BH-Q2-LifecycleVitals-20260905-114140`,
  `BH-Q2-Column-20260905-115018`, and
  `BH-Q2-TextFollowup-20260905-115915`.
- The coordinator inspected the full 720p text-followup frame and native 4K
  column/transport crops; no blocking text occlusion was observed in those views.
  The test engineer independently checked widget identity/value/geometry earlier.
- Final scoped review cleared HUD diagnostic removal and the Defense A fixture
  readiness correction in `BHWarGameState.cpp`: phase 4 waits for
  `Snapshot.Phase == AwaitingWave`. The fixture edit is two insertions/one deletion.
- Failed Defense A runs `120841-e48a280b` and `121017-31770f76` are preserved.
  The exact corrected rendered run passed with ten PNG assertions, both owner
  Continue acknowledgements, two checkpoint confirmations, and no cleanup errors:
  `Saved/Logs/Codex/BH-A1-Vitals-DefenseA-20260905-192648-7e37cdce-Summary.json`.
  The coordinator inspected all ten fresh full frames. Native ammo crops of ClientA
  wave 2/securing and ClientB securing confirmed complete STABLE text with right
  padding; apparent clipping in the full-frame display was not present in those
  native pixels. Vitals, state, medical, and debrief are clear for this bounded scope.
- Final `Tools/Validate.ps1 -RequireTests -SkipReview` passed. Project Doctor:
  zero errors/warnings; Editor build:
  `Saved/Logs/Codex/BuildEditor-20260905-192833.log`.
  Automation: 125 successes plus two expected-warning successes, zero
  failed/not-run/in-process (127 total):
  `Saved/Logs/Codex/AutomationReport-20260905-192834/index.json`.
- All seven normal HUD frames passed and were inspected by the coordinator:
  `Saved/Reports/BH-A1-FinalHUD-20260905-120509-Summary.json`.
  This evidence remains valid after the fixture-only readiness adjustment.
- Canonical First Light and navigation/grenade regression passed under log prefix
  `BH-A1-Vitals-FirstLight-20260905-1208`, with zero of twelve navigation fallbacks.
- Fresh Vitals Development package passed (exit 0, 84.05 seconds):
  `Saved/Logs/Codex/PackageDevelopment-20260905-192943.log`;
  archive `Builds/Alpha-Development-20260905-Vitals/Windows`.
- Packaged First Light passed all four objectives:
  `Saved/Reports/BH-A1-Packaged-Vitals-20260905-193217-FirstLight-Summary.json`.
  This NullRHI run proves the packaged route only.
- Packaged HUD at 1280x720, 150% scale, and 100% safe area passed native fixture
  and decoded-PNG assertions:
  `Saved/Reports/BH-A1-Packaged-Vitals-20260905-193217-HUD150-Summary.json`
  and its matching PNG. The coordinator inspected the actual frame and accepted
  bars, strategic, medical, and ammo layout. This is the actual First Light scene
  with synthetic HUD data, not packaged multiplayer or physical-input proof.
- Packaged runs reported no cleanup errors; all owned processes ended.
- Consolidated final visual review records seven normal HUD frames, ten fresh
  multiplayer frames, the packaged 150% HUD frame, native ammo-crop confirmation,
  and evidence limits:
  `Saved/Reports/BH-A1-Vitals-20260905-FinalVisualReview.json`.
  Independent review cleared the apparent ammo concern; no further fix or rerun
  was required.

| Final Q2 gate | Current evidence boundary |
| --- | --- |
| Stable source build and full automation | Passed: Doctor 0/0, build 192833, 127 tests at 192834. |
| Normal HUD matrix | Seven normal frames passed and visually inspected. |
| First Light and Defense A regression | Passed; all ten fresh Defense A frames and selected native ammo crops inspected. |
| Fresh package and packaged acceptance | Vitals package, four-objective route, and inspected 720p HUD150 capture passed. |
| Final scoped review | Passed, including diagnostic removal and fixture readiness delta. |

Q2 is Verified within its prior visual/HUD scope. The current topology evidence
above separately proves bounded packaged listen and hybrid dedicated functionality.
A0/A1/G2 remain open for wider promised configurations, remote/menu/physical-input
acceptance, performance, and quality/content; neither bounded result closes those gates.

## Release boundary and preceding checkpoints

- The alpha target is canonical G5 Alpha / M6: a complete playable limited-region
  resistance campaign, ordered by [Alpha Roadmap](Alpha_Roadmap.md);
  [ModuleImplementationPlan.md](ModuleImplementationPlan.md) retains the detailed backlog.
  G1 Networked FirstLight is an earlier milestone; no release date is implied.
- Foundation `167893e` and same-process reconnect `9b4cd86` were pushed to
  `origin/codex/first-light-acceptance` before this slice.
- Reconnect acceptance retained one client PID/GameInstance/WarSubsystem through
  real LeaveSession -> menu -> host restart -> reconnect; all 18 assertions passed,
  including actual lower revision 4097 -> 2 on a new connection:
  `Saved/Logs/Codex/BH-Alpha-SameProcessReconnect-20260905-072735-cb2a86c5-Summary.json`.
  This was loopback acceptance with a fresh campaign, not crash/save recovery.
- The foundation/reconnect checkpoint passed 125 automation tests and packaged standalone
  First Light. Its package predates the current UI changes; current status is below.

## Prior checkpoint: delivered HUD behavior and evidence

- Medical/load text now has a padded, measured dark Charcoal backdrop. The latest
  correction measures width with active Slate scale so it spans the text at 4K;
  existing text, warning colors, wrapping, and bottom anchoring remain.
- The actual bound ammo text is retained inside a native border with safe anchors
  and immediate shared styling, adding contrast without replacing its binding.
- Final source correction build passed (29 seconds):
  `Saved/Logs/Codex/BuildEditor-20260905-103248.log`.
- The seven-case HUD run at 10:21:21 passed capture/assertion checks and retains
  ammo layout/contrast evidence. Visual review found a small 4K medical-width
  underestimate, corrected in the subsequent scale-aware measurement change.
- Final targeted medical rerenders passed at 720p default and 4K/75% HUD/80% safe area:
  `Saved/Reports/BH-Alpha-Readability-Medical-20260905-103421-Summary.json`.
  The coordinator inspected the full 720p frame and native 1:1 4K medical pixels;
  the full inventory line is inside the backdrop with padding.
- Scoped review cleared all three HUD files, including the final scale-aware
  measurement and Charcoal backdrop adjustment.
- Actual wounded Defense A multiplayer rerun passed (exit 0), with ten PNG
  assertions, both independent Continue acknowledgements, and no cleanup errors:
  `Saved/Logs/Codex/BH-Alpha-Readability-Medical-DefenseA-20260905-103702-1cc005a6-Summary.json`.
  The coordinator inspected the fresh ClientB/securing full frame: all seven real
  wounded lines fit the dark panel, red warnings remain intact, and ammo/tactical
  labels are clear. This does not claim visual inspection of all ten fresh frames.
- Consolidated visual review records seven matrix frames, final 720p/native 4K
  medical checks, selected multiplayer images, and remaining observations:
  `Saved/Reports/BH-Alpha-Readability-20260905-VisualReview.json`.
- Final `Tools/Validate.ps1 -RequireTests -SkipReview` passed (exit 0):
  Project Doctor reported zero errors/warnings and the up-to-date Editor build
  succeeded: `Saved/Logs/Codex/BuildEditor-20260905-103900.log`.
  Automation passed 127 tests (125 successes, 2 expected-warning successes), with
  zero failed/not-run/in-process:
  `Saved/Logs/Codex/AutomationReport-20260905-103902/index.json`.
- Fresh Development package passed (exit 0, 103.59 seconds):
  `Saved/Logs/Codex/PackageDevelopment-20260905-104035.log`.
  Archive: `Builds/Alpha-Development-20260905-Readability/Windows`;
  launcher `BrokenHorizon.exe`, runtime `BrokenHorizon/Binaries/Win64/BrokenHorizon.exe`.
- Packaged canonical First Light passed all four objectives with isolated saves:
  `Saved/Reports/BH-Alpha-Packaged-Readability-20260905-104326-FirstLight-Summary.json`.
  This NullRHI run proves the packaged route only.
- Packaged 1280x720 HUD capture passed native fixture and decoded-PNG assertions:
  `Saved/Reports/BH-Alpha-Packaged-Readability-20260905-104508-HUD720-Summary.json`
  and its matching PNG. The coordinator inspected the fresh full frame and accepted
  medical/ammo backing and layout. The scene is actual First Light with synthetic
  HUD data; this does not prove packaged multiplayer or physical input.
- The initial 10:43:26 HUD probe falsely failed because it required an optional
  engine trace. That failure was retained; only the local Saved probe was corrected,
  and the fresh 10:45:08 run passed. All owned processes closed cleanly.
- `Content/Python/repair_first_light_lighting.py` was prepared and reviewed, but
  automatic approval review denied the map-save launch. Specific user approval is
  pending; the script has not been executed or committed and
  `Content/BrokenHorizon/Maps/L_FirstLight_Graybox.umap` is unchanged.
- At this prior checkpoint, authored health/stamina bars extended past the right
  edge at 150% HUD scale. The verified Q2 correction above resolves that recorded
  defect. Black sky/overbright world remains the separate Q1 lighting issue.

## Preceding checkpoint: Defense A (`7de8bf3`)

The following behavior and evidence describe the preceding committed checkpoint,
not validation of the later HUD readability or active A1/Q2 layout changes.

- Real two-client Defense A deployment runs authored first-wave activation,
  natural inter-wave delay, runtime second-wave spawning, physical securing,
  completion, actual HUD/debrief presentation, then Continue back to the War Map.
- Tactical objective text no longer overlaps generic objectives or health readouts;
  stale keyed strategic briefings are selectively cancelled at transitions.
- Tactical text stays fixed at the upper left while bearing chevrons remain
  separate. The observed wounded medical/load block fits above the bottom edge.
- Debrief body is bounded and readable with a separate Continue footer.
  Notification presentation is suppressed during debrief; unrelated queued alerts
  remain available to resume afterward.
- Activation notice describes the dynamic expected total waves (two in this fixture)
  rather than aging wave-one state. Continue exercises the widget delegate, save boundary, owner acknowledgement,
  and War Map transition. Physical input and scroll interaction remain untested.

## Verified preceding Defense A evidence

- Defense A source build passed (38.68 seconds):
  `Saved/Logs/Codex/BuildEditor-20260905-092709.log`.
- Focused notification coverage passed 3 tests, zero warnings/failures:
  `Saved/Logs/Codex/AutomationReport-20260905-091633/index.json`.
  Two new deterministic queue lifecycle tests cover this change.
- Final source/UI/fixture/script review, including the final two-file adjustment,
  found no supported blocking issue.
- Final rendered two-client lifecycle plus Continue passed:
  `Saved/Logs/Codex/BH-Alpha-DefenseA-Multiplayer-20260905-092832-e9e3e40a-Summary.json`.
  Actual HUD/debrief markers and both owner Continue acknowledgements passed;
  terminal waypoints hide on both clients. The fixture deliberately skips reload.
- The coordinator inspected all ten actual 1280x720 captures (five phases/client).
  Tactical text/chevrons clear health at both bearings, the observed medical/load
  block fits, stale overlays clear, and both debrief bodies/footers are readable:
  `Saved/Logs/Codex/BH-Alpha-DefenseA-Multiplayer-20260905-092832-e9e3e40a-VisualReview.json`.
  PNGs: `Saved/Automation/DefenseAMultiplayer/20260905-092832-e9e3e40a`.
- Separate standalone Defense A save/reload regression passed: reload retained
  five living guards/one casualty, second wave spawned two, terminal casualties eight:
  `Saved/Logs/BH-Alpha-DefenseA-UI-Standalone-20260905-0920-DefenseAGarrison.log`.
- Canonical First Light and navigation/grenade regression passed; this proves
  normal objective behavior, not its rendered appearance:
  `Saved/Logs/BH-Alpha-DefenseA-UI-FirstLight-20260905-0921-FirstLight.log` and
  `Saved/Logs/BH-Alpha-DefenseA-UI-FirstLight-20260905-0921-FirstLight-NavigationGrenade.log`.
- Final `Tools/Validate.ps1 -RequireTests -SkipReview` passed: 127 tests
  (125 successes, 2 expected-warning successes), zero failed/not-run/in-process:
  `Saved/Logs/Codex/AutomationReport-20260905-093207/index.json`.
  Project Doctor: zero errors/warnings; final build current:
  `Saved/Logs/Codex/BuildEditor-20260905-093205.log`.
- Fresh Development package passed (exit 0, 171.01 seconds):
  `Saved/Logs/Codex/PackageDevelopment-20260905-093342.log`.
  Archive: `Builds/Alpha-Development-20260905-DefenseA/Windows`;
  launcher `BrokenHorizon.exe`, runtime `BrokenHorizon/Binaries/Win64/BrokenHorizon.exe`.
- Packaged canonical First Light standalone smoke passed (exit 0): four objectives,
  one player completed, no failure markers or cleanup errors, reconnect/Defense A
  multiplayer helpers inactive, isolated UserDir and unique saves verified:
  `Saved/Logs/BH-Alpha-Packaged-FirstLight-DefenseA-20260905-093756-Summary.json`.
  NullRHI proves packaged startup/route only, not packaged rendering or multiplayer.

## Remaining full-alpha gates

| Gate | Evidence boundary and remaining work |
| --- | --- |
| Code/unit | Latest water correction: Editor build, scoped review, three targeted water tests, and final 141-test suite pass. Earlier HUD/Q2 127-test and bounded package results remain historical evidence. |
| Live network | Two-client tactical lifecycle/Continue passes under controlled fixture damage/positioning and natural director clocks. Remote networking, campaign crash/save recovery, and soak remain. |
| Rendered/player | Prior targeted medical rerenders and wounded runtime rerun pass; selected fresh multiplayer images inspected. Prior Defense A inspected ten 1280x720 frames. Actual Enter/M Continue, scrolling, combat feel, localization, and broader safe-area coverage remain. |
| Presentation/performance | HUD contrast correction built and targeted static visuals inspected. Black sky/overbright world remains; Q2 150% vitals correction is verified for the recorded cases. Lighting map-save launch was denied by automatic approval review. Earlier local two-client VRAM warnings do not constitute performance acceptance. |
| Campaign/content | Complete campaign and authored-content gates remain; this tactical acceptance slice is not full alpha. |
| Package | Latest WaterGeometry package passes ordinary numeric startup geometry only. Prior FirstLightTopology retains its scoped standalone and loopback proof (fully packaged listen and hybrid Editor dedicated with packaged clients); the water geometry check does not refresh that evidence. Wider packaged, remote, menu, physical-input, and dedicated-distribution acceptance remain open. |

## Current water geometry delivery files

- `Content/Python/inspect_first_light_logistics.py`
- `Source/BrokenHorizon/Private/BHWaterSurface.cpp`
- `Source/BrokenHorizon/Public/BHWaterSurface.h`
- `Source/BrokenHorizon/Private/Tests/BHWaterSurfaceAutomationTests.cpp`
- `Docs/Production/Alpha_Progress.md`
- `Docs/Production/Alpha_Roadmap.md`
- `Docs/Production/Alpha_Manifest.md`

## Prior Continue delivery files

- `Source/BrokenHorizon/Private/BHSaveSubsystem.cpp`
- `Source/BrokenHorizon/Public/BHSaveSubsystem.h`
- `Source/BrokenHorizon/Private/BHSessionSubsystem.cpp`
- `Source/BrokenHorizon/Public/BHSessionSubsystem.h`
- `Source/BrokenHorizon/Private/BHMainMenuWidget.cpp`
- `Source/BrokenHorizon/Private/BHContinueRecoveryTest.cpp`
- `Scripts/Test-BrokenHorizonContinueRecovery.ps1`
- `Source/BrokenHorizon/Private/Tests/BHSessionAutomationTests.cpp`
- `Source/BrokenHorizon/Private/Tests/BHSaveLoadAutomationTests.cpp`
- `Source/BrokenHorizon/Private/Tests/BHSaveLoadTestObserver.h`
- `Docs/Production/Alpha_Progress.md`
- `Docs/Production/Alpha_Roadmap.md`
- `Docs/Production/Alpha_Manifest.md`

## Prior session-recovery delivery files

- `Source/BrokenHorizon/Private/BHSessionSubsystem.cpp`
- `Source/BrokenHorizon/Public/BHSessionSubsystem.h`
- `Source/BrokenHorizon/Private/Tests/BHSessionAutomationTests.cpp`
- `Scripts/Test-BrokenHorizonSessionRecovery.ps1`
- `Docs/Production/Alpha_Progress.md`
- `Docs/Production/Alpha_Roadmap.md`
- `Docs/Production/Alpha_Manifest.md`

## Prior performance delivery files

- `Scripts/Test-BrokenHorizonPerformance.ps1`
- `Docs/Production/Alpha_Progress.md`
- `Docs/Production/Alpha_Roadmap.md`
- `Docs/Production/Alpha_Manifest.md`

## Prior topology delivery files

- `Scripts/Test-BrokenHorizonFirstLightMultiplayer.ps1`
- `Source/BrokenHorizon/Private/BHWarGameState.cpp`
- `Source/BrokenHorizon/Public/BHWarGameState.h`
- `Source/BrokenHorizon/Private/BHWeaponComponent.cpp`
- `Docs/Production/Alpha_Progress.md`
- `Docs/Production/Alpha_Roadmap.md`
- `Docs/Production/Alpha_Manifest.md`

## Prior Q2 delivery files

- `Source/BrokenHorizon/Private/BHCombatStatusWidget.cpp`
- `Source/BrokenHorizon/Public/BHCombatStatusWidget.h`
- `Source/BrokenHorizon/Private/BHWarGameState.cpp`
- `Docs/Production/Alpha_Progress.md`
- `Docs/Production/Alpha_Roadmap.md`

## Prior HUD checkpoint files

- `Source/BrokenHorizon/Private/BHCombatStatusWidget.cpp`
- `Source/BrokenHorizon/Private/BHAmmoHUDWidget.cpp`
- `Source/BrokenHorizon/Public/BHAmmoHUDWidget.h`
- `Docs/Production/Alpha_Progress.md`

The prepared lighting repair script is outside the completed HUD delivery until
its map-authoring approval and execution evidence are resolved.

## Reproduction and continuation

Use `powershell.exe -NoProfile -ExecutionPolicy Bypass -File` from the project root:

- `Tools/BuildEditor.ps1`
- `Scripts/Test-BrokenHorizonFirstLightMultiplayer.ps1` (preserved Editor default)
- `Scripts/Test-BrokenHorizonFirstLightMultiplayer.ps1 -Runtime Packaged -Topology Dedicated -PackageRoot Builds/Alpha-Development-20260905-FirstLightTopology/Windows` (hybrid Editor dedicated host)
- `Scripts/Test-BrokenHorizonFirstLightMultiplayer.ps1 -Runtime Packaged -Topology Listen -PackageRoot Builds/Alpha-Development-20260905-FirstLightTopology/Windows` (fully packaged listen)
- `Scripts/Test-BrokenHorizonRenderedUI.ps1` (use the scoped HUD case filter)
- `Scripts/Validate-BrokenHorizon.ps1 -DefenseAGarrison`
- `Scripts/Test-BrokenHorizonDefenseAMultiplayer.ps1 -Rendered`
- `Tools/Validate.ps1 -RequireTests -SkipReview`

Read this record and relevant ownership docs, inspect the current diff and named
reports, then select one playable slice. Keep one writer per bounded file set,
preserve unrelated work, and follow standing automatic commit/push delivery after
validation. Keep code, network, rendered, content, and package evidence distinct.
