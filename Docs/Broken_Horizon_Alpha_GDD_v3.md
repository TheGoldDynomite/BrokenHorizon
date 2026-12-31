# Broken Horizon game design for the two-player alpha

**Version 3, 30 December 2026.** Pre-alpha on Unreal Engine 5.9 for Windows. This is the working design for First Light and the six-sector campaign. The [design modules](GDD_Modules/Broken_Horizon_Modular_GDD_Index.docx) retain the wider game vision.

## What two players should remember

One player has the last dressing. The other is down in the doorway to Security. The pair can spend smoke and attempt a rescue, or risk a replacement running back from the shelter while the survivor holds the door. They should remember that decision when they read the next order and see what equipment they have left.

Broken Horizon is a first-person military simulation about keeping a small resistance force alive in a fictional mountain region. A rifle can win the fight at Comms. Getting both people and their support troops back to staging determines what the force can attempt tomorrow.

![The view from Korona staging toward Admin in the saved First Light level.](Production/FirstLight/24-Final-Staging.png)

### The first playable milestone

Two people start at Korona, clear First Light, defend the captured compound and return together. They compare the same result, inspect their own remaining supplies and identify the next order. Repeat with the players trading responsibilities. The pair must finish with ordinary controls and no developer intervention.

Aim for **15–25 minutes from staging to the first report** for a new pair. Time the follow-up defense separately. This is the [First Light pacing target](GDD_Modules/GDD-06_Missions_and_First_Light.docx). A timed run with two new players is still due.

## First Light, from the shelter to Rally

Give the pair one shared objective and two useful jobs. The closest player can interact while the other watches an exposed angle, checks a route or brings aid. Swap as the fight changes.

| Landmark | Player taking the lead | Partner and shared result |
| --- | --- | --- |
| 01 Admin | Follow the road to the desk. Face the red card and use F. | Cover the entrance. Both players see Security become the next objective. |
| 02 Security | The other player opens the door with F. Step aside so the pair can pass. | Try the lock early on a repeat run. Refusal leaves the card available and the route recoverable. |
| 03 Comms | Clear three opening guards. Call a reload before breaking cover. | Watch the second angle, treat a wound and account for each threat. Rally becomes active once. |
| 04 Rally | Turn toward Security. Take either outside lane around the wall. | Watch the vehicle and regroup in the marked zone. Compare the first report before continuing. |

The end wall is solid. If both players follow the marker into the wall, improve the sightline from Comms to the outside lane before adding another HUD message.

### The second trip changes the stakes

Use **Enter** as host and **M** as guest at the report. The host selects Route A for **Defend Korona Crossroads**. Restart the checkpoint with the guest connected. Check for one deployment charge and compare health, ammunition and medical stock.

Let the guest enter the perimeter first. Repel two waves totaling four attackers, hold for eight seconds, then lead surviving support through Security. Let one player reach the shelter alone. Both screens should show **1/2** until the partner arrives. Regroup with the survivors and compare the turn-two report, merit and next priority.

![The lit doorway back toward Admin on the return from Comms.](Production/FirstLight/26-Final-Return.png)

## Combat, recovery and limited equipment

Check the assault kit at spawn and after Continue. Each player starts with 30 rounds loaded, 90 in reserve, three dressings, two medkits, two fragmentation grenades and one smoke grenade.

| Situation | Decision and feedback |
| --- | --- |
| Crossing a lane | Fire with the left mouse button. Reload with R from cover. Use K for smoke or G for a fragmentation grenade. Call the crossing. |
| Hurt but mobile | H treats bleeding. J uses a medkit. Show the injury, available treatment and remaining stock without covering the sight or the route. |
| Partner down | Face the casualty’s chest within three metres. Use F for a dressing to stop the countdown at 1 HP. Use F again for a medkit. The partner should stand at 35 HP and regain movement and aim. |
| Replacement needed | After a second lethal hit, cover the replacement’s return from the shelter. Compare kit and objective before moving on. |

## Who owns the result

The server decides each outcome. Players share access and orders, each with their own kit. The [decision record](DECISIONS.md) defines how to restore that state.

| Transition | Required behavior |
| --- | --- |
| First Light and idle planning | In First Light, pause strategic time between orders. The first result advances one turn. Active orders keep their deadlines. |
| Connected restart | Keep one order and one charge. Restoring distinct kits currently requires the original connection and matching primary save. |
| Lost connection | Explain how to rejoin. Check identity, item counts and the order after reconnecting. Never transfer a stranger’s kit. |
| Continue | Report success after loading. Offer a valid backup if needed. If both files fail, preserve them and explain why. |

**Save boundaries.** Start Solo uses BrokenHorizon_Solo. Hosted and direct-map games use BrokenHorizon_Checkpoint. Each has its own backup. Use separate test profiles.

**Hosting.** Test one listen host and one guest, then two clients on a dedicated server. Compare both reports and inventories. This UE 5.9 installation lists Game and Editor targets. A packaged server still needs a build path.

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

**The long delivery uses four roads.** Western FOB to Dovren, then Korona, South Bridge and Eastern Depot. The pair must have a way to recover a broken link. A boat remains a candidate until boarding, unique route identifiers, a working receiver and saved delivery all pass.

### Winning, losing and recovering

The [campaign rules](../Source/BrokenHorizon/Private/BHWarSubsystem.cpp) award victory when every sector is friendly. Enemy control of headquarters or loss of all friendly sectors ends the campaign in defeat. Resolve the committed operation before declaring either result. Reload the terminal save and verify the same outcome on both screens.

A lost bridge or an empty store is a setback while the force still holds headquarters. Test an affordable recovery order before the situation becomes terminal. A player must understand why the force lost and choose deliberately whether to start again.

## What the player must see and hear

The first view should answer three questions. Where is my partner? Where do we go? What can we use for cover? Keep the shelter warm, the yard cool and the distant ridges quieter than the silhouettes in the compound. White lane edges and numbered signs make the route readable without relying on color alone.

![Lane markings, a pallet and concrete barriers frame the approach to Admin.](Production/FirstLight/25-Final-Approach.png)

**Current visual pass.** The [First Light setup and evidence](Production/FirstLight_Fab.md) covers four free Quixel assets, original mountain and utility meshes, a corrected berth sign and a light at the return door. The new scenery leaves existing collision in charge. Walk both sides and check that decorative cover never promises protection the player cannot use.

**Readability.** Test at 1280 × 720 with the HUD at 100% and 150%. Check that the unlock notice clears the objective list, the vehicle label leaves space for Rally and the final report line stays reachable with the wheel or Page Up and Page Down. Keep Continue visible. Repeat with the supported controller layout.

**Sound and motion.** Distinguish an empty rifle, nearby fire, a lock opening and a completed treatment. Pair each essential sound with text or animation. Check your partner’s stance, injury and recovery from both sides of a doorway. Repeat at reduced volume.

### Make the cause of failure visible

Each player needs to distinguish a locked door, a missed interaction, an empty kit and a teammate outside the regroup zone. During fire, prioritize immediate injury and ammunition. Restore the nearby door prompt once fire stops. A failed action should explain what the pair can do next.

In the first usability session, observe when the players call out a threat, announce a reload, request treatment or wait for a partner. Record the first missed cue and its consequence. A second attempt with no verbal coaching tests whether the fix helped.

## When to invite a second pair

The [current evidence](PROJECT_STATE.md) includes scripted co-op runs, a saved visual pass and previews in both local hosting modes. Two people still need to complete the new presentation using their own controls. A fresh pair should be able to begin, recover from a mistake and reach the next decision using the game’s cues.

| Checkpoint | Forecast at 20 hours per week | Evidence required |
| --- | --- | --- |
| First playable | 29 Jan, 80 hours | Two people complete First Light and the return from defense, then swap responsibilities. |
| First Light quality, G2 | 26 Feb, 160 hours | Prove recovery, both hosting paths, real controls, sound, legibility and measured performance in an approved build. |
| Three sectors, G3 | 2 Apr, 260 hours | All four operations change a later choice and survive a reload. |
| Six sectors, G4 | 14 May, 380 hours | Check both directions of all six roads, casualties and a disrupted four-road delivery. |
| Private alpha, G5 | 16 Jul, 560 hours | Reach victory, recovery and defeat. Pass remote tests, a two-hour session, a clean installation and a fresh pair’s run. |

These are cumulative estimates from Monday 4 January 2027. The [editable timeline](Production/outputs/01a2c9e4-a366-75c1-bb80-f716339aee5e/Broken_Horizon_Alpha_Timeline.xlsx) reserves four of each 20 hours for fixes and retesting. Measure actual effort after the first four tasks. The first full campaign target of four to six hours is provisional. Time two paths before committing to it.

### What can wait

Protect the two-person route, four operation families and six connected sectors. Keep larger squads, the complete arsenal, extra mission variants, escort and rescue outside the estimate. Revisit them against the [alpha roadmap](Production/Alpha_Roadmap.md) once the pair can finish the campaign.

A crash on reload, lost save, conflicting report, unreachable order or unreadable threat stops acceptance. Keep the build private until the distribution path, performance limits and tester audience are agreed. A forecast date alone cannot close a milestone.
