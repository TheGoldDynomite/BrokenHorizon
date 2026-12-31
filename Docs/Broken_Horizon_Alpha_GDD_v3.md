# Broken Horizon game design for the two-player alpha

**Version 3.3, 31 December 2026.** First Light and the six-sector resistance campaign. Pre-alpha on Unreal Engine 5.9 for Windows. The [design modules](GDD_Modules/Broken_Horizon_Modular_GDD_Index.docx) hold the wider scope.

## A foothold at Korona

One fighter is bleeding behind the Comms desk. The second has the last dressing. The road home is exposed, and the occupation has a vehicle covering the crossing. Do they spend their last medical supplies to hold Korona, or withdraw while both can still walk?

Broken Horizon is a first-person guerrilla warfare simulation. Two local fighters belong to a small resistance in an occupied mountain region. They depend on civilian trust, captured stores and roads they can keep open. A raid can succeed even when the pair leaves the enemy in control of the site.

![Two players approach Admin in the running First Light level. The guest sees the partner in a muted red beret.](Production/FirstLight/28-Partner.png)

### The first playable milestone

On the same LAN, choose **Host First Light**. Once the host is in the field, the partner chooses **Join Campaign**. On a later visit the host chooses **Resume First Light**. See the [title screen](Production/FirstLight/60-First-Light-LAN.png).

Clear First Light at Korona, repel the counterattack and return with the survivors. Compare one shared report and two personal kits. Each player explains the next order. Repeat with the roles reversed and no developer help.

Aim for **15–25 minutes from staging to the first report** with a new pair. Time the counterattack separately. These are [pacing targets](GDD_Modules/GDD-06_Missions_and_First_Light.docx). A timed human run is still due.

## First Light, from the shelter to Rally

One objective, two useful jobs. One fighter can check a route, watch an exposed angle or bring aid while the other works a lock or reloads. Switch jobs as conditions change. Controls below use the default bindings.

| Landmark | Player taking the lead | Partner and shared result |
| --- | --- | --- |
| 01 Admin | Look down by the divider. Take the red card from the wooden crate with F. | Cover the entrance. Both players see Security become the next objective. |
| 02 Security | The other player opens the door with F. Step aside so the pair can pass. | Try the lock early on a repeat run. Refusal leaves the card available and the route recoverable. |
| 03 Comms | Clear the three guards. Check the helmet, plate and medical supplies. Decide who needs the 30 rounds by the switchboards. | Watch the other approach. Account for each threat and call the reload. Both players draw from one cache. |
| 04 Rally | Turn toward Security. Take either outside lane around the wall. | Watch the vehicle and regroup in the marked zone. Compare the first report before continuing. |

The end wall is solid. Use a lane beyond Security. Rally waits for a downed partner to stand or be replaced. If both leave to give aid, return to finish.

### The second trip changes the stakes

At the report the host can use **Enter** to continue. **M** opens Command by default. Once the host finishes reading, either fighter can request **Defend Korona Crossroads** on Route A. The host saves. Restart together. Compare both kits and check for one 10-supply charge.

Have the guest enter Comms first. Repel two waves of two attackers. Hold for eight seconds and escort survivors through Security. Both screens must show **1/2** until the second player reaches the shelter. Compare merit and the next order on turn two. If a deadline passed in the field, account for the extra turn.

![The lit doorway back toward Admin on the return from Comms.](Production/FirstLight/26-Final-Return.png)

## Combat, recovery and limited equipment

Check each assault kit at spawn and after Continue. Start with 30 rounds loaded, 90 spare, three dressings, two medkits, two fragmentation grenades and one smoke grenade. A tin holds rounds. A pouch holds medicine. Only the player who takes a supply gains it.

| Situation | Decision and feedback |
| --- | --- |
| Crossing a lane | Aim with the right mouse button, fire with the left and reload with R. Use K for smoke or G for a fragmentation grenade. Call the crossing. |
| Hurt but mobile | H treats bleeding. J uses a medkit. Show the injury, available treatment and remaining stock without covering the sight or the route. |
| Partner down | Face the casualty’s chest within three metres. Use F for a dressing to stop the countdown at 1 HP. Use F again for a medkit. The partner should stand at 35 HP and regain movement and aim. |
| Replacement needed | After a second lethal hit, cover the replacement’s return from the shelter. Compare kit and objective before moving on. |

## Who owns the result

The server decides each outcome. Players share access and orders, each with their own kit. The [decision record](DECISIONS.md) defines how to restore that state.

| Transition | Required behavior |
| --- | --- |
| First Light and idle planning | In First Light, pause strategic time between orders. The first result advances one turn. Active orders keep their deadlines. |
| Connected restart | Keep one order and one charge. Restoring distinct kits currently requires the original connection and matching primary save. |
| Lost connection | The host reopens the campaign. A guest uses Join Campaign and gets a fresh kit. Saved progress stays with the host. |
| Continue | Report success after loading. Offer a valid backup if needed. If both files fail, preserve them and explain why. |

**Save boundaries.** First Light uses BrokenHorizon_FirstLightCoop for a pair and BrokenHorizon_Solo for one player. The world campaign and direct map starts use BrokenHorizon_Checkpoint. Each has a backup.

**Hosting.** Host New Campaign replaces world progress. Test with separate profiles. Repeat as a listen pair and on a dedicated server. A packaged server still needs a build path.

## Keeping the resistance alive

At the map, the pair should be able to explain what the occupation controls, how reliable the last report was and what they can afford to lose. Give them a reason to leave a stronger enemy alone. Coming home with the truck, two survivors and information about the next attack can be worth more than another checkpoint.

### A working example for the three-sector test

Dovren needs aid. North Pass is neutral. Korona is under pressure. There is stock for one commitment before the next shipment. One player reads the report. The other checks the vehicle, medicines and support. Both can propose a choice. The server accepts one valid order and the host saves it.

| Choice | Immediate trade | Evidence on the next turn |
| --- | --- | --- |
| Deliver aid | Spend 10 supply at a legal source. A route into hostile territory risks exposing the delivery. | Show the recipient, cost and change in civilian support or intelligence. Explain an interrupted convoy. |
| Take the pass | Commit a team and transfer troops if the source can spare them. | Show who controls the road and whether a permanent garrison actually arrived. Warn if the new position is thin. |
| Raid and leave | Choose an eligible hostile site. Exposure or casualties can make the same sabotage more costly. | Report the alarm, support, enemy response and remaining stock. A quiet success and a loud one should lead to different choices. |
| Keep the pair alive | Abandon an exposed objective when the cost becomes too high. Bring back whoever can travel. | Account for personnel, consumed medicine and lost cargo. Offer an affordable recovery order while HQ survives. |

### What already has rules

The [war subsystem](../Source/BrokenHorizon/Private/BHWarSubsystem.cpp) tracks local support, intelligence, enemy pressure, garrisons and supply. In the current tuning, a clean success adds four support and removes eight pressure as a separate raid adjustment. A loud raid removes six support and adds twelve pressure. Other operation effects and limits also apply. The final report must reconcile the total.

### What still needs proof

Run the same raid twice from one save. Leave quietly in one run and trigger an alarm in the other. After Continue, ask both players what changed in local trust, patrol pressure and available orders. Each should be able to name a decision they would now make differently and explain why.

## Growing from one compound to six sectors

After First Light passes the multiplayer quality review, connect Dovren Village, North Pass and Korona Crossroads. This triangle lets the pair choose between a direct road and a longer approach. On every trip they should know why they are going, what they carry, what they risk and where they can recover.

The six-sector plan uses the [existing strategic connections](Production/Alpha_Manifest.md). Starting control describes a fresh strategic state. First Light can change control at Korona. Each road still needs an actual departure, arrival and return with both players.

| Sector | Initial control | Neighbors and purpose |
| --- | --- | --- |
| Western FOB | Friendly | Dovren. Recruit, treat casualties, equip and pay for a deployment. |
| Dovren Village | Friendly | Western FOB, North Pass and Korona. Defend the route back to base. |
| North Pass | Neutral | Dovren and Korona. Secure a checkpoint to retain an alternative approach. |
| Korona Crossroads | Enemy | Dovren, North Pass and South Bridge. Hold the route between the two halves of the region. |
| South Bridge | Enemy | Korona and Eastern Depot. Recover the crossing when access is lost. |
| Eastern Depot | Enemy | South Bridge. Establish a usable destination before sending supplies. |

### A choice with a visible consequence

Suppose the pair has enough stock for one deployment and the direct Dovren road is threatened. Holding North Pass might preserve the longer route. Defending Dovren might protect the next shipment. The briefing should show the cost and threatened service. The report should show which service survived. This is a proposed tuning scenario for the three-sector playtest.

### When a road counts as playable

Check each of the six links in both directions. Start at a recognizable departure point and follow the route using its signs. At the far end, find the same partner, vehicle, casualty, fuel and cargo that left the previous sector. Load the checkpoint and compare again. Record a separate failure for a missing physical site even if the strategic map shows a valid connection.

## Four operations that change the next decision

Prepare at a friendly site, choose an order and route, travel together, fight or evade, recover casualties, then extract or return. Review the outcome, treat and recruit, restock, save and choose again. Every family must make at least one subsequent decision meaningfully different.

| Family | Proposed test | Consequence to verify after Continue |
| --- | --- | --- |
| Attack | Approach North Pass head-on or flank the checkpoint. The Attack A site has five guards, separate from the three in First Light. | Capture changes access and garrison cost. A withdrawal leaves a legal route home. |
| Defense | Protect Dovren’s perimeter. Compare holding the site with pulling out to save a casualty. | A lost service or reduced strength changes the next order. A successful hold preserves an option. |
| Raid | Choose a hostile depot site, approach quietly, sabotage once and escape under alert. Confirm the site before assigning it to Korona. | Credit sabotage once. Early withdrawal and a completed raid produce distinct reports and rewards. |
| Resupply | Prove a short run to an eligible friendly receiver in the triangle, then a longer trip after securing access to the east. | Debit the sender once, account for any lost cargo and credit the receiver once. The next order reflects available stock. |

**The long delivery uses four roads.** Go from Western FOB through Dovren, Korona and South Bridge to Eastern Depot. Recover a broken link. The optional launch beyond Rally carries 15 supplies. Use F to board, W/S to move, A/D to steer and E to leave at a clear bank. A receiving station and a delivery that survives reload are still due.

### Winning, losing and recovering

The [campaign rules](../Source/BrokenHorizon/Private/BHWarSubsystem.cpp) award victory when every sector is friendly. Enemy control of headquarters or loss of all friendly sectors ends the campaign in defeat. Resolve the committed operation before declaring either result. Reload the terminal save and verify the same outcome on both screens.

A lost bridge or an empty store is a setback while the force still holds headquarters. Test an affordable recovery order before the situation becomes terminal. A player must understand why the force lost and choose deliberately whether to start again.

## What the player must see and hear

At first light the occupied compound should look like a place people worked in yesterday. Use wired fencing, numbered doors, a radio desk and weathered stores. The tower and warm entrance lights guide the return. A moving head must stand out against the slope. Clothing and posture should identify a partner at a glance.

![A cargo launch at the edge of the compound, facing the opposite quay. Captured in First Light.](Production/FirstLight/74-Riverbank.png)

**Realism standard.** The [45 free Fab listings](Production/FirstLight_Fab.md) cover terrain, stores, uniforms, rifle, sight and the river crossing. Use documented scans, artist-made models and recorded or authored sound. Exclude AI-generated assets. Verify grip, sight alignment, footing, scale and cover under fire.

**Readability.** Test at 1280 × 720 with the HUD at 100% and 150%. Check that the unlock notice clears the objective list, the vehicle label leaves space for Rally and the final report line stays reachable with the wheel or Page Up and Page Down. Keep Continue visible. Repeat with the supported controller layout.

**Sound and motion.** Distinguish an empty rifle, nearby fire, a lock opening and a completed treatment. Pair each essential sound with text or animation. Check your partner’s stance, injury and recovery from both sides of a doorway. Repeat at reduced volume.

### Make the cause of failure visible

Each player needs to distinguish a locked door, a missed interaction, an empty kit and a teammate outside the regroup zone. During fire, prioritize immediate injury and ammunition. Restore the nearby door prompt once fire stops. A failed action should explain what the pair can do next.

In the first usability session, observe when the players call out a threat, announce a reload, request treatment or wait for a partner. Record the first missed cue and its consequence. A second attempt with no verbal coaching tests whether the fix helped.

## When to invite a second pair

[Scripted checks](PROJECT_STATE.md) cover local co-op, recovery, the first order, contested ammunition and the river. Two people still need to complete the route with their own controls. A fresh pair must be able to recover from a mistake and reach the next decision using the game’s cues.

| Checkpoint | Forecast at 20 hours per week | Evidence required |
| --- | --- | --- |
| First playable | 29 Jan, 80 hours | Two people complete First Light and the return from defense, then swap responsibilities. |
| First Light quality, G2 | 26 Feb, 160 hours | Prove recovery, both hosting paths, real controls, sound, legibility and measured performance in an approved build. |
| Three sectors, G3 | 2 Apr, 260 hours | All four operations change a later choice. After reload, compare support, pressure and available orders. |
| Six sectors, G4 | 14 May, 380 hours | Check both directions of all six roads, casualties and a disrupted four-road delivery. |
| Private alpha, G5 | 16 Jul, 560 hours | Reach victory, recovery and defeat. Pass remote tests, a two-hour session, a clean installation and a fresh pair’s run. |

These are cumulative estimates from Monday 4 January 2027. The [editable timeline](Production/outputs/01a2c9e4-a366-75c1-bb80-f716339aee5e/Broken_Horizon_Alpha_Timeline.xlsx) reserves four of each 20 hours for fixes and retesting. Measure actual effort after the first four tasks. The first full campaign target of four to six hours is provisional. Time two paths before committing to it.

### What can wait

Protect the two-person route, four operation families and six connected sectors. Keep larger squads, the complete arsenal, extra mission variants, escort and rescue outside the estimate. Revisit them against the [alpha roadmap](Production/Alpha_Roadmap.md) once the pair can finish the campaign.

A crash on reload, lost save, conflicting report, unreachable order or unreadable threat stops acceptance. Keep the build private until the distribution path, performance limits and tester audience are agreed. A forecast date alone cannot close a milestone.
