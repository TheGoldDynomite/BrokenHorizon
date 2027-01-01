# Broken Horizon - Architecture

## Reload feedback in First Light

`ABHCharacter::Reload` hands accepted requests to the visible local
`UBHAmmoHUDWidget`. A client request can precede the server response.
The widget waits for `UBHWeaponComponent::IsReloading` and reads the
replicated reload type. A second tap can discard a magazine without
changing state. The existing ammo refresh handles that transition.
Only the count before the discard is cached for the loss message.

The widget subscribes to the weapon while waiting and reloading.
Leaving the state or removing the widget releases the subscription.
An interrupted reload on a hit uses a 1.25-second local timer. A new
reload or removing the widget clears it. Other maps and a missing or
hidden ammo display keep the existing notifications. Neither the timer
nor the readout changes rounds, interruption rules or damage.

## First Light sound

`UBHFirstLightSounds` in `Source/BrokenHorizon/Private` holds optional
level references on the tagged `FL_PlayerStart`. It builds transient
spatial attenuation and per-owner voice limits once during play.
`ABHRifle` and `ABHEnemySoldier` cache the level component weakly.
`ABHArmoredThreat` resolves it on a burst. The muzzle report cycles
through three clips locally. The existing environment check selects
the reflection. The mounted weapon uses the outdoor reflection.
A dedicated server skips playback. The audio path cannot trigger
another damage trace, stimulus or ammunition change.

`ABHRifle` owns the magazine sounds and their timers. Its active reload
duration drives three stages. Cancellation clears pending timers and
fades live components. `ABHDoor` emits an unreliable cosmetic event
for denial, unlocking, ordinary opening and finishing the closing
swing. The saved door state does not replay a latch. Gameplay still
depends on the replicated lock and door state. A missing sound set
keeps the rifle and infantry fallback paths available.

## Display mode during Play in Editor

`UBHUserSettingsSubsystem::ApplyVideoSettings` runs at Game Instance
startup and when settings are restored or changed. All PIE worlds in
the process share one `UGameUserSettings`. The last video apply can
affect the whole preview. In editor mode we set the quality preset
and call `ApplyNonResolutionSettings`. This also covers startup before
a world exists. The editor keeps control of each window. Outside the
editor the existing fullscreen, apply and save calls remain in place.
The game still stores the chosen window mode in its settings slot.

## Direction and countdown

`UBHCombatStatusWidget::NativePaint` chooses one imminent grenade and
the nearest armored contact from valid sources. It measures both labels
at the local HUD scale and DPI. The grenade goes first. The combined
bounds feed the same column as Local AO and squad status, and the
transport marker avoids the occupied area.

[BHContactWarningLayout.h](../Source/BrokenHorizon/Private/BHContactWarningLayout.h)
sizes each row and turns the relative angle into a bearing. The row
includes its own arrow because a centered prompt can hide the world
chevron. High contrast and reduced motion keep both accents steady.
The weapon, server contact rules and countdown use their existing events.

## The patrol at Rally

`ABHArmoredThreat::ConfigureFirstLightPatrol` recognizes the First Light map
suffix, tag, persistence ID and two recorded placements. The serialized
legacy pose stays intact. At BeginPlay all peers use the parking space
in [BHFirstLightPatrol.h](../Source/BrokenHorizon/Private/BHFirstLightPatrol.h).
The chassis, cab, four wheels and mount take hits. The vehicle, fixed base
and moving head on the placed actor are optional art references. All three
must resolve together. A dedicated server uses the same blocking shapes.

The server checks the nearest valid contact at the existing 0.25 s cadence.
`BHPlayerResolver::CanBeTargeted` checks the selected player or the driver
of this particular transport, including the 1 HP incapacitation state.
`ABHEnemyAIController` uses this check for infantry acquisition and combat.
It does not change the player's damage handling or the bleed-out timer.

For the patrol, the sight line starts at the elevated bore. The server checks
the vehicle's own roof, smoke and world sight blockers, traverses at 120°/s
and traces the actual shot from the muzzle when aligned. The replicated
aim drives the visible head. Interpolation stops at alignment. A cosmetic
multicast places the flash and snaps to the firing angle. Zero integrity
clears the target, drops the gun below its firing arc and retains cover.
Each client rechecks possession on the existing sensing tick because
transport occupancy and target references can arrive separately.

## The north lane and the launch

`ABHWaterSurface::BeginPlay` recognizes the tagged First Light footprint.
The visible copy wins, with actor names breaking ties. Only the authority
destroys extra runtime copies. `ContainsWorldLocation` rejects them while
clients wait for replication. This leaves dry footsteps and full movement
speed on the ground up to the bank at X 8700.

`ABHSalvagePickup` orders coincident, tagged ammo pickups by actor name.
The server grants ammunition and records the shared persistence ID when
empty. The local save of a joining player cannot remove the host’s cache.
`BHFirstLight::FitStore` keeps the interaction cube and supplies three
optional models. The authority owns inventory even without a renderer.

`ABHFieldTransport` calls `BHFirstLight::Landing::RepairLegacyPose` on
startup and restore. The one upright launch starts at (8925, 300, 0).
An existing in-channel transform passes through. Movement constrains
rotated hull corners before the normal sweep. An exit needs a supported
deck and a clear character capsule. The tagged Western FOB to Eastern Depot
shipment stays pinned when the HUD refreshes. Other loads use the regular
destination policy.

The controller owns the first-person view. `ABHArmoredThreat` follows
the driver when its target is a transport. `UBHCombatStatusWidget`
recomputes bearing and range from live contacts.

All field transport uses server movement. The driver sends input and
receives the same built-in movement field as observers. The native pawn
implementation skips the autonomous proxy, so the transport applies that
server transform to unattached, non-physics drivers in
`OnRep_ReplicatedMovement`. The normal path handles other roles.
The server sets the seated character to `MOVE_None`. Repossessing the
character restores the default movement mode. On clients the attachment
callback `ABHCharacter::OnRep_AttachmentReplication` suspends capsule
collision and restores it on detach.
Speed stays owner-only. The save format is unchanged.

## Fixed stores and the card cache

[The dressing script](../Content/Python/first_light_comms.py) hides four
cover meshes in game. Their levels, GUIDs, locations, collision profiles
and navigation settings stay in place. The replacement cabinets and loads
have no collision. [The equipment script](../Content/Python/first_light_stores.py)
puts six optional static mesh references on `FL_PlayerStart`.

[The shelter](../Source/BrokenHorizon/Private/BHFirstLightCorridor.cpp)
selects the four persistent supply IDs and the First Light card cache.
[FitStore](../Source/BrokenHorizon/Private/BHFirstLightSupplies.cpp)
attaches the model parts to the original actor's query target. The actor
owns visibility and consumption. Its target keeps blocking visibility
traces until consumption, with no pawn collision. The dedicated server
skips the models. Missing equipment keeps the original presentation.
Guard drops take a separate path.

[Armor](../Source/BrokenHorizon/Private/BHArmorSupply.cpp) and
[medicine](../Source/BrokenHorizon/Private/BHMedicalSupply.cpp)
recognize the exact stale settings in the original map at BeginPlay and
recover their Blueprint defaults. The local level stores those values
directly. The character resolves the current input and local durability.
The supply still grants the repair on the server. The card cache keeps
its serialized identifiers and shows a short label for the red keycard.

## From the report to Command

[Both screens](../Source/BrokenHorizon/Private/BHCommandInput.h) resolve
the local device preference and field bindings. The report listens to
`UBHUserSettingsSubsystem::OnInputBindingsChanged` while constructed.
[The report](../Source/BrokenHorizon/Private/BHMissionCompleteWidget.cpp)
lets the body take scroll keys immediately and waits for two matching
layout measurements before changing the footer. Slate and controller
polling share a latch for one Continue request.

[Command](../Source/BrokenHorizon/Private/BHWarMapWidget.cpp) allows
repeats for browsing orders. A new selection or new feedback cancels a
pending readiness warning. Return takes precedence over a paid shortcut.
For Defend Korona the [listen server](../Source/BrokenHorizon/BHCharacter.cpp)
routes the guest request to the host's pawn. If the host is still reading,
`ClientHostReportPending` replies only to the requester. No order is queued.
The host remains the save owner.

## Interrupted reloads

[Weapon state](../Source/BrokenHorizon/Private/BHWeaponComponent.cpp)
owns ammunition and the reload timer. A second tap changes the type of
the current reload. The client listens for both state and type. Firing
retains the current aim request. Stopping all actions clears it.

[The rifle](../Source/BrokenHorizon/Private/BHRifle.cpp) tracks the
active reload duration and a weak reference to its sound. Duplicate
notifications for a single reload leave the motion in progress. A
change of duration restarts it. The end of a reload puts the parts
back at rest. A remote shot retires the reload first so that a later
idle update cannot cancel the bolt movement.

## Between orders in First Light

[ABHCharacter](../Source/BrokenHorizon/BHCharacter.cpp) refreshes the
objective panel on a mission change, the first war snapshot or a new
binding. [ABHFirstLightShelter](../Source/BrokenHorizon/Private/BHFirstLightShelter.cpp)
supplies the reminder and the shelter bounds. This display leaves
the replicated objective list empty. The existing visibility check
handles movement, pause, Command and incapacitation. Changing HUD scale
reapplies [the panel layout](../Source/BrokenHorizon/Private/BHObjectiveWidget.cpp).

The server publishes the count and ammunition of returning support to
[ABHWarGameState](../Source/BrokenHorizon/Public/BHWarGameState.h)
when it restores the roster or prepares a report in networked First Light.
Clearing the active mission leaves this summary available for a late join.
The saved roster and the deployment logic still belong to the campaign
owner. [Command](../Source/BrokenHorizon/Private/BHWarMapWidget.cpp)
uses the summary for the force preview and staged support row. It reads
personal ammunition from the player's own weapon.

## First Light from the title

[UBHMainMenuWidget](../Source/BrokenHorizon/Private/BHFirstLightMenu.cpp)
presents a pair action alongside Solo and the world campaign.
[UBHSessionSubsystem](../Source/BrokenHorizon/Private/BHSessionSubsystem.cpp)
resolves the online subsystem for the current world. HostFirstLightPair
requests two LAN seats and an explicit destination. The menu reads
summary data before travel. Loading the checkpoint must finish before
success. A failed launch clears the pair selection and drops a newly
created advertisement. PIE can restrict searches to its own editor.

[UBHSaveSubsystem](../Source/BrokenHorizon/Private/BHSaveSubsystem.cpp)
keeps the selected profile on the game instance through travel. Solo and
pair slots validate the First Light map. A campaign reset discards the
old squad snapshots. [ABHGameMode](../Source/BrokenHorizon/BHGameMode.cpp)
also enforces the two-player cap on the host so a direct connection
cannot claim a third seat.

[SBHFirstLightBackdrop](../Source/BrokenHorizon/Private/BHFirstLightBackdrop.h)
shares the captured game frame across open title screens. The procedural
fallback remains available when the file is missing. The Slate folder
has an explicit staging entry in `Config/DefaultGame.ini`. Verify it in
an approved build before relying on it outside the editor.

## Session loss and return

`UBHSessionSubsystem::HandleNetworkFailure` accepts a played guest's
failure only from that game instance's current client world and driver.
Direct entries can still be Idle. A menu exit marks the departing world,
and the first loss stays visible through menu construction. A new
direct client world clears the old error. Normal session search and
travel keep their own pending driver checks. `UBHMainMenuWidget`
shows the recovery message and initially focuses Join Campaign.
A disconnect does not establish identity or restore a remote kit.

## Field kit and action prompts

`FBHFieldKitLayout` allocates the lower-left kit column in the local
paint space of `UBHCombatStatusWidget`. The widget measures at the
actual Slate scale. Injury and treatment lead, followed by bound items.
It adds protection and load details when complete groups fit below the
objective. Only the bleeding stripe pulses. High contrast and reduced
motion keep the stripe steady.

`UBHInteractionPromptWidget` uses the same column limits for native
First Light prompts. It rechecks viewport width and HUD scale even
when the action string is unchanged. `ABHCharacter` looks up the local
binding once for each supply prompt and uses the current weapon's
reserve limit. `ABHAmmoSupply` and the weapon still decide the transfer
on the server.

A spent map store is hidden and has no collision. Unreal's usual
relevancy rule would leave the visible level copy on a fresh client.
`ABHSupplyBase::IsNetRelevantFor` keeps a spent non-runtime store in
range eligible for replication. It preserves distance and owner
restrictions and leaves attached actors to the normal rule. Runtime drops
have no placed copy. They still leave relevancy after use.

## First Light runtime supplies

`ABHEnemySoldier` asks `ABHFirstLightSite::SupplyDropLocation` for the
server spawn point before it finishes the deferred spawn. Inside the
First Light corridor the function traces to a static floor on each side
of the casualty. Other sites retain their offsets.

`ABHSupplyBase` calls `FitCorridorDrop` on startup and when its runtime
flag arrives. Each world keeps one query target. A rendering world can
add one noncolliding scan from `UBHSquadmateAppearanceComponent` on the
tagged start. Without it the target remains visible. Neither mesh affects
navigation. The supply actor still owns authoritative use and consumption.

`ABHCharacter::ResolveInteractionTarget` uses the player's control direction
during First Light so the downward trace agrees with the view during lean
updates. The fallback search requires a close look at a tagged drop.
`UBHInteractionPromptWidget` displays the local action below the sight.
Aiming and the recent-shot window suppress routine supply hints.

## Korona reinforcement appearance

`UBHSquadmateAppearanceComponent` on the tagged First Light start caches the
level's guard outfit, body, rifle and grip transform. It retains equipment
references across guard removal. `ABHEnemySoldier::RefreshReinforcementAppearance`
runs on faction refresh and garrison activation. The fitted uniform follows
the original body. The weapon uses its existing hand socket. Faction updates
can switch the uniform without adding another pair of components.

These components are transient and local to a rendering world. The original
body still owns the pose, capsule, hit tests and gameplay sockets. Without
a matching rig and a complete set of references the original appearance stays
visible. Placed guards keep their authored components. The dedicated server
does no fitting.

## Shelter report

`ABHCharacter::ApplyMissionVictory` uses the director's
`CountPlayersAtStaging` for the player fraction and the support roster
and casualties for the other counts. The frozen message is shared and
saved. `BHUIStyle::RefreshAll` asks `UBHMissionCompleteWidget` to
recalculate the scroll area and type sizes when local settings change.
This leaves the original message and Continue handler in place.

## Connected Korona restarts

`UBHSaveSubsystem::StartPreparedLoad` uses relative server travel with
`?listen` so a non-seamless PIE reload binds the original port.
`ABHGameMode::PostSeamlessTravel` lets Unreal finish each remote restart
after the client acknowledges the new world. Spawning before that point
put the checkpoint on a disposable pawn.

`RememberSquadDefense` holds remote kits on the server for the current
primary checkpoint. The listen host uses the campaign record. A dedicated
server keeps a kit for each connection, including the controller selected
to apply the shared order. `BeginPreparedLoad` disallows a backup or
different checkpoint. `FindDefenseKit` also checks the order, open
connection, current controller and possession. `ApplySaveData` and
`RestoreSquadDefense` restore each matching fighter once. A new remote
connection gets starting supplies. Player index and spawn order confer
no claim on another person's kit.

`ABHCharacter::ConfigureStrategicMissionPresentation` keeps the older
defense director out of this opening. The open-world operation director
owns the two waves and the support return.

## First Light recovery and Rally

`ABHExtractionZone` checks the server's shared opening participants
before finishing ReachExtraction. During a casualty it sets a one-shot
half-second timer. Each retry uses current overlaps. An empty zone
ends the retry. This leaves the solo and strategic return paths alone.

`UBHInjuryComponent` runs treatment and bleeding on authority. Owning
clients display replicated progress and stock. A finished mission pauses
wounds through the report. `ABHCharacter` balances a remote controller's
death locks on the server at respawn. The owner handles its own locks
and the report still owns its separate input lock.

## First Light access and guidance

`BHFirstLightGuidance.h` recognizes the four authored objective IDs in
order. `ABHCharacter::ConfigureStrategicMissionPresentation` applies their
local display overrides before looking up a strategic priority. The
opening does not need a war snapshot to name the next sign. Runtime orders
keep their own briefing even when they use the same guard objective.

`ABHDoor::RequiresAdminCard` gates the Security prompt and the interaction
on the server. In the authored opening, F cannot plant a breach charge
before Admin. Shared pickup, the unlock and subsequent objective changes
still use the existing authority paths. `ABHFirstLightShelter::FinishAccessCard`
places the original face and trim on an optional, nonblocking crate and
preserves the pickup actor's interaction geometry. The fallback places the
face at floor level when the scan is absent.

## Evidence key

- **Verified:** confirmed in the current descriptor, source, configuration,
  asset tree, or completed command output.
- **Pending:** requires Unreal Editor, PIE, a real map, or a network harness.
- **Planned:** not implemented or not selected for the current slice.

## System map

    BrokenHorizon.uproject
    |
    +-- BrokenHorizon runtime module
    |   +-- ABHCharacter
    |   |   +-- Objective, health, injury, weapon components
    |   |   +-- Enhanced Input runtime setup
    |   |   +-- Interaction trace and authority dispatch
    |   |   +-- Local gameplay widgets
    |   +-- ABHGameMode / ABHWarGameState
    |   |   +-- seamless travel and shared campaign shell
    |   |   +-- persistent war and operation state
    |   +-- UBHObjectiveComponent
    |   +-- ABHDoor / ABHKeycard / IBHInteractable
    |   +-- UBHWeaponComponent / ABHRifle
    |   +-- save/session/war/AI/logistics systems
    |   +-- Source/BrokenHorizon/Private/Tests automation suite
    |
    +-- BrokenHorizonEditor module
        +-- UBHWorldBuilderLibrary
        +-- editor-only world construction helpers

The runtime module is declared in BrokenHorizon.uproject and
Source/BrokenHorizon/BrokenHorizon.Build.cs. The editor module is declared in
the descriptor and has source under Source/BrokenHorizonEditor. The editor
target build passes, but the editor target's ExtraModuleNames currently lists
only BrokenHorizon; module loading of BrokenHorizonEditor is a pending editor
verification item.

## Ownership and data flow

### Player shell, input, and UI

1. ABrokenHorizonPlayerController adds its Blueprint-configured
   DefaultMappingContexts in SetupInputComponent.
2. ABHCharacter::EnsureRuntimeInputActions creates transient fallback actions
   for the expanded gameplay action set.
3. ABHCharacter::RefreshPlayerInputMappings clones the authored
   PlayerMappingContext, applies user remaps, adds fallback bindings, and
   installs the runtime context.
4. ABHCharacter::SetupPlayerInputComponent binds movement, look, posture,
   interaction, weapon, grenade/smoke, medical, engineering, squad, map, and
   menu actions to character handlers.
5. ABHCharacter::BeginPlay creates local-player widgets from its class
   properties. ABHMainMenuGameMode creates the main-menu widget and switches
   the local player to UI-only input.

The C++ widget classes are native. The current content tree contains
Content/BrokenHorizon/UI/MBP_InteractionPrompt,
WBP_Objective, WBP_ObjectiveNotification, WBP_AmmoHud, WBP_CombatStatus,
WBP_PauseMenu, WBP_Settings, and Content/BHAmmoHUDWidget. Blueprint property
assignments and visual layout remain pending Editor/PIE evidence.

### Title screen and solo travel

`ABHMainMenuGameMode::BeginPlay` restores the hosted context before
creating `UBHMainMenuWidget`. `BHFirstLightMenu.cpp` keeps the Blueprint
button instances, puts them and the new solo action on a scaled canvas,
and renders `SBHFirstLightBackdrop` behind them. The backdrop does not
accept input. The saved turn, completed operations, merit and backup
notice come from `UBHSaveSubsystem::GetSoloCampaignSummary`. An unavailable
solo action puts initial focus on Settings. `UBHWarSubsystem::Tick`
skips this game mode, including time against a convoy deadline.

`UBHSessionSubsystem::PlaySoloCampaign` rechecks the action before
switching saves. `SelectSoloCampaign` accepts only the standalone main
menu, resolves First Light from the configured gameplay maps and resets
runtime state with war autosave suppressed. A new campaign opens the
map directly. Continue prepares the checkpoint and waits for its request
to finish applying in the expected world. Neither path creates an
online session. Controls stay disabled during travel.

The game instance keeps the solo selection through map travel, saving
and death. `CampaignSlot` resolves both primary and backup from that
selection. `IsCompatibleCampaignSlot` applies the same map checks
when selecting a checkpoint, writing it or moving the previous primary
to the backup. A world-map file cannot replace a good solo backup
during recovery. `ABHCharacter::ReturnToMainMenu` requires a successful save
before leaving. `EnterMainMenu` clears runtime state and bootstraps the
original hosted campaign. It never deletes either profile.

### Interaction, doors, and keycards

UBHInteractable/IBHInteractable is the polymorphic contract. The prompt path
checks IsValid(HitActor) and interface implementation before
Execute_GetInteractionText. The authoritative path in
ABHCharacter::ExecuteInteraction rejects non-authority/invalid targets,
handles explicit character/enemy cases, then checks
TargetActor->Implements<UBHInteractable>() before Execute_Interact.

`AttachInteractionPrompt` handles both initial widget setup and
creation after possession. First Light places the prompt below the
aiming point at 60% of viewport height on solo and network players.
Other maps keep the original anchor. In First Light,
`ABHCharacter::UpdateInteractionPrompt` hides open-door, checkpoint and
transport hints for 0.4 seconds after a shot. `UBHWeaponComponent::HasFiredWithin`
uses the last live or locally predicted shot. This leaves aid, locked
doors, breach warnings, input handling and server target checks intact.
`UBHInteractionPromptWidget` owns visibility. The interaction trace
continues to resolve the current text, including input bindings.
The widget skips an unchanged visible line and a second clear of
an already collapsed prompt. A different action or forced hide
causes an update on the next prompt.

`UBHMissionCompleteWidget` anchors its debrief panel before applying
the HUD style. `BHUIStyle::GetHUDScale` scales the body and footer fonts
inside the safe area. The footer stays outside the scroll box.
`UBHWarMapWidget` puts the equipment counts, loadout risks and squad
on separate rows. The same risks inform deployment confirmation.

In network play, `ABHCharacter::ResolveInteractionTarget` checks nearby
incapacitated team members in the game state's player list. The camera
can miss a visible body because its bones have no query collision.
`ServerInteract` rechecks aim, distance, line of sight and target identity.
`TryTreatPlayerCasualty` consumes the helper's supplies on the authority.
The bleed timer uses server time. The owner's reliable message and
replication updates share one movement lock. Notifications use a
separate key for each patient. A field replacement without a friendly
sector anchor can use `BHOperationRoute::ReturnFromFirstLight` to find
a free shelter slot without completing the mission.

`Private/BHSquadmatePresentation.cpp` supplies a body and rifle
animation for network characters whose Blueprint mesh is empty.
The owner sees the existing arms. The other player sees a mannequin.
When downed, its body simulates locally against static geometry. A
horizontal pelvis constraint keeps the torso close to the aim point
in the lower third of the authoritative capsule. Network smoothing
and normal motion resume when the pawn stands. `ABHRifle` fits the
supplied assault rifle to the hand and preserves the original muzzle
offset for obstruction and sound calculations.

ABHDoor owns replicated bIsOpen, bLocked, TargetOpenRotation, bBreached, and
bBreachChargePlanted. RequiredKeycard and instance-only PersistenceID are
content contracts. ABHDoor::Interact_Implementation is authority-only and
uses ABHDoor::CanUnlockWithKeycard, TryPlaceBreachingCharge,
CompleteSharedObjective, and the open/close state. The local interaction
prompt uses the same credential check. ABHCharacter::GetAttackWaypointInstruction
uses the closed door plane and operation center to distinguish the approach
from the compound on First Light Route A. Each player sees their own instruction
even when another player opens the shared door.

ABHKeycard owns KeycardID, KeycardName, and instance-only PersistenceID.
Its authority-only interaction iterates valid player-controlled ABHCharacter
actors, calls CollectKeycard, completes FindRedKeycard, and destroys the
pickup after the interacting character receives the credential.

This design makes a map-backed interaction route useful integration coverage,
but not a clean unit-test seam. A future policy extraction must remain a
generally useful access rule, not a test-only getter for protected actor state.

### Mission and persistence state

UBHObjectiveComponent is replicated and has no Tick. It is created and owned
by ABHCharacter, so objective fields are per-character replicated state even
when CompleteSharedObjective keeps player progress aligned on the authority.
StartRuntimeMission activates the first definition. CompleteObjectiveByID
accepts only the current objective, advances in order, broadcasts completion,
and marks the mission complete after the final definition. FailMission is
terminal until state is restored or cleared. RestoreRuntimeMissionState
filters invalid/duplicate completed IDs and reconstructs the first incomplete
objective when needed.

When the objective changes, `UBHObjectiveWidget` measures its wrapped
text before sizing the background. The character gives its combat HUD
a weak reference to that panel. `UBHCombatStatusWidget` maps the panel
bounds to local coordinates before placing the vehicle icon and wrapping
its label. The character hides this waypoint while the strategic briefing
is on screen. A queued or suppressed briefing leaves the waypoint alone.

`UBHMissionCompleteWidget` keeps
Continue outside the scroll box. Keyboard and D-pad navigation move
the report and the scroll hint appears only when content overflows.
The `DressCheckpoint` method on `ABHFirstLightShelter` draws the
transient 04 / Rally markers at the end of the route.

For networked First Light, `ABHCharacter::CompleteSharedObjective` defers
the campaign result while it completes `ReachExtraction` on each eligible
character. The initiator then calls `ApplyMissionVictory` once and sends
the same report to the other participants via `PresentSharedOperationDebrief`.
Only the initiator requests the result checkpoint. Each player still
acknowledges their own report. A joining player inherits a pending
report via `AdoptSharedMissionStateFrom`. Only the owning client applies
the input lock. `UBHSaveSubsystem` retains the report in the existing
`OperationDebrief` field until acknowledgement.

Initial replication can precede both the HUD and possession on a new
connection. On a replicated client, `UBHObjectiveComponent::StartMission`
binds the local objective definitions without changing server-owned IDs
and completion flags. The character defers presenting the result until
the HUD is ready. `PawnClientRestart` restores missing movement and look
locks if possession interrupts a report. The first server snapshot
establishes the baseline for subsequent territory notifications.

`BHOperationRoute::HasFirstLightVictory` recognizes the successful
`FirstLightExtraction` record while Korona is friendly. On checkpoint
restore the save subsystem deactivates the placed guards for that
completed opening. This check leaves the solo destination rules in
`IsKoronaCompoundHeld` intact. When the host has already continued,
`AdoptSharedMissionStateFrom` copies the keycard and clears the guest's
objectives. A blank current objective would otherwise select the first
incomplete step during mission restore.

For the four-objective route, `ABHWarGameState` counts the placed tutorial
guards at server startup. The group objective requires the last guard to
die, so the result still includes earlier casualties after their bodies
expire. `FirstLightExtraction` supplies the opening operation ID for the
normal after-action record. Before saving, `BHOperationRoute::ReturnFromFirstLight`
finds separate grounded positions at the original shelter. It moves each
survivor with their existing health and equipment. Runtime deployments
continue to use their own directors, operation IDs and casualty counts.

ABHGameMode owns ABHWarGameState, enables seamless travel, adopts the most
progressed mission state for joining players, and restarts missing pawns after
travel. BHSaveSubsystem persists campaign/player state and resolves world
actors through stable instance PersistenceID values. Unique IDs are therefore
save/content contracts, not optional labels.

### Weapons and combat

UBHWeaponComponent is an actor component on ABHCharacter. It owns magazine and
reserve ammunition, reload state/type, fire mode, aiming, role, heat,
overheat, timers, replication callbacks, server RPCs, and the equipped
ABHRifle. ABHRifle performs configurable hitscan/ballistic response and
presentation/audio hooks. Existing tests cover weapon state persistence,
reload interruption presentation, role profiles, and replication contracts.

On the owning client, `UBHWeaponComponent` counts down `LocalBurstAmmo`
once per predicted presentation. The HUD takes the lower of this value
and the server's `MagazineAmmo`. A server update that wins the race by a
round leaves the next local cue intact. Larger corrections skip the
missed cues. An empty held burst stops its timer while the last updates
arrive. Releasing the trigger, cancelling or changing roles discards the
estimate. The server remains the sole writer of confirmed ammunition.

ABHCharacter sends frag press, release or cancellation and smoke requests
through its owning connection. The server rechecks possession, health,
action locks and stock. It times the frag hold, computes the viewpoint,
spawns the projectile and spends one item on success. A client can interrupt
the local weapon action immediately. Only the server changes the kit.
The existing owner-only inventory notifications update both HUD and pack.

ABHFragGrenade replicates movement. Only the authority starts the fuse,
checks for nearby threats, applies the blast or spawns the smoke zone.
ClientNotifyGrenadeThreat sends the nearby player's warning without giving
each client a second fuse. SavePlayerResources still follows the campaign
slot and connected defense rules below.

`ABHEnemySoldier::BeginPlay` keeps the five Attack A defenders inactive
until deployment. The three First Light guards remain separate. In network
play the server keeps these eight placed pawns relevant even when hidden
with collision off, so a joining client receives the inactive flags.

ABHOpenWorldOperationDirector registers each living `BH_Auto_AttackA_Garrison`
soldier with the same HandleEnemyDeath callback as spawned enemies. The
callback updates losses, applies sector attrition and requests a checkpoint.
GetLivingEnemyCount counts surviving tracked actors separately. The local
combat HUD reads both values from the operation snapshot.

ABHEnemySoldier attaches its non-colliding plate and radio to `spine_03`
and its helmet to `head` when the mesh provides those bones. These components
are visual only. ABHEnemyAIController projects follow positions onto nearby
navigation mesh before issuing formation moves around cover.

On Attack A, ABHOpenWorldOperationDirector::PrepareAttackEntry resolves
`FirstLightSecurityDoor` at activation and checkpoint restore. Where that
door exists, the director pauses the three overlapping tutorial guards via
ABHEnemySoldier::SetOperationGarrisonActive. The director remembers which
guards it paused and restores survivors on reconfiguration or destruction.
Inactive guards cannot be targeted or affect morale or grenade safety.

SpawnFriendlySupport gives each follower a weak reference to the door.
ABHDoor::GetOpenPassage returns
the center of the closed leaf in the original doorway frame only when the
unlocked door has swung at least 88 degrees. The authoritative door grants
one pawn at a time a renewable 0.35-second reservation.

ABHEnemyAIController::UpdateFollowPassage uses normal movement input to line
up and cross after the leader is 3.6 m into the compound. A soldier already
entering the frame clears it before turning back under suppression. After
the open leaf, the soldier moves toward their assigned side. Hold orders
and grenade evasion can interrupt passage. Without 25 cm of progress in three
seconds, the soldier stops reserving the opening and resumes ordinary AI
for at least 1.5 seconds. The passage adds no replicated state or saved
orders. During Attack A, only the first hostile casualty queues an alert.
The combat HUD tracks subsequent losses while wave notifications continue.

For friendly troops, Hold Here cancels an active patrol or search path.
Hearing fire or losing sight does not start a pursuit. The soldier can
still fire, withdraw or evade an explosive. After a dodge the soldier
returns to the ordered location. Move and Hold uses a separate facing
order. A canceled path does not count toward the hold failure limit.

### First Light compound hold and return

`ABHOpenWorldOperationDirector::PrepareAttackEntry` locates the
`APlayerStart` on the approach side of the security door. In First Light
this is the shelter on the approach road. The Western FOB supplies the
operation, but its separate world kit lies outside the walkable floor.
When the shelter is present, reaction forces enter the compound's side
lanes and comms corridor via `BuildSpawnTransform`. Other routes retain
their existing spawn and completion rules.

Once the last wave clears, the director runs the existing uncontested
hold. Inactive guards cannot contest the objective.
`BeginReturnToStaging` recalls support and checkpoints
`FBHOpenWorldOperationState::bReturningToStaging`. This is a substate
of `Securing`. The operation centre stays fixed. The replicated snapshot
supplies hold duration, shelter position and the number of survivors
at staging to `ABHCharacter::UpdateOperationWaypointHUD`. Followers use
the same reserved doorway in reverse. A grenade dodge aims down the lane
away from the blast while a follower lines up within 2.5 m of the open
door and 1.2 m of the centerline with the reservation, and while clearing
the threshold. If the Admin wall cuts that retreat short,
`BHDoorEvasion::PlanExit` keeps the soldier on the centerline until
their capsule has cleared the leaf. `ContinuePassageEvade` then
checks both sides of the wall once, starting with the side away
from the grenade. A projected point must stay outside the doorway
and have a clear navigation ray. The movement cannot initially
close the distance to the threat. Without a clear route the
original retreat stands. The turn does not extend the evade
timer, alter speed or renew the passage lease.

Other followers use ordinary evasion. When the leader is within
9 m of staging, `ABHEnemyAIController::UpdateFollowMovement` switches
from trailing the leader to positions on either side of the entrance.

`UpdateReturnToStaging` waits for living players within 4.5 m and mobile
support within 7.5 m of the shelter, on foot. Only then does the normal
shared objective completion apply the war result and present the debrief.
`UBHSaveSubsystem` stores the unacknowledged report in
`UBHSaveGame::OperationDebrief`. `ABHCharacter::RestoreRuntimeOperationState`
uses that report on load without applying the result again.
`RestoreOperationCommitment` distinguishes the saved assignment shown
in the debrief from an active order. It restores commitments only for
unfinished operations, both at startup and on checkpoint load.

### Campaign continuation

`ABHOpenWorldOperationDirector::CaptureSupportRoster` records the active
soldiers first, followed by anyone still at staging. Each has an operative
ID, archetype, health, readiness, ammunition and grenade count.
`FBHOpenWorldOperationState::DeployedSupportCount` keeps the two groups
distinct even when a soldier has run dry or needs aid. At debrief,
`ABHCharacter::EnterMissionCompleteState` retains the mobile survivors
before the director is destroyed. `UBHSaveSubsystem` restores
`UBHSaveGame::OperationSupportRoster` before the runtime objectives.
A failed Korona assault can end before the team walks back.
With no independent field team, its report uses the same returning
roster and remaining rounds as the next deployment. The failed
report is saved before the operation director is destroyed.

`UBHWarMapWidget::RefreshOperationChoices` obtains the placed
Korona guard count for the solo briefing. The director also uses
`BHOperationRoute::FindAssaultGarrison` for a fresh Attack A. With
no available placed guards, the normal force calculation applies.
On checkpoint restore, `PrepareAttackEntry` pauses both the
tutorial guards and the original assault garrison. The director
rebuilds only the saved wave. Leaving the operation releases the
paused guards when the compound remains contested.

Noncombat orders leave the roster at staging. `BHWarOperationRules::BuildForcePackage`
applies the same support limits to the map preview and the director.

`UBHWarSubsystem::IsStrategicClockHeld` protects First Light and
order selection in `L_FirstLight_Graybox` when there is no committed
operation. `Tick` skips elapsed time for the authority and clients.
`UBHWarMapWidget` displays **UPDATE ON HOLD**. The first extraction
uses the regular result path. The hold has no effect on the separate
timers for bleeding, medical treatment, respawn or a deployed convoy.

`UBHWarSubsystem::ApplyMissionResult` converts elapsed combat time to
the equivalent fraction of a strategic turn. `RestoreWarState` restores
sector response pressure and enemy adaptation before recomputing priority.
`UBHSaveSubsystem::Initialize` also restores difficulty and progression
on startup. `RestoreCommittedOperation` reuses the saved ID, supply source
and the attacking force's source from the matching operation snapshot.
`ABHCharacter::BeginOperationInWorld` pays the deployment cost once.
Arrival at the objective and checkpoint restoration do not debit supply.

After a shared First Light victory, the Korona A defense returns to
`FirstLightAttackA`. `ABHCharacter::PlanSquadDefense` in
`BHSquadDefense.cpp` checks the team and reserves grounded positions
before payment. `JoinSquadDefense` adopts the existing director and
order for each teammate. Both players start outside the 6 m perimeter.
`ABHOpenWorldOperationDirector` starts the first wave when a live
participant crosses it. The approach timer runs during this phase.

On the listen host, `UBHSaveSubsystem::RememberSquadDefense` holds a
separate kit per guest connection when a defense save succeeds.
A resource update preserves the checkpoint position. For a matching
primary save, `ApplyPendingSave` waits for the current world and pawn
on each surviving `UNetConnection`. `RestoreSquadDefense` gives each
replacement character its own equipment and rejoins the commander's
operation. See D-024 for lifetime limits.

For the networked defense, `PrepareAttackEntry` locates Security and
the staging shelter. After the final hold, `BeginReturnToStaging`
recalls surviving support. The server publishes player and support
arrival counts with the shelter waypoint. `UpdateReturnToStaging`
waits for the living players on foot within 4.5 m and surviving
support within 7.5 m. The return flag uses the existing saved field.
At the shelter `ABHCharacter::CompleteSharedObjective` completes the
defense objectives with each callback deferred. The commander alone
applies the result, builds the roster and requests the checkpoint.
The director sends the same report to the other players. Each
participant keeps their own acknowledgement and input state.

`UBHWarSubsystem::RecalculatePriority` checks the restored war log for
a `CounterinsurgencyBroken` event at the same sector this turn. That
event removes the completed sweep from automatic recommendations.
Remaining response pressure, other sectors, actual frontline danger
and the player's ability to choose a defense stay intact.

For a solo defense of friendly Korona after a campaign victory,
`BHOperationRoute::Resolve` selects the `FirstLightAttackA` marker.
The map and director use that same marker. The separate Defense A pad
at the Western FOB is disconnected from the playable corridor.
`ABHOpenWorldOperationDirector` checks the insertion floor, stages the
squad inside security and uses the compound's side lanes and corridor.
`BHOperationRoute::IsKoronaCompoundHeld` gates the original guards at
soldier startup, checkpoint application and director teardown. The active
snapshot retains the defense location and `bDefendingCapturedCompound`.
Other defense sites keep their existing assignment and garrison rules.

`BHCounterattack::SpawnOffset` and `Describe` share the wave approaches.
`ABHCharacter::UpdateOperationWaypointHUD` combines the operation snapshot
with the solo director's current breach and center checks.
`UBHCombatStatusWidget` draws the wave segments or timed progress.
The notification widget replaces the previous `CompoundOperationPhase`
message when the phase changes. `ABHWarGameState` checks the turn before
announcing weather, so casualties no longer repeat the briefing.
The eight-second final hold requires a player or field operative inside
the radius. Armed support can prevent a breach during combat.

The director applies each loss at the time of death. On either outcome,
`ABHCharacter` calls `UBHWarSubsystem::RecordOperationCasualtySummary`
with the director's actual source sectors. Routed troops are accounted for
at resolution. `RecordOperationAfterAction` ignores a replay of the latest
operation ID. The terminal checkpoint stores the displayed report and the
survivor manifest together.

### Solo South Bridge crossing

`ABHOperationSiteMarker::PostInitializeComponents` creates the transient
`ABHFirstLightBridge` trigger at `FirstLightAttackB` in solo First Light.
Deployment or a restored player entering the trigger builds the road,
sheltered walkway and banks. Keeping the bridge out of the initial
navigation mesh prevents the starting compound formation from snapping
onto the far side of a gap. The site registers a local volume with
dynamic Recast. The runtime actor
owns the meshes, navigation volume and local presentation. The concrete
floor, parapets and substantial cover have collision. Paint, trim and
the river surface do not affect navigation.

`BHOperationRoute::Resolve` gives the map and director the same offset
site for the South Bridge attack. The director places the initial guard
force and reaction waves on the west bank. `BHOperationPlacement` limits
new arrivals and respawns to clear, walkable ground 32 m east of the
checkpoint. The same rule recovers a paid order stranded on the old
compound floor. On a normal load, `UBHSaveSubsystem` restores the player
transform before the operation. Positions within the crossing survive.
The route is derived from the map marker, order and variation.
The campaign uses the existing operation snapshot and support manifest.

While the local character is within the crossing, the site listens for
spawned supply actors. It waits for deferred creation to finish before
placing the existing ammo and medical pickups on the deck. The player
uses the usual interaction trace. `ABHSupplyBase` owns consumption and
the individual supply classes apply the inventory change. Loose runtime
drops are local to the loaded world. The player's collected supplies are
part of the normal checkpoint.

### West bank defense and service

For a friendly South Bridge defense in solo First Light,
`BHOperationRoute::Resolve` selects the same marker. The character and
director insert on the west bank facing east. The director creates
support first and sets wave zero to waiting. On restore it uses the
remaining time in `FBHOpenWorldOperationState` and checks the site flag
and saved center before creating any temporary station.

`ABHFirstLightBridge::CreateDefenseStation` gives ownership of the crate
to `ABHOpenWorldOperationDirector`. Only that director may supply the list
of nearby support for service. `ABHSectorResupplyStation` prices the
request, charges the sector, repairs and replenishes kit, marks use and
requests a checkpoint. Regular stations retain their transport and field
squad rules. Wave one closes any remaining crate. The attack direction
changes from road to walkway to both. `BHCounterattack::Describe` feeds
the countdown, approach, losses, support and hold status to the waypoint.

The current source already contains the weapon foundation. The next Codex
slice should not recreate it; manual Blueprint/presentation review and the
broader authored arsenal remain roadmap work.

### Eastern Logistics Depot and shared First Light sites

`ABHFirstLightSite` owns the on-demand geometry, overlap, local
navigation bounds, sky, fog, dusk and night grading, pickup placement
and temporary station creation for both sites. `BHFirstLightLayout.h`
describes the parts. Both concrete actors choose their walkable floor,
solid cover and decorative batches. Leaving a site removes its local
presentation. The routes keep the original marker actors intact.

For a solo First Light attack on Eastern Depot, `BHOperationRoute`
selects the apron 10 m in front of `FirstLightRaidA`. The new route
does not change raid orders. `ABHFirstLightDepot` provides the south
gate, rail spur, freight lane and receiving bays. The director inserts
the player 32 m south of the apron and places the guards near the bays.
The gate case uses `ABHSectorResupplyStation` against the committed
friendly staging sector. The order pays for insertion once. The case
charges separately on interaction and closes on use or after the
first wave. Schema 64 saves `bDepotResupplied` with the operation.

For a fresh solo depot defense, `BHOperationRoute` sends the squad back
to the same receiving bays. `ABHOpenWorldOperationDirector` supplies
the insertion offset to `ABHCharacter` and opens a new 20 second
preparation window. The case draws from Eastern Depot even if a
different sector staged the attack. `FBHOpenWorldOperationState`
stores `bDefendingCapturedDepot` from schema 65. Restoration checks
the saved center and the operation before reinstating the case.
Bridge and depot share countdown and closure logic. Site flags
determine the price source, display and enemy approach.
`ABHFirstLightDepot::CounterattackOffset` keeps retries in the lane
announced by `BHCounterattack::Describe`.

While a player occupies a site, `ABHFirstLightSite::RefreshConditions`
listens for `UBHWarSubsystem::OnWarStateChanged`. A turn change updates
the sky, fog and exposure in place. `LeaveSite` unregisters the
listener and releases local presentation on exit or shutdown.

The outer sentries use the guard option on
`ABHEnemyAIController::SetHoldPosition`. They can evade explosives
and return to their posts. The inner pair retains normal investigation
and pursuit. `ABHTacticalSupportZone` assigns a shared soft alpha mask
to the existing smoke material at runtime. Visibility still uses the
same smoke radius and lifetime for both sides.

`UBHWarSubsystem::ApplyMissionResult` and `ResolveContestedSectors`
check for a counteroffensive on a change of ownership. When one side
loses its last sector and neutral territory remains, the response
can add local opposition and spend supply. `RecalculatePriority`
also runs during load, station use and order changes. It must never
replay the counteroffensive or its cost.

### North Pass assault and campaign outcome

`ABHOperationSiteMarker` creates the North Pass trigger relative to
`FirstLightDefenseA`. The offset keeps the original garrison and
navigation area separate. `BHOperationRoute::Resolve` uses the post
for solo North Pass Attack A after Korona has been secured.
The director checks the actual saved location on restore. Its
`UsesCompoundAttack` distinguishes the original door, garrison and
return-to-staging sequence from the customs checkpoint.

`ABHFirstLightPass` owns the two screened approaches, booths, radio
desk, insertion, patrol and reinforcement slots. The active order
owns the optional staging case and the live `ABHPassRadio`. At full
hold progress `ArmPassRadio` checkpoints the order before scoring it.
Restoring a held post re-creates a single transmitter without granting
credit. `TransmitPassSignal` checks authority, owner, range, actor,
wave and remaining opposition before calling `CompleteOperation`.

`UBHWarSubsystem::EvaluateCampaignOutcome` derives liberation from the
sector graph. `RecordWarEvent` avoids replaying an existing campaign
end event. `ABHCharacter::EnterMissionCompleteState` captures the
returning roster and presents the final outcome. Acknowledgement
opens the strategic map in review mode and persists the epilogue.
`EnterCampaignEpilogueFreeRoam` restores player controls on later loads.

### Recover inside a paid solo order

When a stand-alone player dies with an active First Light bridge,
depot or pass order, `ABHCharacter::RespawnAfterDeath` restores health
and clears wounds through `UBHInjuryComponent::RestorePersistentInjuryState`.
It keeps the operator's actual armor and medical inventory. Other
respawn paths retain their previous reset behavior.

`ApplyRapidOperationRedeployment` uses the site's insertion and
restores the view. For these orders only, the caller waits to announce
the result until `UBHSaveSubsystem::SaveProgressForCharacter` reports
whether the new checkpoint was written. A failed placement skips this
write. The regular active-order snapshot already stores the player
transform, site, supply use, current wave, roster and hold. A recovery
does not issue an order, award a result or change the strategic turn.

### Return from an isolated battlefield

`UBHWarMapWidget` renders the final deployed roster and handles the
configured War Map and Reload bindings in campaign review. The widget
can request travel only through the delegate that
`ABHCharacter::OpenWarMap` binds for acknowledged solo victories on
a detached First Light site. `TryReturnToStagingShelter` checks the
campaign, pawn and movement state again on the key press.

`BHOperationRoute::FindStagingShelter` serves the compound director
and the return trip. It locates the PlayerStart across the security
door from the compound. `TryFindShelterArrival` checks the ground
and capsule clearance near that start. The character moves, writes
the ordinary campaign checkpoint and closes the map on success.
A refused write restores the field transform. The saved location,
facing, final support roster and acknowledgement already exist in
schema 66.

Standalone First Light calls `ABHFirstLightShelter::PrepareCorridor`
from `ABHCharacter::BeginPlay`. Network play calls it from
`SetupPlayerInputComponent` after local possession. Only a rendered local
player builds the transient network scene. Dedicated servers skip it and
the survivor display stays exclusive to solo play. On a fresh guest
`ABHFirstLightShelter::FindOrCreate` asks the controller whether it
owns the local view. The pawn's player state may arrive after input
setup. Using that record to classify the pawn at startup could skip
the entire corridor for a guest.
The character's overlap events switch presentation between
Korona and a distant site. When Continue is applying a checkpoint,
`HandleSoloReady` waits for the session to finish placing the pawn.
This avoids building the shelter and starting exposure on the wrong
ground. `EndPlay` removes the timer and bindings.

`BHFirstLightCorridor.cpp` gives generated static meshes that still use
the grid a WorldKit finish. The shelter reuses `ABHFirstLightSite`
for weather and batched detail without another navigation volume
or drop handler. Each placed supply owns its case markings. The
existing `ABHSupplyBase::RestoreConsumedState` then hides or shows
the entire case with its original visibility trace. `ABHKeycard`
selects the conventional render path for the First Light red card
before component registration. No save fields encode presentation.

`ABHFirstLightShelter::Present` adds idle figures to this scene only
on successful return or a restored, acknowledged victory. They carry
their member IDs and have no collision or AI. The character hides the
transport marker inside the completed shelter. `ABHWarGameState`
still applies ambient conditions while suppressing the combat
briefing after solo victory.

## Verified class inventory

| System | Class/file | Owner | Inputs | Outputs/events | Assets/contracts | Status |
|---|---|---|---|---|---|---|
| Game shell | ABHGameMode in Source/BrokenHorizon/BHGameMode.* | World/game mode | travel/player join | GameState/pawn setup | BP_BHGameMode | Verified in source; PIE pending |
| Player | ABHCharacter in Source/BrokenHorizon/BHCharacter.* | Player pawn | Enhanced Input actions | movement, interaction, UI delegates | BP_BHCharacter; IMC_Player | Verified in source; Blueprint assignment pending |
| Interaction | UBHInteractable, IBHInteractable, ABHCharacter | Character trace and target actor | visibility trace, Interact action | prompt text and authority dispatch | MBP_InteractionPrompt | Guard verified; direct test seam pending |
| Door/keycard | ABHDoor, ABHKeycard | World actor plus character credential set | interaction target, RequiredKeycard | lock/open/breach/objective/save | PersistenceID, FindRedKeycard, UnlockSecurityDoor | Source verified; map/PIE pending |
| Objectives | UBHObjectiveComponent | ABHCharacter | runtime/authored definitions | current/completed/failed/complete delegates | BHMissionData, objective IDs | Sequence, failure, and restore tests verified |
| Weapons | UBHWeaponComponent, ABHRifle | ABHCharacter/component | fire/aim/reload actions | ammo, damage, presentation delegates | BP_Rifle; First Light audio | Source and automation verified; feel pending |
| Campaign | ABHWarGameState, UBHWarSubsystem, operation directors | GameState/subsystems/directors | turns, operations, travel | replicated snapshots, events, saves | operation IDs/PersistenceID | Source/automation verified; multiplayer soak pending |
| Editor tools | UBHWorldBuilderLibrary | BrokenHorizonEditor module | editor calls | map/world construction helpers | editor-only assets/maps | Build target verified; module use pending |

## Automation inventory

Source/BrokenHorizon/Private/Tests currently contains 12 C++ test files and
103 IMPLEMENT_SIMPLE_AUTOMATION_TEST registrations. The registrations use
FBH...Test names, BrokenHorizon.* paths, and
EditorContext | EngineFilter. The objective registrations are:

- BrokenHorizon.Gameplay.Objectives.OrderedSequence
- BrokenHorizon.Gameplay.Objectives.FailureState
- BrokenHorizon.Gameplay.Objectives.RuntimeRestore

The runner is Tools/RunTests.ps1 and the full gate is Tools/Validate.ps1.
The exported automation report is authoritative when UnrealEditor-Cmd returns
no usable process exit code after a completed report.

## Test and extension seams

- Deterministic state tests can construct a transient UBHObjectiveComponent
  with StartRuntimeMission and exercise completion/failure/restore/clear
  without a map.
- BHObjectiveStateTransitionTests.cpp is the focused deterministic coverage
  for FailMission terminal behavior and RestoreRuntimeMissionState filtering.
- Generic interaction safety is currently embedded in private
  ABHCharacter trace/dispatch code. A direct test would require a small
  reusable predicate or a world-backed trace fixture; adding a public API
  solely for a test is out of scope.
- Door/keycard transitions depend on authority, UWorld actor iteration,
  player-controlled characters, map IDs, and transforms. Use the existing
  First Light route smoke/manual PIE for the complete chain unless an access
  policy is intentionally extracted.
- Replication property flags are cheap contract checks. Packet delivery,
  reconnect, OnRep presentation, and client/server authority require a
  multi-process or PIE network run.
- Native widget ownership can be checked from C++, but layout, safe frame,
  input glyphs, audio balance, navigation, and interaction feel require
  rendered/manual review.

## Direct evidence files

- BrokenHorizon.uproject
- Config/DefaultEngine.ini and Config/DefaultGame.ini
- Config/ProjectManifest.json
- Source/BrokenHorizon/BrokenHorizon.Build.cs
- Source/BrokenHorizon.Target.cs and Source/BrokenHorizonEditor.Target.cs
- Source/BrokenHorizon/BHCharacter.cpp and BHCharacter.h
- Source/BrokenHorizon/Private/BHDoor.cpp and Public/BHDoor.h
- Source/BrokenHorizon/Private/BHKeycard.cpp and Public/BHKeycard.h
- Source/BrokenHorizon/Private/BHObjectiveComponent.cpp and Public/BHObjectiveComponent.h
- Source/BrokenHorizon/Private/BHWeaponComponent.cpp and Public/BHWeaponComponent.h
- Source/BrokenHorizon/Private/Tests
- Tools/ProjectDoctor.ps1, BuildEditor.ps1, RunTests.ps1, Validate.ps1
