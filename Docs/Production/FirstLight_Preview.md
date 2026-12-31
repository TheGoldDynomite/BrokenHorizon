# First Light measured in two editor windows

**31 December 2026.** Use two **1280 × 720** views and start on Epic
for local checks on this PC. A listen host used to fill the ultrawide
desktop even with a small play window selected. The paired view went
from 1.87 to **24.74 fps** at Rally after the game stopped overriding
the host size. The [corrected host view](FirstLight/85-Host-Preview.png)
keeps the patrol and its contact warning in frame.

[Repeat the profile](../EDITOR_HANDOFF.md#profile-both-first-light-windows)
to compare changes. These results describe the entire editor process on
one Windows PC. They cannot set the target for a player on a separate PC.

## Captures

UE 5.9, D3D12, RTX 5060 Ti with 8151 MiB, driver 621.47. The oversized
host rendered 3434 × 1402 alongside one 1280 × 720 guest. Every later
pair used two 1280 × 720 windows, including the client pair on an editor
server. HUD scale was 100%. Scene percentage was 100 unless indicated.
The four High groups were lighting, reflections, shadows and post-processing.
The separate High row used the game's quality selector.

| Run | CSV time | Frames | FPS | Frame p95 ms | GPU p95 ms | Peak MiB | Least free MiB | Over / samples | >50 ms |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Oversized host, Epic | 101550 | 105 | 1.87 | 687.27 | 570.44 | 6759 | -212 | 42 / 70 | 105 |
| Oversized, 55% scene | 101708 | 158 | 4.29 | 300.92 | 265.94 | 6707 | -266 | 80 / 80 | 158 |
| Oversized, 55%, four High groups | 101817 | 210 | 17.52 | 61.29 | 55.47 | 6060 | 388 | 0 / 210 | 209 |
| Listen, Epic | 102326 | 263 | 24.74 | 40.72 | 15.78 | 5565 | 739 | 0 / 263 | 1 |
| Listen, High | 102406 | 390 | 24.72 | 40.81 | 13.03 | 4156 | 2967 | 0 / 390 | 1 |
| Listen, Epic, 60 fps limit | 102515 | 484 | 24.73 | 40.80 | 15.62 | 4802 | 1576 | 0 / 484 | 1 |
| Two clients, Epic | 102816 | 261 | 24.72 | 40.83 | 16.11 | 5694 | 713 | 0 / 261 | 1 |
| Listen, smoke | 102607 | 620 | 24.71 | 40.80 | 15.98 | 5636 | 749 | 0 / 619 | 2 |
| Two clients, smoke | 102839 | 620 | 24.69 | 40.96 | 16.48 | 5626 | 760 | 0 / 619 | 2 |
| Listen, live patrol and smoke | 103046 | 735 | 24.72 | 40.79 | 15.90 | 5587 | 766 | 0 / 734 | 2 |

CSV times identify local files named `Profile(20261231_HHMMSS).csv`
under `Saved/Profiling/CSV`. FPS uses total frames divided by measured
seconds. The 95th percentile uses nearest rank. The last column counts
whole frames over 50 ms. Each memory sample pairs used local GPU memory
with its current budget. Negative free memory means the editor exceeded
that budget. Rows with an absent memory counter contribute to timing only.
The [reader](../../Content/Python/validate_first_light_preview.py) and a
separate calculation agreed on all ten captures and 3,846 frames.

## What the numbers cover

- **At Rally.** Both cameras looked toward the occupied vehicle. To keep
  the view stable the test paused three guards and extended the interval
  between patrol shots. Some movement requests failed while those guards
  were held. At native scene resolution the small views left at least
  713 MiB free across 3,370 paired samples. Changing High to Epic or
  trying a 60 fps cap had little effect on the editor frame rate.
- **In smoke.** Both players started past Security at 43.5 m in opposite
  lanes. The script held forward for 7.85 seconds and spent one smoke
  grenade. At four seconds the first player crossed the cloud near 58 m.
  Both players passed 72 m. The two controlled runs each recorded two
  frames over 50 ms. The slowest frames were 92.14 ms and 92.12 ms.
- **With live opposition.** In a fresh listen session all three guards
  moved on patrol for 32 seconds. After the same staged start they
  pursued the pair and switched between combat, investigation and search.
  No navigation fallback appeared in those 32 seconds or the 25 sampled
  seconds of pursuit. The host reached 1 HP and needed aid. The guest
  returned to staging. Neither player fired back. This measures render
  cost during contact and cannot establish combat balance.

## Remaining checks

On this hardware the small views avoided the measured memory overruns.
The frame rate remained close to 25 fps with frequent game-thread waits.
GPU p95 below 17 ms in the corrected runs does not establish 60 fps.
Use a longer route with players on separate PCs to isolate frame pacing,
measure input response and agree on a target device and settings.

The tests pinned scene percentage in the console. Project and game
overrides also kept the shadow page limit, blur, depth of field and
fringe settings in place. The editor reported the expected priority
warnings. An unsupported sync-interval probe was dropped. The map
switch, deferred prompt, jump binding and EOS Friends scope warnings
remain separate. No editor error was recorded in the final check.
Local observations are in `Saved/AlphaPlan-20261231/FirstLightPreview.json`
and `PreviewGuards.json`.
