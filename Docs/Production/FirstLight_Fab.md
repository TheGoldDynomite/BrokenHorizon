# First Light visual setup for UE 5.9

**Local pass verified on 30 December 2026.** Open `/Game/BrokenHorizon/Maps/L_FirstLight_Graybox` and press **Play** to see the Korona shelter, signage and skyline together. The working copy already has this pass. Skip the import on this machine.

![Korona staging in a running editor session](FirstLight/24-Final-Staging.png)

## What changed

The existing road, apron, covers and walls use 43 material overrides. The berth sign draws on one side to avoid backwards lettering. Eight barriers and two pallets sit against existing blockers. Two original meshes add road markings, structural fittings, a radio dish, conifers and distant ridges. The return towards Admin has a cool, movable 25 cd point light at (4400, 32, 249) cm with a 495 cm radius, source radius 24 cm and shadows off.

The 13 added actors are tagged `BH_Fab_FirstLight_01`. In the World Outliner, expand **First Light > Local Fab**. Mesh collision, overlaps and navigation influence are disabled on new props. Original geometry remains responsible for cover. In the Material Editor the project’s `/Game/BrokenHorizon/Environment/WorldKit/Materials/M_BH_Keycard` has **Usage > Used with Nanite** enabled, applied and saved. No new Blueprint, input mapping, objective, save field or runtime dependency is required for the original map.

The working copy uses 26 packages totaling 83,109,839 bytes under `Content/BrokenHorizon/Environment/FirstLightFab/`. The original mesh generators reproduced the imported files byte for byte. The inspection after restart found all 138 expected actors and zero keycard material errors.

[Approach to Admin](FirstLight/25-Final-Approach.png) and [return through Security](FirstLight/26-Final-Return.png) show the two directions. These are rendered game views. The downloadable source assets remain local.

## Reproduce on a fresh checkout

Use the Unreal Engine medium downloads from the four Quixel listings with an appropriate [Fab Standard License](https://www.fab.com/eula). The four downloads used here cost $0. Do not buy a paid replacement. Keep the original filenames in the operating system's Downloads folder or pass a different folder to `import_local`.

| Fab listing | Expected local ZIP |
| --- | --- |
| [Asphalt](https://www.fab.com/listings/eb97ec51-1041-46a4-831d-78178efd2651) | `asphalt_tjmnbdmcw_2k_ue_mid.zip` |
| [Weathered Concrete Wall](https://www.fab.com/listings/9485cd8b-02f5-42c0-9cfd-097b5b7b7f55) | `weathered_concrete_wall_vi4idbm_2k_ue_mid.zip` |
| [Concrete Barrier](https://www.fab.com/listings/8ce89649-c62a-4779-96fa-ca8ed4006287) | `concrete_barrier_tlirffpfa_ue_mid.zip` |
| [Wooden Pallet](https://www.fab.com/listings/6622c5d8-691b-4f1b-a29c-80c0e9d54af8) | `wooden_pallet_vh1jeck_ue_mid.zip` |

1. Use a checkout with LFS content available, no existing `Environment/FirstLightFab` assets and the original level. In UE 5.9 open **Content > BrokenHorizon > Maps > L_FirstLight_Graybox**. Stop PIE and finish pending edits. The scripts reject dirty editors, unexpected archive hashes, duplicate destinations or non-default target materials.
2. In **Window > Output Log**, choose **Python** as the console language. Run each line separately. The project exposes `Content/Python` on the Unreal Python path. Allow imports and shader compilation to finish before inspecting the result. The first three commands that create content save local packages. The last command previews the map change in memory.

```python
from pathlib import Path
import import_first_light_fab as fab
import first_light_fab_materials as finishes
import first_light_scenery as scenery
import dress_first_light_fab as dress
fab.import_local(Path.home() / "Downloads")
finishes.create_finishes()
scenery.create_scenery()
report = dress.preview()
print(report)
```

3. Check the Outliner and the route before saving. The preview copies the original level to `Saved/FirstLightFab/<UTC timestamp>/`, records its SHA-256 and writes `before.json`. Keep this directory. If the check fails, leave the level unsaved and investigate the first mismatch. Do not rerun an import into a partial destination.
4. With only First Light dirty, run `print(dress.save_preview(report["backup"]))`. This checks the original file hash, actor identities, transforms, assigned materials and added actors before saving just the current level. Save the printed backup directory for later inspection.
5. Reopen the level from disk. Run `import dress_first_light_fab as dress` then `print(dress.inspect(r"FULL_BACKUP_DIRECTORY"))` with the recorded directory. Expect 125 original actors, 43 finishes, one text override, 13 decorations including one light and 138 total actors. A different base map needs its own review.
6. With no edits pending, run `import validate_first_light_graybox as route` then `print(route.validate())`. Expect the First Light route PASS and three canonical guards. The validator can change the open level. Reopen First Light before PIE.

The [importer](../../Content/Python/import_first_light_fab.py) reads fixed members of four SHA-256 checked archives. The [materials](../../Content/Python/first_light_fab_materials.py), [scenery](../../Content/Python/first_light_scenery.py) and [map pass](../../Content/Python/dress_first_light_fab.py) are separate so an existing level can be inspected without reimporting. Keep `Content/BrokenHorizon/Environment/FirstLightFab/`, source ZIPs, generated meshes, backups and the modified `Content/BrokenHorizon/Maps/L_FirstLight_Graybox.umap` out of public Git. The map is already tracked, so explicitly check the staged file list before each commit. A fresh clone uses the original level until the local pass is applied.

## Editor handoff and acceptance

Use **Play > Multiplayer Options > Number of Players = 2**, **Play As Listen Server**, then **New Editor Window (PIE)**. Wait for the guest. Repeat in **Play As Client** with two clients on the editor server. Restore the previous settings afterward. Use isolated test profiles. Follow the [two-player route](../Broken_Horizon_Alpha_GDD_v3.md) and [detailed input checks](../EDITOR_HANDOFF.md). No Blueprint compile or Save All is needed.

- Inspect both views from staging. The sky, berth numbers and Admin entrance must be legible. Check that the red card prompt appears, both players fit through Security, threats read against the wall and both outer lanes reach Rally. Check return lighting with real movement.
- Compare 100% and 150% HUD scale and capture the first missed prompt, misleading cover edge, guard stall, memory warning or state mismatch. A clean image cannot establish a performance budget.
- Local proof is in `Saved/FirstLightFab/Review-0335/Summary.json` and the numbered PNGs alongside it. Compare 02 and 04 from the same approach, 22 and 23 for network previews, and 24 to 26 for the final views. The verified backup is `Saved/FirstLightFab/20261231T034314012156Z/`. It contains the pre-pass level, the original keycard material and the before/save reports. Keep it separate from source control.

**Observed limits.** The solo approach used movement input. Several later camera checks used staged pawn positions. Both active PIE hosting modes showed two pawns, one local shelter, one sky, 13 additions and the asphalt material in each rendering world. This was a local loading and visual check. Physical co-op, full traversal, audio and remote performance remain open.

The RTX 5060 Ti reported 8,151 MiB total. Two later samples used 7,225 and 7,423 MiB across the whole GPU with 3434 × 1402 and 640 × 482 client views. Earlier previews displayed a memory warning, including one after restart. Repeat under fixed settings and profile the game separately. A map-load Recast warning and previous guard stalls at south cover also warrant a natural run. No new package or distributed server was tested.
