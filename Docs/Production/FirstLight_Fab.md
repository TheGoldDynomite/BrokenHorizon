# First Light in Unreal Engine 5.9

**Local review, 31 December 2026.** Open `/Game/BrokenHorizon/Maps/L_FirstLight_Graybox` and press **Play**. The working copy is already dressed. Leave the import steps below for a separate fresh checkout. The public branch keeps the original level and the scripts.

![A partner with a red beret covers the entrance to Admin in a two-client Play in Editor session.](FirstLight/28-Partner.png)

## Visual checks along the route

| View | What to check in Play mode |
| --- | --- |
| [Staging](FirstLight/24-Final-Staging.png) | From the shadowed shelter, find the road, covered stores, antenna and first lit entrance. |
| [Approach](FirstLight/25-Final-Approach.png) | Follow the worn asphalt. Check that apparent protection matches the real cover on both sides. |
| [Sight](FirstLight/29-Sight.png) | Aim, fire, interrupt a reload, finish another and release aim. Confirm one reticle and no loose magazine. |
| [Guard](FirstLight/30-Guards.png) | Distinguish the armed sentry from the red-beret partner. Confirm a hit follows the body, including on a moving target. |
| [Return](FirstLight/26-Final-Return.png) | From Comms, read the return sign above Security and follow each outside lane to Rally. |
| [River](FirstLight/74-Riverbank.png) | Follow the bank beyond Rally. The boat carries 15 supply for Eastern Depot. Check the timber posts, cargo and shoreline. |
| [Patrol](FirstLight/77-Patrol.png) | Follow the stationary tripod and moving head. Look for the [lowered gun](FirstLight/81-Lowered.png) after destruction. |

These are Unreal game views with staged positions. The pictures omit the HUD. Use both clients with the HUD enabled for acceptance.

## What the saved map contains

The [level check](../../Content/Python/dress_first_light_fab.py) compared the saved pass against the original 125 actors by GUID, transform, tags and recorded collision settings. The editor reloaded 756 actors. The 631 tagged additions comprise 621 mesh placements, eight lights, a cloud layer and a grading volume. In **World Outliner > First Light > Local Fab**, inspect the `BH_Fab_FirstLight_01` actors. The [cover check](#solid-cover) lists the exceptions to the default of cosmetic placement. All additions have overlap events disabled on the placed meshes. The level uses 43 finish assignments, two corrected sign materials, fourteen fitted covers and adjustments to the sun and skylight. The previous custom scenery meshes are unused.

The [placement list](../../Content/Python/first_light_scenery.py) uses the original Fab content. UE supplies the sky, cloud and water materials. The [uniform setup](../../Content/Python/first_light_uniforms.py) fits Janxo3D's Skin2 on three opening guards and the five Attack A garrison actors. The existing character mesh owns animation and hit tests. `FL_PlayerStart` holds the alternate Skin3 partner, rifle, optic and the existing Infima Games fire and reload references. A level without this equipment uses the original player presentation.

[Equipment setup](../../Content/Python/first_light_rifle.py) connects EmKay's and Karnaval's supplied textures to Unreal materials. [Rifle presentation](../../Source/BrokenHorizon/Private/BHFirstLightRifleView.cpp) samples the existing magazine, bolt and trigger tracks during an action. The original sockets still determine gameplay. [Partner presentation](../../Source/BrokenHorizon/Private/BHSquadmatePresentation.cpp) follows the existing body pose and hides the wearer's own coat. The dedicated server skips the extra player models.

## Title and partner grip

[The title](FirstLight/60-First-Light-LAN.png) uses an unedited game
capture from the dressed level. The camera and figures were positioned
in PIE. [Korona.png](../../Content/Slate/FirstLight/Korona.png) matches
the source frame byte for byte at 3434 × 1402. It contains the rendered
scene only. Contrast and cropping come from the Slate widget.

The second player's display rifle and optic now follow the grip on the
alternate body. First-person offsets and the source weapon stayed the
same. In a 61-frame sample during a short walk, shot and reload, the
trigger and right index joint stayed within 1.2 cm. Both views showed
the bolt and magazine move and return to rest. The extra models still
had no collision. This check does not measure every finger or prove
hand contact through a complete reload.

## The return to Comms

After taking Korona, the pair can face a counterattack. [The attackers](FirstLight/45-Comms-Reinforcements.png)
wear Skin2. [The scout and other support](FirstLight/46-Support-Scout.png)
wear Skin3, as the partner does. The red head covering is a friendly cue.
The game reuses the Infima Games rifle and grip from the level's guards.
No new download or change to the map is needed for reinforcements on an
already dressed level. [Check both player views](../EDITOR_HANDOFF.md#inspect-the-counterattack-in-play-mode)
after restarting a paid defense.

## The stores at Comms

Approach the [relay cabinets](FirstLight/70-Comms.png) from the side path. The
four original cover actors still block shots, players and navigation. The
[layout](../../Content/Python/first_light_comms.py) fits 68 pieces to their
surfaces, reusing the four old relay actors. Steel lockers close the ends,
boxes fill the open shelves and tarped loads sit above solid supports.

The [equipment setup](../../Content/Python/first_light_stores.py) binds six
meshes on `FL_PlayerStart`. The helmet uses Revynn's Ranger finish. The
undamaged front plate uses Barnus Model's 716 original triangles in the
bind pose. The radio uses Camille BARRAL's base colour, normal and packed
maps. The field case and three cabinet scans use local copies of their
Quixel materials with Nanite enabled. The first aid pouch is entry 31.
Entry 34 is a separate plate listing with a Standard offer.

[Medical supplies](FirstLight/71-Field-Medicine.png) add one medkit and
two dressings. [The helmet](FirstLight/72-Replace-Helmet.png) restores
helmet durability. A vest uses the plate. The [fixed stores](../../Source/BrokenHorizon/Private/BHFirstLightSupplies.cpp)
keep the original interaction targets and disappear on use. Each rendering
world has 18 visual parts across those four pickups and the red card cache.

## The north lane and the landing

On the dry side of Comms, [the pair can recover 30 rounds](FirstLight/73-Salvage.png)
from a tin on a tarped crate. Both players compete for the same stock.
There is a separate ammo supply inside the yard. At Rally, keep the post
and report as the primary objectives. The river is optional.

The [landing helper](../../Content/Python/first_light_landing.py) binds a
Quixel boat on `FL_PlayerStart`, places 48 cosmetic pieces and faces eleven
existing background scans towards the water. The deck and the original
collision remain. The boat carries the two existing cases while loaded.
The same channel and collision work on the public graybox. See
[the test procedure](../EDITOR_HANDOFF.md#check-the-north-lane-and-the-boat).

## Source register

The linked Fab listings showed **Free** and **Generated with AI** set to **No** at review. These are publisher declarations. Retain the acquisition record for each download. Use the approved [Fab Standard License](https://www.fab.com/eula) and only a zero-cost offer. Stop if the license, provenance or price differs. No generated concept images, meshes, texture maps, animations or audio are part of this pass. Earlier assets elsewhere in the project still require their own audit.

| ID | Fab listing | Publisher | Import | Use |
| --- | --- | --- | --- | --- |
| 01 | [Asphalt](https://www.fab.com/listings/eb97ec51-1041-46a4-831d-78178efd2651) | Quixel Megascans | UE medium ZIP | Service lane |
| 02 | [Weathered Concrete Wall](https://www.fab.com/listings/9485cd8b-02f5-42c0-9cfd-097b5b7b7f55) | Quixel Megascans | UE medium ZIP | Concrete walls |
| 03 | [Concrete Barrier](https://www.fab.com/listings/8ce89649-c62a-4779-96fa-ca8ed4006287) | Quixel Megascans | UE medium ZIP | Collision cover details |
| 04 | [Wooden Pallet](https://www.fab.com/listings/6622c5d8-691b-4f1b-a29c-80c0e9d54af8?lang=en) | Quixel Megascans | UE medium ZIP | Freight base |
| 05 | [temperate Vegetation: Spruce Forest](https://www.fab.com/listings/f8044501-17a2-498f-b198-5f1bc71ee87a) | Project Nature | Unreal project pack | Evergreen screen and treeline |
| 06 | [Massive Tundra Rock Formation](https://www.fab.com/listings/c2288fef-0c83-4a4f-8a63-a089c0443e00) | Quixel Megascans | UE medium | Distant upland rock |
| 07 | [Nordic Forest Cliff Large](https://www.fab.com/listings/3a67a52f-0d3c-4f84-aa60-67b771062e0a) | Quixel Megascans | UE medium | Cliffs and banks |
| 08 | [Wild Grass](https://www.fab.com/listings/50d9a417-73ed-4132-9421-6be3d4f7432e) | Quixel Megascans | UE medium | Verge and cracks |
| 09 | [Corrugated Metal Sheet](https://www.fab.com/listings/60054f60-89df-40f3-8b1e-0d00b4e2d48f) | Quixel Megascans | UE medium | Shelter lining and awning |
| 10 | [Industrial Junkyard Storage Pallet Wood Tarp](https://www.fab.com/listings/90893ea5-4909-4694-9e1b-416162109836) | Quixel Megascans | UE medium | Cargo and dock |
| 11 | [Wooden Military Crate](https://www.fab.com/listings/84d42d4f-f08b-4316-8709-a5a71eadbf64) | Quixel Megascans | UE medium | Shelter stores |
| 12 | [Military Trenches Pile Sandbag Canvas 01](https://www.fab.com/listings/a08111c9-a69a-4f03-a8ce-45d283ed6edc) | Quixel Megascans | UE medium | Loose sacks at cover |
| 13 | [Rusty Metal Barrel](https://www.fab.com/listings/5f4c0800-6c8d-4945-8fdf-6855ab6a566d) | Quixel Megascans | UE medium | Yard and dock |
| 14 | [Electrical Box](https://www.fab.com/listings/13191855-e0b1-40d7-af2c-06efbd4bc24e) | Quixel Megascans | UE medium | Admin panels |
| 15 | [Urban Camping Gear Bag Canvas Large](https://www.fab.com/listings/6cd4ad87-3091-4aaa-9355-ffc0eb84f9a9) | Quixel Megascans | UE medium | Staging lockers |
| 16 | [Military Trenches Equipment Sandbag Canvas Stack 01](https://www.fab.com/listings/026141fb-0be2-45a4-93dd-ed5ba611f714) | Quixel Megascans | UE medium | Security revetments |
| 17 | [Tarped Crate](https://www.fab.com/listings/8aa1f000-e6b2-48dc-b33d-e233fdf59956) | Quixel Megascans | UE medium | Fitted freight cover |
| 18 | [Industrial Abandoned Factory Window Worn 01](https://www.fab.com/listings/ff134770-5b1c-4d87-a2bb-ff800689b402) | Quixel Megascans | UE medium | Admin facade |
| 19 | [Industrial Purification Plant Lamp Metal Rusty](https://www.fab.com/listings/79af951f-d3a7-4d74-ac33-f85b7515556a) | Quixel Megascans | UE medium | Perimeter fittings |
| 20 | [Rusty Bulkhead Light](https://www.fab.com/listings/ac3508b0-0a5d-43c2-b4ef-2ae102e08824) | Quixel Megascans | UE medium | Entry lights |
| 21 | [Military Trenches Debris Patch Rock Corner](https://www.fab.com/listings/9c255b4f-d759-4504-bb68-3371d657d23f) | Quixel Megascans | UE medium | Road shoulders |
| 22 | [Asphalt Debris Pack](https://www.fab.com/listings/00f021df-e2f7-45ba-b3df-5dd40f671fe6) | Quixel Megascans | UE medium | Loose chips |
| 23 | [Military Trenches Barrier Sandbag Canvas 01](https://www.fab.com/listings/b6989eea-8b04-409a-b008-52c90dbc1a48) | Quixel Megascans | UE medium | Barrier faces and berth |
| 24 | [Industrial Abandoned Factory Panel Console Modular 01](https://www.fab.com/listings/5fe8fb42-030e-40fe-bc1d-3a68c0696e52) | Quixel Megascans | UE medium | Terminal fittings |
| 25 | [Wet Destroyed Asphalt](https://www.fab.com/listings/e81bb9cf-35c4-4459-8ff9-e1ed1a07226a) | Quixel Megascans | UE medium | Apron and worn surfaces |
| 26 | [Fabric Clothes Cotton Twill Weave Gray](https://www.fab.com/listings/b69fccb7-5e91-4d23-9c21-4dc6ff691cbe) | Quixel Megascans | UE medium | Sleeves and cloth |
| 27 | [Painted Metal](https://www.fab.com/listings/af71bbad-32f6-4562-9a35-1af71b378f82) | Quixel Megascans | UE medium | Shelter and door steel |
| 28 | [Modern Insurgent 7 FREE](https://www.fab.com/listings/453b2a2b-2dca-4edb-85a1-b698355ba059) | Janxo3D | Unreal project pack | Guard and partner variants |
| 29 | [FREE M4 Assault Rifle - Game Ready Rigged PBR](https://www.fab.com/listings/48300d3a-81a6-4ef5-a492-0e223a0f83a9) | EmKay | FBX | Player rifle, original PBR maps |
| 30 | [Holographic Sight](https://www.fab.com/listings/f87b8689-78ba-4605-ad33-841816f57d31) | Karnaval | FBX | Holographic sight and reticle artwork |
| 31 | [Urban Camping Gear Pouch Canvas Worn 01](https://www.fab.com/listings/67f22f45-05e4-40c4-8b28-7cf3dfdd3eaa) | Quixel Megascans | UE medium | Dropped medical supplies |
| 32 | [Military Trenches Storage Box Metal S](https://www.fab.com/listings/ac956f54-ee0f-4ac5-842a-b7ad857adaf0) | Quixel Megascans | UE medium | Dropped ammunition |
| 33 | [Helmet MICH High Cut - FREE](https://www.fab.com/listings/3698f68d-f357-4205-b099-ba3922859e8e) | Revynn | UE pack | Helmet pickup, Ranger material |
| 34 | [Armor plates](https://www.fab.com/listings/395f5a81-afd4-476e-af0d-cce3860fda73) | Barnus Model's | FBX | Plate pickup, intact front plate |
| 35 | [Military Radio - Game Ready](https://www.fab.com/listings/61defbfb-f21e-4601-ae96-0eb25832cb68) | Camille BARRAL | FBX | Card cache radio |
| 36 | [Military Trenches Storage Box Metal Rusted](https://www.fab.com/listings/9e44aceb-844d-4bcf-8dd6-38df7e755291) | Quixel Megascans | UE medium | Ammo and card cases |
| 37 | [Industrial Railway Station Electrical Metal Medium 03](https://www.fab.com/listings/93ad5994-d255-4864-849d-a772c247b31b) | Quixel Megascans | UE medium | Relay switchboards |
| 38 | [Rusty Metal Cabinet](https://www.fab.com/listings/67e3eb7c-ea67-47a9-9b61-84faad191d24) | Quixel Megascans | UE medium | Steel lockers at the ends of each bank |
| 39 | [Industrial Railway Station Electrical Metal Medium 01](https://www.fab.com/listings/a530bbd7-3271-4ec3-9186-fe36256e7a27) | Quixel Megascans | UE medium | Electrical isolators |
| 40 | [Wooden Boat](https://www.fab.com/listings/44ddaeb1-fe4c-4db5-bdec-fa58d5e82622) | Quixel Megascans | UE medium | Working launch at Rally |
| 41 | [Tundra Mossy Boulder](https://www.fab.com/listings/23cfedaf-dbfd-4402-a64d-095021355728) | Quixel Megascans | UE medium | Riverbank outcrops |
| 42 | [Mossy Forest Boulder](https://www.fab.com/listings/8cf6b5fa-fc74-4e00-aa37-8cb239bf9782) | Quixel Megascans | UE medium | Stones along the waterline |
| 43 | [Industrial Abandoned Factory Wall Set Concrete Modular 01](https://www.fab.com/listings/5c4c9e0e-c0c2-4fc3-887d-b5a71813c838) | Quixel Megascans | UE medium | Four front and six side quay panels |
| 44 | [Wooden Post](https://www.fab.com/listings/f4d4e657-f1ea-4081-9279-7c857ebe59ee) | Quixel Megascans | UE medium | Timber fenders |
| 45 | [Industrial Dock Mooring Bollard Metal Painted 03](https://www.fab.com/listings/63db28c7-b761-4e30-896a-3dea76932c46) | Quixel Megascans | UE medium | Two mooring bollards |
| 46 | [Tactical 4x4 APC Armored Military Vehicle](https://www.fab.com/listings/141f148d-085b-4547-8582-55e76a4800e3) | Jermesa Studio | GLB | Parked vehicle with its original doors and panels |
| 47 | [Fixed Machine Gun (Turret)](https://www.fab.com/listings/8e27c133-2541-46d0-bca8-90ef4ee4f656) | LionBlacksmith | FBX | Stationary tripod and independently moving head |
| 48 | [Free Weapon Sound Effects](https://www.fab.com/listings/1697af22-7e2a-410e-b8c0-88239216520d) | SoundLab1 | UE content | Three shots, two tails and three reload stages |
| 49 | [Latches: Mechanical Locking / Unlocking_SFX_Pack1](https://www.fab.com/listings/2a90a855-ec57-4475-bcb4-fe5a8af60813) | ShashiRaj Productions | UE content | One empty click and four Security latch cues |

## Set up a fresh checkout

1. Restore the project's LFS files. Build the editor target with `Tools/BuildEditor.ps1` and open the original First Light map in UE 5.9. Stop Play in Editor and finish pending edits. Use a clean destination with no local FirstLightFab content. Leave a working local map intact.
2. Get the Unreal medium archives for entries 01–04. Preserve the filenames below in Downloads. The [importer](../../Content/Python/import_first_light_fab.py) checks hashes and archive members.

| Fab listing | Expected local ZIP |
| --- | --- |
| Asphalt | `asphalt_tjmnbdmcw_2k_ue_mid.zip` |
| Weathered Concrete Wall | `weathered_concrete_wall_vi4idbm_2k_ue_mid.zip` |
| Concrete Barrier | `concrete_barrier_tlirffpfa_ue_mid.zip` |
| Wooden Pallet | `wooden_pallet_vh1jeck_ue_mid.zip` |

3. Use signed-in Fab **Add to Project** for 05 and 28. Check `/Game/PN_interactiveSpruceForest` and `/Game/Modern_Insurgent_7`. For 06–27 import the Unreal medium assets into the default `/Game/Fab/Megascans` folders. For 29 and 30 select FBX. Check for `/Game/Fab/FREE_M4_Assault_Rifle_-_Game_Ready_Rigged_PBR/SK_AR_M4` and `/Game/Fab/Holographic_Sight/holographicpacked`. Let imports and shaders finish. Do not retarget skeletons or edit the imported characters. For entry 33, use Add to Project on the Unreal version. Verify `/Game/Mesh/SM_MICH_High_Cut` and `/Game/Material_Inst/MI_Helmet_MICH_High_Cut_Ranger`. Import 34 and 35 as FBX, leaving the default import folders and names. Add 36–39 as Unreal medium Megascans.
4. In **Window > Output Log**, choose **Python**. Run each line separately, waiting for completion. The first four content operations save local packages. [Finishes](../../Content/Python/first_light_fab_materials.py) also enables mesh usage on the local Quixel surface master. The level preview backs up the current level before changing it in memory. Keep the printed backup path.

```python
from pathlib import Path
import import_first_light_fab as fab
import first_light_fab_materials as finishes
import first_light_rifle as equipment
import first_light_stores as stores
import dress_first_light_fab as dress
fab.import_local(Path.home() / "Downloads")
finishes.create_finishes()
equipment.create()
print(stores.prepare())
info = dress.preview()
print(info)
print(dress.inspect(info["backup"]))
```

5. Confirm 125 original actors, 583 additions, 43 finishes, 14 fitted covers, six store references, two sign materials, eight uniforms, one partner outfit and one rifle setup, 21 ground props and ten pieces that block sight without changing navigation. Check the route in the viewport. Only First Light should be dirty. If the inspection fails, preserve the backup and investigate before saving. Never rerun the import into a partial destination.
6. Run `print(dress.save_preview(info["backup"]))`. Reopen First Light from disk. Run `import dress_first_light_fab as dress` and `print(dress.inspect(r"FULL_BACKUP_DIRECTORY"))` with the recorded path. With no pending edits, run `import validate_first_light_graybox as route` then `print(route.validate())`. Expect a First Light route PASS and three opening guards. Reopen First Light if the validator switched levels.
7. Add entries 31 and 32 at medium quality to the default `/Game/Fab/Megascans` folder. Run `import first_light_drops as drops`, then `print(drops.prepare_materials())`. This enables Nanite use on just the two local material instances where needed. Run `gear = drops.preview()` on the clean dressed map, then `print(gear)`. It creates a verified backup. Only the two blank equipment fields on FL_PlayerStart should change. Run `print(drops.save_preview(gear["folder"]))`. Reopen the saved map and run `print(drops.inspect())`. An already fitted map needs only `inspect()`. [Supply check](../../Content/Python/first_light_drops.py).
8. Import 40–45 as Unreal medium Megascans. With the saved Comms pass and the two supply references present, run the [landing steps](#fit-the-riverbank) once.
9. Import 46 and 47, then [fit the patrol](#fit-the-patrol) to the existing marker.
10. Add 48 and 49, then [fit the sound cues](#fit-the-sound-cues) on the same local level.
11. Select **Play > Multiplayer Options > Number of Players = 2**, **Play As Listen Server**, then **New Editor Window (PIE)**. Repeat with **Play As Client** and two clients on the editor server. Use isolated test saves. Restore the previous settings afterward. Follow the [two-player route](../Broken_Horizon_Alpha_GDD_v3.md) and the [input checks](../EDITOR_HANDOFF.md). No Blueprint compile or Save All is needed.

Keep all 49 imports, the helmet paths specified in `.gitignore`, `Content/Fab/`, `Content/FreeWeaponSFX/`, `Content/Latches_Mechanical_Locking_Unlocking_SFX_Pack1/`, `Content/Modern_Insurgent_7/`, `Content/PN_interactiveSpruceForest/`, `Content/BrokenHorizon/Environment/FirstLightFab/`, source downloads, backups and the dressed `Content/BrokenHorizon/Maps/L_FirstLight_Graybox.umap` local. The map is tracked. Inspect every staged path. This machine was upgraded in stages. The full sequence on a second fresh checkout remains untested.

## Solid cover

[The paired drums](FirstLight/67-Approach-Drums.png) sit on the right
of the approach to Admin. A shot into the near drum should stop on its
surface. A shot above it still reaches the pallet. Use the same dressed
level on every machine. The public map has no drums or additional blockers.

[Placement rules](../../Content/Python/first_light_cover.py) use the
imported hulls on 21 ground props. These block movement, affect navigation
and take impacts. Ten smaller pieces sit above existing solid cover. Only
visibility traces hit these pieces. These changes affect the placed
components. The source meshes and the 125 original actors are unchanged.

### Upgrading a previous local installation

Skip this section on a new installation and on the updated map. For an
earlier fully dressed level with the two supply items, open First Light
with no unsaved work. In **Output Log > Python**, set `original` to the
directory containing the original `before.json` from step 4.

```python
import first_light_cover as cover
import dress_first_light_fab as dress
info = cover.preview(original)
print(info)
```

Keep the new backup directory in `info["folder"]`. Run
[the movement and impact checks](../EDITOR_HANDOFF.md#check-the-drums-outside-admin).
Stop PIE. If they pass, run `print(cover.save_preview(info["folder"]))`.
Open the main menu level, reopen First Light and run
`print(dress.inspect(original, legacy_comms=True))`. Check `ground_cover` is 21 and
`trace_cover` is 10. Save only this level. No mesh rebuild is required.

The local backup is in `Saved/FirstLightFab/20261231T143828311623Z/`.
Its `cover-saved.json` records both hashes. The reopened map was
`eb94704dd195ce7178f31bc8d721e77eec029945c075546cc7fa4377dd030bfe`.

### Upgrading the stores

Use this step only on the earlier 519-addition map with both drop references
and solid cover. Import entries 33–39 as above. With the editor idle and
no pending changes, open First Light. Set `original` as above. In Python run

```python
import first_light_stores as stores
import first_light_comms as comms
print(stores.prepare())
info = comms.preview(original)
print(info)
```

Check the [two-player store test](../EDITOR_HANDOFF.md#check-the-stores-at-comms)
before saving. After PIE stops, run `print(comms.save_preview(info["folder"]))`.
Reopen the level and run `print(dress.inspect(original))` and `print(stores.kit())`.
Expect 125 original actors, 583 additions and six fixed equipment references.
The local backup is `Saved/FirstLightFab/20261231T154252481938Z/`. The new
map hash is `b3fc923edf44c3daafb1ab78cc0c1bf0a6d7058e61f57b9915a297710c5aaba0`.

## Fit the riverbank

For a fresh setup or the saved 708-actor version, import the six scans
above. Stop Play and finish pending edits. In the Output Log Python field,
run each of the following steps separately. Supply the directory containing
the **original 125-actor** `before.json` from the first dressing pass.

```python
import first_light_landing as landing
print(landing.prepare())
shore = landing.preview(r"FULL_ORIGINAL_BACKUP_DIRECTORY")
print(shore)
```

Inspect the preview. Expect 48 additional scans, 756 actors and one new
reference on the existing PlayerStart component. Check the hull, cargo,
river and quay in Play. Stop, keep the new backup and run
`print(landing.save_preview(shore["folder"]))`. Reopen the map. No Blueprint
connections, compilation or Save All are required.

The local backup before this change is `Saved/FirstLightFab/20261231T162833809185Z/`.
The saved SHA-256 is `70a6479ec2a46ad4f276a3fb12fa7952ffb89ca6154c8065f27c0483a155ce07`.
The source review is in `Saved/AlphaPlan-20261231/Fab45.json`. The boat
importer warned about its LOD naming pattern. Its one imported LOD loaded
in Play. Check the selected dependencies before distributing any build.

## Fit the patrol

For a fresh checkout, complete the riverbank first. In Fab use the GLB
from entry 46 and the FBX from entry 47. Keep the original import paths
listed in [first_light_patrol.py](../../Content/Python/first_light_patrol.py).
The two packages produced 39 and nine saved assets respectively. The
publisher's GLB contains the body as `interior` and panels as
`DoorRearHatch`. Its reference pose contains four zero-scale light
switches. The UE mesh build drops collapsed faces. The parked copy has
38,335 rendered triangles from 38,613 input faces and eight material
slots. The FBX import warned about missing smoothing groups. The split
preserves 1,688 stand and 2,579 moving-head faces. Review the materials
and shading again on any source revision.

Open the clean dressed First Light level. Use **Output Log > Python**
with the original 125-actor backup directory. Run each step separately.
The scripts keep local mesh and material copies under `FirstLightFab`.

```python
import first_light_patrol as patrol
print(patrol.prepare())
print(patrol.finish())
print(patrol.articulate())
fitting = patrol.preview(r"FULL_ORIGINAL_BACKUP_DIRECTORY")
print(fitting)
```

In **World Outliner > FirstLight Armored Threat > Details > First Light >
Presentation**, confirm `Patrol Vehicle`, `Patrol Base` and `Patrol Head`
reference `SM_FL_PatrolVehicle`, `SM_FL_PatrolBase` and `SM_FL_PatrolHead`.
Leave the original actor and its transform in place. Review both lanes in
Play, then stop. With only the reviewed level dirty, run
`print(patrol.save_preview(fitting["folder"]))`. Reopen the level and use
`print(patrol.inspect(r"FULL_ORIGINAL_BACKUP_DIRECTORY"))`. On an already
fitted level only run the inspection. [Verify the gun and collision](../EDITOR_HANDOFF.md#check-the-patrol-at-rally).

This machine's source review and package counts are in
`Saved/AlphaPlan-20261231/Fab47.json`. The prior map and comparison
record are in `Saved/FirstLightFab/20261231T174134011850Z`.

## Fit the sound cues

The first 47 listings supply visual assets. Entries 48 and 49 are
artist-made audio packs. Both offered the Standard license at $0 on
the Personal and Professional tiers and declared no generative AI.
The weapon publisher describes original sound design. The patrol
uses the rifle report at 0.80 pitch until a distinct approved recording
is available. This is a temporary distinction between the two weapons.

Use **Fab > My Library > Add to Project** for each sound pack. The
local UE 5.9 editor read both UE 5.7 packs. The imports added 94 and
1,662 packages respectively. Leave the publisher folders in place.
The [binding script](../../Content/Python/first_light_sounds.py) checks
the 13 stereo clips, rates and loop flags. The rifle WAVs are 44.1 kHz.
The mechanical clips are the 48 kHz versions.

On a newly fitted copy only, open the saved patrol level. In **Output
Log > Python**, run the following with the original 125-actor backup.
Record the folder returned by the preview.

```python
import first_light_sounds as sounds
binding = sounds.preview(r"FULL_ORIGINAL_BACKUP_DIRECTORY")
print(binding)
```

In **World Outliner > FL_PlayerStart > BHFirstLightSounds > Details >
First Light > Sound**, check the three shots in order, indoor and
outdoor tails 01 and 02, and magazine out, draw and insert. The empty
click is 2. Denied, release, open and close use 99, 43, 8 and 241.
Run the [two-player sound check](../EDITOR_HANDOFF.md#listen-to-first-light)
and stop Play. Save the preview with
`print(sounds.save_preview(binding["folder"]))` only if this is the sole
dirty level. Reopen it. On any already fitted copy, use only
`print(sounds.inspect(r"FULL_ORIGINAL_BACKUP_DIRECTORY"))` to verify
the setup. No import, Blueprint compilation or second component is needed.

The local copy backed up the patrol map under
`Saved/FirstLightFab/20261231T184926739816Z/`. Saving only First Light
produced SHA-256
`8b40a665f89d46badddcfae3bea0d9d1b81cf4733e19b2673a1cd643ddb0ccfc`.
The editor reopened 756 actors. The 13 clips are level references. The
game module has no hard reference to either pack. Keep all isolated
exports and in-game recordings under `Saved` out of the repository.

## Evidence and remaining limits

- Local proof lives in `Saved/FirstLightFab/Review-0811/Summary.json`. Keep `Saved/FirstLightFab/20261231T034314012156Z/` for the original backup. The inspected map SHA-256 was `f717d8a3acca3c6be4a58722acd29e55dc6a4651c6208ee75294eca142560c0a`. The editor was clean after restart.
- The [supply pass](../../Content/Python/first_light_drops.py) preserved the earlier dressed map in `Saved/FirstLightFab/20261231T114351001874Z/`. Its saved successor is `d01d6ddac6dd6a927af5e9807ff31d2b1a4ab8126a5a3aade890fcbcd491aecd`. All 644 actor records and the existing equipment matched after reopening. The two scan instances have a local Nanite usage override. The 32 listing records in `Saved/AlphaPlan-20261231/Fab32.json` showed US$0 Personal and Professional offers and the publisher's AI generation flag set to false. Keep the license records with the local project.
- In both hosting modes, the rendering worlds each had two pawns, one shelter, matching 68-bone partner poses, a collision-free rifle and optic per player and correct owner visibility. With staged positions and server-applied damage, the guest used F twice. Stabilization left 1 HP and stopped bleeding. The partner rose at 35 HP. Server and guest agreed on two dressings and one medkit remaining.
- In the solo check the idle sight differed from the camera axis by 0.068 degrees. Firing, interrupting a reload with a second shot and completing another reload changed 30/90 to 29/90, 28/90 and 30/88. The display parts returned to rest and their update stopped.
- The RTX 5060 Ti reported 8,151 MiB. The ultrawide host plus a second 1280-wide editor view displayed a 237.43 MB over-budget warning. A separate two-client sample used 7,325 MiB across the whole GPU. The [Epic shadow preset](../../Config/DefaultScalability.ini) uses a directional bias of −0.65 on all maps. Earlier virtual shadow page overflow did not recur in the final samples. Measure frame times, draw cost and peak memory separately in an approved build.
- Six placed water actors and two placed salvage records remain available for editor inspection. In Play each has one active instance. The [water helper](../../Content/Python/add_first_light_water_route.py) and [salvage helper](../../Content/Python/add_first_light_salvage.py) now find the existing IDs. Boarding is separate from a completed, saved resupply operation.
- The [small red card](FirstLight/33-Admin-Card.png) now sits on the lid of the existing Quixel crate inside Admin. This runtime change adds no licensed source files. Check its floor fallback on a clean public checkout.
- The character pack references legacy Humanoid rig metadata. Some unused winter forest examples reference unavailable Pivot Painter content. The sight import warned about a duplicate packed map. Check the selected dependencies during cook. Support characters, other vehicles and visible damage still need detail work. Check movement at south cover, both HUD scales, audio and a full run with two people.
