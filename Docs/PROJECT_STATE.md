# Broken Horizon - Project State

This file records verified present-tense repository facts. It is updated from
the actual checkout, not from the historical bootstrap assumptions.

## First Light reload feedback and 0.0.3 candidate on 2027-01-01

**Verified in UE 5.9 on Windows.** The ammo panel shows the live
reload decision, control and count. A hit moves the interruption
notice there too. [Two PIE pairs](Production/FirstLight_003.md)
kept the sight and lock prompt clear. No Blueprint edits are required.

`Tools/BuildEditor.ps1` and `Tools/Validate.ps1 -RequireTests` passed.
`AutomationReport-20261231-184732` and the isolated
`AutomationReport-20261231-185138` each had 201 clean passes, six
warning-only passes, no failures and no skips. The isolated build
uses the staged gameplay code without the pending Safehouse edits.

`Tools/PackageDevelopment.ps1` built a Win64 playtest. The existing
launcher installed the candidate from a locally supplied ZIP and
upgraded a separate 0.0.2 test installation. The packaged listen pair
completed the rescue, defense and return on turn two. Large defense
messages can overlap the ammo panel. The first 1080p traversal missed
the existing 16.67 ms frame target. Keep the candidate private for
further checks. The launcher still serves 0.0.2.

## First Light audio and burst prediction on 2026-12-31

**Verified in UE 5.9 PIE.** The local level reopened with 756 actors
and 13 sound references on `FL_PlayerStart`. The [Fab register](Production/FirstLight_Fab.md#fit-the-sound-cues)
now includes 47 visual sources and two sound packs. The base map and
module retain a path without these private downloads.

A firing guest could lose the last cue when the updated magazine
reached `UBHWeaponComponent` before the corresponding local timer.
With the correction, [eight 30-round holds](Production/FirstLight_Sound.md)
produced 240 shots per view across listen and dedicated PIE. None of
441 sampled ammo changes increased the display during the hold. These
checks include 75 and 125 ms per direction. Testing with two people
on separate PCs remains open.

`Tools/BuildEditor.ps1` and `Tools/Validate.ps1 -RequireTests` passed.
`AutomationReport-20261231-110412` recorded 200 clean passes, six
warning-only passes and no skipped or failed tests.
The isolated build matched 1,939 staged inputs. `AutomationReport-20261231-111159`
also passed all 206 checks. In a separate listen PIE run, two players
on the original 125-actor level fired and reloaded without either
private sound pack. Both finished at 30 loaded and 89 in reserve.

## Two-player preview size on 2026-12-31

**Verified in UE 5.9 PIE.** The video preferences in
`UBHUserSettingsSubsystem::ApplyVideoSettings` now preserve editor
window sizes. A 1280 × 720 host alongside a 1280 × 720 client ran at
24.74 fps at Rally on this PC. The previous fullscreen override had
enlarged the host to 3434 × 1402 and produced 1.87 fps. Applying window
and quality options preserved both sizes. The non-editor path is unchanged.

[Ten profiles](Production/FirstLight_Preview.md) cover 3,846 editor
frames including a crossing under fire. No measured overrun remained
in the smaller pairs. Pacing and two-PC testing remain open.
`Tools/BuildEditor.ps1` and `Tools/Validate.ps1 -RequireTests` passed.
`AutomationReport-20261231-102152` recorded 198 clean results,
six warning-only passes and no skipped or failed tests.
The isolated editor build matched 1,934 staged inputs.
`AutomationReport-20261231-103350` recorded the same 204 passes.

## First Light contact warnings on 2026-12-31

**Verified in UE 5.9 PIE.** The armor warning used to sit under the
boarding prompt at 150% scale. A separate row below the vitals now
carries its range and bearing. A grenade adds a countdown above it.
[Two player views](Production/Alpha_Progress.md#reading-the-landing)
show both rows with the boarding prompt and weapon panel. One machine
ran each pair. The ultrawide run also showed a video memory warning.

`Tools/BuildEditor.ps1`, `Tools/Validate.ps1 -RequireTests` and
`validate_ui_polish.main()` passed. `AutomationReport-20261231-100440`
recorded 198 clean passes, six with warnings and no failures.
The isolated build matched all 1,933 staged inputs with the original
tracked level. `AutomationReport-20261231-101345` recorded the same
204 passes with no tests skipped.

## First Light patrol and rescue on 2026-12-31

**Verified in UE 5.9 on one PC.** The saved local level reopened with
756 actors and [47 free Fab sources](Production/FirstLight_Fab.md#fit-the-patrol).
The original threat now appears as a parked armored vehicle in Play.
`ABHArmoredThreat` turns the roof gun toward the selected player or
occupied launch. Smoke breaks contact. The vehicle stops firing and the
gun drops on destruction. Its seven blocking parts remain. Infantry and
armor use `BHPlayerResolver::CanBeTargeted` to skip downed players.

[Scripted two-player runs](Production/Alpha_Progress.md#under-fire-at-rally)
covered both PIE hosting modes. In the dedicated run one smoke grenade,
one dressing and one medkit brought a partner back at 35 HP. The patrol
could see the player again once the cloud cleared. In the listen run the
warning followed the driver. All five checked lanes remained open.

`Tools/BuildEditor.ps1` and `Tools/Validate.ps1 -RequireTests` passed.
`AutomationReport-20261231-094957` recorded 196 clean, six warning-only
and no failures across 202 tests. Check the large HUD at 720p, get
two human perspectives and profile the run before accepting G2.
The isolated project matched 1,931 staged inputs. Its report
`AutomationReport-20261231-095627` recorded the same totals. A listen
pair on the original 125-actor level passed the seven blockers, five
sight probes and five crossing checks with no Fab assets. The original
map and the two existing test saves retained their hashes.

## North approach and river crossing on 2026-12-31

**Verified in UE 5.9 on one PC.** First Light reopened with 125 original
actors and 631 additions. The [local dressing](Production/FirstLight_Fab.md#fit-the-riverbank)
uses 45 Fab listings. The original map still has its serialized duplicates.
At runtime there is one water volume beyond Rally, one shared 30-round
cache and an upright launch moored at the west bank. A clean source
checkout uses fallback shapes for the licensed models.

[Two scripted crews](Production/Alpha_Progress.md#the-north-lane-and-the-river)
tested the cache, driver, banks and cargo with both PIE hosting modes.
The driver now follows server movement on a remote client. The seated
character stays in the hull until a safe exit. The boat is optional.
An authored receiver, a saved transfer and a live two-person run still
need proof.

`Tools/BuildEditor.ps1` and `Tools/Validate.ps1 -RequireTests` passed.
`AutomationReport-20261231-090457` recorded 194 clean, six warning-only
and no failures across 200 tests. These include the two landing tests
and `BrokenHorizon.Multiplayer.FieldTransport.DriverMovement`.
The staged source compiled with the original map and no Fab imports.
`AutomationReport-20261231-091553` in the isolated project recorded the
same totals. A listen host and guest saw one cache, one water volume,
an upright launch with 15 supplies and the corrected store prompts.
The original map and the two pre-existing test saves kept their hashes.

## Comms, stores and cache on 2026-12-31

**Verified in UE 5.9.** The [local level](Production/FirstLight_Fab.md#the-stores-at-comms)
reopened with 125 original actors and 583 additions. Fourteen cover
actors have fitted skins. Each player sees a helmet, an armor plate,
ammunition, medicine and a radio at the card cache. The
[paired checks](Production/Alpha_Progress.md#restocking-at-comms)
passed with a listen host and a dedicated PIE server. These were scripted
tests on one PC.

`Tools/BuildEditor.ps1` and `Tools/Validate.ps1 -RequireTests` passed.
`AutomationReport-20261231-080647` recorded 191 clean, six warning-only
and zero failures. The new regression test reproduces stale helmet and
medical settings with the original Blueprint classes. No Fab assets or
dressed level are required by that test. The isolated editor build of
the staged source returned the same totals in `AutomationReport-20261231-081253`.
In two listen windows the original graybox retained its simple meshes and
showed **Replace Helmet** and **Restock Medical Supplies** on both peers.

The [river check](#north-approach-and-river-crossing-on-2026-12-31)
above addresses the misplaced launch and the coincident pickups.

## Report controls and guest requests on 2026-12-31

**Verified in UE 5.9.** The [report and Command](ARCHITECTURE.md#from-the-report-to-command)
use each player's bindings. Repeating a button cannot confirm a warning.
On a listen server, a guest can request Defend Korona after the host
finishes the report. The [guest sees a reason to wait](Production/FirstLight/69-Wait-For-Report.png)
if they try early. No supply moves until a fresh request succeeds.

The [local replay](Production/Alpha_Progress.md#choosing-the-next-order)
includes 60 frames per player at 150% HUD scale, one shared order and
two different kits. `Tools/Validate.ps1 -RequireTests` passed in
`AutomationReport-20261231-071427` with 190 clean tests, six warning-only
and no failures. An isolated editor build of the staged source with the
original map produced the same totals in `AutomationReport-20261231-072106`.
Physical controllers and a separate PC remain untested.

## Cover at Admin, Security and Rally on 2026-12-31

**Verified on the local UE 5.9 level.** The [cover pass](Production/FirstLight_Fab.md#solid-cover)
keeps all 644 actors. It enables collision on 21 ground props and makes ten
elevated pieces respond to visibility traces. Keep the level together with
its local assets on all machines. The public branch retains the original map.

The route validator passed. [Rifle impacts and movement](Production/Alpha_Progress.md#checking-the-drums-outside-admin)
agreed on the reopened map with a listen pair and two editor-server clients.
The dedicated pair also completed a revive and returned from opposite lanes.
`Tools/Validate.ps1 -RequireTests` passed with 188 clean tests, six with
warnings and no failures in `AutomationReport-20261231-064721`.
[Check real devices](EDITOR_HANDOFF.md#check-the-drums-outside-admin) on separate
PCs. Repeat the [report and Command checks](EDITOR_HANDOFF.md#read-the-report-and-choose-an-order)
with both players present.

## Rifle handling on 2026-12-31

**Verified in UE 5.9 PIE.** Firing during a tactical reload returns to
aim only if aim is still requested. Command, pause and a direct hit
stop the reload. Both players see the magazine reset and the shorter
emergency reload. [Test sequence and counts](Production/Alpha_Progress.md#rifle-handling-under-interruption).

`Tools/BuildEditor.ps1`, `Tools/Validate.ps1 -RequireTests` and the
weapon ballistics validator passed. `AutomationReport-20261231-062512`
recorded 188 clean tests and six with warnings. A second build used the
isolated branch files and original level. `Tools/RunTests.ps1` matched
the count in `AutomationReport-20261231-063239`. Human timing, grip and
sound remain open. Next compare cover with movement and impacts.

## Orders at the shelter on 2026-12-31

**Verified in UE 5.9 PIE.** The [shelter prompt](Production/FirstLight/64-Shelter-Orders.png)
uses the local Command binding. It hides outside staging and during pause
or Command. Returning support is shared while each player's ammunition
is personal. Compare [both views](Production/Alpha_Progress.md#orders-at-the-shelter)
from the same defended checkpoint.

`Tools/BuildEditor.ps1` and `Tools/Validate.ps1 -RequireTests` passed.
`AutomationReport-20261231-061048` recorded 185 clean tests, six with
warnings and no failures. The UI and strategic map validators passed in
the editor. The isolated branch build and `Tools/RunTests.ps1` matched
those totals in `AutomationReport-20261231-061627`. On its separate
turn-two save the host and guest saw two fighters and 144 rounds,
matching the field report. The main save returned 138. The next check
is interruption during a reload. Real controllers and a pair on two
computers remain open.

## Host and resume First Light on 2026-12-31

**Verified in UE 5.9 PIE.** Start from [Host First Light](EDITOR_HANDOFF.md#host-first-light).
The pair has a separate save and backup. Solo and world profiles survived
a failed search, a full lobby, a return to the title and another host.
The LAN checks used separate windows on this computer.

A separate checkout of the staged game files with the original tracked
level exposed a [post-defense resume fault](Production/Alpha_Progress.md#replaying-the-same-defense-checkpoint).
After the fix, a fresh join left both fighters between orders with
Security unlocked and all three opening guards gone. The isolated UE
5.9 build and `Tools/RunTests.ps1` passed in report
`AutomationReport-20261231-054804` with 184 clean tests and six warnings.

A [scripted pair](Production/Alpha_Progress.md) lost a fighter, revived the
other, captured Korona, restarted its paid defense and brought both support
fighters home. Both reports matched. A full editor restart recovered
[turn two and 191 merit](Production/FirstLight/63-Defended-Korona.png).
The host retained 19 loaded rounds and an empty reserve. The new guest
received 30 and 90. Both saw Defend Korona Crossroads again.

`Tools/BuildEditor.ps1` and `Tools/Validate.ps1 -RequireTests` passed.
`AutomationReport-20261231-051230` recorded 184 clean tests, six with
warnings and no failures. Local travel logged online session membership
warnings. The cold resume logged no console errors. A second machine,
real controls, a timed pair and packaged play remain open.

## Returning after a lost host on 2026-12-31

**Verified in UE 5.9 PIE.** A guest who loses the host gets a
[connection notice](Production/FirstLight/59-Host-Loss.png), the name of
the retry button and the fresh kit policy. Join Campaign receives focus.
Choosing Return to Menu leaves that notice hidden. Two dedicated clients
reconnected twice by direct address. The listen test kept the host ready
and reported the loss to the guest. See the [procedure](EDITOR_HANDOFF.md#lose-and-rejoin-a-host).

`Tools/BuildEditor.ps1` and `Tools/Validate.ps1 -RequireTests` passed.
`AutomationReport-20261231-044306` recorded 183 clean tests, six with
warnings and zero failures. A separate menu route into the two-player
campaign is next. LAN discovery on two machines remains unverified.

## A readable field kit on 2026-12-31

**Verified in UE 5.9 PIE.** `UBHCombatStatusWidget` scales the lower-left
kit with the user's HUD. The injury line shows the dressing action when
one is available. An empty kit asks the player to find a pouch. The
[720p checks](Production/Alpha_Progress.md#using-the-kit-under-pressure-on-2026-12-31)
include high contrast, reduced motion and a narrow safe area. Controller
labels were selected in settings. Physical device checks remain open.

In a dedicated pair, a full rifle reserve left the tin for the other
player. A fixed store showed the local key and gave 30 rounds. The
[editor check](EDITOR_HANDOFF.md#compare-kit-and-action-labels) compares
the same action in two worlds. No gameplay costs or save fields changed.

`Tools/BuildEditor.ps1` and `Tools/Validate.ps1 -RequireTests` passed.
`AutomationReport-20261231-042537` recorded 182 clean, six with warnings
and zero failures. Next, make host loss and the return path clear on the title screen.

A returning guest used to see a spent cache and a stale action.
`ABHSupplyBase::IsNetRelevantFor` now lets the late connection receive
the store's spent state. Both local hosting modes preserved the first player's kit,
the objective and the spent cache. The new connection got a starting kit.

## Recovering supplies at Comms on 2026-12-31

**Verified in UE 5.9.** At First Light, look down at a fallen soldier's
ammunition tin or medical pouch. The prompt shows the local key and
whether to hold it. Aiming hides the supply prompt. Both local network
modes awarded a contested tin once and applied medical supplies to the
guest alone. A [connected restart](Production/Alpha_Progress.md#recovering-a-limited-kit-at-comms-on-2026-12-31)
kept each kit and left the opening drops behind.

The local map uses two more Quixel scans. All [32 Fab listings](Production/FirstLight_Fab.md)
showed free Standard tiers and a negative AI generation declaration.
The editor reopened the map with 644 matching actors. Only the level's
two equipment references changed. A checkout without the scans retains
usable substitutes. The license records, binaries and dressed map stay local.

`Tools/BuildEditor.ps1` and `Tools/Validate.ps1 -RequireTests` passed.
`AutomationReport-20261231-034938` recorded 181 clean, six with warnings
and zero failures. The next pass above covers HUD scale and fixed
stores. Repeat with two human players.

## Reinforcements and a connected return on 2026-12-31

**Verified in the dressed UE 5.9 level.** Both screens showed distinct
friendly and hostile equipment in the first counterattack wave in both
PIE network modes. `UBHSquadmateAppearanceComponent` reuses level references.
The dedicated server retained the original bodies. The [visual check](EDITOR_HANDOFF.md#inspect-the-counterattack-in-play-mode)
uses `Content/Python/validate_first_light_uniforms.py`.

A scripted listen pair played from spawn through the paid restart, both
waves, a field replacement and the return. Both saw 175 merit, turn three
and no active order on the [same campaign map](Production/Alpha_Progress.md).
North Pass fell during the defense. Timing and identification by two human
players remain open. The supply check above covers the next pass.

`Tools/BuildEditor.ps1` and `Tools/Validate.ps1 -RequireTests` passed.
`AutomationReport-20261231-030954` recorded 180 clean, six with warnings
and zero failures. Neither test required packaging or a map change.

## Player and support counts on 2026-12-31

**Verified in UE 5.9 PIE.** A successful shelter return now distinguishes
the players who reached staging from support survivors and losses.
Both clients showed 2/2 players and zero support home with two lost.
The report followed each client's HUD scale when it changed on screen.
[Captures and inputs](Production/Alpha_Progress.md) include the footer,
scroll limits and separate Continue actions at 1280 × 720.

`Tools/BuildEditor.ps1` and `Tools/Validate.ps1 -RequireTests` passed
with 180 clean and six warning results in `AutomationReport-20261231-025917`.
`BHCharacter.cpp` formats the director's counts. `BHUIStyle.cpp` refreshes
the open `UBHMissionCompleteWidget` on accessibility changes.
Saved reports keep their original wording.

## Connected Korona checkpoints on 2026-12-31

**Verified in local UE 5.9 PIE.** Both a listen host with one guest
and a dedicated server with two clients kept distinct kits, positions,
input and a single paid order across ten consecutive seamless restarts
per session. The dedicated pair finished the return on turn two. With
seamless travel disabled, both dedicated clients reconnected on port
17777 with starting stock. The longer return ended on turn three.
[Run details](Production/Alpha_Progress.md) separate the controlled
setup, defense, travel settings and human checks still open.

`BHGameMode.cpp` waits for the client's world acknowledgement.
`Private/BHSaveSubsystem.cpp` matches personal kits by connection
and keeps the server port. `BHCharacter.cpp` prevents a second
defense director starting at the shelter. No save format change.

`Tools/BuildEditor.ps1` and `Tools/Validate.ps1 -RequireTests` passed.
`AutomationReport-20261231-022934` contains 180 clean and six warning
results. Next, make the silhouettes of arriving allies and attackers
readable under the same conditions and repeat the paired route.

## First Light walking limits on 2026-12-31

**Verified in UE 5.9.** The main yard now stops pawns at all four edges
on the server and clients. During the previous listen-host counterattack,
a wounded soldier ran off the south side and kept the first wave open
while falling. The new transient shapes leave the outside lanes open and
ignore camera, weapon and ferry channels. No level asset changed.

`Tools/BuildEditor.ps1` and `Tools/Validate.ps1 -RequireTests` passed
with 179 clean and six warning results in `AutomationReport-20261231-021734`.
All 12 real capsule sweeps stopped inside the floor. Three PIE worlds
had exactly four edges before and after travel. Both cover paths passed.

[Restart observations](Production/Alpha_Progress.md) distinguish this
movement repair from a dedicated load that reset both kits and spawned
enemies beyond the west edge. The connected restart fix above covers both.

## Rally, death and medical treatment on 2026-12-31

**Verified in controlled UE 5.9 PIE on a dedicated server.** A player
in Rally now waits for an incapacitated teammate to get up or be
replaced. A dressing alone keeps the wait active. An empty Rally zone
does not finish the mission. Both clients received the same report,
one defense order costing 10 supply and control of their characters.
The replacement moved and treated a wound from 42 to 87 HP. This spent
one of two kits and produced one authoritative treatment checkpoint.

`Tools/BuildEditor.ps1` and `Tools/Validate.ps1 -RequireTests` passed.
Report `AutomationReport-20261231-015831` recorded 178 passes and six
passes with warnings. [Test conditions and images](Production/Alpha_Progress.md)
include both occupied and vacated Rally cases.

**Separate failure in task 04.** At 10:03 UTC, restarting that defense
checkpoint returned true, then timed out waiting for a player. The PIE
clients kept trying port 17777. The server had unloaded its driver and
showed zero characters. The retest above covers both staying connected
and reconnecting to the original port.

## Comms cover and a turn-two return on 2026-12-31

**Verified on a fresh UE 5.9 editor server with two rendered clients.**
The two static cover blocks stopped characters but were missing from
Recast. `ABHWarGameState::BeginPlay` now includes solid First Light
geometry in navigation on authority. `repair_first_light_navigation.py`
keeps both blocks enabled in future rebuilds. No map rewrite was needed.

The [live test](Production/Alpha_Progress.md) reached one report at
Rally, one defense charge and a [shared turn-two report](Production/FirstLight/39-Defense-Report.png).
Both support fighters returned on foot without help. The server and clients
agreed on the next priority, Defend Korona, with no committed order.
The editor build, `Validate.ps1 -RequireTests` and the [cover path check](TEST_MATRIX.md)
passed. `AutomationReport-20261231-014020` recorded 173 clean passes and
nine passes with warnings. No console errors in the fresh session.
Check casualty timing at Rally and client medical saves next. A listen
restart, human controls and performance still need separate evidence.

## Shared First Light access on 2026-12-31

**Verified in UE 5.9 PIE with two dedicated clients.** The opening HUD now
names 01 Admin, 02 Security, 03 Comms and 04 Rally on both screens.
[The card](Production/FirstLight/33-Admin-Card.png) fits on the crate beside the
divider. Early F at Security left the door locked, both charges available
and the card in place. The partner collected it. The other player opened
the door to 90 degrees. Both walked through. The first attempt included
a field respawn after a test driver interruption. A fresh run with swapped
roles passed without that interruption.

Both players then cleared the three guards, treated bleeding, reloaded to
30/77 and took opposite lanes. They reached the shelter at 46 and 98 HP
with one and zero medkits. The reports agreed on turn one and 94 merit.
The [run record](Production/Alpha_Progress.md) separates this from a
casualty at Rally, client medical save warnings and a blocked support route.
Human controls, a listen role swap and the full timed run are still open.

`Tools/BuildEditor.ps1` and `Tools/Validate.ps1 -RequireTests` passed.
`AutomationReport-20261231-011808` recorded 182 passes including nine
with warnings and the new `FirstLight.Guidance.AuthoredRouteOnly` case.

## Two-player grenade handling on 2026-12-31

**Verified in UE 5.9 PIE.** Previously a guest could spend a grenade
without the server seeing either the throw or its cost. The server now
owns both projectiles and each player's stock. The [other player's
view](Production/FirstLight/32-Shared-Smoke.png) shows the guest's smoke
at Admin and the observer's unspent smoke. Two dedicated clients saw the
same zone and moving frag, and the server recorded only the thrower's cost.
An empty K and a downed G produced no new projectile.

The listen host and guest traded jobs. A 1.50 s held frag left 2.00 s on
the fuse. In the clean repeat a long hold stopped at 2.50 s and left
1.00 s. The host retained one smoke and one frag. The guest retained no
smoke and two frags. A separate standalone restore of the earlier host
checkpoint showed zero smoke and one frag. This does not prove reconnects.

The first automated layout probe asserted before a net driver existed.
It now checks reflected callbacks, with delivery verified in live PIE.
A separate diagnostic call to the engine's generic slot reader crashed
the editor on a BHSE checkpoint. Both files passed integrity checks,
the map hash was unchanged and `UBHSaveSubsystem::LoadProgress` succeeded
after reopening. See [safe slot checks](EDITOR_HANDOFF.md).
The editor build, `Validate.ps1 -RequireTests` and
`Content/Python/validate_frag_grenade.py` passed. The final report
`AutomationReport-20261231-005727` recorded 181 passes, nine with warnings.

## Starting kit and Western FOB on 2026-12-31

The starting widget and a late possession use the same inventory refresh.
Standalone PIE showed one smoke at spawn, zero after K and zero after
`LoadProgress` from the resulting checkpoint. Both owners in dedicated
First Light PIE started with one smoke and two frags. Testing the guest's
throws exposed a separate server ownership issue.

The [Western FOB capture](Production/FirstLight/31-WesternFOB-HUD.png)
shows the sector report between the vehicle and weapon panels at 150%.
The same view passed at 1920 × 1080. The waypoint was also inspected
on both sides and in the center, with longer intel and an immobilized label.
The editor target and `Validate.ps1 -RequireTests` passed on UE 5.9.
`AutomationReport-20261231-005017` recorded 180 passes, including the
same nine warning cases as the previous run. Title-screen Continue and
human acceptance are separate checks.

## First Light resistance presentation on 2026-12-31

**Verified locally on UE 5.9.0 CL 61469031.** The [saved pass](Production/FirstLight_Fab.md)
supersedes the 13-actor pass below. The level now reloads with 644 actors.
`Content/Python/dress_first_light_fab.py` matched the 125 originals against the
pre-pass backup and inspected 519 additions, 43 finishes, ten cover treatments,
two signs, eight guard outfits and one player kit reference. The route validator
passed. Keep all 32 Fab imports and the dependent map local. The original map
remains on the public branch. [D-027](DECISIONS.md) records the source policy.

`Source/BrokenHorizon/Private/BHSquadmatePresentation.cpp` and
`BHFirstLightRifleView.cpp` fit the optional outfit, rifle and sight.
The original weapon sockets and character collision remain authoritative.
A solo fire, interrupted reload and completed reload ended with 30/88 and no
active display update. Both listen and dedicated PIE runs showed two player
bodies on each rendering world. The extra partner and rifle components were
absent on the dedicated server. A guest using F twice in each staged test
restored a partner to 35 HP and retained two dressings and one medkit.
See `Saved/FirstLightFab/Review-0811/Summary.json` on the authoring machine.

`Tools/BuildEditor.ps1` and `Tools/Validate.ps1 -RequireTests` passed.
`Saved/Logs/Codex/AutomationReport-20261231-001103/index.json` records 170
clean and nine warning passes out of 179, with no failures or skips. The
checkout includes earlier uncommitted campaign work. No new package ran.
The editor reported EOS friends scope and crowd navigation warnings, a
deferred prompt and a JumpAction log, with no console errors in the final check.

**Next milestone.** [GDD v3.1](Broken_Horizon_Alpha_GDD_v3.md) and the
[20-hour schedule](Production/Alpha_Roadmap.md) prioritize a pair playing
First Light before regional production. Check smoke against inventory at spawn
and after K, then Western FOB HUD spacing and agreement on the first order.
Keep A0 and G2 open. The ultrawide host plus a second view exceeded the GPU
budget by 237 MB. Six overlapping water volumes remain. Recheck south cover,
both HUD scales and the entire route without staged movement.

## First Light local visual pass and two-player scope on 2026-12-30

**Verified locally in UE 5.9.0 CL 61469031.** The saved
`Content/BrokenHorizon/Maps/L_FirstLight_Graybox.umap` reloaded with
138 actors. [The inspection script](../Content/Python/dress_first_light_fab.py)
matched the 125 original actor identities, transforms and recorded collision
settings against the backup. It verified 43 surface overrides, one berth
text material and 13 additions including a return light. The project material
`M_BH_Keycard` retained Used with Nanite after restart with zero reported
material errors. [First Light setup](Production/FirstLight_Fab.md) records
the 26 local packages, import steps, pictures and evidence. Public Git retains
the original map. The locally modified map depends on the ignored packages.

`Content/Python/validate_first_light_graybox.py` passed. A solo approach
showed the red card and F prompt. Both listen and dedicated PIE previews
loaded two pawns, the local shelter, sky, surface finish and all additions
on both rendering worlds. Some sights were reviewed from staged positions.
Neither preview constitutes a new two-person mission completion.

`Tools/Validate.ps1 -RequireTests` passed the editor build, automation
and change review. In `Saved/Logs/Codex/` both the post-material report
`AutomationReport-20261230-195537/index.json` and the final report
`AutomationReport-20261230-201714/index.json` record 170 clean passes, nine
with warnings and zero failed, skipped or in progress. The local build
included existing uncommitted gameplay changes. No new package ran.
The current checkout remains under OneDrive. UBT warned about an undeclared
ToolsetRegistry dependency in the installed Fab plugin.

`Tools/ReviewChanges.ps1` now classifies DOCX and XLSX alongside other
binary archives in its plain-text scan. The two review modes passed. The
Office files were checked separately for package integrity, links, layout,
weekly dates, workbook formulas and totals.

Remaining issues include earlier GPU memory warnings, a Recast warning
on level load, guard delays near south cover and the two HUD defects below.
The editor logged an EOS friends-list permission warning. The installed
UE 5.9 `Engine/Config/BaseEngine.ini` lists Win64 x64 Editor and Game.
The project has Game and Editor targets only. A packaged server is unproven.

**Next milestone.** [D-025](DECISIONS.md) sets two-player First Light before
the six-sector campaign. Start with the smoke HUD discrepancy at spawn,
throw and checkpoint recovery. [Near-term queue](ROADMAP.md),
[GDD v3](Broken_Horizon_Alpha_GDD_v3.md) and [editable timeline](Production/outputs/01a2c9e4-a366-75c1-bb80-f716339aee5e/Broken_Horizon_Alpha_Timeline.xlsx)
use a 20-hour development week. The first pair and G2 are still open.

## Windows engine migration and live audit on 2026-12-30

`BrokenHorizon.uproject`, both `Source/*.Target.cs` files and
`Config/ProjectManifest.json` now target UE 5.9. Project Doctor found
5.9.0 (CL 61469031) in the user's Epic Games folder without an override.
The checkout remains under OneDrive. `Tools/BH.Common.ps1` now checks
the user profile. `Scripts/Resolve-ProjectEngine.ps1` uses the same lookup
when the manifest's default install is missing. Windows CI calls the
PowerShell validator directly so it receives the engine path and test flags.
The self-hosted runner configuration has not been verified remotely.

Both Win64 Development targets built with V8 settings and 5.9 include
order. `Tools/Validate.ps1 -RequireTests` passed, including change review.
`Saved/Logs/Codex/AutomationReport-20261230-183500/index.json` records
170 clean passes and nine passes with warnings, no failures or skipped
tests. The same tests warned in the preceding 174904 report. Validation
included existing uncommitted work in the checkout. No cook or package ran.

In single-player PIE on the original 5.9 override, Western FOB movement
and Strategic Command worked. On the title screen the Start Solo handler
opened First Light. The player collected the red card, died, resumed at
Admin and unlocked Security using the restored card. The HUD clipped
Local AO over the transport readout at Western FOB. Three First Light
guards temporarily blocked near the south cover at Comms and recovered.

After rebuilding, the local AI Game Developer launcher reconnected MCP.
Direct First Light PIE reproduced the smoke HUD discrepancy. At 1280 × 722
the HUD showed zero while `ABHCharacter::SmokeGrenadeCount` was one.
K spawned `ABHSmokeGrenade` and reduced inventory to zero. Next check
initial synchronization in `Private/BHCharacterHUD.cpp` against
`ABHCharacter::RefreshSmokeGrenadeHUD` and verify fresh spawn, throw
and checkpoint recovery. First Light Map Check also flagged missing
Nanite usage on `/Game/BrokenHorizon/Environment/WorldKit/Materials/M_BH_Keycard`.
No assets were resaved. The original world and camera were restored,
PIE stopped and all four campaign slots were empty again. Screenshots,
runtime samples and event excerpts are local under
`Saved/Audits/Live-20261231-0221/` (UTC). Co-op acceptance remains open.

## Returning from the compound on 2026-12-30

`Tools/TestFirstLightCoop.ps1 -Topology Listen -FinishDefense` passed
in the Editor (`Coop_52761db777bf4747b8ea38c18e3cb6d2`). The private
Win64 Development build added `-Casualty` in
`Coop_2a42cc9d91a74babbe81141b39a35270`. The medic brought the host
back at 35 HP. After field replacement, both players completed First
Light. The host deployed the squad, reloaded and paid once. Western FOB
retained 70 supply. The host returned at 64 HP with 30/88 rounds and the
guest at 46 HP with 30/73. Each retained their remaining supplies.

`ABHOpenWorldOperationDirector` counted four enemy losses across two
waves and an eight-second hold. The guest returned through Security
first. The report stayed closed at one of two players. Both players
and both support soldiers reached staging. `ABHCharacter` delivered
one shared victory (9564BFFA), 97 new merit, 191 total and turn 2.
Both players reached orders. The survivors carried 142 rounds, with
70 HP on the more injured soldier. Korona still had 45% enemy response.
The next order was Operation Safehouse.

The first cook omitted the character mesh. Rescue failed in
`Coop_44eb14c02718491bbc1e786fb307469e`. The pass without a
casualty in `Coop_60605d1f7c1c48fe8bcb20d7c0522b9e` could not
establish that players could see each other. `Config/DefaultGame.ini`
now cooks the mannequin meshes. The rebuilt package passed the rescue
and the full mission path. `PackageDevelopment-20261230-174940.log`
records the private archive `Packaged/A1-ReturnSquad-c9e3a81`.
The test ran on a hash-verified copy. Two packaged clients also passed
First Light on an Editor server in `Coop_7c5720cd6d82410a9b68b0e633387252`.
Fresh packaged processes loaded the opening report before Continue
(`Recovery_03b44550292445b58225aeed7967d88b`) and afterward
(`Recovery_98bc0658251443088207f5af84cae29c`). The first required
two acknowledgements and the second none. Both restored turn 1,
94 merit, the card, 64 host HP and 30/88 rounds. These recovery runs
used the opening checkpoint, separate from the live defense restart.

The UE 5.9.0 override passed `Validate.ps1 -RequireTests` in
`AutomationReport-20261230-174904` with 170 clean passes, nine with
warnings and no failures. All five `FirstLightReturn_*` checks passed
for defense, assignment, AI, war and map.
The project association remains 5.8. No human controls, audio, public
release or off-machine connections were part of these runs.

## A squad order after First Light on 2026-12-30

`Tools/TestFirstLightCoop.ps1 -Topology Listen -ContinueDefense` passed
in `Coop_65383f0753ac4faaaa189eb95e416fa5`. Both players finished the
opening, cleared the reports and deployed to defend the same Korona
compound. The host paid 10 at Western FOB, leaving 70. The checkpoint
restart preserved turn 1, 94 merit, one order and the original connection.
Both characters reappeared on the ground 10 m from the objective.

| Player | HP | Magazine / reserve | Dressings | Medkits |
| --- | ---: | ---: | ---: | ---: |
| Host 256 | 79.57 | 30 / 67 | 2 | 1 |
| Guest 257 | 28.00 | 30 / 84 | 3 | 2 |

Both moved after the reload. The guest entered first and both counted
two hostiles in wave one. The probe stopped at contact. The guest's
Editor capture showed video memory pressure on this machine during
travel. Performance and physical input checks remain open.

The first probe expected the old objective list during the approach.
The tactical waypoint replaces it. In the next run Unreal replaced the
controllers during seamless travel. `UBHSaveSubsystem` now matches the
surviving connection to the same primary save and waits for the guest
pawn. `BHSquadDefense.cpp` assigns the new pawn the existing operation.
The host save can be read separately. Guest equipment recovery covers
this live restart only. See D-024 and the multiplayer handoff in
[Editor Handoff](EDITOR_HANDOFF.md).

## First Light combat and command on 2026-12-30

Two players finished the opening operation on a player host in
`Coop_29b1a70095aa4308aa2de0c57723def3`. In the first dedicated
run with in-game HUD scale at 150%, `Coop_a44a75ac8c51487097e11d35edbf349b`,
the report overran the screen and hid the Continue hint. The panel
now stays within the safe area while the text scales inside it.

The dedicated repeat `Coop_07aaf7c8cba841869c9d396eea4bee37`
passed. A used the in-game HUD scale at 150%. B used 150% application
scale. Both crossed Security, fired with no close-door, checkpoint
or transport hints on the sampled shot, and reached the same
`BC167EE2` report. All text fitted on A's screen. B scrolled to
the last line and back. Both kept the Continue hint in view and
reached Defend Korona Crossroads with distinct kits. A had 46 HP
and 30/72 rounds. B had 52.9 HP and 30/79 rounds.

Strategic Command now separates the gear warning from the counts.
The warning still requires a second confirmation for a material risk.
The two checks above used isolated, offscreen sessions on one machine.
They do not establish physical control, audio or lighting acceptance.

`Tools/BuildEditor.ps1` and `Tools/Validate.ps1 -RequireTests` passed
on the UE 5.9 override. `AutomationReport-20261230-170515` had 170
clean and nine warning successes with zero failures or skips.
The command map, UI and presentation Python checks passed in
`Saved/AttackPlayerQA/FirstLightCombatHUD_*`. The next milestone is
a player-hosted squad moving into the captured compound's defense.

## First Light teammate rescue on 2026-12-30

The first co-op rescue found a downed player at 1 HP with no
interaction prompt in `Coop_23df6eb80d1e4fe485086d55627873d2`.
`BP_BHCharacter` had first-person arms and an empty world mesh.
`ABHCharacter::ResolveInteractionTarget` now checks aim, range and
visibility for downed teammates on both ends. The medic sees the
current Interact binding and hold setting. Stabilization stops the
server countdown. Revive clears the alert and a single movement
lock, including when the reliable message and replication both arrive.

`BHSquadmatePresentation.cpp` uses the existing mannequin and
rifle animation for a missing network body. `ABHRifle` keeps the
gameplay muzzle independent of the animated hand. A free ragdoll
rolled away from the player capsule in
`Coop_d5b783e574784110813c7f740bd8e09a`. Constraining the pelvis
horizontally keeps the torso near the point that the server checks.
The final bone pose can differ by machine. This is temporary art.

In `Coop_351e7c317aaa4335a4d678c9cfe5a874` the second fatal hit
returned the player to the exact spot of death. When First Light
has no sector anchor, `ABHCharacter::RespawnAfterDeath` now asks
`BHOperationRoute::ReturnFromFirstLight` for a free staging slot.
The two-second replacement keeps the card and next objective on
turn zero. No victory or debrief is issued at that point.

The rescue and all four objectives passed on a player host in
`Coop_f0f274e5527340388931638f60c0cc63`. A dedicated Editor server
in `Coop_84aff8cb31bb4bb689ae86d9c44b9791` advanced the war at the
120-second mark. Enemy forces took North Pass before Rally.
The one Korona victory applied on turn two. The test rejected it.

`UBHWarSubsystem::IsStrategicClockHeld` now prevents automatic turns
in `L_FirstLight_Graybox` while there is no committed order. Both
sides keep any strategic time banked in an older save.
`UBHWarMapWidget` shows **UPDATE ON HOLD**. This addresses the
opening, report and order selection. The existing background clock
still runs on a committed operation. See [D-023](DECISIONS.md#d-023---hold-the-first-light-strategic-clock-between-orders).

The isolated case `BrokenHorizon.PersistentWar.FirstLight.StrategicClock`
passed in `AutomationReport-20261230-163110`. It checks that a wait
past one interval does not advance the turn, a deployment starts the
clock and clearing that order keeps time already banked.

The combined `Tools/TestFirstLightCoop.ps1 -Casualty` runs passed on
an Editor dedicated server in `Coop_c4bfde31d7534291a56b6b97d1bee44d`
and a player host in `Coop_f15ee578a74f470988d9576a08a46150`.
Both waited for over 122 seconds of server time before Security.
The server and clients stayed on turn zero until the one victory.
The medic saw the chest within 16 cm horizontally of the player
at both holds in each run. The medic spent one dressing, then one
medkit. The player could walk after the 35 HP revive and again
at 100 HP after a separate fatal hit. Server respawn times were
1.98 and 2.00 seconds. Both squads crossed Security, fought,
reloaded and extracted. All four reports matched `BC167EE2` on
turn one with 94 merit, three hostile losses and 4.5 recovered
supply. Both sides acknowledged once. The command screen showed
a neutral North Pass and **Defend Korona Crossroads**.

`Tools/BuildEditor.ps1` and `Tools/Validate.ps1 -RequireTests` passed
under the UE 5.9.0 override. `AutomationReport-20261230-163919` in
`Saved/Logs/Codex` recorded 170 clean passes and nine passes with the
same warning cases as the previous report. No tests failed or were
skipped. The clock case now includes a timed convoy. Only its own
escort order reduced the remaining deadline from 91 to 86 seconds.

Eleven Unreal Python checks passed in `Saved/AttackPlayerQA/FirstLightAid_*`.
They covered Attack and Defense, injuries, medical armor, mission
assignment, enemy ballistics, first-person presentation, tactical AI,
persistent war, Strategic Command, UI and field transport.
The presentation check initially asked for the retired template
gunshot. The setup script, C++ rifle and Blueprint now agree on
`SW_FirstLight_WeaponFire`. Playback quality still needs a listening test.
The updated runner parsed in both PowerShell 7 and Windows PowerShell
5.1 and rejected failed runs and dedicated sessions as restore sources.

The new player host above supplied two checkpoints. In
`Recovery_ac839ee173d84f238d169ac60dbebb26` both players read the
pending report and each continued once. In
`Recovery_315b81d3586c4aab82642aab31863493` neither saw the cleared
report. Both hosts recovered 55.65 HP and 30/83 rounds. Both squads
walked at staging on turn one with 94 merit and the same cleared
compound.

The pre-fix save pair from `Coop_f0f274e5527340388931638f60c0cc63`
already held different amounts of strategic time. The pending copy
in `Recovery_f32d7f2d029c40ec92771a895e19286e` retained 98.1606
seconds after both players continued. The acknowledged copy in
`Recovery_d1850ba26bda4dda9a5544962831b510` retained 101.8231
seconds. Both hosts recovered 45.40 HP and 30/79 rounds. Each
guest joined with fresh equipment and shared world progress.
All four restarts used offscreen clients on one machine. The logs
showed no cleanup errors. Restoring a returning guest's own equipment,
checking controls and listening to cues remain open.

The 150% combat capture showed overlapping Security, objective
and injury text. Strategic Command also cut off a medical warning
when the medic was wounded and out of medkits. Those are the next
A1 readability checks.

## First Light guest view on 2026-12-30

On a player host, the guest in `Coop_919450f0137546a5a0d0ab21b1da916d`
had local input before the pawn received its player state. No local
corridor existed. `ABHFirstLightShelter::FindOrCreate` now recognizes
the local player controller during input setup. The test checks for
one visible corridor owned by that player, sky, post-processing and
the Security and Rally signs at startup, extraction and restored play.

At 150% scale the vehicle label crossed the last objective at Rally.
`UBHCombatStatusWidget` now positions the marker using the actual
objective panel and backs the text with a dark strip. `ABHCharacter`
hides the marker while the strategic briefing is visible. In
`Coop_7c6a1ec2f14d493da605d96bafd0d155` the guest's 1280×720
capture showed the label clear of the objective and both players
extracted. Separate briefing checks ran at 1280×720 and 1920×1080.
The guest's first frame can still be bright while exposure settles.

With the UE 5.9.0 override, `Tools/BuildEditor.ps1` and
`Tools/Validate.ps1 -RequireTests` passed. The report under
`Saved/Logs/Codex/AutomationReport-20261230-152726` recorded 169
clean successes, nine with warnings and no failures or skipped tests.
Six Python checks passed for Attack and Defense, assignment, ballistics,
tactical AI, UI and field transport. The transport check now covers the
schema 66 default and the server's transport occupant lookup. It ends
with the convoy salvage check. A separate run under
`Saved/AttackPlayerQA/FirstLightTransportProof_validate_field_transport`
confirmed its success marker and zero errors.

The private Win64 Development archive `Packaged/A1-Views-e32e38a`
completed with one shadow setting warning. All 50 files matched
the copy used for play. In `Coop_930067060ad94713a74422aec1a66f99`
A took the card and B opened Security. Both extracted and received
the same report. The guest's vehicle label cleared the last objective
at 150% scale. The opening briefing was legible against a bright scene.

Two fresh hosts loaded copies of that campaign. The pending report
in `Recovery_29c9cc3590d2470a9e8070dae06eb98c` required both players
to continue. In `Recovery_9cb5d67aa1bd43b2bafe29b61fd6706d` the report
stayed closed. Both runs kept the host at 64 HP, 30/78 rounds,
one victory, 94 merit and turn one. The new guest started with
a fresh kit. After closing Command all four views had the correct
local scene, a visible HUD and 43–49 cm of grounded movement.

In `Coop_58473a83fa05409c925eec9c9591851c` the first packaged
client timed out. The dedicated Editor server had loaded its game state
but had yet to leave engine initialization. `Tools/TestFirstLightCoop.ps1`
now waits for that second startup message before launching client A.
The connection timeout is unchanged. In `Coop_88b100bb73324ad69f2ad0ba2cebd847`
the server finished initializing 8.6 seconds after game state became
ready. Two packaged clients joined, used the card and door, fought,
reloaded, extracted and returned to Command with one shared result.
Both saw the route signs. These were offscreen loopback sessions.
A distributed dedicated server, remote play, lighting, physical controls
and sound still need validation. Next is networked aid and field
respawn in First Light.

## Restarting a hosted First Light campaign on 2026-12-30

The first restart reproduced three live opening guards at a secured
compound. A new guest with the red card could lose the four completed
objectives or see FindRedKeycard again. A later run showed that
possession cleared the input locks of a guest reading the report.

- `UBHSaveSubsystem::ApplySaveData` recognizes a saved First Light
  victory through `BHOperationRoute::HasFirstLightVictory`. Security
  stays unlocked, the pickup stays absent and the opening guards
  stay inactive. The separately deployed garrison remains available.
- `UBHObjectiveComponent::StartMission` respects the server's initial
  objective state. `ABHCharacter` waits for local presentation, restores
  lost input locks in `PawnClientRestart` and shares a cleared state
  after acknowledgement. `UBHWarSubsystem::ApplyReplicatedSnapshot`
  sets the first territory baseline without replaying an old alert.

`Tools/TestFirstLightCoop.ps1 -ResumeFrom Coop_433eac75f1af40e8980da4e6859f4ed9`
restarted the host from each side of Continue in isolated Editor games.
`Recovery_d121c1947e764460b8bf6a02ee1c1e3e` restored the pending
report on both players. `Recovery_dced0e8c2fed4f4a904c737ba525e860`
restored staging without the report. All four views returned to the
field after M, with 40–49 cm of grounded movement and the weapon HUD
visible. Both restarts retained 94 merit, 54.5 supply and one victory on
turn one. The host had 82 HP and 30/78 rounds. The new guest received
shared progress and starter gear. The guest's initial staging view was
bright while exposure settled. The stale Frontline Update was absent.

The dedicated run `Coop_702b425d5a2d417f9dee8aa5475f13ac` showed
a timing problem in the test. Both had reached Rally, but one player
triggered the shared result while the other was still turning for the
picture. The route now waits for both complete `Extraction.png`
files. No gameplay trigger changed. The fresh dedicated run
`Coop_60d7ca2122264d9294e27ec3b337fcff` and player-hosted run
`Coop_220ed9192e5c42aaaf2a2f3a6aaf3831` passed. Both returned
one victory with identical reports. The host had 62.2 HP and 30/76
rounds. The guest had 28 HP and 30/85 rounds.

The automatically captured saves from that host passed both replay
checks, `Recovery_5c7ad596e0f14990ba593ad11a0554b4` before Continue
and `Recovery_59a1bbff4e7a4446a3f9cd4b852d7a08` after. The host kept
62.2 HP and 30/76 rounds. The pending report required two separate
acknowledgements. The cleared report required zero. Each player could
close command and walk with the weapon HUD visible.

`FirstLightOneResult-20261230-145854-11ca0d37` verified that a fresh
connection inherited all four completed objectives and the pending
report with one result checkpoint. In the separate Defense A test
`DefenseAAfterFirstLight-20261230-145956-fe6e99de` both clients tracked
the server through two waves, securing, debrief and Continue. Defense A
used controlled damage and positioning with the real operation clocks
and HUD data. These were local tests without physical desktop input.

The solo menu regression loaded the assault and paid replacement order
in `Solo_d2f313cd5937496bb53d9ef6ffe932c0` and
`Solo_286da60a0b2b4eccb0adedbe3dccd8cc`. Both restored two soldiers.
`Solo_d6c2a9f3f5cf4464b58d217ae38afa69` continued the first report
into defense. `Solo_04805d098b5e426f8588e54488d8dc14` reopened the
North Pass victory at turn eight with seven operations and 700 merit.
On UE 5.9.0, `Tools/Validate.ps1 -RequireTests` passed. See
`Saved/Logs/Codex/AutomationReport-20261230-150429/index.json`
for 169 clean passes and the same nine warning cases. All five
`Saved/AttackPlayerQA/FirstLightRecovered_validate_*/Check.log`
reports passed for Attack/Defense, mission assignment, ballistics,
tactical AI and UI.

### Packaged gameplay and visual findings

`Tools/PackageDevelopment.ps1` built a local Win64 Development archive
in `Packaged/A1-Coop-48f2bd5e/Windows`. All 50 files matched the
test copy by SHA-256. With `Tools/TestFirstLightCoop.ps1 -PackageRoot`,
`Coop_15c6793248d341388dabd33ee1b19c05` used two packaged processes.
`Coop_49fea0d773f34566b402696b28c79131` used two packaged clients
and an Editor dedicated host. Both completed the four objectives with
one result. Packaged runs `Recovery_80c94a11441f4aea9fc73daf1a91ff3e`
and `Recovery_c2a5f0eafe284b09a773c162dba0eaa3` restored both sides of
Continue at 49.97 HP and 30/84 rounds and returned both players to
the field. No standalone server package or external connection was used.

The fresh listen guest's `Door.png` and `Extraction.png` showed a black
sky and missing route signs in both Editor and packaged play. The 150%
transport label crossed the objective text at Rally. These defects were
visible despite passing mission checks. The cook kept the configured
shadow page limit of 1024 and reported one priority warning. The
packaged runtime also warned that `M_BH_Keycard` lacked Nanite usage
and would use the default material. No binary assets were changed.

## Player-hosted First Light on 2026-12-30

`Tools/TestFirstLightCoop.ps1 -Topology Listen` ran two rendered
Editor games on loopback. `Coop_433eac75f1af40e8980da4e6859f4ed9`
confirmed one local authority and one connected remote. The guest
initiated extraction. Both reports matched and each player opened
Strategic Command independently. After five seconds the host had
82 HP, 30/78 rounds, two dressings and one medkit. The guest had
28 HP, 30/81 rounds, three dressings and two medkits. Both saw
Defend Korona Crossroads on turn one. The dedicated run
`Coop_568c9021e62c4e23a8ec407fe77f1c75` produced the same report
and campaign reward with independent player inventories.

For three guard losses, `UBHWarSubsystem::RecoverBattlefieldMateriel`
credited 4.5 supply. Earlier captures showed 4 on the map and 5 on
the report. The event, `ABHCharacter` debrief and
`ABHAmbientWarDirector` notice now format the actual recovered
amount. Both roles saw 4.5 in the event and report. The accounting
and score are unchanged. This is local offscreen gameplay evidence.
The ambient notification was compiled but its appearance was not
tested in the field.

The incremental Editor build and `Tools/Validate.ps1 -RequireTests`
passed on UE 5.9.0. `AutomationReport-20261230-142454` recorded 169
clean passes and the same nine warning cases. BattlefieldRecovery and
AmmoPrediction both passed cleanly. All five `FirstLightListen_validate_*`
checks in `Saved/AttackPlayerQA` passed.

## First Light co-op extraction on 2026-12-30

**Pre-alpha.** See the [alpha roadmap](Production/Alpha_Roadmap.md)
and [progress record](Production/Alpha_Progress.md). The immediate
milestone is a two-player First Light mission with individual controls
and one shared outcome. Scope agreement and human play remain open.

In `Playtest002FirstLight-20261229-191248-94553b92-Host.log`, extraction
advanced Korona on turns 1 and 2 and wrote two result checkpoints.
`ABHCharacter::CompleteSharedObjective` now finishes the participants'
objectives first and applies one victory. `BHOperationRoute::ReturnFromFirstLight`
moves survivors to separate spots at the shelter before the report.
`ABHWarGameState` preserves the opening guard count for the report and
`UBHWeaponComponent` separates local shot prediction from replicated ammo.

| Editor check | Verified result |
| --- | --- |
| `Coop_3e1769da5c0b4aaf85562d3555779b76` | Two rendered game clients on a loopback dedicated server finished the four objectives. Both reports matched, including three hostile losses, score 94 and merit 94. One turn, one result checkpoint and two acknowledgements. |
| The same run at 1280 × 720 | Both clients kept all four objective texts inside the panel. B at 150% application scale scrolled to 20.71 and back to zero with the footer fixed. Both players used dressings. Five seconds into command A still had 71.30 HP, 30/82 rounds and two dressings. B had 28 HP, 30/81 rounds, two dressings and one medkit. Both saw Defend Korona Crossroads. |
| `FirstLightOneResult-20261230-141037-d951e472` | The separate headless run accepted a fresh connection with four completed objectives and the pending report. One victory and one result checkpoint after rejoin. No ownerless stop-action request. |
| `Deployment_35b4a3873c4345c89335e67affd999e2` | Three active tutorial guards and five inactive Attack A guards before the order. Five active defenders after deployment. A recorded hit took the target from 25 HP to zero and the magazine from 23 to 22 with the hit indicator visible. Both followers crossed the door and survived to wave two. |

`Deployment_5b5882ee4314488c98f9005e943235c1` then passed the full
three-wave fight, hold, return and defense order. Its `.Cold.log`
matched both operative IDs, 90 and 60 HP, 12/60 and 10/45 rounds,
and one and zero grenades. The player resumed on the same defense
with 66.35 HP, 96.25 armor, 10/10 rounds and the card.
`Solo_a2e011d5bc6044d6b716e2612f5d88af` restored two active enemies
at wave two. `Solo_bd783703c37842a8a0da2a113c269bc9` restored the
replacement order with five. Neither reactivated the opening guards.
`Solo_bfa19f3d24034e95b4fad4398aed2876` continued the stored Korona
report into defense. `Solo_52fd761b2b7f4e83b8f57e2df17b614b` resumed
the final victory on turn eight with 700 merit and two survivors.

`Tools/Validate.ps1 -RequireTests` passed on the local UE 5.9.0 override.
`AutomationReport-20261230-140821` recorded 169 clean passes and nine
passes with the existing warnings. The new ammo prediction case passed.
Attack/Defense, assignment, enemy ballistics, tactical AI and UI checks
also passed. The project association stays at 5.8. The runs use isolated
test profiles and simulated game input. No map or Blueprint edit is needed.
These checks leave physical controls, sound, remote recovery, performance
and packaged multiplayer open.

## First Light follower movement and reload timing on 2026-12-30

In `Deployment_9bfe8ed291eb4020a3b656e88ffb1382` the scout
retreated along the security lane to X 3911.5 and stopped. The
grenade exploded at X 4001.5 and incapacitated the scout.
`Deployment_24ad0f54c02a4ea6a344dfccd3c96a35` showed the same
stop near the Admin wall. The evasion now keeps the soldier
in the lane until clear of the open leaf and checks for room
along the wall. See `BHDoorEvasion.h` and
`ABHEnemyAIController::ContinuePassageEvade`.

`Deployment_ec76db41eb574c21bf90e2fcf15a8c20` saved both
soldiers at wave two. In `Solo_513417d9477741bdb3b141ac067af053`,
`BH_SOLO_READY` logged at 21:18:44.296 UTC. At .298 a follower
dealt 15 damage. At .327 the test failed its comparison with
the pre-shot save. `BHSoloCampaignSmokeTest.cpp` now compares
the two full roster snapshots with live soldiers at the Idle
event, then checks that the controlled pawn and world persist.
The game keeps running during both checks.

A replay of that checkpoint passed in `Solo_beb5fbe02d124b45bd0113ed177e3ffc`.
The handoff matched both soldiers and two enemies before the
ready log, followed by 100 HP, 30/66 rounds and the keycard in
play. `Solo_5bbc16ab7dc9438e9adfcc963d6dae12` repeated the check
with a different second-wave save at 95.22 HP and 30/61 rounds.

`Deployment_febc74e9b0e3459b9f629de6ba6e71c4` ended at player
death in the first wave. In `Deployment_489acafef04745e49e7fd21195fc4f13`
both soldiers returned through the security door after all three
waves. After the next order and two reloads, a separate process
in `Deployment_fdfe0fe7afd2494ebe3deb91f27c5627` showed the same
defense, 100 merit and 60 supply. The player kept the keycard,
84.6 HP and 11/65 rounds. The rifleman had 100 HP and 14/60,
the scout had 45 HP and 0/45. Neither had grenades.

In `Deployment_ed3a9052863e4baa8053ea207b05197c` the scout
received a 1.70 s warning. The same retreat toward X 3800 now
turned at X 3954.75. At Y 219.3 he was still moving at 260 cm/s.
The grenade exploded at X 4027.07, Y -33.80 with its original 550 cm
radius and 120 maximum damage. He survived that and a second blast.
This run did not complete the assault. The rifle killed a defender
after changing targets, but the test could not confirm a matching
hit marker. The earlier full run supplied the completion evidence.

The incremental UE 5.9.0 build and `Validate.ps1 -RequireTests`
passed. `AutomationReport-20261230-132604` recorded 168 clean
successes including `BrokenHorizon.Gameplay.Interaction.DoorEvasion`,
the nine prior warning successes and no failures or skips.
The five additional checks for attack and defense, assignment,
ballistics, tactical AI and UI passed under
`Saved/AttackPlayerQA/PassageEscape_validate*`. The paid
replacement assault also reloaded with five physical enemies
and the consumed case in `Solo_d2b352e687dc40048ecd855c1ca90cb3`.

## Korona withdrawal and combat reload on 2026-12-30

A failed assault at Korona can be followed by another paid order.
The first Backspace on the active map asks for confirmation. The
second within three seconds records one failed operation. A saved
report reopens through Continue Solo and Enter returns to command.
See `Docs/Production/ActivePlayableSlice.md` for the player steps.

The original report in `Solo_ef326b4cd8a7485388a10f7de0708b81`
asked for recruits despite saving two soldiers. The report now
uses the support roster when there is no separate field team.
`Solo_6385fbc69a1241d5b1f6bdfe29021994` withdrew after using the
ammunition case. Both soldiers kept their IDs, 100 and 80 HP,
150 combined rounds and one grenade. The campaign advanced from
turn zero to one. The existing score for this withdrawal was 40.

After a restart `Solo_dddccdeaf4c94907ab2815ccd9b46f78` restored
the report, acknowledged it and bought a new Korona attack. Western
FOB went from 70 to 60 supply. `Solo_06f9cd8c121b4b6799a251b7d214839f`
reopened the paid order at 1024x768. The player kept 30/120 rounds,
the used case stayed gone and both soldiers returned.

The old command map predicted six defenders. The level supplied
five. `Command.png` in `Solo_14ed39618d6b4649be9dbd03a9fabe7f`
shows five confirmed defenders and one pair of reinforcements.
An independent count in `Solo_c141de37e639414aab6c83b866616b57`
found ten active enemies on reload despite the save and HUD showing
five. The five level guards remained active beside five spawned
replacements. `ABHOpenWorldOperationDirector::PrepareAttackEntry`
now suspends those guards when rebuilding a saved assault.
`Solo_5717b222a6c643328c44186345380a98` reopened the same
checkpoint with five active hostiles, all tracked. The original
five were hidden, nonblocking, invulnerable and inactive.

An independent launch in `Solo_14f8892a0f1346af8b26b0b78ab6688f`
loaded four actual hostiles, one casualty, both followers, the card
and 23/90 rounds. The return checkpoint from a copy of the backup
in `Deployment_29a32ba25f25483c99aa42cd3d04791f` reopened in
`Solo_c3ea9a5c2eab4294981c76ecbe7b50a5` with zero actual hostiles,
nine casualties, both soldiers and the completed eight-second hold.

An older wave-two fixture `Deployment_dddc4c1dda4c448c9712f6e50388ff0a`
retains a support count but contains no `OperationSupportRoster`,
`DeployedSupportCount` or individual operative IDs. In
`Solo_1cf2bcc7645b4baa9b23947e7588d826` the game loaded two enemies
and two friendly soldiers. The enemy count check passed, but the
strict saved roster comparison could not match the generated soldiers.
This check requires a current checkpoint with the individual records.

A current `TestAttackDeployment.ps1 -ThroughAssault` run in
`Deployment_8ac0118284564333b10e3158eaf74a57` saved wave two.
`TestSoloCampaign.ps1 -Case Resume` reopened that order in
`Solo_7fe0b1ca280249238c14acd7425de5f9`. The save, director and
physical census agreed on two enemies with five previous losses.
Both soldiers matched their saved records. The player retained
95.22 HP, 30/61 rounds and the red keycard. A nearby watercraft
still offers boarding beside the cover in the compound. Its
placement and interaction range remain unchanged.

The isolated withdrawal, failed report and restart passed again in
`Solo_204026f1d5af4b8fa2d6e00033d8f99b`,
`Solo_113e4c15f2be49b4b5e766e502a09c0e` and
`Solo_7bbd1d14f3fc4e4b921eeece606b18d5`. The successful debrief
and victory checks also passed. UE 5.9.0 `Validate.ps1 -RequireTests`
passed with 167 clean successes, nine existing warning successes
and no failures or skips in `AutomationReport-20261230-130724`.
All five additional checks in `Saved/AttackPlayerQA/KoronaWithdrawal_validate*`
passed. These rendered Editor game sessions used scripted controls.
A separate attempt in `Deployment_ad4b811ed66a46c6a5a353957e861a2a`
stopped at player death. Two earlier attempts lost the scout after
a grenade retreat stopped short beside the Admin wall.

## Korona from deployment to homecoming on 2026-12-30

Solo First Light now opens under the same Korona shelter used at
the end of the campaign. Follow the marked route through **Admin**,
**Security** and **Comms**. The interaction prompt sits below the
aiming point. The checkpoint is marked SAVE. The four field cases
keep their existing interactions. See `BHFirstLightCorridor.cpp`,
`BHFirstLightShelter.cpp` and `Docs/Production/ActivePlayableSlice.md`.

A rendered Continue check previously built the staging scene at spawn
before restoring the player at Eastern Depot. `ABHFirstLightShelter`
now waits for placement. These separate sessions each had one
visible scene and sky. No remote resume built the corridor first.

| Reloaded location | Isolated test profile | Observation |
|---|---|---|
| Korona | `Solo_b83217aef0584e2983fbb20436675a34` | Defense restored with 82.88 HP and 21/42 rounds |
| South Bridge | `Solo_ab013a2c79794c939f20dfb047030829` | Bridge scene only |
| Eastern Depot | `Solo_f6d6109fff664b8ebd5e35c85589ab9f` | Depot scene only |
| North Pass | `Solo_5635065919504c848a44c193509a0817` | 600 merit, two soldiers and 20/121 rounds |
| Staging | `Solo_c07bd615fd57464c9c062caf033befd4` | The two survivors returned with 16 and 7 HP |

The new `TestSoloCampaign.ps1 -Case New -CheckPickup` check in
`Solo_3b1136218c4f455f8f96bd7e2f9de354` used the actual ammunition
case via the interaction interface. Reserve went from 90 to 120 and
stayed at 120 after another use. Both the title round trip and a
separate 1024x768 session in `Solo_5133dd661caa4ee5b46b6b2a7ff8ee73`
kept that case hidden and unusable. The test bypasses aiming for this
pickup. It does not change the original world item ID or the save format.

In `Deployment_2cb7c002f6564d35aec0cfdea2c1ba21` an enemy incapacitated
a follower after both cleared the door. The two-survivor check stopped.
In `Deployment_0d06294b0ade45289692b681c4172e43` both got back after
three waves and nine hostile casualties. The next Korona defense cost
10 supply once. The fresh process in
`Deployment_226f2b2146bc46808ddbea0fe1e6800c` matched the same order,
100 merit, 60 supply at Western FOB and the same two IDs. The surviving
scout still had 15 HP, 8/45 rounds and zero grenades.

`TestNorthPass.ps1 -FromVictory` also passed. In
`Defense_562ba1573a514e3f80e634ea18f3cd89` a blocked return and
refused save left the field position and save intact. A successful
return then saved 700 merit, seven victories and the two survivors
from the North Pass report.
`Defense_b8455c275e39419faf5a7fccdb389bdb` restored the shelter
with both figures visible. The player walked 121.5 cm without
changing the primary.

The red card uses its assigned `M_BH_Keycard` material. With
the original Nanite path, Unreal logged that it would substitute
the default material. A close-up at Admin with the corrected mesh
path in `KoronaView_c5d656626c934bedb964e36df7cd7475` showed the
red finish, chip, stripe and Security 02 marking. The direct trace
hit the original pickup at 205 cm. The close-up used a diagnostic
camera position. The deployment run walked in and used F.

The earlier deployment check in
`Deployment_72de573c7d4a4dce93c09a1e18b9156f` could not confirm
a lethal marker even though the rifle was credited with a casualty.
The test now observes damage on the targeted soldier during firing.
In `Deployment_322adc4734364ea9add60a2fed3a8f36` four marked
rifle hits took the same guard from 100 HP to zero. Each spent a
round. The keycard, locked door and open door prompts matched at
62.8% to 65.7% of viewport height. The native widget skips repeated
text updates. The two full assaults logged 6,009 prompt writes
before that change and 34 on the final run.

Both soldiers cleared the door, survived three waves and deployed
again. In the new process `Deployment_8974b9fd58b14b29ac91dda038a32f57`
the player retained 80.83 HP, 10/62 rounds and the keycard. The
same two soldiers had 80 and 70 HP. Western FOB supply stayed at
60. `Solo_5f74f772548c4515a26e12be4dbff68e` repeated the single
ammunition grant and restored the 120 rounds in reserve.

The final North Pass recovery run started with
`Defense_d781bb54852040acaedb983196697470`. After death and
reinsertion the player had 89.75 armor, one dressing, one medkit
and a 36 m walk back to the radio. The restart retained the
completed hold. Transmission resolved the campaign at 700 merit.
The final restart in `Defense_c56f65b4ad76427e8a10b5d745186084`
put both soldiers in the shelter at 16 and 7 HP. A 125 cm walk
left the primary save unchanged.

On installed UE 5.9.0 the incremental build and
`Validate.ps1 -RequireTests` passed. Report
`AutomationReport-20261230-124019` recorded 167 clean passes,
nine passes with the existing warnings and no failures or skips.
Earlier compiler failures included C1001 and an access violation
in `BuildEditor-20261230-120548.log`, `120940.log` and the single
worker `121659-Local.log`. Retrying unchanged succeeded. The
cause is unconfirmed. The descriptor still targets 5.8.

The five Python checks for attack and defense, mission assignment,
ballistics, tactical AI and UI polish passed. Evidence is under
`Saved/AttackPlayerQA/KoronaScene_validate_*`. Rendered testing used
isolated standalone games. Manual PIE and live network combat remain
unverified. See the withdrawal and reload results above.

## Solo entry and restart on 2026-12-30

The default `L_MainMenu` now offers **Start Solo** or **Continue
Solo** for First Light. Enter activates it. Press M in the field
to open Strategic Command. Use Return to Command on the pause
menu to save and return. See `Docs/Production/ActivePlayableSlice.md`
for the manual route. The existing five menu buttons are preserved
in a scaled native layout. No asset or engine association changed.

Solo uses its own primary and backup. There is no automatic conversion
of hosted or direct-map slots. A valid backup is identified before
Continue. If both files fail validation, solo is disabled, focus goes
to Settings and neither file is replaced. The main menu previously
advanced a turn while idle in `Solo_38a502ce849543d4b6b296674cb18335`.
The title game mode now freezes simulation and convoy time.

In `Deployment_29a32ba25f25483c99aa42cd3d04791f` the squad breached the
security door, cleared three waves with nine hostile casualties and
returned both soldiers to the shelter. In a new process, the solo
title action reloaded the report in `Solo_3e49d1a4ae304879b25e5fd2c0a9eb57`.
Enter opened Strategic Command and deployed Korona defense with
100 merit, both original soldiers, 82.88 health, 21/42 rounds and
the red keycard. Western FOB went from 70 to 60 supply once.

In `Solo_c3faa948870943cfa7dd4dfbb0becf98`, a new campaign started
at zero while the hosted campaign was on turn eight. The squad
deployed at Korona and continued on the same order after returning
to the menu. Hosted turn eight and accumulator 64.329 were restored.
Neither hosted file changed. `Solo_34c914d8ee644bd1b00d49a4d4573a30`
reopened the 600-merit North Pass insertion with both allies, the
red keycard and 20/121 rounds. `Solo_1316f25d4149496490ae6d111276fcfa`
restored the completed shelter with 700 merit.

`Solo_3bb221c8f15e46ccbe5c47d1c2e031ee` loaded the 692-merit campaign
from its backup. `Solo_7b06533081be43c39181c641ca088d55` then resumed
from the repaired primary alone. `Solo_5ea6f3bd88154a5d82fd713498e3b350`
preserved both invalid files. Rendered checks included 1024x768,
1280x720, 1920x1080 and 1680x720. Profiles, screenshots and logs
are local evidence under `Saved/TestUsers` and `Saved/Logs/Codex`.

A fresh process in `Solo_09facc397fac4f778fb525a1d336a9a0`
loaded the defense from the solo primary with the same operation,
supplies, squad and loadout. `Solo_4edcf783b3304a7cb3d0b2138d2957fc`
opened the seventh report through Continue Solo and acknowledged it
on the final map. North Pass remained in the after-action record and
there was no further assignment. An earlier check had incorrectly
required the completed assignment to remain active.

`Tools/TestSoloCampaign.ps1 -Case WrongMap` reproduced a rotation bug
in `Solo_8895ee3125b0458ea8ad19e4e5548ad0`. Reading a valid First
Light backup correctly skipped a hosted-map primary. Healing then
copied that incompatible primary over the backup. With the same
compatibility check for reads and rotation,
`Solo_a26ea8b3665641acb0cec49e85b74d46` healed the primary,
retained the 29,275 original backup bytes and reopened the paid
Korona defense without buying it again.

Two local recovery fixtures passed under `Saved/Automation`. The
scripts use the UE 5.8 installation from `Config/ProjectManifest.json`.
For this run their in-memory copies used the verified checkout root
and installed UE 5.9 instead. No manifest or script change was made.
`Scripts/Test-BrokenHorizonContinueRecovery.ps1` run
`20261230-115119-187eee95` injected a real validation failure,
preserved both hosted files and retried into turn 37 at
`UnlockSecurityDoor` with 73 health and 17/91 rounds.
`Scripts/Test-BrokenHorizonSessionRecovery.ps1` run
`20261230-114038-c655e238` checked empty search, rejected host
travel, host retry, LAN join, disconnect and rejoin to a replacement
host in the same client process. The two fixtures used NullRHI.

On UE 5.9.0, `BuildEditor.ps1`, `TestSoloCampaign.ps1` (all seven
cases) and `Validate.ps1 -RequireTests` passed. The automation report
`AutomationReport-20261230-115135` has 176 passes including nine with
the existing warnings, no failures and no skips. Attack/defense,
assignment, ballistics, tactical AI and UI polish validators passed.
Menu testing used rendered standalone sessions. Slate delivered
keyboard input and checked each enabled button's hit area. Hardware
mouse clicks, manual PIE and network combat remain unverified.
That menu test exposed a black sky, engine grid and overexposed
ground in Korona. The corridor update above addresses this.

## Saved solo recovery on 2026-12-30

`ABHCharacter::RespawnAfterDeath` now keeps worn armor and remaining
medical supplies during an active solo First Light bridge, depot or
pass order. A successful insertion checkpoints the player and displays
**REDEPLOYED // CHECKPOINT SAVED**. A refused write produces a warning.
Health recovers and wounds clear. No resupply, new order or extra turn
is issued. The original compound and network paths keep their existing
behavior. No Editor setup or save migration is needed.

`Tools/TestNorthPass.ps1 -FromRadio Defense_68021b7a10e645d5b37fe289f7c3eeb8 -ThroughRecovery`
first reproduced the problem in `Defense_37a9271745334fca83a4c66cfc2d18b4`.
The player respawned 36 m from the mast with 100 armor, three dressings
and two medkits. The primary still placed the player at the radio with
78.55 health, 89.75 armor, one dressing and one medkit.

On the updated build `Defense_1f4b52ce7ead4d1a880bcfce47ce99d7` recorded
the death screen and input lock, then its removal, normal movement and
100 health on the original order. Both the player and primary retained
89.75 armor, 20/121 rounds and one of each medical item at the 36 m
insertion. `Defense_1364edfecc2841588c6b31e413444e7a` restored the
same position from that primary, walked back through the right lane
and transmitted once. The eight-second hold and 35.70 staging supply
survived. The final shelter restart in `Defense_507125a589c44f65986ad6be1ad49b11`
retained 700 merit, a rifleman at 16 HP and a scout at 7 HP.

The second run started at `Defense_72d4e6f223674a6c99c100e375014410`.
`Defense_eb7fb59ef80849c380844a93c754e40c` recovered with zero dressings,
one medkit and 87.50 armor. `Defense_24f89ffcf17f473caf1b41c89a364432`
restored the 36 m insertion with 48.70 staging supply and transmitted.
`Defense_fae410f098ff45e9bbfa9e4cf6721d47` restored both scouts,
19/155 rounds, zero dressings and 692 merit at home. The original
50 m Attack A recovery passed in `Attack_d42385f4533d4132993f86404169a1fd`.

The controlled death used test damage at the held radio. Mid-combat
deaths at the bridge and depot, a refused recovery write, interactive
PIE and network play remain unverified.

`BuildEditor.ps1` and `Validate.ps1 -RequireTests` passed on UE
5.9.0. `AutomationReport-20261230-111349` recorded 176 passes,
the same nine warnings by test case and no failures or skips.
Attack/defense, assignment, ballistics and tactical AI checks passed.
These recovery checks opened First Light directly. The title screen
entry is verified in the later work above.

## Returning the squad to Korona on 2026-12-30

After an acknowledged solo victory on an isolated First Light site,
**M** opens the final command map. Review the sector balances and
each survivor's role, health, rounds and grenades. Press **M** or
**Esc** to remain in the field. With the player standing on the
ground, press **R** on the map to return and save. The prompt uses
the configured Reload binding. At the shelter the travel action is
gone. `ABHFirstLightShelter` builds the idle squad, numbered health
signs and approach on the existing ground. The figures represent
saved survivors and accept no orders. No Editor asset changes are
needed. The save format remains at 66.

The following isolated runs used the original squad from the campaign
below. Starting at the sixth report in
`Defense_544123da66884ac8841bc71ebc7ccc8c`,
`Tools/TestNorthPass.ps1 -FromDepotDefense` completed all six stages.
The second check used `-FromEpilogue` to exercise checkpoint refusal.

| Step | Profile |
|---|---|
| Pay for the order, reload and refit | `Defense_edc0dad055b64fa5b6a3461413dc9fb3` |
| Hold the post and save the radio | `Defense_68021b7a10e645d5b37fe289f7c3eeb8` |
| Reload and transmit once | `Defense_320772b1ce3849e2a5c3a7a6470a5576` |
| Acknowledge the seventh victory | `Defense_1c5190db7d9e415986d26b013cb19d3a` |
| Reach the staging shelter | `Defense_bb7ce34bb3ba4dba859caf50426c3ffe` |
| Restore the squad and walk | `Defense_cf1c053f94124f4ba33006477a9c50ca` |
| Block the landing, refuse a write and retry | `Defense_36f2fef845e24b15917615cea48939bf` |
| Restore after the retry | `Defense_f3ea13ffed1746c497bee74e9ae5cb11` |

The rifleman returned with 16 HP, 18/60 rounds and one grenade.
The scout had 7 HP, 4/45 rounds and no grenades. The player had
78.55 HP, 89.75 body armor, 20/121 rounds, the red keycard, one
dressing, one medkit, two grenades, two charges and no smoke.
Both field IDs, all six sector balances, the eighth turn, seven
successes, 700 merit and a single victory event survived the trip.
In a different campaign, the two scouts had 65 and 33.54 HP and
112 total rounds. The shelter restored that roster and 692 merit
in `Defense_d39d8aa23cd3430dbd1581f6eb89c6c6`.

The refused write used the existing checkpoint protection flag for
one key press in a test build. The player reached staging and rolled
back to a walkable floor at North Pass with the map open, the site
visible and the primary save byte-identical. This checks refusal
before disk I/O. It does not simulate a partial disk write. A normal
retry saved at the shelter. After the restart another **R** on the
map did nothing. Walking 124.5 cm left the primary save unchanged.

The original Attack A recovery passed in `Attack_6bf9022cc12a482a8809ad294b0c12c2`.
In the first rendered opening assault, `Deployment_24462cdffde64316b79148439c708e79`,
a grenade killed a squadmate in wave three. The two-survivor check
stopped there. A fresh run of `TestAttackDeployment.ps1 -ThroughContinuation`
in `Deployment_556b6a1e396b4c668674e69b45dc2bf1` recorded nine hostile
casualties, both allies through the security door and home, and 100
merit at debrief. A fresh process in
`Deployment_876786f0ecd5479187b7cac1caf0da55` restored the same Korona
defense order 10 m from the center, two allies and 60 supply after
a single debit of 10.

`BuildEditor.ps1` and `Validate.ps1 -RequireTests` passed on the
installed UE 5.9.0 with the 5.8 project association unchanged.
`AutomationReport-20261230-110025` recorded 176 passes with warnings
in the same nine cases as the baseline. The attack/defense, mission
assignment, enemy ballistics and tactical AI commandlets passed.
These checks used rendered standalone games and isolated profiles
for the campaign. Interactive PIE and multiplayer remain unverified.

## North Pass and campaign victory on 2026-12-30

In solo First Light, after Korona is held, select **Attack North Pass**
from Strategic Command. **A** and **D** cycle eligible orders even if
command recommends a defense. The map and director use the same
36 m route past the customs booths. Use the staging case on the left
with **F**, throw **K** over the lane screen and move through the smoke.
Defeat the garrison and reinforcements. Hold the radio post for eight
seconds. The checkpoint records an active order with the radio ready.
Use **F** on the blue radio to report in. The campaign ends in victory
only if this leaves all six sectors friendly.

The first successful field run started from
`Defense_ba271af3f1ee47dbaca658b82927d27d`. Deployment and service
took 10 and 8.40 supply at Eastern Depot, leaving 35.70 in
`Defense_42016ca385774fed9cf7f157aa1d0e10`. Early attempts exposed
a long line of fire down the shoulder. The route now has staggered
screens, with the outer paths kept open. In
`Defense_db54f06485954891b9ce8c0346a8e124` smoke blocked sight while
the squad moved through the right gap. The player treated injuries
between waves and defeated the last pair at the mast. The hold saved
600 merit and six successes with no premature capture.

On a new process, `Defense_57eb75d3d41c44baa912f0934d57e3fc` loaded
that hold and transmitted. All six sectors were friendly on turn eight
with 700 merit and seven successful operations. Both soldiers survived
at 50 and 65 HP with a combined 134 rounds. The player kept 88.75 HP,
92.25 body armor, 30/102 rifle rounds, two grenades, two charges,
the red keycard and no unused smoke. The report matched on restart
in `Defense_e1bba7264cde408dacd62b93bd894286` and the acknowledged
save reopened in `Defense_42e78dd8c5264b6cb73de2646f75906d`
with movement enabled. These runs used isolated primary saves.

The final pass over presentation moved Link Ready onto the radio
display and kept the view facing the saved heading. The HUD suppresses
off-site transport and resupply hints on the isolated post. The
resolved map shows control, operations won and merit. **F6** and **F7**
left difficulty, plan, supply, score and orders unchanged. The radio
restart from the held checkpoint above passed again at -83 degrees
in `Defense_7d60c94651874d858111d21ca4ca99f0`, `Defense_87e273b85123479cbfc455988cf3ce97`
and `Defense_a926c8fc2e5f4ac1ab1251bd87029fe7`.

The other campaign started with 592 merit after an earlier casualty.
`Tools/TestNorthPass.ps1 -FromDepotDefense Defense_993714decf4e4eceb114579516e8c5e8`
took both scouts through the full route. `Defense_a07c6984ef994f3195be0e5c9b7d5de2`
saved 48.70 at Eastern Depot after service. In
`Defense_72d4e6f223674a6c99c100e375014410` the squad defeated five attackers
and held the post with 592 merit. `Defense_645e3bf38fd4424cacca0e7286c287e1`
reported 692 merit on turn eight. Both scouts survived with 65 and
33.54 HP and 112 total rounds. The player retained 80.27 HP and 19/155
rifle rounds. The final report in `Defense_96f2bb197226479197d145e3c8884ea9`
and free roam in `Defense_b4cb0911e8a04233aa96392e26bf0261` preserved
those values at -96.7 degrees. There was one capture and one victory
event across the five processes. No map or Blueprint setup is needed.

### Fresh First Light solo campaign

The following chain started in a fresh profile. Each later test
copied the preceding primary checkpoint into its own isolated profile.
These are the checkpoints that supplied the next order and the ending.

| Action | Profile | Merit |
|---|---|---:|
| Korona, including the paid counterattack | `Deployment_b464f519627a4e1e8017b5742052bdb4` | 100 |
| Hold Korona | `Defense_8635a3fa88b341bebf8a25e9e06f22ca` | 200 |
| Take South Bridge | `Defense_764690283f0f47a29fce2f9d73ba4fca` | 300 |
| Defend the west bank | `Defense_5e043c9421624e53bf69e88b0121cb66` | 400 |
| Take Eastern Depot | `Defense_efde546234c74adc97289bec7979e986` | 500 |
| Defend the receiving bays | `Defense_544123da66884ac8841bc71ebc7ccc8c` | 600 |
| Hold the post before reporting | `Defense_ce6232d4229e4ce49715ae0c9b8685ee` | 600 |
| Transmit from North Pass | `Defense_8780c3c7e4b44422ba090cde61a72434` | 700 |
| Review the outcome | `Defense_5587b272711440e6a6941511fa593029` | 700 |
| Resume free roam | `Defense_9640f233355f4b5abd8c14a51713f15a` | 700 |

The rifleman and scout are identifiable by their IDs starting
`FieldOperative_EF45CF01` and `FieldOperative_1EB2B5F2`.
After the first fight both followed the player back through the door
to the staging shelter. At the bridge the scout finished with 15.95 HP.
Preparation for the defense restored the scout to 80 HP and cost 8.40
supply for the full refit. One depot assault ended in player death.
A retry from `Defense_433ba4b92f7f4e85bb1add4ac2038932` passed. The defense
reopened at 43.30 player HP. Supply restored equipment and the player
used medkits during preparation and between waves. The squad held
the receiving bays through eight attackers in four waves.

Two losses at the customs bend showed sentries could fire over the
low crates. The revised stacks leave 3.46 m between each stack and
the adjacent booth. After the incremental build, the same paid order
in `Defense_e3fcba78df774fc6b439bfca6de46fcf` restored both soldiers, 600
merit and 35.70 staging supply. Both navigation paths passed and
visibility traces hit the stacks before reaching the sentries.
The rifleman finished with 37 HP and 16/60 rounds. The scout had
26 HP and 8/45 rounds. After restart the player still had 80.45 HP,
85 body armor, 30/103 rifle rounds, one dressing, no medkits, two
frag grenades, two charges, the red keycard and no smoke grenades.

Run the scripts in `Tools/` in order. Start with
`TestAttackDeployment.ps1 -ThroughContinuation` and `TestCounterattack.ps1`.
Then use `TestSouthBridge.ps1 -ThroughAssault`, `TestBridgeDefense.ps1`, `TestEasternDepot.ps1`,
`TestDepotDefense.ps1` and `TestNorthPass.ps1`. Arguments and input
profiles are in `Docs/TEST_MATRIX.md`. `TestAttackRespawn.ps1` also
passed on the original 50 m Attack A entry in
`Attack_9a7b1ccda2fc4738b8fd2c42e7e10856`.

UE 5.9.0 passed `BuildEditor.ps1` and `Validate.ps1 -RequireTests`.
`AutomationReport-20261230-102907` has 176 passing tests, including
both new North Pass cases. The same nine cases had warnings as in
the baseline. Attack/defense, mission assignment, ballistics and
tactical AI commandlets passed. The campaign runs used offscreen
standalone Unreal. Interactive PIE and multiplayer remain unverified.

## Eastern Logistics Depot defense on 2026-12-30

Fresh solo First Light orders to defend a friendly Eastern Depot
deploy on the apron 2.6 m behind the objective. The previous Defense B
pad was 201 m away. `ABHOpenWorldOperationDirector` starts 20 seconds
of preparation. Use **F** at the case on the left to spend local supply
once or let the case close at wave one. Defend freight, rail and the
rear alleys, then both gate lanes if a fourth wave is assigned.
Hold for eight seconds. `ABHFirstLightSite` updates conditions while
occupied, including the transition from night to dawn. Schema 65
preserves the active defensive site and paid orders keep their center.
No map or Blueprint setup is required.

- `Tools/TestDepotDefense.ps1 -FromDepot Defense_c9b042c417284f3fbd2adb325ca26b33`
  spent 10 for deployment and 8.40 to service two soldiers and the
  player's kit. `Defense_318b8d12d91e419095bb9b54933a6a9b` saved
  18.44 seconds remaining and 53.10 depot supply. In
  `Defense_ba271af3f1ee47dbaca658b82927d27d` the case stayed closed
  after loading. Through turns five to seven the sky changed from a
  storm at night to rainy dawn and then daylight. All eight attackers
  fell. The debrief and `Defense_9ffa0556da6345f184ac7f596857b41e`
  matched at 600 merit, 54.10 depot supply and 33.30 at Dovren. The
  soldiers retained their IDs, 85 and 50 HP and 137 total rounds.
- The campaign with a previous loss used
  `-FromDepot Defense_eece1f06655a4d40be3bc20855008139`.
  In `Defense_743496d9182441508c34554d79afe261` and
  `Defense_993714decf4e4eceb114579516e8c5e8` the squad faced six
  attackers in three waves. Both scouts survived at 50 and 80 HP.
  `Defense_bd577084d5a44367acd23bf54c1f6963` restored the sixth
  success, 592 merit, 67.10 depot supply, 36.60 at Dovren and 30/101
  player rounds. Both campaigns reached turn seven with five of six
  sectors held. Command recommended defending South Bridge while
  North Pass was enemy held.
- `-FromDepot Defense_b30fd167c5084d70b5f8bdb4fcdfc190 -SkipRefit`
  confirmed the station closed as the first pair attacked with
  71.50 supply still available in `Defense_81e9e08d51d94e7d8c63c267049ac1ca`.

The rendered regression held the bridge against nine attackers in
`Defense_abf532225dfd445bb6fab3b2d9fe200c`. Unreal crashed in
`UnrealEditor-ShaderCompilerCommon.dll` on Background Worker 17
after loading the report in `Defense_81c78e3470b249a9979db280badfe096`.
Two clean runs of `TestBridgeDefense.ps1 -FromDefenseReport` against
the same file restored the field inventory and next orders in
`Defense_4ae4dfa8c249429d8990d3e6a5ead3c0` and
`Defense_c247a015683745da92db10da15ae1934`. The cause remains
unknown. The unused bridge crate test passed. The depot assault
with smoke and the turn change from night to dawn passed in
`Defense_5a218de616c640d189d90873772e9b77` with a matching fifth
report in `Defense_2144208bd56245b480c133ade5560a9a`.

UE 5.9.0 passed `BuildEditor.ps1`, `Validate.ps1 -RequireTests`
and the four attack/defense, mission assignment, ballistics and
tactical AI commandlets. `AutomationReport-20261230-094029`
contains 174 passing cases with the same nine warnings by test name.
Hands-on PIE and multiplayer remain unverified for that defense.

## Eastern Logistics Depot assault on 2026-12-30

The fifth solo First Light order reaches a separate freight yard at
`FirstLightRaidA`. `ABHFirstLightDepot` builds a 32 m approach to
three receiving bays. **Enter** deploys the squad at the south gate.
**F** spends the displayed amount from Dovren Village while the initial
guards are active. The left rail spur and right freight lane reach the
apron. Two sentries guard the outer bays, two defenders can investigate
and two more pairs arrive from behind the warehouse. Hold for eight
seconds after the last wave. No Blueprint or map edits are needed.
Schema 64 stores depot case use separately from bridge service.

The original fourth win with 400 merit spent ten supply to deploy
and 6.70 for one returning soldier and the player's kit. The two-scout
campaign with an earlier loss kept 392 merit, 66.95 player health
and 26/9 rounds at insertion. In `Defense_1548c23388d8488ea0b82a1503c8c40c`
the gate case serviced both scouts and took 8.40, leaving Dovren at 36.60.
After a restart, the player used a medkit and **K** to cover the
freight lane. Both scouts returned on turn six with 492 merit,
80.60 player health, 30/58 rounds and no smoke grenades left. North
Pass had fallen during the battle, so no counteroffensive was needed.
The depot kept 81.50 supply across `Defense_5be7a97087f04a968386e31f315b3b1a`
and `Defense_11afbdaff27140ae87596dc55da060ef`.
The full three-process smoke and service check then passed in
`Defense_e962ed53206a45a0b6253db53d8b5706`,
`Defense_eece1f06655a4d40be3bc20855008139` and
`Defense_c483c46b52cb4c898333c130bb1a92f4`. The scouts returned
with 45 and 40 HP, both IDs and their exact remaining ammunition.

The veteran run in `Defense_d147c2b5ff884cca93ab52a84ad68571`,
`Defense_b30fd167c5084d70b5f8bdb4fcdfc190` and
`Defense_47ddeb020cc9443bb4ee47bb5be68b9e` retained 500 merit,
59.25 player health, 30/30 rounds and two soldiers at 70 and 80 HP
on turn six. An earlier, faster capture on turn five left North Pass
neutral and triggered exactly one counteroffensive. The result in
`Defense_c9b042c417284f3fbd2adb325ca26b33` and
`Defense_348a8a1732f747bbb23d01b559bae6c1` kept 71.50 depot supply.

The fifth win exposed a duplicate debit in earlier code.
`UBHWarSubsystem` now triggers the counteroffensive on a transfer of
territory. Reopening the older `Defense_596c0207734f406b876c43ed96909f8e`
result in `Defense_3e8e193cb8d045b3a334a13237c5ff5f` preserved 61.50
depot supply, 38.30 at Dovren, 500 merit, the exact player inventory
and both soldiers. The previous code left 51.50 at the depot after load.

UE 5.9.0 passed the editor build and all 173 cases in
`AutomationReport-20261230-092147` through
`Tools/Validate.ps1 -RequireTests`. The same nine cases have warnings.
Both new `BrokenHorizon.Missions.EasternDepot` cases passed without
warnings. The active descriptor still targets UE 5.8.
The attack and defense, mission assignment and enemy ballistics
commandlets passed. `Content/Python/validate_tactical_ai.py` also passed
after aligning its old speed and ammunition assertions with the current
300 cm/s patrol, 260 cm/s withdrawal cap and checks in both secure-area
methods. It also verifies the sentries' orders. AI movement speeds were
unchanged. The rendered bridge defense kept both soldiers
in `Defense_710ed952a66f469b9caa434708898889` and
`Defense_43377cd05b2d4403b04963956027ba49`. The crossing through the
walkway recorded one loss and a 292 merit balance in
`Defense_14a663642f5641fc802fef4e11803e7f` and
`Defense_a9370044eb3a44c082d46ebc0a248552`. The Korona
counterattack and restored orders passed in
`Defense_c1e43897c86940429bbac8f825ca0442` and
`Defense_6d38df5da66f417586bbba1f30a8e192`.
The original security-door assault, walk back, debrief and next paid
order also passed again through a cold restart in
`Deployment_2ada28f141eb476da65178e3a318a127`. These runs use the
rendered standalone game in separate test profiles. Hands-on PIE and
multiplayer remain unverified.

The follow-up defense now uses the same site as detailed above.

## Campaign orders after a broken sweep on 2026-12-30

`UBHWarSubsystem::RecalculatePriority` recognizes a sweep already
broken this turn in the same sector. Other sectors, manual orders,
breakthrough threats and normal pressure decay still apply. No schema
change. Two existing fourth-victory saves reopened in fresh profiles
via `Tools/TestBridgeDefense.ps1 -FromDefenseReport`. In
`Defense_04e7fe30797e46da91367efd7edae97a` and
`Defense_ce8c23e0beff450baff49b6cb328215b` the recommendation changed
from another South Bridge sweep to attacking Eastern Logistics Depot.
The full saved reports, 400 and 392 merit, balances, inventory and both
soldiers matched the original runs. The map still reported 0 m to
the depot from the bridge because both used the offset attack marker.

UE 5.9.0 passed the editor build and all 171 automation tests with
the same nine warning cases in `AutomationReport-20261230-082712`.
The new `SweepPriorityAfterVictory` case verifies a restored 49 pressure,
the next turn and independent threats. The depot route above supersedes
the shared attack marker.

## South Bridge defense on 2026-12-30

In solo First Light, new orders to defend friendly South Bridge use the
west bank of the crossing. `ABHOpenWorldOperationDirector` gives the
player 20 seconds to prepare with the returning squad. Press **F** at
the marked crate to repair armor, top up supplies and service nearby
support, or let it close with no charge. The road, walkway and split
waves end with an eight-second hold. No map or Blueprint steps.

`Tools/TestBridgeDefense.ps1 -FromBridge` started with schema 62 profile
`Defense_d8268e6ad265482da038ed79c5ab264b`. Both veterans and the
player kept their injuries and kit through deployment and a reload.
Korona spent ten supply once. In `Defense_d7e7a5050ca6453c8e5cc7927b9c3a5b`
the crate quoted and charged 8.40, including the recovery perk, leaving
34.60 at the bridge. The player kept 80.55 health and gained 90 rounds.
Schema 63 preserved the closed crate and the remaining 18.48 seconds.

The fresh process `Defense_943a3fdb71b44850a003bb6990f90328` resumed
on the same paid order, defeated nine attackers and held the west bank.
`Defense_c2193d90cc9c4d9885373ebe33b75ff5` reloaded only the primary
result. Turn 4, four victories, 400 merit, 15/0 rounds, no medical
supplies, both soldier IDs, their 138 rounds and sector balances matched.
The scout returned at 56 health. The `-SkipRefit` run in
`Defense_f4a5ab7f208f4aeda7b9b53b44981ca6` kept 43 local supply and
both original loadouts through preparation. The crate closed at wave one.

With one survivor from `Defense_c448d366519742fb8cc83deba10d211a`,
`Defense_2ce13efe87704f5fbe23c339ae4d55c5` kept the 9-health scout's
ID and assigned a fresh ID to the second support soldier. Only the
scout needed service so the case cost 6.70. Both came back in
`Defense_d2d279d6706e4cd8bf0b735e62294f76` with 392 merit, preserving
the earlier casualty penalty. The rifleman remained absent. The cold
report and next orders matched in `Defense_02e79d9072e7424dbdbc47a15d0dc634`.

UE 5.9.0 passed `Tools/BuildEditor.ps1` and `Tools/Validate.ps1 -RequireTests`.
All 170 cases passed, including the bridge defense test, with the same
nine warnings as before. See `Saved/Logs/Codex/AutomationReport-20261230-082210`.
The three attack, assignment and ballistics validators passed under
`Saved/AttackPlayerQA/BridgeDefense_validate_*/Check.log`.
Both fourth results recorded a broken sweep yet command recommended
another sweep in the same turn. The priority change above fixes this.
Interactive PIE, packaging and multiplayer
are outside this rendered solo check.

## South Bridge assault on 2026-12-30

In solo First Light, Strategic Command now sends the South Bridge attack
to the east bank, facing the checkpoint 32 m away. The former 110 m order
pointed off the main floor. `ABHFirstLightBridge` builds the crossing
at `FirstLightAttackB` and adds a local dynamic navigation volume.
`BHOperationPlacement` checks the landing area and `ABHOpenWorldOperationDirector`
places the guards and response teams on the west bank. Road barriers and
the screened walkway lead to the same objective. Two 12-second breaks
allow first aid and scavenging. The marked field supplies use the existing
interaction and inventory rules. No changes to the map or save schema.

`Tools/TestSouthBridge.ps1 -FromPaid` completed an assault with a loss
in `Defense_ae2ebfbe9849455dad1d50c61c1b4bf8`. The scout crossed the road.
The player used the walkway, took 30 rounds and two medical packs, and
secured the west bank for eight seconds. The result applied once.
`Defense_d6047a1fbd574c50bc7fe17c238a9bc3` reloaded only the primary
save, opened command and matched turn 3, three victories, 292 merit,
78.97 health, 12/0 rounds and the scout's 20 health and 5/30 rounds.
The fallen rifleman was absent. The source save and player slots were
untouched. Logs and frames are under `Saved/Logs/Codex` and
`Saved/TestUsers` respectively.

The longer `-ThroughAssault` run from
`Defense_02a1948c75134db59caf259ed67da769` saved the paid order in
`Defense_9af8384a8fa34ba1a7fc3be7f5483ec2`. Western FOB paid ten supply
once. `Defense_74195c37a28841c89843b29849d48d53` verified both paths
and walked the road. `Defense_d8268e6ad265482da038ed79c5ab264b` crossed
the walkway while both veterans crossed the road. Both returned.
`Defense_4bc58a6e98a34abaaf5b7e0423005c02` reopened the report and
command with 300 merit, 17/6 player rounds, the rifleman at 24 health
and 12/60 and the scout at 17 health and 10/30. Both attempts showed
the expected next order to defend South Bridge.

Regression run `Deployment_df4b65f95b784edabbad9a99bc87b33c` revealed
that registering the bridge at level start stranded one soldier at
(-513, -399) during the original compound assault. The site now adds its
floor and navigation bounds on demand. The shorter east bank and a
local projection keep the two spawn areas apart. The four-process
bridge check passed again with `Defense_2b1b832da12f45a9a275609ae11de62c`
(order), `Defense_bdd26080b03047bb9bdfde32cc939565` (road),
`Defense_c448d366519742fb8cc83deba10d211a` (walkway and hold) and
`Defense_2b38306866ee4c18a62e8fdf8a1a2880` (restart and command).
The AI can report a navigation fallback for the first two frames of
tile generation. Both lanes had complete paths and actual crossings.
The original route then passed `Tools/TestAttackDeployment.ps1
-ThroughContinuation` in `Deployment_725b52de5712405da80ba26f195f63f7`.
Both soldiers crossed, reached staging and rejoined after a restart.
The solo respawn and Korona defense regression checks also passed
in `Attack_21770f206bef4d9aa90f1cf42912bc89` and
`Defense_7de4d563d0ee4df6abe3a22d5fff6f61`.

The editor build and `Tools/Validate.ps1 -RequireTests` passed on UE
5.9.0. All 169 tests passed with the same nine warning cases. See
`Saved/Logs/Codex/AutomationReport-20261230-075800/index.json`.
The attack, assignment and ballistics validators passed under
`Saved/AttackPlayerQA/SouthBridge_validate_*/Check.log`.
The original map still logs
a pre-existing Nanite material warning for the keycard. The bridge
uses static components for kit materials lacking instanced shaders.
Interactive PIE, multiplayer and packaged play remain unverified.
At this checkpoint, the next order still targeted the separate defense
pad, 45 m away. The west bank defense above supersedes that route.

## Korona counterattack and second debrief on 2026-12-30

In solo First Light, the captured compound takes three waves. In the
verified run, two attackers entered each wave. The first pair used the
flanks, the second used the comms corridor and the last pair split.
`BHCounterattack` shares that sequence between the director and HUD.
The waypoint warns when the line is overrun and counts down the final
eight-second hold. Phase messages replace stale orders, the weather notice
runs once per world and turn, and dead scouts lose their overhead labels.
The original guards stay inactive through the report and command.

`UBHWarSubsystem` records a summary for losses already applied by the
director. Previously nine assault kills depleted Korona twice. After the
fix, the attack left 55.5 supply at Korona. The defense spent five there
and recovered nine, ending at 59.5. Six attackers cost South Bridge three
supply, leaving 47. Western FOB stayed at 60 after the second deployment.
Replaying the latest report cannot grant merit again. The operation keeps
its attacking sector across load. No save schema change was needed.

In rendered UE 5.9.0 runs, a grenade dodge started outside the last
70 cm of the doorway and took a scout around the open leaf. The AI now
aims along the reserved approach when evading. A separate run caught
a soldier following a search path through the door during a hold order.
Hold Here now stops that path. The full-route test uses normal squad
orders and rejects an early crossing. Combat can still kill the player
or a soldier. `Tools/TestAttackDeployment.ps1 -ThroughContinuation`
passed on `Deployment_b1daccc08d7b4e0fa96340abd28d0e7a`. Both soldiers
waited for recall, then crossed within 2.3 cm of the centerline. The
squad returned, deployed to the defense and resumed the paid order
after a restart.

`Tools/TestCounterattack.ps1` passed from that deployment.
`Defense_02a1948c75134db59caf259ed67da769` recovered from a breach
that reached 16.5 seconds, reloaded between waves, held the center and
loaded the victory. The fresh process
`Defense_d40f74cc821347a78816a3d37bd1d972` loaded just the result save
and pressed Enter to return to command. Both showed two successes,
turn two and 200 merit. The rifleman had 70 health and 15/60 rounds.
The scout had 60 health and 0/45. The player kept 84.5 health, 97.5
armor, 30/14 rounds, two dressings, two medkits, two frags, one smoke,
two charges and the keycard. Logs are under `Saved/Logs/Codex` and frames
are under `Saved/TestUsers` using those profile names.

Two earlier isolated starts crashed at frame zero in an Unreal Asset
Registry worker before gameplay, including
`Defense_dead6ba09f9f4fe5bbf26c9d3d5b8f07.log`. The rendered runners now
limit discovery and gather to one worker each. This is a test-only
mitigation. The underlying engine fault has not been isolated.
An intermittent MSVC C1001 in the 23:08 build cleared on an unchanged
retry in `BuildEditor-20261229-231033.log`.

`Tools/BuildEditor.ps1` and `Tools/Validate.ps1 -RequireTests` passed.
All 168 automation tests passed, including the four new counterattack
cases. The same nine tests emitted warnings. See
`Saved/Logs/Codex/AutomationReport-20261230-071248/index.json`.
The attack/defense, mission assignment and ballistics validators passed
under `Saved/AttackPlayerQA/Counterattack_validate_*/Check.log`.
The separate legacy `validate_persistent_war.py` still expects older APIs
and schema 37. A source scan found 19 pre-existing mismatches there.
Project Doctor flags OneDrive. The project remains associated with 5.8.

Inspection of First Light found the `FirstLightAttackB` marker at
(-4700, -1800, 40), outside the original floor and navigation bounds.
The Dovren checkpoint kit is nearby.

## First Light campaign continuation on 2026-12-29

Schema 62 preserves the operation squad separately from permanent recruits.
Survivors retain their IDs, roles, health, ammunition, grenades and combat
readiness. Smaller orders leave excess support at staging. A pre-62 save
has no individual support records to recover.

The post-attack checkpoint preserves the fraction of the current war turn,
enemy response pressure and adaptation. Campaign progression and difficulty
also restore at startup. Continuing the solo Korona debrief leads to a
counterattack on the captured compound. The map previews the returned
team's rounds and the squad deploys on foot inside security.

An initial rendered run exposed an unreachable objective on the separate
Defense A pad. The follow-up order now uses the secured compound and its
two side lanes. The stock Defense A route remains available for other
orders. A fresh process using only the deployment save from
`Deployment_5a6600c990344c54b117441dfc1287dc` confirmed the scout's
30 health and 9/45 rounds, the player's 71.50 health and 92.50 body
armor, two live attackers, both allies on the ground and one active order.
See `Saved/Logs/Codex/Restart_Deployment_667e3b6d003d44f199574ab9d27b2bb8.log`.
The probe now records inventory before the first exchange of fire.

`Tools/TestAttackDeployment.ps1 -ThroughContinuation` passed on UE 5.9.0.
Run `Deployment_d9acb6b4102b49eb84877c871be6954e` finished the three
assault waves, returned both soldiers, loaded the debrief, opened command,
deployed on the defense and reloaded wave one. The fresh process
`Deployment_1d2ce78816914d1c9ac6db99710eef06` repeated the load with only
the active checkpoint. The rifleman retained 40 health and 29/60 rounds.
The scout retained 65 health and 7/45 rounds. The player retained 12/63
rounds, 97.5 body armor, two dressings, zero medkits, both frag grenades,
one smoke, two charges and the admin keycard. The campaign retained turn
one, one victory, 100 merit and friendly control. Western FOB supply fell
from 80 to 70 to 60. Each order cost 10 once. See both profiles under
`Saved/TestUsers/` and the first profile's `.log` and `.Cold.log` under
`Saved/Logs/Codex/`.

`Tools/BuildEditor.ps1` and `Tools/Validate.ps1 -RequireTests` passed.
All 164 tests passed, including the three new regression tests. The same
nine tests emitted warnings. See
`Saved/Logs/Codex/AutomationReport-20261229-221328/index.json`.
The attack/defense, war mission assignment and enemy ballistics validators
also passed. See `Saved/AttackPlayerQA/Continuation_validate_*/Check.log`.
An earlier MSVC C1001 and an UnrealBuildTool CLR failure cleared on
incremental retries. Project Doctor still flags OneDrive. The 5.8 project
association is unchanged. Earlier live runs encountered a combat death
and a missed wave-two window. The final run passed without a retry.

This earlier run stopped on defense wave one. See the counterattack
section above for the verified second report and supply balances.

## First Light compound secured and squad debrief on 2026-12-29

Korona Crossroads Attack A now continues past the last wave. In
`ABHOpenWorldOperationDirector`, reinforcements enter playable lanes,
inactive guards no longer contest the site, and an eight-second hold
starts a saved return to the deployment shelter. The shelter is First
Light's walkable field base. The strategic Western FOB kit sits beyond
the map floor. `ABHEnemyAIController` uses the security lane in reverse
and regroups the squad at the shelter. `ABHCharacter` shows the countdown,
return distance, survivor count and after-action report. Operation support
is separate from the permanent fireteam.

`UBHSaveSubsystem` preserves the report and no longer creates a fresh
order when loading a finished mission. The rendered UE 5.9.0 run
`Deployment_8b588c284c3240f49cbe64a180ca817c` verified a single supply
charge, all three waves, nine hostile casualties, both original soldiers
back on foot and a successful checkpoint load. The debrief showed friendly
control, zero support losses and 100 merit. The same mission, report,
sector ownership and counters survived reload with no active order.

In that run the campaign advanced to turn two after the result save.
The turn-two recommendation differed between the live and reloaded
simulation (defend Korona Crossroads versus attack North Pass).

After limiting vehicle proximity checks to colliding components,
`Tools/TestAttackDeployment.ps1 -ThroughDebrief` passed again. The
boarding prompt no longer obscured the compound or return instructions.
The final run recorded one victory on turn one before and after reload.
Both soldiers returned on foot, 7.26 m and 7.40 m from the shelter
marker. See the eleven images in
`Saved/TestUsers/Deployment_8456c87df7eb4608b155a7147d2b1990/`
and the corresponding log under `Saved/Logs/Codex/`. The script requires
both soldiers alive. Earlier attempts ended in genuine combat casualties.

`Tools/Validate.ps1 -RequireTests` passed the Editor build, all 161 tests
(the same nine with warnings) and change review. See
`Saved/Logs/Codex/AutomationReport-20261229-213952/index.json`.
The attack/defense, mission assignment and ballistics validators passed
under `Saved/AttackPlayerQA/Debrief_validate_*/` before the final prompt
adjustment. Intermittent MSVC C1001 errors in engine headers cleared
on incremental retries. The existing OneDrive location warning remains.

The continuation checks above supersede the earlier priority discrepancy.
Manual PIE, multiplayer and loading a mid-return checkpoint remain open.

## Attack A squad entry and reinforcements on 2026-12-29

In First Light's Korona Crossroads Attack A, both followers can cross the
open security door using ordinary character movement. Once the player
has moved 3.6 m past the door, `ABHEnemyAIController::UpdateFollowPassage`
queues the soldiers single file using `ABHDoor::TryReservePassage`. They
split to their assigned sides inside.
`ABHOpenWorldOperationDirector::PrepareAttackEntry` pauses the three
overlapping tutorial guards so only the five operation defenders fight.
The HUD tracks live casualty totals
without queuing a separate notification for every kill.

Two consecutive rendered runs of `Tools/TestAttackDeployment.ps1 -ThroughAssault`
passed with separate fresh profiles on UE 5.9.0. In both runs, the same
two soldiers from deployment crossed within 2.3 cm of the opening's
centre and reached walkable ground at least 2 m inside. Both runs saved
wave one with zero hostiles, then wave two with two hostiles and both
followers alive. The second run's HUD showed wave 2/3, five enemy losses
and support 2/2. See the seven captures per run in `Saved/TestUsers/<id>/`
and the matching logs in `Saved/Logs/Codex/<id>.log` for these IDs.

- `Deployment_befe2a6c518040e9908d6420b6eebd23`
- `Deployment_dddc4c1dda4c448c9712f6e50388ff0a`

`Tools/Validate.ps1 -RequireTests` passed the Editor build, all 160 tests
and change review. The same nine tests as before reported warnings.
`BrokenHorizon.Gameplay.Interaction.DoorPassage` passed without warnings.
See `Saved/Logs/Codex/AutomationReport-20261229-210137/index.json`.
The Unreal Python checks for attack/defense, mission assignment and enemy
ballistics passed. Their logs are in `Saved/AttackPlayerQA/Assault_validate_*/`.
An intermediate MSVC C1001 cleared on an unchanged retry. Project Doctor
continues to flag the OneDrive path. The engine association is unchanged.

These earlier checks ended at the start of wave two. The public playtest
remains v0.0.2.

## Attack A security door and first casualty on 2026-12-29

In First Light, the player can leave admin, use the red keycard with F,
cross the open door and fight the Korona Crossroads garrison. The locked
prompt and unlock action use `ABHDoor::CanUnlockWithKeycard`. A planted
charge keeps its own warning. `ABHCharacter::GetAttackWaypointInstruction`
shows the door distance and asks the player to go through until they move
to the compound side. The redundant development overlay is opt-in with
`-BHDebugInteractionPrompt`.

`ABHOpenWorldOperationDirector` now binds the placed Attack A defenders to
`HandleEnemyDeath`. Before this change, a rifle kill left the operation at
zero losses. The updated HUD and subsequent wave-one checkpoint showed four
hostiles after the player's first kill. `ABHEnemySoldier` fits its placeholder
gear to the animated torso and head. `ABHEnemyAIController` projects blocked
formation positions onto nearby walkable ground.

The UE 5.9.0 run of `Tools/TestAttackDeployment.ps1 -ThroughCombat` used
simulated input in a fresh rendered standalone game. It recorded one
commitment, one 10-supply charge, door rotation of 89 degrees, a grounded
crossing, player health of 87.7, ammunition dropping from 28 to 23 in the
fight, a casualty credited to the local rifle and a successful checkpoint.
Both squadmates reached the security wall with no navigation fallback
warnings. See the six images under
`Saved/TestUsers/Deployment_20b6c695481b482a83534df62d8282a7` and the
matching log in `Saved/Logs/Codex`.

The original deployment check also passed. `Tools/Validate.ps1 -RequireTests`
passed the Editor build, all 159 tests (the same nine with warnings as
before), and change review. See
`Saved/Logs/Codex/AutomationReport-20261229-203719/index.json`. The Unreal
Python validators for attack/defense gameplay, war mission assignment and
enemy ballistics passed. The ballistics validator now checks the current
multicast impact flag and damage target. Two incremental builds encountered
MSVC C1001 in different files and passed on unchanged retries. Project
Doctor still flags the existing OneDrive location.

This earlier check ended at the first confirmed casualty.

## Attack A approach and keycard on 2026-12-29

In a fresh First Light campaign, `Tools/TestAttackDeployment.ps1` exercises
the default Korona Crossroads attack through player-controller and Slate input
in a rendered Editor game. It verifies a single commitment, one 10-supply
charge from Western FOB (80 to 70), five authored defenders, a wave-one
checkpoint, restored controls, walking around the roadblock, firing and
collecting the admin keycard. The same active operation owns the entire run.
The inventory contains `RedKeycard` and the pickup record contains
`FirstLightRedKeycard`. Reloading that record is a separate check.

`ABHCharacter::GetAttackWaypointInstruction` reads the First Light door lock
and keycard ownership for Route A. `UBHCombatStatusWidget` shows the campaign
sector name and objective distance in metres below 1 km. The rendered run
showed the search instruction at 41 m and the security door instruction at
38 m. `BHOperationRoute::FormatDistance` has automation coverage for nearby
and long distances.

The UE 5.9.0 Editor run of `Tools/Validate.ps1 -RequireTests` passed
159 tests (nine with warnings) and change review. Both Unreal Python
validators, `validate_attack_defense_gameplay.py` and
`validate_war_mission_assignment.py`, passed. Local evidence includes
`Saved/Logs/Codex/AutomationReport-20261229-195902/index.json` and the three
screenshots in `Saved/TestUsers/Deployment_b61401faff5b42e486b3ad7779114151`.

This earlier run stopped at the pickup and logged two soldiers using
navigation fallback at deployment. The extended run above covers the
approach to security and first contact.

## Attack A deployment on the development branch, 2026-12-29

`UBHWarMapWidget` and `ABHOpenWorldOperationDirector` share the destination
and force rules in `Private/BHOperationDestination.cpp`. Fresh attacks at
Korona Crossroads and North Pass use A. South Bridge and Eastern Depot use B.
The First Light deployment preview shows the authored objective 61 m from
the starting position at Korona Crossroads. The map separates readiness
and key prompts from travel and intelligence. Low intel advises recon.

Rendered Editor game sessions at 1280x720 and 1920x1080 showed the objective,
both control rows and a clear gap between the transport marker and the
strategic briefing. `UBHObjectiveNotificationWidget` uses normal line spacing
to prevent the opening Slate `ValidateLineLayout` error at 1080p. Local
captures are under `Saved/WarMapQA` in `Deployment720`, `Deployment1080`,
`Clear720` and `Clear1080`.

The UE 5.9.0 Editor gate passed all 158 tests, including nine with warnings.
`Tools/TestAttackRespawn.ps1` verified a grounded 50 m redeployment with
the original operation, health and controls restored. The next check is a
player-controlled Attack A run through combat, debrief and the following
deployment as described in `Production/ActivePlayableSlice.md`. These source
changes have not been packaged into the public playtest.

## Windows playtest v0.0.2 on 2026-12-29

The Win64 Development package built with UE 5.9.0 via
`Tools/PackageDevelopment.ps1 -EngineRoot <UE_5.9> -ArchiveDirectory Packaged/Win64-Playtest-002`.
The game target uses the installed UnrealGame build defaults so the shared
test-folder setting matches. The project association and include order remain 5.8.

The distribution ZIP contains the packaged Windows runtime, prerequisites and
notices. Debug files and build manifests are excluded. All 41 extracted files
matched their packaged hashes. In that extracted copy, the main menu rendered
at 1280x720, the campaign world loaded, and Attack A retained operation identity
after death and a grounded 50 m redeployment. The First Light packaged listen
test completed four objectives for two local processes. A fresh client inherited
completion and the consumed loot stayed absent. These are automated checks,
with no separate-machine or human gameplay acceptance implied.

## GitHub release launcher on 2026-12-29

The Windows GUI in `Scripts/BrokenHorizonLauncher/GuiLauncher` uses GitHub
Releases and records the verified SHA-256 of each installed game. The first
install is manual. Subsequent downloads can be automatic. The self-contained
EXE and distribution ZIP were built locally under `Builds/Launcher/GUI`.
The isolated live test installed the published 593,797,963-byte First Light
0.0.1 ZIP and recognized the result. The test did not start the game.
See the launcher's README for package layout and verification commands.

## First Light checkout on 2026-12-29

The local branch is `codex/first-light-acceptance` at baseline `c281fbf`.
The project still targets UE 5.8. The Windows Development Editor built with
UE 5.9.0 using an explicit `-EngineRoot`. Project Doctor warned about OneDrive.
The full `Validate.ps1 -RequireTests` run passed build and change review.
The local `AutomationReport-20261229-184307/index.json` recorded 146 passes
without warnings and 9 with warnings (test-world rifle cleanup, rejected
objective transitions and simulated session failures). None failed or skipped.

Two isolated standalone First Light runs forced NorthPass Attack A. Both
recorded death, rapid redeployment 50 m from the objective after about two
seconds, 100 health, enabled input and walkable ground in the same operation.
The second run used the final `Tools/TestAttackRespawn.ps1` checks. See
`Saved/Logs/Codex/Attack_5e9bc1b167804f66a250f3c535edeec6.log` locally.
The next check remains player-controlled PIE as described in
`Docs/Production/ActivePlayableSlice.md`. Remote recovery is also unverified.

## Historical bootstrap identity

| Field | Current value | Evidence |
|---|---|---|
| Project | Broken Horizon | BrokenHorizon.uproject |
| Engine | Unreal Engine 5.8.0 | BrokenHorizon.uproject EngineAssociation=5.8; Project Doctor; Engine/Build/Build.version |
| Platform | Windows | BrokenHorizonEditor Win64 Development build; Visual Studio 2022 toolchain |
| Architecture | C++ runtime/editor modules plus Blueprint/content assets | BrokenHorizon.uproject; Source/BrokenHorizon; Source/BrokenHorizonEditor; Content |
| Runtime module | BrokenHorizon | Source/BrokenHorizon/BrokenHorizon.Build.cs |
| Editor module | BrokenHorizonEditor | Source/BrokenHorizonEditor/BrokenHorizonEditor.Build.cs and Private/BrokenHorizonEditor.cpp |
| Git branch | codex/realistic-gameplay-expansion | git branch --show-current |
| HEAD at bootstrap | ff3ed94ae32dc83a1bf3062958780a8ea7119492 | git rev-parse HEAD |
| Working tree | Pre-existing dirty WIP; preserve unrelated changes | Project Doctor reported 133 changed/untracked entries before this bootstrap |
| Engine root | C:/Program Files/Epic Games/UE_5.8 | Project Doctor and BuildEditor.ps1 |
| Editor target | BrokenHorizonEditor Win64 Development | Source/BrokenHorizonEditor.Target.cs |
| Game target | BrokenHorizon Win64 Development | Source/BrokenHorizon.Target.cs |

## Verified baseline

Project Doctor passed on 2026-08-14 with zero errors and zero warnings. It
confirmed the descriptor, UE 5.8.0 installation, UnrealEditor-Cmd, both target
names, 223 C++/C# source files, all kit files, Git LFS, Unreal ignore/LFS
rules, and the Visual C++ toolchain.

The exact baseline editor command was:

    powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\Tools\BuildEditor.ps1

It passed before any source or documentation edit. The native build resolved:

    Build.bat BrokenHorizonEditor Win64 Development C:/UnrealProjects/BrokenHorizon/BrokenHorizon.uproject -WaitMutex -NoHotReloadFromIDE

The build completed successfully in 14.77 seconds. Its log is
Saved/Logs/Codex/BuildEditor-20260814-022802.log.

The first full automation invocation discovered 101 tests and reached
Automation Test Queue Empty. Its exported report contained 100 successful
tests, one successful-with-warning test, and zero failed tests. The wrapper
incorrectly returned Failed because the Unreal process exit code was null and
the wrapper treated null as nonzero before consulting the report. The wrapper
was corrected to refresh the process and use the exported report when present;
the focused OrderedSequence rerun then passed. After the objective tests were
added, the full suite discovered 103 tests and reported 101 successes, two
successes-with-warnings, zero failures, and zero tests not run. The report is
Saved/Logs/Codex/AutomationReport-20260814-023959. The strict report gate now
requires a complete exported summary (failed, notRun, and inProcess fields);
missing or incomplete reports fail instead of passing on log heuristics.

Validate.ps1 -RequireTests -SkipReview passed on 2026-08-14. It completed
Project Doctor, the incremental editor build, and the full 103-test suite with
testsStatus=Passed. The default Validate.ps1 -RequireTests gate reaches
ReviewChanges but remains blocked by the dirty-checkout baseline: the report
contains the nine pre-existing tracked new-blank-line-at-EOF findings plus
additional whitespace findings in pre-existing untracked/user files.
generatedPathCount is zero, and the bootstrap files themselves have no
diff-check findings. Those unrelated files were not normalized. The final
skip-review run report is Saved/Logs/Codex/AutomationReport-20260814-032009;
Saved/Logs/Codex/validation-latest.json records success=true,
testsStatus=Passed, and reviewStatus=Skipped. A separate default run at
02:59:15 reached ReviewChanges and failed as expected because of the
dirty-checkout findings; review-latest.json recorded 24 diff-check findings
and zero generated paths.

## Verified gameplay architecture

- The runtime module directly declares Core, CoreUObject, Engine, PhysicsCore,
  InputCore, EnhancedInput, AIModule, NavigationSystem, StateTreeModule,
  GameplayStateTreeModule, DeveloperSettings, UMG, Slate, SlateCore, Niagara,
  Json, OnlineSubsystem, and OnlineSubsystemUtils dependencies in
  Source/BrokenHorizon/BrokenHorizon.Build.cs.
- The editor module directly depends on BrokenHorizon, Landscape, and Foliage,
  with UnrealEd private dependency in
  Source/BrokenHorizonEditor/BrokenHorizonEditor.Build.cs.
- Source/BrokenHorizon.Target.cs and Source/BrokenHorizonEditor.Target.cs use
  BuildSettingsVersion.V7 and EngineIncludeOrderVersion.Unreal5_8.
- Config/DefaultEngine.ini sets the game default map to
  /Game/BrokenHorizon/Maps/L_MainMenu and the global game mode to
  /Game/BrokenHorizon/Core/BP_BHGameMode.BP_BHGameMode_C. Config/DefaultGame.ini
  includes L_MainMenu, L_FirstLight_Graybox, and L_BrokenHorizon_World in the
  gameplay/cook configuration.
- ABHCharacter is the main player integration owner. Its constructor creates
  the objective, health, injury, and weapon components. BeginPlay creates the
  local-player objective, interaction prompt, ammo, combat-status, subtitle,
  and related widgets when their class properties are assigned.
- Enhanced Input flows through ABrokenHorizonPlayerController default mapping
  contexts and ABHCharacter runtime action/mapping setup. The authored content
  includes Content/BrokenHorizon/Input/IMC_Player and IA_Move, IA_Look,
  IA_Jump, IA_Crouch, IA_Sprint, IA_Interact, IA_Fire, IA_Aim, IA_Reload, and
  IA_Pause.
- ABHMainMenuGameMode owns the main-menu widget. The player controller owns
  optional mobile controls. ABHCharacter owns the gameplay widget instances.
- UBHInteractable and IBHInteractable define the interaction contract.
  ABHCharacter::UpdateInteractionPrompt and
  ABHCharacter::ExecuteInteraction validate actor validity and interface
  implementation before calling an IBHInteractable Execute_* function.
- ABHDoor is a replicated interactable. Its authority-only interaction handles
  locked/unlocked/open state, RequiredKeycard, breaching-charge state, the
  UnlockSecurityDoor objective, and PersistenceID-based save/restore.
- ABHKeycard is a replicated authority-only interactable. It calls
  ABHCharacter::CollectKeycard for player-controlled characters, completes the
  FindRedKeycard shared objective, and destroys itself after a successful
  collection.
- UBHObjectiveComponent is a replicated, no-Tick actor component owned by
  ABHCharacter. StartRuntimeMission, CompleteObjectiveByID, FailMission,
  RestoreRuntimeMissionState, and ClearMissionState provide deterministic
  state-transition APIs. The source test
  BrokenHorizon.Gameplay.Objectives.OrderedSequence already covers ordered
  completion, out-of-order rejection, replicated fields, mission completion,
  and clearing. The added
  BrokenHorizon.Gameplay.Objectives.FailureState and
  BrokenHorizon.Gameplay.Objectives.RuntimeRestore tests cover the safe
  terminal-failure and runtime-restore seams.
- UBHWeaponComponent and ABHRifle already implement the weapon foundation;
  weapon implementation is not a planned-empty system. Existing code covers
  authoritative magazine/reserve state, reload, fire mode, heat, hitscan,
  replication, and presentation hooks. ABHRifle references the First Light
  weapon-fire, indoor/outdoor tail, dry-fire, and reload sound assets.

## Known gaps and boundaries

- The generic interaction guard is source-verified but has no direct
  deterministic test because the dispatch helper is private and the normal
  path depends on an authoritative camera trace. Do not add a test-only public
  API or fake a dispatch assertion.
- There is no safe direct unit test for ABHDoor or ABHKeycard missing/wrong/
  correct keycard behavior. The current behavior depends on actor authority,
  player-controlled actors in a UWorld, map PersistenceID values, transforms,
  and shared objective dispatch. Keep this as First Light integration/manual
  coverage until a generally useful access-policy seam is intentionally
  designed.
- Reflection flags prove that objective and door fields replicate; they do not
  prove packet delivery, reconnect convergence, client HUD refresh, or
  multiplayer timing.
- The editor target build passes, but the target lists BrokenHorizon in
  ExtraModuleNames while the descriptor declares BrokenHorizonEditor. Whether
  editor-only Blueprint library functions are loaded in the editor remains an
  explicit Editor verification item.
- C++ and asset-path existence do not prove Blueprint assignments, map actor
  placement, navigation coverage, widget layout, audio balance, interaction
  feel, or visual quality. Those remain PIE/editor gates.
- The checkout includes pre-existing modified source, tests, scripts, maps,
  localization, binary assets, and untracked accelerator/world-kit material.
  None of those files were reset, cleaned, or replaced.
- ReviewChanges checks both tracked diffs and untracked text files. The current
  dirty checkout has the nine pre-existing tracked EOF findings plus
  pre-existing untracked/user whitespace findings; the bootstrap files pass
  that check and generatedPathCount remains zero. This is a dirty-checkout
  review blocker, not a build or test failure.

## Current active milestone

**Verified Codex development baseline.** The repository is buildable and its
headless automation workflow now understands the real project test report.
The next slice is First Light interaction/operation-route acceptance and
manual editor verification, not a new weapon foundation.

## Validation record

| Date | Commit/branch | Project Doctor | Editor build | Automation | PIE/manual | Notes |
|---|---|---|---|---|---|---|
| 2026-08-14 | codex/realistic-gameplay-expansion / ff3ed94a... | Passed, 0 errors, 0 warnings | Passed before and after the test addition | Final full suite: 103 discovered, 101 success, 2 success-with-warning, 0 failed, 0 not run | Pending | Validate -RequireTests -SkipReview passed; default review is blocked by pre-existing tracked and untracked whitespace findings |

## Progress log

- 2026-08-14: Verified UE 5.8.0 descriptor, targets, modules, source
  ownership, input/UI/interaction/objective/weapon paths, and existing
  automation conventions.
- 2026-08-14: Project Doctor passed; pre-edit editor build passed.
- 2026-08-14: Fixed the tooling-only null-process-exit/report classification
  in Tools/BH.Common.ps1 and Tools/RunTests.ps1.
- 2026-08-14: Added deterministic objective failure and runtime-restore
  automation tests in
  Source/BrokenHorizon/Private/Tests/BHObjectiveStateTransitionTests.cpp;
  the focused objective filter passed.
- 2026-08-14: Full post-change automation passed with 103 discovered tests,
  zero failures, and zero tests not run.
- 2026-08-14: Hardened the test runner to reject missing/incomplete exported
  reports and hardened change review to inspect untracked text files while
  preserving the existing dirty-checkout findings.
