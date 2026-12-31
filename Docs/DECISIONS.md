# Broken Horizon - Durable Decisions

Record new choices with date, status, rationale, consequences, and affected
systems. Repository evidence can update an existing decision without creating
a new one.

## D-001 - Engine and platform

- **Accepted 2026-12-30** on the owner's request. The Windows project now
  targets Unreal Engine 5.9. The previous 5.8 baseline from 2026-08-14 is
  superseded. Recent playtests were already using a 5.9 override.
- `BrokenHorizon.uproject` and `Config/ProjectManifest.json` specify 5.9.
  Both targets use `BuildSettingsVersion.V8` and `EngineIncludeOrderVersion.Unreal5_9`.
  Use a Windows runner labelled `unreal-5.9` and set `UE_5_9_ROOT` for a custom CI install.
- The change does not require resaving assets or changing plugin versions.

## D-002 - C++ and Blueprint split

- **Status:** Accepted.
- **Decision:** Keep durable gameplay state, rules, and reusable architecture
  in C++; use Blueprint for asset assignment, animation, audio, VFX, layout,
  and tuning.
- **Consequence:** C++ exposes deliberate presentation hooks while Blueprint
  remains thin.

## D-003 - Binary asset safety

- **Status:** Accepted.
- **Decision:** Never hand-edit .uasset or .umap files.
- **Consequence:** Binary changes require Unreal Editor automation that is
  actually available or exact manual handoff steps.

## D-004 - Incremental validation

- **Status:** Accepted.
- **Decision:** Use incremental editor builds during development and the full
  validation script before completion. Clean builds are evidence-driven
  exceptions.
- **Consequence:** Faster iteration without routinely destroying useful
  generated state.

## D-005 - Agent coordination

- **Status:** Accepted.
- **Decision:** Parallelize read-only exploration; allow only one writer on
  overlapping files.
- **Consequence:** Faster mapping with fewer conflicting edits.

## D-006 - Interaction dispatch invariant

- **Status:** Accepted and source-reverified 2026-08-14.
- **Decision:** Validate object lifetime and UBHInteractable implementation
  before every interaction Execute_* call.
- **Evidence:** ABHCharacter::UpdateInteractionPrompt,
  ABHCharacter::ServerInteract, and ABHCharacter::ExecuteInteraction.
- **Consequence:** The invariant remains a code-review target. Direct test
  coverage waits for a generally useful seam or a real world-backed fixture.

## D-007 - Source control

- **Status:** Accepted.
- **Decision:** Track Unreal binary assets with Git LFS, ignore generated
  Unreal output, and never auto-commit from setup tooling.
- **Consequence:** Local checkpoints remain intentional and reviewable.

## D-008 - Automation report authority

- **Status:** Accepted 2026-08-14.
- **Decision:** When UnrealEditor-Cmd completes and exports a complete
  automation report but Windows exposes no usable process exit code,
  RunTests.ps1 uses the report's failed/test/notRun/inProcess counts instead
  of treating a null exit code as a failure. A missing or incomplete report is
  a failed run; an exported report with zero tests is NoTests.
- **Rationale:** The pre-test-addition project completed all 101 discovered
  tests, but the original wrapper false-failed on a null process exit code.
- **Consequence:** The report and logs must be retained and inspected; actual
  nonzero process exits, timeouts, incomplete reports, and report failures
  still fail the gate.

## D-009 - Untracked-file review

- **Status:** Accepted 2026-08-14.
- **Decision:** The default ReviewChanges.ps1 path checks untracked text files
  with the same whitespace/conflict-marker rules as tracked diffs while
  excluding generated folders and Unreal binary assets from that text pass.
- **Rationale:** Codex bootstrap documents, scripts, and tests can be
  untracked in an inherited checkout, so tracked-only diff checks would miss
  defects in the files being prepared.
- **Consequence:** A dirty checkout can expose additional pre-existing
  untracked whitespace findings. They remain review blockers until the owner
  intentionally normalizes or scopes that unrelated work.

## D-010 - Campaign routes for new deployments

Accepted 2026-12-29. `ABHOpenWorldOperationDirector::ResolveOperationVariationIndex`
selects A or B using the uppercase sector name and operation type. Unreal's
internal name indices depend on load order. The stable selection lets the war
map and director agree across sessions. New operations can differ from older
builds. Saved operation snapshots retain their stored route and center.

The map and director share the authored destination, activation radius check
and force modifiers in `Private/BHOperationDestination.cpp`. Recon, resupply,
escort and rescue bypass the director and use their sector for the map preview.

## D-011 - Returning operation support

Accepted 2026-12-29. Support that survives an operation can deploy again.
The campaign saves these soldiers separately from the permanent field squad
so continuing a mission never grants free recruits. Veterans fill the normal
support slots first. A smaller assignment leaves the others at staging.
Vacancies filled by local troops receive new identities.

Schema 62 adds an operation roster and the deployed count. Older saves can
still restore the number of active soldiers. Their earlier combat resources
and identities cannot be recovered. The director restores an active order
from its snapshot. Only a new deployment charges the operation cost.

## D-012 - Live operation casualties

Accepted 2026-12-29. The operation director debits each source sector
when a soldier dies. This lets a mid-wave checkpoint retain the effect
on supplies, strength and garrison. The previous assault log showed a
second debit for all nine deaths at victory.

On success or failure, the character now records the totals as one
war event. Direct callers that have no live director can still use
`UBHWarSubsystem::ApplyOperationCasualtyResult` to apply a batch.
Older checkpoints retain the balances they already recorded.

## D-013 - South Bridge in solo First Light

Accepted 2026-12-30. The offset attack marker lies off the playable floor.
The marker creates an overlap trigger. Deployment or restoring a player
at the site adds the crossing and navigation bounds before movement.
Registering them at map start put a soldier from the original compound
formation on the disconnected east bank during a rendered test. The same
marker supplies the destination for command, deployment and restore.
An east bank insertion is constrained to the road. A paid order already
on the crossing keeps its saved position.

This change is limited to the solo First Light prototype. It uses project
materials and native components, so no binary map, asset conversion or
save version change is required. Replace the temporary geometry and its
navigation volume together when an authored crossing takes over.

## D-014 - Prepare at the captured west bank

Accepted 2026-12-30. A new solo First Light defense of friendly South
Bridge reuses the captured checkpoint. The old Defense B marker is
45 m away on a separate pad. Orders already saved there keep their site.

The preparation window runs for 20 seconds on the existing wave timer.
The squad may keep its current kit or pay for service once from South
Bridge stock. Staging and service are separate transactions. Only living,
nearby support who need service add to the price. The existing recovery
discount and difficulty apply. Player health still requires first aid.
The timer, two site and service flags, support state and balances travel
in the checkpoint. Schema 63 defaults both new flags to false on older
saves. A reload resumes the saved time and cannot reopen a used crate.

## D-015 - A captured sector can trigger a counteroffensive once

Accepted 2026-12-30. When a faction loses its last sector and a neutral
sector remains, the counteroffensive can add a garrison and spend ten
supply. Check this when the simulation or the player displaces an owner.
Keep `UBHWarSubsystem::RecalculatePriority` free of this mutation. It also
runs during save restoration, order selection, and supply transactions.
A rendered fifth victory went from 61.50 to 51.50 supply on load when
priority selection replayed the charge. Keep the balances stored in
existing saves. There is no record of every old charge to refund safely.

## D-016 - First Light depot approach

Accepted 2026-12-30. The generic offset attack marker put the next
objective at the player's feet on the captured bridge. The authored
depot also has no approach floor. For a solo Eastern Depot attack, use
the apron in front of the existing `FirstLightRaidA` facility. Leave the
raid's order type and rules intact. The temporary yard shares site
rendering, collision, navigation and field pickup presentation with
the bridge. A crate at the gate charges the friendly staging sector.
The guards are already in position. The case closes after use or on
clearing the first wave. Schema 64 tracks depot use independently.

## D-017 - Hold the captured receiving bays

Accepted 2026-12-30. The standard Defense B marker was 201 m from
the fifth debrief with no connected approach. New solo First Light
depot defenses reuse the yard. Keep the initial deployment charge,
price optional squad service against the local depot, and preserve
the actual preparation clock and station use across a restart.
Schema 65 records the defensive site. Older paid orders keep their
original objective. Preserve the campaign's wave count and enemy
strength so that a fourth wave can attack through both gate lanes.

## D-018 - Signal from the North Pass checkpoint

Accepted 2026-12-30. After the player holds Korona, sending the squad
to North Pass through Attack A reused the cleared security door.
Preserve the baseline for new campaigns and old paid orders. For
fresh solo First Light attacks from a held crossroads, use a separate
road above the valley. It shares the existing staging supply rules.

Keep scoring and territory changes on the normal operation completion
path. Reaching eight seconds at the post arms a radio. The final
wave, enemy count, hold progress and saved center already identify
this state. Schema 66 adds only the pass supply case. A validated
interaction completes the operation. Campaign victory requires all
sectors to be friendly, regardless of which operation was last.
Restoring the sector graph can rediscover the outcome, so preserve
the existing campaign end record when rebuilding the event log.

## D-019 - Offer a saved return to staging after victory

Accepted on 2026-12-30. The elevated sites have no walking route to
the staging shelter. Let the player stay in the field to review the
battle or use the configured Reload action on the final map to return.
The action is available only after acknowledging a solo victory,
while on an isolated site with no active order.

Reuse the original staging point and checkpoint. Require a clear
arrival on the floor and a successful write before closing the map.
Keep the last operation, sector balances, injuries, kit and surviving
roster. This trip grants no resupply or new turn. Build the idle squad
from the saved roster on arrival or load. These figures cannot be
commanded or counted as additional combatants.

## D-020 - Save rapid redeployment with the remaining kit

Accepted on 2026-12-30. On solo First Light bridge, depot and pass
orders, the operator can recover after death while the same battle
continues. Restoring the starting medical and armor values bypassed
the site's paid supply rules. In a held post there may be no further
checkpoint before transmission.

Restore player health and clear wounds on recovery. Keep armor wear,
medical stock, ammunition, squad state and the paid order. Save after
a successful insertion and tell the player if the write fails. Keep
the original compound, campaign restart and network paths unchanged.
No save schema change is required.

## D-021 - Enter First Light from the main menu

Accepted on 2026-12-30. A title-screen campaign action previously
hosted a network game on the world map. Give solo players one action
that starts First Light or continues the existing solo checkpoint.

Keep `BrokenHorizon_Checkpoint` and its backup for existing hosted
and direct-map games. Use `BrokenHorizon_Solo` and
`BrokenHorizon_Solo_Backup` for title-launched standalone play.
Never infer that an old direct-map save belongs to a solo player.
Missing or invalid data after a Continue selection must never fall
through to a new game. A valid backup is offered for recovery and
two unreadable files disable the action. There is no destructive
restart on this button. Pause campaign time on the title screen
and only report a successful resume once the save has been applied.
Keep the existing schema and the hosted session flow.

## D-022 - One scene for the playable Korona corridor

Accepted on 2026-12-30. The original First Light approach was also
the final return point. Present the same shelter, administration
building, security gate and communications compound throughout solo
play. Reuse the map's walkable surfaces, cover, door and interaction
actors. Put additional signs and detail on nonblocking components.

Select the active scene after checkpoint placement so that only the
current battlefield owns sky, haze and exposure. Keep survivor figures
exclusive to a completed return. Continue using the saved roster,
pickup IDs and existing campaign format without serializing scenery.

## D-023 - Hold the First Light strategic clock between orders

Implemented on 2026-12-30 for the opening and staging portion of
[GDD-02](GDD_Modules/GDD-02_Multiplayer_and_Campaign_Loop.docx).
A dedicated host reached a strategic interval while the squad was on
its way to Rally. North Pass changed hands before the first extraction.

In `L_FirstLight_Graybox`, hold elapsed strategic time on the host
and clients whenever there is no committed operation. The opening
uses its existing mission result to advance the turn. Waiting for
a player, reading the report, reviewing orders and reloading must
preserve any banked time. Keep the saved field for older campaigns.
Strategic Command displays **UPDATE ON HOLD** during this period.

A committed operation still runs its existing deadlines and background
simulation. Other maps retain their previous timing. Full conversion
of active operations and travel to milestone-driven strategic turns
needs separate coverage of logistics, supply and reinforcement pacing.

## D-024 - Keep squad equipment with the connected player at Korona

Accepted on 2026-12-30. The listen host owns the paid defense of the
captured compound even if a teammate requests it. The host checkpoint
contains one campaign, order and host loadout. During a checkpoint
restart, Unreal can keep the connection while replacing both player
controllers and pawns.

For this handoff, keep each guest's equipment in the host game instance
against the surviving network connection and the exact primary save.
Apply it only during a matching restart. A new connection, a fallback save
or a host relaunch cannot claim that equipment. This preserves the
existing save format. Returning after a disconnect needs separate
player identity and inventory continuity work.

## D-025 - Make First Light playable for two before expanding the region

Accepted on 2026-12-30. Prioritize one pair completing First Light and
returning from the defense of Korona. Then prove the four operation
families in a three-sector subset before completing the six-sector campaign.
This keeps the first playable test small enough to observe both players and
their separate kits. The two-player target and six-sector scope are settled.
Actual-player acceptance, the supported server build and asset selection
remain open. See the [alpha GDD](Broken_Horizon_Alpha_GDD_v3.md).

Plan for 20 developer hours per week. The start date, four-hour weekly
reserve, 28-week estimate and proposed site assignments are planning
assumptions. Review effort after the first four tasks and again at G2.
No date commits a release or expands distribution rights.

## D-026 - Keep the four free Fab sources local

Accepted on 2026-12-30 for First Light. Use the approved Quixel asphalt,
concrete wall, barrier and pallet in the local editor pass. The level
references local packages. Keep both together on the working machine
and leave the original map on the public branch. Publish the editor
scripts, project-owned keycard usage fix, rendered examples and
[reproduction steps](Production/FirstLight_Fab.md). Review any new
asset or distribution separately.

## D-027 - Build a realistic resistance campaign with documented art

Accepted on 2026-12-31. The pair leads a local guerrilla effort against a
fictional occupation. Access, civilian support, intelligence, attrition and
the ability to return with supplies should shape the next order. Compare
a quiet and an exposed raid from the same starting state at the three-sector
gate. Keep First Light first, followed by the existing six-sector plan.

This extends D-026 to additional free Fab content under the same license.
Use documented scans and artist-made assets. Exclude AI-generated artwork,
models, textures, animations and sound. Record each listing, source and use
in the [register](Production/FirstLight_Fab.md). Keep acquired content and
the dependent map out of public Git. The register covers this pass only.
Review the older library and distribution separately.

## D-028 - Keep the team in play during a rescue

**Accepted 2026-12-31.** First Light waits for downed partners to stand
or be replaced before resolving the shared opening. A stabilized casualty
still needs a medkit. One player must remain in Rally or return after aid.
This keeps the next deployment from stranding a partner in a death or
treatment sequence. The separate defense return still counts both players
and surviving support at staging.

## D-029 - Keep the paid order across travel and match each remote kit

**Accepted 2026-12-31.** Extend D-024 to dedicated Korona defense.
A server without a local player may select a different first controller
when loading. The campaign owns the order and its payment. Each live
connection owns its current personal snapshot. Require the same primary
checkpoint, order and connection before returning that kit.

An interrupted connection rejoins with starting stock. The order and cost
still stand. A seamless restart can restore both personal kits, including
their positions. This adds no account identifiers or save format changes.
Rejoining with the former kit remains a separate identity decision.

## D-030 - Give the pair an independent First Light campaign

**Accepted 2026-12-31.** Host First Light and Resume First Light share
a two-seat LAN campaign. The host owns `BrokenHorizon_FirstLightCoop`
and its `_Backup` slot. Both must describe the First Light map before
they can be used. The existing solo and world slot names remain valid.
Direct map launches still use the shared profile. The game instance
selects the campaign before travel and clears the selection at the menu.

This lets a pair continue the opening without replacing either player's
solo or world campaign. A reconnect uses the starting kit under D-029.
An unreadable pair of files blocks this host action and leaves the files
intact. Automatic LAN selection presumes one available campaign. Discovery
among multiple intended hosts and remote identity remain open.
