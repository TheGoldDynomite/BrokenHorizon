# First Light, the next four weeks

**Current priority, 31 December 2026.** Get two people through the opening and the
return from Korona using ordinary controls. Budget 80 developer hours, including
16 hours for fixes and retests. The [alpha GDD](Broken_Horizon_Alpha_GDD_v3.md)
describes the experience. The [timeline](Production/outputs/01a2c9e4-a366-75c1-bb80-f716339aee5e/Broken_Horizon_Alpha_Timeline.xlsx)
holds the editable estimates and the [production roadmap](Production/Alpha_Roadmap.md)
defines the gates after this run.

**Immediate engineering work.** The [title route](EDITOR_HANDOFF.md#host-first-light)
passed a scripted two-player run through the defense and a cold resume.
Both players now see [the next order and support](Production/Alpha_Progress.md#orders-at-the-shelter)
alongside their own ammunition. [Reload interruptions](EDITOR_HANDOFF.md#interrupt-a-reload)
passed in two local windows. [The cover checks](Production/Alpha_Progress.md#checking-the-drums-outside-admin)
passed in both local multiplayer modes. The [report and Command](Production/Alpha_Progress.md#choosing-the-next-order)
passed a scripted listen pair with different bindings. Either player can
request Defend Korona once the host has finished reading. The host saves.
[Comms stores](Production/Alpha_Progress.md#restocking-at-comms) and
[the river](Production/Alpha_Progress.md#the-north-lane-and-the-river)
passed both local hosting modes. [The patrol at Rally](Production/Alpha_Progress.md#under-fire-at-rally)
tracks the player and launch. Smoke covered a two-player rescue.
The optional delivery stays outside the First Light win condition.
Next check the HUD at 100% and 150% on both 720p screens. Keep the
vehicle warning clear of the sight and the Rally instructions.
Retest controls and reload sounds with two people on separate PCs.

## 1. Fix the starting HUD and agree on the test setup

The initial smoke count now matches the kit. A standalone checkpoint kept
the spent grenade. The [HUD checks](EDITOR_HANDOFF.md) cover the Western FOB
transport marker and sector report. Both local network modes now show
shared grenade effects with separate stock. Repeat Restart Checkpoint
and Continue with both roles. Test personal kits across the connected
defense restart separately from reconnecting.

Use 100% and 150% HUD scale at 1280 × 720. Record both views, each player's
kit, test saves, device and settings. Identify who will join the hosted run and
which server setup can be packaged. Keep existing player saves separate.

## 2. Repeat shared access with human controls

Two dedicated PIE clients passed the [role swap](PROJECT_STATE.md) using
scripted movement and interaction. Repeat on a listen host and a guest.

On `L_FirstLight_Graybox`, compare the objective text on both screens at spawn.
Check that the pair recognizes each other at dawn without a marker. Refuse
an early attempt at Security without consuming access. Have the guest
collect the red card at Admin and the host open the door. Repeat with the roles
reversed. Both players must pass the leaf and agree on each transition once.
Check the [saved presentation](Production/FirstLight_Fab.md) in Play mode.

## 3. Finish the opening under fire

The [staged recovery checks](Production/Alpha_Progress.md) passed. Rally waits
for a revive or replacement. The guest's medkit spends once. Repeat with two
people, including a rescue that takes both players out of the zone.

Fight the three Comms guards, reload, treat a partner and test replacement.
Check the sight, hand contact, bolt, magazine and return to aim after a reload
interruption. Watch south cover for stalls. Take both outside lanes on separate
runs. Compare the Rally reports, remaining kits and next defense order.
Time a new pair from staging to the first report. Target 15–25 minutes.

## 4. Return together

The dedicated PIE [return](Production/Alpha_Progress.md) passes with
both fighters navigating around solid cover after ten connected
restarts. Repeat with two people and compare both personal kits.

Commit Defend Korona Crossroads once. Keep the guest connected through a
checkpoint restart. Hold for eight seconds after two waves and return with
surviving support. At one player in the shelter, verify 1/2 on both screens.
Regroup and compare the turn-two result. Record a longer run separately
if the strategic clock advanced. Swap responsibilities for a second run.
Log any coaching, missed cue, crash or differing game state in the workbook.

Only advance to the First Light quality review with both reports and both
perspectives. Licensed source assets and the locally dressed map stay out of
the public branch. Keep regional production behind G2.
