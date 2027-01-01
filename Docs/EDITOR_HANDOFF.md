# Broken Horizon - Unreal Editor Handoff

These items remain pending because C++ build and NullRHI automation cannot
prove Blueprint assignments, binary asset wiring, rendered layout, navigation,
interaction feel, or client/server presentation.

## Check the reload at Security

1. Open `/Game/BrokenHorizon/Maps/L_FirstLight_Graybox`. Set **Play >
   Multiplayer Options** to **2 players** and **Play As Listen Server**.
   Choose **New Editor Window (PIE)** at **1280 × 720** for both players.
   Use separate test profiles. Repeat in **Play As Client** with two players.
2. Fire a different number of rounds on each screen. Press **R** once.
   Each weapon should report its own retained count beside the ammunition,
   then revert to the normal display. Check the sight during the change.
3. Fire away from the other player. Before collecting the red card, face
   the lock at **02 Security**. Set **HUD scale** to **150%** and prompts
   to **Gamepad**. Start a reload. Read the denial and the entire button
   hint at the same time. Neither panel should cover the other.
4. Double-tap reload on a partial magazine. Verify the exact loss and
   that reloading an empty weapon reports no loss. At **75%** remap
   reload to **P** and check that the hint follows it. Interrupt with
   fire and with a hit. A hit during a reload should show the brief
   interruption beside the ammo. Start again before it fades.
5. Restore the original binding, prompt mode and scale, then stop PIE.
   No Blueprint or map edits are needed.

## Listen to First Light

Use the [local setup](Production/FirstLight_Fab.md#fit-the-sound-cues)
and a separate test profile. The fitted map is
`/Game/BrokenHorizon/Maps/L_FirstLight_Graybox`. No Blueprint edits
or changes to project audio defaults are required.

1. In **Editor Preferences > Level Editor > Play**, note the previous
   settings. Enable game sound. Select **New Editor Window (PIE)**, two
   players, one process, and **Play As Listen Server**. Focus each view
   to hear its mix. Repeat as **Play As Client** with two clients.
2. At staging, aim away from the partner. Hold fire through 30 rounds.
   Compare the last shot on both views. The display should reach zero
   once. Press fire again for one dry click, then R for an empty reload.
3. Fire once, press R, then interrupt with fire before seating the new
   magazine. Listen for a missing or late insertion. Repeat with damage,
   then finish a reload. Double-tap R on a partial magazine and compare
   the faster three stages with the motion and reserve count.
4. At Security, try F before the card. The refusal should identify
   **01 Admin**. Have one player take the card and the other unlock.
   Listen to the release, swing the door closed and reopen it. Expect
   one closing click as the leaf meets the frame.
5. Compare an indoor shot with one outside. Check the guard and roof
   gun from cover. Repeat at reduced game volume. Record any callout
   that disappears behind the gunfire or lacks a visual counterpart.
6. Stop Play, restore the previous editor settings and leave the map
   unchanged. For a diagnostic repeat, enter
   `Log LogBHFirstLightSound Verbose` in **Output Log**. Return it to
   `Log LogBHFirstLightSound Warning` afterward. Each trace line names the world and source.

## Profile both First Light windows

1. On an isolated test profile open `/Game/BrokenHorizon/Maps/L_FirstLight_Graybox`.
   Under **Editor Preferences > Level Editor > Play**, note the current
   values. Choose **New Editor Window (PIE)**, two players, one process
   and **Play As Listen Server**. Use 1280 × 720 for the new window and
   multiplayer client size. A 718 px height produced 720 visible pixels
   in the measured Windows preview. No Blueprint or level edits are needed.
2. In **Output Log > Python**, run `import validate_first_light_preview as preview`,
   then `print(preview.validate_play())` after both players appear.
   Expect a host and a client. Open Settings and apply a different window
   mode and graphics preset. Verify the quality change and run the check
   again. Restore the original choices. Restart and repeat in **Play As
   Client**. Expect two clients and a server without a player window.
3. After warming the scene, open the console in one window. Check
   `r.ScreenPercentage` and record the graphics preset. Run
   `CsvProfile FRAMES=620` once. Move from Security through smoke in
   opposite lanes. Wait for **LogCsvProfiler** to report the file, then
   use `print(preview.summarize("Profile(YYYYMMDD_HHMMSS).csv"))` in
   Python with that filename from `Saved/Profiling/CSV`.
4. Record the actual dimensions, frame and GPU times, memory and
   stalls. [Compare matching runs](Production/Alpha_Progress.md#two-windows-on-one-gpu).
   Test once more with the guards moving and the patrol firing normally.
   Stop play and restore the previous editor settings.

## Check the warnings at the landing

1. Use the two PIE modes in [Check the patrol at Rally](#check-the-patrol-at-rally).
   The change is in the native HUD. Use the existing Combat Status
   widget without changing its Blueprint, bindings or level.
2. With the other player behind cover, approach the patrol. Aim down the
   sight, then face away and look at the launch until **Press [F] to board**
   appears. The range and yellow bearing belong under health and stamina.
   The label must leave the optic, cargo prompt and weapon readout clear.
3. Repeat on the other screen. In **Settings** try HUD scale 100% and
   150%, then reduced motion and high contrast. In either mode the
   warning stays steady. Check 75% on the smaller display.
4. With an enemy grenade nearby, the amber contact should move below
   the countdown. Compare both bearings, then let the grenade expire
   behind cover. Only the remaining contact should be listed. Break
   contact with smoke. Restore settings and stop PIE.

## Check the patrol at Rally

1. Open `/Game/BrokenHorizon/Maps/L_FirstLight_Graybox`. On a fresh
   licensed install follow [Fit the patrol](Production/FirstLight_Fab.md#fit-the-patrol).
   On the public base map leave all three Patrol fields empty. No Blueprint
   compile or extra level save is needed. The editor marker moves at Play.
2. In **Play > Multiplayer Options** choose two players and **New Editor
   Window (PIE)**. Test **Play As Listen Server** and **Play As Client**
   with two clients. Use separate test saves. After both appear, run
   `import first_light_patrol as patrol` and `print(patrol.validate_play())`
   in **Output Log > Python**. Use `dressed=False` inside `validate_play`
   on the base map. Expect five clear crossings, seven blocking components
   and five sight lines per world. Also rerun `validate_first_light_cover`.
3. Use either outside lane from Security. Leave the other player out of
   sight. Check that the support stays still when the gun turns. Use
   `print(patrol.validate_contact("foot"))` once the head settles. Test
   the warning in smoke with `"clear"`. Stabilize and revive the casualty
   with two separate Interact presses. Move away before the smoke clears.
4. In another run board the launch, stop and check `"boat"`. Compare
   the driver's warning and range with the other player's view. After
   destroying the patrol, allow a second for the head to lower, then use
   `"destroyed"`. Verify the warning clears, health stops dropping and
   the body still stops movement. Stop PIE and restore the play settings.

## Check the north lane and the boat

1. In UE 5.9 open `/Game/BrokenHorizon/Maps/L_FirstLight_Graybox`.
   Choose two players and **New Editor Window (PIE)**. Use an isolated
   test profile. Repeat in **Play As Listen Server** and **Play As Client**.
2. Walk the outside lane beside Comms. Turn towards the ammunition beside
   the switchboards. Try to collect it with both players. Check the
   combined reserve rises by 30, the tin disappears and a retry gives
   neither player more rounds.
3. Go past Rally to the west bank. Aim low at the stern and press
   **Interact** (default **F**). Watch for 15 supplies with Eastern Depot
   as the destination. Use **W** to move, **A/D** to steer and **Space**
   to brake. Stop midstream. **E** should leave the driver aboard.
4. Approach the quay between the posts. Stop and press **E** to step
   onto the deck. Look down at the bow to board again. Reverse with
   **S** towards Rally. Stop and exit on the west bank. Check fuel,
   personal kit and the destination on both screens.
5. Stop Play and restore the previous multiplayer settings. The saved local
   version has the [fitted launch](Production/FirstLight_Fab.md#fit-the-riverbank).
   A clean branch uses the original geometry. No Blueprint wiring, compile or
   asset save is required to play the public version.

This check does not award a sector or complete a resupply mission.

## Check the stores at Comms

Open `/Game/BrokenHorizon/Maps/L_FirstLight_Graybox`. Use two players
and **New Editor Window**. Run **Play As Listen Server**, then **Play As
Client**. Use fresh test slots. The [equipment setup](Production/FirstLight_Fab.md#the-stores-at-comms)
is already present on the dressed working copy. No Blueprint compile or
Save All is required.

1. Get the red keycard in Admin. Past Security, have the carrier store
   and take the card at the north cache. Both windows should see the
   state change. A partner already carrying the card cannot take a second.
2. Have one player take the ammo tin and the other restock medicine.
   Expect 30 reserve rounds within capacity, one medkit and two dressings.
   Spent stock must vanish in both windows and reject a second use.
3. Try the helmet and plate at full durability. They should remain.
   After a hit, check the damaged item offers the local interaction key.
   Repair the helmet and confirm the vest value stays unchanged. Repeat
   for the plate. Try a rebound key and switch the binding back afterward.
4. In **Window > Output Log > Python**, with both players active on the
   dressed map, run the following after replication settles.

```python
import first_light_stores as stores
import first_light_comms as comms
import validate_first_light_cover as lanes
print(stores.validate_play())
print(comms.validate_cover_edges())
print(lanes.validate())
print(lanes.validate_placements())
```

Expect 18 parts per view, 48 edge hits in each world, two complete
Comms routes and 31 impact checks per world. Test results include the
dedicated server when used. The public graybox has the gameplay settings
and simple cases. The extra meshes and dressed checks require the local
imports. Stop PIE and restore the previous Play settings.

## Host First Light

Use `/Game/BrokenHorizon/Maps/L_MainMenu`. This path starts at the
[title screen](Production/FirstLight/60-First-Light-LAN.png) in UE 5.9.
No controller Blueprint changes or new assets are required for the controls.
Use separate test profiles. The pair keeps one host save and backup.

1. Open **Play options > Advanced Settings > Multiplayer Options**.
   Use **Play Standalone**, **Number of Players 2** and
   **Run Under One Process**. Use **New Editor Window (PIE)**.
   To restrict the search to this editor, enter `bh.Session.LocalPIEOnly 1`
   in the Output Log before starting. For the connected checkpoint test
   also enter `net.AllowPIESeamlessTravel 1`.
2. In one window choose **Host First Light**. Wait until the character
   can move. In the other choose **Join Campaign**. Check Admin on both.
   For a repeat use [Resume First Light](Production/FirstLight/61-Resume-First-Light.png).
   Do not click **Host New Campaign** for this test. It starts over in
   the separate world campaign.
3. Give the characters different kits. Have the guest leave and return.
   Check for starting gear on the new connection and the host's current
   objective. Compare a connected restart during defense separately.
4. Return to the menu as host. Check that the guest sees
   [Join Campaign](Production/FirstLight/62-Join-First-Light.png) highlighted.
   Resume as host and rejoin. Check the campaign location and inventory.
   On another pass reverse the hosting roles using separate test saves.
5. Stop PIE and restore the original window, player and console settings.
   Both console variables default to 0 here. For two PCs keep the local
   search filter at 0 and use one standalone PIE window on each machine.
   Test on a LAN with only the intended open campaign. Search currently
   selects the first eligible game.

Check the title at 1280 × 720 and at 3434 × 1402. The player's eyes and
the objectives should stay clear of the controls. Inspect the partner's
trigger hand and optic in motion. Retry a reload interrupted by damage.

## Read the report and choose an order

1. [Host First Light](#host-first-light) with disposable profiles. In
   **Settings > Remap Controls**, assign **War Map** to N for one player and
   a free gamepad button for the other. In **Input Prompts** try Auto and
   Both. Use 1280 × 720 and 150% HUD scale. Finish the opening together.
2. Compare the two reports and each footer. Each player must see the
   assigned button. On long reports hold Page Down or D-pad Down. The
   last line must be reachable without opening Command. Try the old M key.
3. Guest opens Command first. Select **Defend Korona Crossroads**. Keep
   the host on the report. Request defense. Expect a message to try again
   after the host finishes. Check the source supply. Wait for the host
   to open Command and verify the request did not run by itself.
4. When short of ammunition, hold confirm through the warning. Check for
   no charge. Change operation, return, then wait four seconds after the
   next warning. The next press must ask again. Press and release again
   within four seconds to send the request. Both players should arrive
   on one defense with exactly 10 supply spent. Repeat with roles swapped.
5. Restore the recorded bindings, prompts and HUD scale. No Blueprint
   connections or map saves are needed.

## Check the drums outside Admin

1. All players and the server need the same [dressed level](Production/FirstLight_Fab.md#solid-cover).
   Open `/Game/BrokenHorizon/Maps/L_FirstLight_Graybox`. Set **Play >
   Number of Players** to **2** and **Net Mode** to **Play As Listen Server**.
   Choose **New Editor Window (PIE)**.
2. Wait for the navigation build to finish. In **Output Log > Python**,
   run `import validate_first_light_cover as cover` and
   `print(cover.validate_placements())`. Expect 31 impact checks, 21
   body sweeps, two clear traces per world and ten complete routes.
3. Leave the shelter and take the right side of the first tarped load.
   Fire at the nearer drum, then over the lid. Watch the strike on both
   screens and walk into the drum. The player should stay outside it.
   Repeat at the barrier by Admin. Check that the red card remains usable.
4. Stop and repeat with **Play As Client** and two players. The check
   should count three worlds. Return the Play settings to their previous
   values. A separate machine and real devices still need a human check.

## Interrupt a reload

Use [Host First Light](#host-first-light) and a fresh test profile on
both machines. The dressed map has a moving magazine and bolt. The
tracked fallback level can still test ammunition and aim. No Blueprint
edits are required.

1. With the assault kit, fire one round at an empty surface. Hold aim
   and tap R once. Aim should return with 30 loaded and 89 spare.
2. Fire one more shot. Start a reload and open Command with M while the
   magazine is moving. Both views should stop the motion. Close Command,
   wait three seconds and check for 29 loaded and 89 spare. Repeat with
   Pause. The partner can keep moving.
3. Hold aim, tap R and fire once during the reload. Check the bolt on
   the partner's screen. Aim returns with 28 loaded and 89 spare. Repeat,
   releasing aim before firing. Expect hip fire and 27 loaded.
4. Double-tap R within 0.35 seconds. The old 27 are lost. Check for one
   faster reload, 30 loaded and 59 spare. Repeat later under fire.
   A direct hit interrupts a reload. A nonlethal bleeding tick alone
   should allow it to finish.
5. Swap the shooter and observer. Listen for a late magazine click after
   cancellation and check hand contact. Record each screen and device.

## Check orders at the shelter

Use [the two-window setup](#host-first-light). With no unsaved changes,
open **L_MainMenu**. In **Output Log > Python** run
`import runpy, unreal`, then each line below. Both should finish with
**ALL CHECKS PASSED**. No Blueprint changes are needed.

```python
runpy.run_path(unreal.Paths.project_dir() + "Content/Python/validate_strategic_war_map.py", run_name="__main__")
runpy.run_path(unreal.Paths.project_dir() + "Content/Python/validate_ui_polish.py", run_name="__main__")
```

1. Start a new First Light pair. Confirm the card objective is visible
   in place of the shelter reminder. Finish the counterattack, record the
   returning support and their rounds, dismiss the report and close Command.
2. In the shelter both players should see **Open Command**. Walk beyond
   the front posts and return. Pause one player. The other should still see
   the prompt. Repeat after the host resumes the save and the guest joins.
3. Under **Settings > Remap Controls** change **War Map** from M to a free key.
   In **Input Prompts** check keyboard, controller and combined prompts.
   Set **HUD Scale** to 75%, 100% and 150%. Apply the change each time.
   Close settings each time. All three lines must stay inside the panel.
4. Open Command. Add each player's loaded and reserve rounds. Each total
   should match their own kit. A defense recommends 90. Compare returning
   fighters and their ammunition against the same report on both screens.
   Try the return and deployment actions using actual controllers.
5. Restore the original user settings, stop PIE and restore the play settings.

## Lose and rejoin a host

1. Use a test profile. Open `/Game/BrokenHorizon/Maps/L_FirstLight_Graybox`.
   In Play options select two players, Play As Listen Server and New Editor Window.
2. On the host choose **Esc**, then **Return to Menu**. Expect the host
   to save. On the guest check **Connection Lost**, **Join Campaign**
   focus and the fresh kit warning. The host should see the usual menu.
3. Start a fresh test session. This time leave on the guest. Expect no
   warning on the guest and no interruption on the host. In a direct PIE
   test, use `open 127.0.0.1:<port>` with the active port from Output Log.
   Repeat once and verify both characters can move.
4. On separate machines with a LAN host, retry through **Join Campaign**.
   Compare the order, identities and kits before and after returning.
   The direct editor connection cannot prove LAN discovery.

No widget graph or level edit is required.

## Compare kit and action labels

1. In the First Light map, choose two players and **Play As Client**
   in **New Editor Window (PIE)**. Use 1280 × 720. Stand at the red
   card with the HUD at 100%, then 150%. The kit must grow along with
   the ammunition display. Keep the sight, card and objective readable.
2. In **Settings**, try controller prompts, **High Contrast**, **Reduced Motion** and the 80% safe area. With a bleeding wound and a dressing,
   check that the whole button name stays together. With no dressings,
   look for the pouch instruction. The stripe should stay steady. After
   stopping the bleed, try the medkit. Watch progress and stock.
3. At Comms, fill one player's reserve to the current weapon limit.
   Have both players look down at one remaining tin. The full player
   sees **Ammo reserve full**. The other sees their interaction key.
   The full player cannot spend the tin. Have the other player take it
   and check the separate fixed store as well.
4. See the [test views](Production/Alpha_Progress.md#using-the-kit-under-pressure-on-2026-12-31).
   No Blueprint edit or map save is required.

To check a fresh connection, use the guest’s return-to-menu action after
taking the fixed ammo cache. Keep the other player in the world. For
this local PIE check, read the active loopback port from **Output Log**.
In the guest window only, open the console and enter
`open 127.0.0.1:17777` if 17777 is that server's port. Substitute the
logged port otherwise. Run `import first_light_drops as drops` in
**Output Log > Python**, then `print(drops.validate_stores())`. Expect
four results, with the ammo store marked spent. Look at its old position.
No ammo action should appear. Confirm both players still have Rally and
the new guest has a starting kit. Stop PIE and restore settings.

## Inspect the Comms pickups

1. Open `/Game/BrokenHorizon/Maps/L_FirstLight_Graybox`. On
   `FL_PlayerStart`, select the squadmate appearance component. In Details
   confirm **Ammunition Tin** is `SM_vlqjdga_tier_2` and **Medical Pouch**
   is `SM_ycgfdenh_tier_2`. The [local map](Production/FirstLight_Fab.md)
   already has both. No Blueprint compile or save is due.
2. Choose **Play > Advanced Settings**, two players, **Play As Client**,
   **Run Under One Process** and **New Editor Window (PIE)**. Use clean
   test saves. Set one HUD to 100% and the other to 150%. Compare
   [Admin](Production/FirstLight/48-Admin-Prompt.png) and open Security.
3. Clear Comms and leave one of each item. In **Output Log > Python**,
   run `import first_light_drops as drops`, then `print(drops.validate_play())`.
   Expect a server and two views with matching available items. The local
   server has one query target per drop. Only the views need the scans.
4. Both look at the same tin. Press the displayed interaction key together.
   One reserve should gain 30. Have the other player take the pouch.
   Only that player's kit should gain two dressings and one medkit.
   Repeat the check in the log. Consumed targets cannot be used again.
5. Try a remapped key and hold mode. A tap must leave the supply in place.
   Aim or shoot while facing a fresh tin. The prompt should clear, then
   return after lowering the rifle and pausing fire. Check the separate
   [pouch hint](Production/FirstLight/51-Pouch-150.png).
6. Repeat in **Play As Listen Server** with roles reversed. Stop Play
   and restore the original settings. Use the [supply results](Production/Alpha_Progress.md)
   to compare a connected defense restart.

## Inspect the counterattack in Play mode

1. Open `/Game/BrokenHorizon/Maps/L_FirstLight_Graybox` in the dressed local
   project. In **Play > Advanced Settings**, use two players, one process and
   **Play As Listen Server**. Start in **New Editor Window (PIE)**.
2. Take the card at Admin, open Security, clear Comms and take both players
   to Rally. Continue through the report, select the Korona defense and have
   the host confirm deployment. Move into Comms to trigger the first wave.
3. In **Output Log > Python**, while both sides are present, run
   `import validate_first_light_uniforms as kit; print(kit.validate())`.
   Expect two `view` rows, each with two friendly and two hostile soldiers.
   For **Play As Client** with the dedicated server in process, also expect a
   `server` row with the same counts. Two bodies from the first wave may
   remain when the next pair arrives.
4. Compare the [dark headgear](Production/FirstLight/45-Comms-Reinforcements.png)
   and [red head covering](Production/FirstLight/46-Support-Scout.png) from both
   directions. Check running, aiming, turning and falling from a second screen.
   No Blueprint wiring, Compile or map save is needed. Stop PIE and restore
   the previous Play settings.

## Check the shelter report on each screen

In two-player First Light, use **Settings > Audio, Display + Accessibility** to try
100% and 150% HUD scale at 1280 × 720. Repeat with the players'
settings exchanged. After defense, wait outside the shelter to check
1/2. Enter together. Compare the player count with the number of
support fighters home and lost. At 150%, use Page Down or End to see
the last line and Page Up or Home to return. The Continue prompt must
remain visible. Press M on one report and Enter on the other. Check
both maps. Press M to get back to the field if bleeding is shown.
Escape can stop PIE. Restore the original settings after testing.

## Retest the paid Korona defense

1. Open `/Game/BrokenHorizon/Maps/L_FirstLight_Graybox`. Save any
   personal session separately. In **Play > Advanced Settings**, note
   the current player, window and network settings. Use two players,
   New Editor Window, 1280 × 720 and Play As Listen Server.
2. With PIE stopped, note `net.AllowPIESeamlessTravel` in **Output Log >
   Console** and set `net.AllowPIESeamlessTravel 1`. Start PIE. Open
   Security together. Spend one smoke on one player and treat an injury
   on the other. Note individual health and ammunition. Finish Rally,
   continue on both reports and confirm Defend Korona Crossroads once.
3. Before moving into Comms, record positions, both kits, the active
   order and Western FOB stock. Use **Restart Checkpoint** on the host.
   Expect the same order, one cost of 10, both players able to move
   and look, and no attack at the shelter. Check each kit against its
   own earlier values. Repeat on the same server and swap roles.
4. Enter Comms, clear both waves, hold eight seconds, reopen Security
   from the east and walk back. Leave one partner outside the shelter.
   Check 1/2 before regrouping. Compare both reports, survivor counts,
   remaining ammunition, next order and campaign turn. Record elapsed
   game time. A strategic tick can occur at 180 seconds.
5. Repeat with **Play As Client** for a dedicated PIE server. In a
   separate run set `net.AllowPIESeamlessTravel 0` before Play. After
   hard travel expect new remote connections and starting stock. Check
   the same server port, shared order and cost. Use the shelter route
   through Security to rejoin Comms if the partner starts there.
6. End PIE. Restore the recorded network mode, player count, sizes and
   travel setting. No Blueprint edits or asset saves are needed.

## Walk the First Light perimeter

In **Play As Client** with two players on `L_FirstLight_Graybox`, wait
for both characters to spawn. Open **Output Log > Python** and run
`import validate_first_light_perimeter as rim`, then `print(rim.validate())`.
Expect four foot boundaries in each of three worlds. Repeat after a
connected restart. In **Play As Listen Server** expect two worlds.

Walk and jump toward the cliff on both outside lanes. Keep moving along
each lane to Rally. Look across the rim through the sight. Foot movement
must stop at the ground, with no snag along the lane. Check the ferry
to the east landing as a separate travel test. Stop PIE. No asset edits
or Blueprint compilation are required.

## Check a casualty at Rally

1. Open `/Game/BrokenHorizon/Maps/L_FirstLight_Graybox`. Set Play to
   **New Editor Window**, two players and **Play As Client**. Start
   with a disposable campaign. Finish Comms before entering Rally.
2. If a partner falls, keep one player inside the zone. Look for the
   [request for aid](Production/FirstLight/40-Rally-Wait.png). Face the
   casualty within three metres. Press **F** to stabilize. At 1 HP,
   look for the [revive prompt](Production/FirstLight/41-Rally-Revive.png).
   Press **F** again. Expect 35 HP and a single shared result.
3. Repeat with a replacement. Leave the zone before the replacement
   arrives. Check that both screens still show Rally until one person
   returns. Continue on both screens and deploy once. Move and turn
   with both characters. Treat an injured guest with **J** and compare
   stock with the server. Repeat as **Play As Listen Server**.
4. Stop PIE and restore the original play settings. No Blueprint,
   asset or map edits are needed.

## Confirm the return from Comms

Follow the [cover check](TEST_MATRIX.md) once the PIE server has built
navigation. Expect **PASS two complete routes around solid Comms cover**.
The fix runs on authority when the level starts. No Build Paths, Blueprint
compile or map save is needed. After defending Korona, take the squad
back through the open Security door. Wait outside the shelter until the
lead player enters. Compare [1/2](Production/FirstLight/38-Regroup.png)
and then the [shared result](Production/FirstLight/39-Defense-Report.png).
Allow for different damage, remaining ammunition and squad casualties.

## Check shared access on the dressed level

1. Use **Content > BrokenHorizon > Maps > L_FirstLight_Graybox** with isolated
   campaign saves. In **Play > Multiplayer Options**, choose **2 players**,
   **Play As Listen Server** and **New Editor Window (PIE)**. Repeat with
   **Play As Client** for the dedicated pair.
2. Confirm both screens say **Take the red keycard inside 01 Admin**. Send one
   player to the locked leaf at **02 Security**. Press **F**. Expect
   [a refusal](Production/FirstLight/34-Security-Locked.png), two charges and
   no armed device. Check that the other player still sees the card.
3. Beside the divider inside Admin, face the [card on the crate](Production/FirstLight/33-Admin-Card.png)
   and press **F**. In a checkout without the scan, check the floor at the same
   pickup. Both screens should name Security. Use **F** there with the other
   player and move aside. Pass the [open door](Production/FirstLight/35-Security-Open.png).
4. Check **Clear the guards at 03 Comms** on both screens. After all three
   fall, follow either outside lane to **04 Rally** and compare the
   [report](Production/FirstLight/36-Korona-Captured.png). Swap roles in a
   fresh session. Restore the previous Play settings. No Blueprint compile
   or asset save is required.

## First Light visuals on UE 5.9

Open **Content > BrokenHorizon > Maps > L_FirstLight_Graybox** and press
**Play** on the authoring machine. The [local setup](Production/FirstLight_Fab.md)
records the 30 listings, import order, map backup, Python checks and pictures.
A public checkout uses the original map. Never resave a dressed map if its
dependencies are missing. No Blueprint compile or Save All is required.

Under **Play > Multiplayer Options**, choose two players, **Play As Listen
Server** and **New Editor Window (PIE)**. Repeat with **Play As Client**.
Check the muted red beret on the other player, uniformed sentries, rifle,
sight, hand contact and reload interruption. Trigger a two-step rescue,
then run through the turn-two return below. Compare each HUD at 100% and
150% at 1280 × 720. Record the actual window sizes, GPU warnings, controls
and both results in [Playtests](Production/outputs/01a2c9e4-a366-75c1-bb80-f716339aee5e/Broken_Horizon_Alpha_Timeline.xlsx).
Restore the previous multiplayer settings after stopping PIE.

### Starting equipment and Western FOB

Use a fresh test profile. Open **L_FirstLight_Graybox** and choose **New
Editor Window (PIE)**. At each spawn compare the lower-left kit with
inventory. Look for **SMOKES 1 [K]** and **FRAGS 2 [G]**. In standalone,
throw smoke with K and load the checkpoint. Expect zero smoke after
loading. Repeat from the title screen with Continue using a separate save.

Open **L_BrokenHorizon_World** and wait for streaming. Walk forward at the
Western Forward Base. In **Settings > Audio, Display + Accessibility** compare HUD scale
100% and 150%. Turn so the vehicle icon passes under the objective, across
the middle and under Local AO. The label should stay clear of both panels.
Check the sector report against the bottom ammunition block at 1280 × 720
and 1920 × 1080. Restore your original preferences. No asset edits are needed.

### Shared smoke and fragmentation

In **Play As Client** with two players, use K on the guest and repeat
while empty. Expect one cloud in both views. Check that only the thrower
loses one smoke. Use G, then repeat on **Play As Listen Server** with the
roles reversed. Hold G for over 2.5 seconds and release. Expect the
server log to report `cook=2.50 fuse=1.00` with the default kit. Separate
enemy grenade events by their `BH_AI_GRENADE_THROWN` log lines.

Validate campaign slots with `UBHSaveSubsystem::HasValidSaveGame` and
`LoadProgress`. Raw `LoadGameFromSlot` cannot read a protected BHSE
checkpoint and can crash Unreal. Keep test profiles separate from player saves.

## Task: Verify the player Blueprint contract

**Why Editor work is required:**

ABHCharacter owns the gameplay components and creates widgets from
Blueprint-assigned class properties. The source and asset paths exist, but the
current text checkout does not prove the assignments inside
Content/Characters/BP_BHCharacter.

**Steps:**

1. Open Content/Characters/BP_BHCharacter in the Unreal Editor.
2. In Class Defaults, inspect the exact properties PlayerMappingContext,
   MissionData, InteractionPromptClass, ObjectiveWidgetClass,
   ObjectiveNotificationWidgetClass, AmmoHUDWidgetClass,
   CombatStatusWidgetClass, PauseMenuWidgetClass, InventoryWidgetClass,
   MissionCompleteWidgetClass, DeathWidgetClass, and SubtitleWidgetClass.
3. Where the project intends an assignment, verify the asset resolves to the
   existing content paths: Content/BrokenHorizon/Input/IMC_Player;
   Content/BrokenHorizon/UI/MBP_InteractionPrompt;
   WBP_Objective; WBP_ObjectiveNotification; WBP_AmmoHud;
   WBP_CombatStatus; WBP_PauseMenu; WBP_Settings; and the corresponding
   native/Blueprint classes present in the Content/BrokenHorizon/UI folder.
   The text asset listing does not show a WBP_Inventory asset, so verify
   InventoryWidgetClass against the actual class and do not guess an
   inventory assignment.
4. Do not invent or substitute a MissionData asset. If MissionData is null or
   points to a missing asset, record the exact property/path and stop for a
   content decision.
5. Compile and save BP_BHCharacter only if an existing assignment is corrected.

**PIE verification:**

1. Set the PIE map to /Game/BrokenHorizon/Maps/L_FirstLight_Graybox.
2. Possess the configured player and confirm the objective, interaction prompt,
   ammo, combat-status, subtitle, and notification widgets appear only for the
   local player.
3. Verify IMC_Player action assets drive movement, look, interact, fire, aim,
   reload, pause, jump, crouch, and sprint. Record any missing binding by
   action name.

**Status:** Pending

## Task: Verify the game-mode and editor-module contract

**Why Editor work is required:**

DefaultEngine.ini points to
/Game/BrokenHorizon/Core/BP_BHGameMode.BP_BHGameMode_C, while the descriptor
declares BrokenHorizonEditor and the editor target currently lists only
BrokenHorizon in ExtraModuleNames. The editor build passed, but Blueprint
availability of UBHWorldBuilderLibrary is not proven.

**Steps:**

1. Open Content/BrokenHorizon/Core/BP_BHGameMode and inspect the parent class,
   GameStateClass, PlayerControllerClass, and Default Pawn Class.
2. Confirm the configured gameplay shell uses ABHGameMode, ABHWarGameState,
   ABrokenHorizonPlayerController, and BP_BHCharacter as intended by the
   source/configuration.
3. Open a test Blueprint or the appropriate editor utility search and search
   for the functions exposed by UBHWorldBuilderLibrary from
   Source/BrokenHorizonEditor/Public/BHWorldBuilderLibrary.h.
4. Do not run destructive world-builder functions during this audit. Do not
   rebuild or overwrite a map.
5. Compile/save only assets that were actually changed by an intentional
   editor decision.

**PIE verification:** None until the editor module's function availability
and ownership are confirmed.

**Status:** Pending

## Task: Run the First Light interaction route

**Why Editor work is required:**

The production keycard, door, guard, extraction, navigation, UI, and audio
chain uses map actors, instance PersistenceID values, Blueprint presentation,
and server authority. C++ route automation can exercise contracts, but it
cannot prove player traversal or feel.

**Steps:**

1. Open /Game/BrokenHorizon/Maps/L_FirstLight_Graybox.
2. Confirm the placed keycard, door, guard/operation site, and extraction
   actors have stable instance PersistenceID values and that the map contains
   the intended navigation data.
3. Start a one-client PIE session and follow the objective order:
   FindRedKeycard, UnlockSecurityDoor, EliminateGuard, ReachExtraction.
4. Before collecting the card, attempt the locked door and record the prompt
   and rejection. If a wrong-card fixture exists, record that rejection too.
   Collect the real card, interact with the door, complete the guard step, and
   overlap extraction.
5. Stop PIE. With `L_FirstLight_Graybox` still open, set **Play > Multiplayer
   Options > Number of Players** to **2** and **Net Mode** to **Play As Client**.
   Start **New Editor Window (PIE)**. Keep both game windows visible. Leave
   Strategic Command closed until extraction so this stays on the opening
   four-objective route. Check the sky and the **Korona / Staging**
   sign in both views. The transport marker should stay out of the
   opening strategic briefing and reappear when the briefing ends.
6. Have one player take the red card in **01 / Admin** with **F**. The
   other player uses **F** at **02 / Security**. Both pass the open leaf,
   fire with **left mouse**, check the hit indicators and reload with **R**.
   Use **H** for bleeding and **J** for a medkit when needed.
   At 1280 by 720 repeat with **Settings > HUD Scale** at its 150%
   maximum. Apply the change, then check that **UNLOCKED** clears the
   objective list and health bars. While firing through the door, check
   that no checkpoint, close-door or boarding hint covers the bleeding
   warning. Stop firing and face
   the open door. Its close hint should return after 0.4 seconds.
   Verify that **F** still works. Reopen the door before regrouping.
7. After the three guards fall, turn back toward Security. Take either
   outer lane alongside the compound and round the far end. Watch for
   the armored vehicle. Regroup at **04 / Rally** and enter the marked
   zone. Verify that both views have a readable **04 / Rally** sign.
   The vehicle label should clear the upper-left objective list. Compare
   both reports before either player continues.
8. Verify the report and Continue hint fit on screen at 150% HUD scale.
   On an overflowing report, use the wheel, **Page Down**, **Page Up**,
   **End** and **Home**. Check the final line and the fixed Continue hint.
   Have one player press **Enter** and the other **M**. Check both are
   at the shelter, the next priority is **Defend Korona Crossroads**, and
   health and kit stay stable. Close Strategic Command with **M**.
   Walk with **W**, look around and check the weapon HUD on each
   player. The red card objective should stay cleared. Repeat with
   **Play As Listen Server**.
9. Record the map, player roles, inputs, report values, any visible or
   audio issues, and the first divergence. Stop PIE. No Blueprint wiring,
   map save or asset changes are required.
10. On a second run of steps 5–9, keep the two players close enough
    for a rescue during combat. When one goes down for the first time,
    have the other face the fallen teammate's chest within three metres.
    Confirm the timer is counting down. Use the indicated Interact key
    (default **F**) once to stabilize. Expect one fewer dressing, 1 HP
    and a stopped countdown. Use Interact again for a medkit. Confirm
    35 HP, no old alert, a standing teammate with the rifle facing
    forward, and working aim and movement. In hold mode check that
    the prompt reflects the setting. Repeat with the players reversed.
11. After the revived player takes another fatal hit, check that the
    replacement can move at the shelter after about two seconds. The
    current objective, shared card and turn should be unchanged.
    Regroup and complete the remaining objectives. Compare reports
    and confirm the rescue did not award an extra result. With no
    operation committed, stay in Command beyond the old two-minute
    interval. Look for **UPDATE ON HOLD**. Both players should still
    see the same turn and sector ownership.
12. With a wounded player below 60% health and out of medkits, open
    the deployment panel for **Defend Korona Crossroads**. Check the
    equipment counts, **WOUNDED + MEDICAL GAP** and the squad summary
    on three separate lines. One press of **Enter** should warn the
    player. Let the four-second warning expire without confirming.
    Restore the previous HUD scale, apply it and stop PIE.
    No Blueprint or map changes are required.
13. In a two-player **Play As Listen Server** session, repeat the
    route through step 8. Compare both players' health, rifle counts
    and medical supplies before leaving Command. On the host, select
    **Defend Korona Crossroads**, Route A, and press **Enter**.
    Confirm within four seconds if the equipment warning appears.
    Look for two separate positions around 10 m from the compound,
    a defense waypoint on both screens and no opening guards.
14. Before entering the 6 m ring, press **Esc** on the host and
    choose **Restart Checkpoint**. Use separate game processes for
    seamless travel if the PIE session does not allow it. Keep the
    guest connected. Verify the original equipment and one deployment
    charge. Move both players with **W**, then move only the guest
    inside the perimeter. Both should enter the first counterattack
    together. Record the enemy count. Keep playing for the return check.
15. Split the two approaches to Comms and repel each wave. Stay
    inside the defensive line until the hold finishes. The objective
    should switch to **Staging Shelter**. Check the support troops
    start following again. Walk both players back through Security,
    opening the door with **F** if needed.
16. Let the guest enter the shelter first. Keep the host at least
    10 m away. Check both players see **PLAYERS 1/2** and can still
    move and fire. Bring the host within 4.5 m of the shelter and
    surviving support within 7.5 m. Check both reports match. Press
    **M** on the guest and **Enter** on the host. Compare the next
    priority and the campaign total on both maps, then stop play.
    No new assets or Blueprint changes are needed.

**PIE verification:** The four objective IDs advance exactly once in order;
the locked door does not open without the required credential; the correct
credential unlocks it; extraction completes; both clients show the same
authoritative result.

**Status on 2026-12-30** — Scripted play passed on loopback with a
dedicated server and with player A hosting. A separate dedicated run
checked a fresh join. Compare **+4.5 supply** on both reports with the
latest campaign event after three hostile losses. Two-person PIE,
audio and feel remain open.
