# Road to the two-player alpha

**Pre-alpha, 31 December 2026.** First deliver a repeatable First Light session
for two people, including the counterattack and return to staging. Then build
the six-sector campaign. G5 requires a fresh pair to complete that campaign
with the supported builds and controls. A0 and G2 are still open.

Read the [alpha GDD](../Broken_Horizon_Alpha_GDD_v3.md) or [Word edition](../Broken_Horizon_Alpha_GDD_v3.docx).
Use the [editable timeline and playtest register](outputs/01a2c9e4-a366-75c1-bb80-f716339aee5e/Broken_Horizon_Alpha_Timeline.xlsx)
to adjust the schedule. [The next four tasks](../ROADMAP.md) lead to the first run.

## Baseline at 20 hours per week

The dates below assume one developer starting Monday 4 January 2027 and five
equal working days each week. They are internal forecasts. A second tester must
be available. The plan includes the developer's test time and assumes no holiday
or approval delays. It gives 283 hours to implementation and preparation,
165 to testing and 112 to fixes and retests. Total effort is 560 hours.

| Phase | Weeks | 2027 forecast | Hours | Exit decision |
| --- | --- | --- | ---: | --- |
| A0 | 1 | 4–8 Jan | 20 | Agree on the test matrix and first content choices. Confirm the smoke count and Western FOB HUD fixes on both screens. |
| A1a | 2–4 | 11–29 Jan | 60 | Two humans complete the opening and defense, trade responsibilities and agree on the turn-two result. |
| A1b, G2 | 5–8 | 1–26 Feb | 80 | Check both hosting modes, actual controls, reconnect, audio, visuals and performance in an approved build. |
| A2, G3 | 9–13 | 1 Mar–2 Apr | 100 | Dovren, North Pass and Korona support Attack, Defense, Raid and a short eligible Resupply run. Save and restore a changed order. |
| A3, G4 | 14–19 | 5 Apr–14 May | 120 | Add Western FOB, South Bridge and Eastern Depot. Prove 12 directed trips, a four-road delivery and recovery from interrupted travel. |
| A4 | 20–23 | 17 May–11 Jun | 80 | Reach all-friendly victory and loss of headquarters. Recover from a nonterminal shortage. Measure two campaign paths. |
| A5 | 24–27 | 14 Jun–9 Jul | 80 | On an approved private build, check clean install, two remote setups, impairment, reconnect, a two-hour soak and targeted regressions. |
| A6, G5 | 28 | 12–16 Jul | 20 | A fresh pair follows the guide on the exact candidate. Record issues, versions, save compatibility and the decision to share privately. |

**Reforecast after tasks 01–04.** Record actual hours in Work, compare
the results with the estimate, then revise remaining work and reserve.
Timeline calculates dates sequentially. A blocked task keeps its place
until its dependency is resolved. If the first 80 hours run long, move
the following milestones. Keep operations, recovery and retests in scope.

**Decisions that can move the dates.** Tasks 07 and 24 need package approval.
The current installed UE 5.9 configuration lists Game and Editor for Win64 x64.
The project has no Server target. Confirm the dedicated-server delivery path
before budgeting a packaged server run. Select a hostile raid site, a friendly
short-haul receiver, final corridor transport and measurable hardware budgets.
These dependencies can extend the forecast.

**Starting point.** Both local multiplayer modes loaded the
[dressed level](FirstLight_Fab.md). The [progress record](Alpha_Progress.md)
covers aid, recovery and the return to staging. Once the host finishes
reading, either player can request the counterattack. The server charges
10 supplies once. Check that early requests wait for a fresh press.

Track these risks in Playtests before signing off G2. Two people still
need to navigate both lanes, recover, complete the return and swap jobs.
Log the first missed cue, repeated load failures and any frame or memory
spike. Earlier package captures missed provisional budgets. A listen
observer briefly saw the launch 1.24 m behind the server in editor testing.

**River scope.** The [launch](Alpha_Progress.md#the-north-lane-and-the-river)
is optional in First Light. The two scripted crossings left the 15 supplies
on board. G3 needs a friendly receiving point, a receipt and a saved stock
change. G4 still needs the four-road delivery.

### Test the cost of resistance at G3

After G2, repeat the same eligible raid from one starting save. Compare
a clean escape with exposure. Track civilian support, pressure, remaining
people and stock, then reload and have each player explain what changed.
Try a supply delivery and an aid order with limited stock. A report must
account for the actual debit, route and availability of the next order.

[The art register](FirstLight_Fab.md) covers 47 free listings for the local
level, including the rifle, uniforms, stores, riverbank and patrol at Rally.
[The rescue under smoke](Alpha_Progress.md#under-fire-at-rally) passed in
a scripted pair. Ask new players to identify the patrol from each lane and
describe what changes when its gun drops. Use documented scans or
artist-made content. Exclude AI-generated media.
Recheck the sight, moving limbs and apparent cover at play distance.
Keep a GPU warning or a misleading cover edge open until reproduced and fixed.

## Document ownership and gate names

This file owns alpha execution order and acceptance gates. The unaccepted
[Alpha Manifest](Alpha_Manifest.md) supplies reviewable content/support candidates; A0 remains open. The
[Module Implementation Plan](ModuleImplementationPlan.md) retains the detailed
backlog; [Alpha Progress](Alpha_Progress.md) owns verified delivery evidence.
The [content inventory](Broken_Horizon_1.0_ContentInventory.md) and
[operation matrix](Broken_Horizon_1.0_OperationMatrix.md) remain production records.

Use the canonical [GDD-12 Production Roadmap](../GDD_Modules/GDD-12_Production_Roadmap.docx):
G0 foundations, G1 networked First Light, G2 vertical slice, G3 three-sector
prototype, G4 content production, G5 Alpha, G6 Beta, G7 release candidate.
The [legacy GDD](../Broken_Horizon_GDD_v2.md) uses G4 as release-candidate shorthand;
use the GDD-12 gate names above for current decisions.
A0-A6 below are work packages toward G5, not replacements for canonical gates.

## Evidence from earlier builds

- Delivered checkpoints: `4a77387` combat HUD readability, `7de8bf3` Defense A,
  and `9b4cd86` same-process reconnect. Reuse their working systems and scoped proof.
- Preceding roadmap baseline suite: 127 tests, comprising 125 successes and two expected-warning
  successes, with zero failed/not-run/in-process:
  `Saved/Logs/Codex/AutomationReport-20260905-103902/index.json`.
- The preceding Readability Development package passed the four-objective First Light
  route and an inspected packaged 720p HUD capture. Details and limits are in
  [Alpha Progress](Alpha_Progress.md).
- These are prior-checkpoint results, not new validation of the resumed A1 slice. They do not prove the
  complete campaign, all earlier canonical gates, packaged multiplayer, or physical play.
- Defense A lifecycle/Continue already passes its fixture. Remaining facility art
  and manual tactical quality should reuse that proof rather than rebuild the runtime.

## Required alpha player outcome

A squad must be able to start a fresh campaign in a connected limited region and
complete this loop using actual controls and included content:

**Prepare -> deploy -> traverse -> fight and handle casualties -> extract/debrief
-> treat, recruit, resupply, and save -> choose the next operation.**

- [ ] Attack, Defense, Raid, and Resupply are all playable operation families.
- [ ] Forces, gear, resources, transport, and world state persist across operations.
- [ ] World state changes the operations available and their consequences.
- [ ] Campaign victory and defeat/recovery are reachable without debug intervention;
      supply loss cannot create an unrecoverable accidental progression dead end.
- [ ] Every promised multiplayer configuration supports objectives and world-state
      convergence, late join, reconnect, host recovery, and travel.
- [ ] All included routes, facilities, interactions, and combat spaces are reachable,
      readable, and usable in actual play.

Authored content is an alpha dependency. The alpha manifest must enumerate included
world spaces, weapons and first-person arms, enemy assets, animation sets, audio,
VFX, and transport, with ownership/source, integration state, and acceptance proof.
Accept each row in its actual gameplay context: enemy/interaction silhouettes,
weapon handling, locomotion and casualty feedback, route readability, sound cues,
and effects must support player decisions. Use
[Art Direction](../../Documentation/Art/ART_DIRECTION.md) and First Light target
quality as the template. Explicitly documented nonblocking temporary art may remain;
missing functional feedback or unreadable enemies cannot be dismissed as polish.

Full 1.0 arsenal breadth, final M8 quantities, all eight A/B operation variants,
the broader 1.0 region, and optional escort/rescue are not
automatic alpha prerequisites. Their obligations remain in the
[1.0 Roadmap](Broken_Horizon_1.0_Roadmap.md) and inventories. Include them in alpha
only through an explicit manifest decision; retain all four required families.

## Agreed scope and remaining A0 decisions

The squad size, region size and weekly capacity follow [D-025](../DECISIONS.md).
A0 must still select playable sites, content and supported configurations.

| Item | Proposed working target | Lock and acceptance record |
| --- | --- | --- |
| Region | Six connected sectors | Use the six strategic defaults. Confirm the physical sites and all six reciprocal links. |
| First campaign | 4-6 hours | A0 states pacing assumptions; A4 measures an actual fresh campaign. |
| Squad | Two players | Host and guest or two clients on a separate server. Larger groups are outside the estimate. |
| Hosting | Listen and dedicated paths are required by G2 | A0 explicitly names the supported alpha topologies, recovery behavior, and travel settings; unresolved scope is a gate, not an implicit omission. |
| Performance | Hardware, resolution, preset, frame-time and memory budgets | Lock measured targets at A1; repeat representative worst-case measurements at A5. No FPS promise is inferred here. |
| Network endurance | Real remote runs, impairment cases, and two-hour soak | A0 defines scenarios; A5 records results. These are existing gate obligations, not current passes. |

The [Module Implementation Plan](ModuleImplementationPlan.md) and canonical
[GDD-12](../GDD_Modules/GDD-12_Production_Roadmap.docx) provide the planning context.
Keep the forecast separate from any public release commitment.

## Ordered milestones

Milestone gates remain open. A1a and A1b divide the existing A1 work into
a playable session and a quality review. Reuse prior results when the
tested content and assumptions still match.

| ID | Dependency and status | Concrete deliverable | Exit proof |
| --- | --- | --- | --- |
| A0 Scope and support lock | First; open | Named alpha content manifest, supported player/topology/settings matrix, four required families, save/recovery expectations, and explicit deferred 1.0 items. | Every included row has an owner, integration dependency, and player-facing acceptance check; working scope accepted before content multiplication. |
| A1 First Light quality and G2 acceptance | Q2 and bounded topology matrix verified; full gate open and A0 scope lock required | Accepted world/combat/UI template with readable lighting, actual controls, coherent weapon/arms/enemy/animation/audio/VFX, measured performance targets, and multiplayer vertical slice. | Two-player natural First Light play plus visual/input review; listen AND dedicated functional paths with packaged clients hosting/joining as appropriate, reconnecting, and completing an operation; first-quality hardware/preset/frame-time/memory record. |
| A2 Connected prototype and four families | A0 plus A1/G2 acceptance; open | Connected three-sector prototype with Attack, Defense, Raid, and Resupply proving the full preparation-to-next-operation loop. | Natural operation routes, traversal, casualty handling, extraction/debrief, logistics, saves, and world-state consequences; reuse existing Defense A fixture evidence. |
| A3 Included regional content and logistics | A2; open | Playable alpha manifest across the included region, authored facilities/routes and required content, functioning movement of personnel/supplies/transport. | Every included inventory row reachable and accepted; corridor delivery/casualty recovery, transport persistence, and no supply dead ends. |
| A4 Complete campaign progression | A3; open | World-state-driven progression from fresh campaign to victory and a meaningful defeat/recovery path. | Recorded complete campaign run, deliberate setbacks, persistence checks, measured first-campaign duration, and no debug intervention. |
| A5 Packaged acceptance | A4; open | Supported multiplayer/recovery/travel, performance and actual-player acceptance in a fresh package. | Every promised configuration, real remote/impairment cases, two-hour soak, late join/reconnect/host recovery, budget measurements, and clean-install play. |
| A6 Alpha candidate handoff | A5; open | Versioned candidate, final validation/review, known issues, tester instructions, save compatibility statement. | Release checklist below satisfied; candidate reproducible and ready for the explicitly authorized testing audience. |

Content production begins alongside A2 only after A1/G2 multiplayer vertical-slice
acceptance and approval of the first template and manifest. This preserves the
Module Implementation Plan prerequisite. Integrate independent manifest rows in parallel where safe;
A3 closes regional coverage rather than postponing all art/content until the end.
Do not require a full repository audit or repeat all previously green tests before
starting the next bounded task; rerun proof when changed dependencies warrant it.

## Prior recovery, logistics and performance evidence

These notes retain the scope of their original checks. For current UE 5.9
settings and unresolved defects, use [Project State](../PROJECT_STATE.md).

Recovery delivery `71dd1ac875eac6015a47d4aa59cf03a598982180` is pushed and remote-SHA verified.
The bounded A1 session-recovery slice is Verified with Editor and packaged evidence: rejected travel,
no-match Join, actual button events, real host loss, and same-client direct Join
retry without hidden Leave. Build, six targeted tests (two expected-warning
successes), 59 parser cases, and four-file review pass; see [Alpha Progress](Alpha_Progress.md).
Fresh package and packaged recovery pass. SameProcessReconnect crashed during the
retained client's second First Light load with EXCEPTION_ILLEGAL_INSTRUCTION;
the exact unchanged retry passed all 18 assertions, but the first crash remains an
open intermittent reload-reliability finding with no supported cause or hardware
attribution. Final Validate passed with 132 tests (128 successes/four warning-successes)
and an up-to-date build; final review found no supported blocker in the unchanged
four files. The crash cannot be declared unrelated or resolved; its reliability
finding and full A1/G2 remain open. Bounded Continue restoration is now Verified:
the Blueprint boolean acceptance signature is preserved, native completion waits for
actual save apply, and checkpoint protection begins before initial host travel and
persists through failure. Successful apply or explicit successful New Game reset
releases protection; failures retain their reason on the actionable menu. Five
Persistence.Load and seven Session tests, 74 parser checks, Editor and fresh packaged
13-phase Continue fixtures, packaged session-recovery regression, focused Editor
host/transport/travel regression, cumulative review, and final 138-test Validate pass.
Per-run primary/backup checkpoint bytes stayed unchanged through failure and retry.
See [Alpha Progress](Alpha_Progress.md) for exact reports and scope. This proves a
pre-apply failure path, not partial rollback; NullRHI/bound button events do not prove
physical controls, rendered appearance, natural pickup/removal, or internet operation.
Physically activating ordinary Continue on a real checkpoint and inspecting restored
HUD/state/presentation remains the quick manual gate. No user-induced fault is required.
Continue delivery `23ce431bee47cf9bf5b26b6d3592c30fd2520c68` is pushed and remote-SHA verified.
Current Q5 water geometry is **Code-complete; quick Editor/PIE validation remains**.
The read-only schema-2 inventory exposed six authored 4200/900/120 water extents
whose old volume was 5000/1600/120 and visual footprint half that size. Construction/
post-registration synchronization now uses actual assigned-mesh bounds, including
its offset center, while preserving actor identities, rotation, profiles, raw authored
values, and .02 Z scale. Post-fix inventory and ordinary Editor/packaged runtime
geometry pass; three water tests, fresh package, scoped review, and final 141-test
Validate pass. The map hash is unchanged. Exact reports are in Alpha Progress.
Inventory completion does not imply raw transport-property coverage, uniqueness,
passability, rendered appearance, crossing, or delivery. The next quick manual step
is overhead water-volume/visual comparison and one Simulate inspection, stopping
without saving. No Blueprint connection or asset write is required for this check.
Six overlapping actors share a WaterID; the boat retains 90-degree pitch at observed
normal startup, and no authored or sampled-startup receiving stations were found.
Station observation is limited to the recorded 3.199/3.760-second window. These remain
separate content/approval work; synthetic-station/teleport integration is not an
authored corridor acceptance test. Full Q5 and G5 Alpha remain open, as does the prior
unexplained First Light reload crash. Do not infer a content repair authorization.
Performance checkpoint `ae20a5238db84418836419dff2aa06a3776be118` is pushed and
remote-SHA verified; its three valid captures still fail provisional budgets.
The earlier UE 5.8 installation lacked Server distribution support. Packaged dedicated delivery
requires an approved server-capable source/custom engine installation, not a metadata
workaround. No Server build was attempted. A0/Q1/actual-control gates remain open.

## Active A1 task queue

The local Q1 pass is available for Q3. The historical Q2 vitals fix remains
verified within its tested settings. Smoke count and Western FOB overlap
need separate regression checks. A0 and G2 precede regional production.

| ID | Scope and dependency | Done when |
| --- | --- | --- |
| Q1 First Light presentation | Local art and return light saved in UE 5.9. The earlier standalone lighting repair was not used. See [local setup](FirstLight_Fab.md). | Compare the route in both views. Accept threat visibility, cover edges, route cues, scaled HUD and performance with actual players. |
| Q2 HUD scale edge | Verified bounded delivery: final source/rendered/package evidence confirms four actual vitals bindings grouped, 150% edge overflow fixed, 80% safe bounds initialized before Slate, and strategic/field/transport text clear of vitals. Long field context wraps with its background. Independent of Q1 approval. | Actual bars remain within the safe area at supported scales/resolutions; existing medical/ammo readability remains intact. |
| Q3 Actual First Light controls | Open. Two offscreen players completed the shared card, door, combat, reload, extraction and report on loopback. Both Editor hosting modes added field aid and respawn to that route. The opening remained on turn zero past 120 seconds. A player host and new guest recovered both report checkpoints in separate runs. | Two people complete the route through Strategic Command and return to the field. Check combat prompts and medical treatment, compare reports and record any control, sound or visual issues in the [Editor handoff](../EDITOR_HANDOFF.md). |
| Q4 Natural Attack A | FirstLightAttackA has five guards and eight cover points. The strategic North Pass and physical marker are distinct concepts; inspect the actual deployment route. | Players deploy, navigate, fight naturally, secure, and debrief with correct world-state consequence; the older deterministic completion hook does not count as natural combat proof. |
| Q5 Logistics corridor | Western FOB -> Eastern Depot, including FirstLightWaterRoute01 and FirstLightWatercraft01; use existing transport/logistics paths. | Boarding, crossing, delivery, casualty recovery, and subsequent save/reload work through actual play without supply/progression dead ends. |
| Q6 Natural Raid A | Depot patrol, sabotage, and exfiltration through the authored route. | Natural patrol/combat or avoidance, sabotage result, extraction/debrief, and campaign persistence are demonstrated with readable facility/interaction cues. |

## Earlier Q2 and hosting checks

Computer Use initialization, retry, and clean-reset third attempt all failed before
any game input: `windows sandbox failed: helper_unknown_error: apply deny-read ACLs`.
No custom input workaround was used. Actual controls and human-feel acceptance
remain open; automated source, rendered, and packaged validation can proceed.
Q2 is Verified: final build/127-test suite/review, seven normal HUD frames, First
Light/Defense A regression, all ten fresh Defense A images, and the fresh Vitals
package with four-objective route and inspected 720p HUD150 pass; see
[Alpha Progress](Alpha_Progress.md). Q2 commit
`58d2380f524dff9812e204d42222d2d0d97f11b9` was pushed to
`origin/codex/first-light-acceptance`; its remote SHA was verified.
Bounded First Light topology coverage is Verified: preserved Editor default,
hybrid Editor dedicated server with packaged remotes, fully packaged listen, and
packaged standalone. The final 127-test suite, scoped review, fresh topology package,
and eight negative cases pass; exact reports are in [Alpha Progress](Alpha_Progress.md).
The validated delivery is tracked by active development-branch history.

This is NullRHI same-machine direct-loopback objective/loot/ammo/rejoin and actual
widget-state proof, not new pixels, physical input, session-menu/debrief flow,
remote-internet play, or a packaged dedicated-server executable. Optional inventory
transfer and weapon-role modes were not rerun. Q2 visual evidence remains separate.
The manifest support rows remain candidates; unanswered A0 scope, full A1/G2,
performance, content, actual controls and Q1 player review remain open.
The recorded strategic graph still needs physical traversal checks.

The topology update was delivered as `1df892b9e9c2b85929ae29cb586fdf3191790e96`
(pushed and remote SHA verified). The completed bounded measurement slice covers Editor compatibility
and packaged first/repeat runs on the same local hardware/configuration: First Light
eight-step, two-loop traversal, 1080p D3D12, unique UserDirs, owned CSVs, and observed
effective settings. All captures are valid: Editor fails primitives and two streaming
budgets; each packaged run fails primitives only. Final review and 45 parser cases
pass; final Validate also passed with 127 tests and an up-to-date build. Exact reports/commands are in Alpha Progress. Provisional budgets are
not accepted promises; boot capture/180-frame prefix does not establish cache warmth,
and differing August reports cannot support an old-versus-new improvement claim.

The [operation matrix](Broken_Horizon_1.0_OperationMatrix.md) still has all eight
A/B rows in progress for authored/manual criteria. Do not schedule already
implemented runtime systems again or require all eight variants for alpha without
manifest adoption. Defense A needs facility art/manual tactical quality, not a
repeat implementation of its accepted lifecycle.

## Working cadence and task card

During active development, select the next unpassed gate and one playable
slice. Assign read-only exploration and architecture review when needed, one
production writer, and one execution owner. Build a coherent change, collect
scoped proof, then run the applicable final automated gate and scoped review.
Record exact evidence and remaining manual limits in [Alpha Progress](Alpha_Progress.md).
Commit and push each completed scoped update under standing user permission;
preserve unrelated WIP. No recurring automation or build is started by this plan.

If asset approval blocks a task, choose an independent ready task. Do not assume elapsed time or planning approval grants asset authorization.
Review this plan after each gate and weekly while actively working; adjust sequence
using evidence without silently changing the accepted alpha manifest.

Use this compact task card for execution:

- **ID / gate / player outcome:**
- **Owned files / writer / execution owner:**
- **Dependencies / accepted scope / unresolved approvals:**
- **Proof:** exact command, report/capture, pass/fail, and evidence boundary.
- **Remaining manual checks / known issues:**
- **Commit / pushed branch:** completed scoped delivery only.

## Alpha candidate release checklist

- [ ] Fresh complete campaign reaches victory and exercises defeat/recovery.
- [ ] Every included alpha inventory row is playable, reachable, and accepted.
- [ ] Inventory, forces/casualties, resources, transport/logistics, and world state persist.
- [ ] Every promised multiplayer configuration passes real remote play, impairment,
      late join, reconnect, host recovery, travel, and the defined two-hour soak.
- [ ] Actual controls, UI/scrolling, navigation, low-light readability, and agreed
      hardware/resolution/preset/frame-time/memory budgets are accepted.
- [ ] No critical campaign stopper, save loss, desynchronization, or crash remains.
- [ ] Final registered tests and scoped review pass for the stable candidate.
- [ ] Fresh versioned package passes clean-install startup and the required campaign route.
- [ ] Known issues, tester instructions, supported configurations, and save compatibility
      are recorded with the candidate and exact evidence references.

Beta (G6) and release candidate (G7) follow alpha. This roadmap grants no public
release, packaged-build distribution, or default-branch merge permission.
