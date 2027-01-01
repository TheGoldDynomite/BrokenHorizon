# First Light Windows playtest 0.0.3

**First candidate, 1 January 2027 UTC.** This is a development check
against the [two-player design](../Broken_Horizon_Alpha_GDD_v3.md).
It does not establish human playtime or a supported server build.
Timestamps in local filenames are Pacific time.

## From 0.0.2 to 0.0.3

The existing Windows launcher checks the latest stable release for
`BrokenHorizon-Win64.zip`. The public release when this check began
was [0.0.2](https://github.com/TheGoldDynomite/BrokenHorizon/releases/tag/v0.0.2).
The existing launcher and its update preferences are unchanged.

- The UE 5.9 Development build used 1,940 branch inputs with the local
  First Light map in place of the tracked graybox. It excluded the
  pending Safehouse code. The private source copy included 2,745
  asset packages. The unapproved pouch and pack example maps were
  excluded. The cook referenced all eight weapon sounds and five
  click or latch sounds. The source register is [here](FirstLight_Fab.md).
- `PackageDevelopment-20261231-185531.log` records the successful build.
  Cooking reported one shadow-setting priority warning and zero errors.
  The ZIP follows the previous Windows layout. All 41 runtime files,
  prerequisites and notices matched before compression and after
  extraction. Nine manifest and debug files were excluded.
- The first ZIP was 1,440,178,516 bytes with SHA-256
  `013db799617bee204f4eb091a86c56bf042945eede2c75d0cb8501544e1f45c2`.
  Two temporary installations ran the unchanged launcher’s
  `GameStore.InstallAsync` with the complete archive in its download
  cache. Both fresh install and upgrade validated the receipt and
  every runtime file. The upgrade retained the 0.0.2 backup, primary
  checkpoint, backup checkpoint and a settings probe. Matching file
  hashes prove preservation. Loading a saved campaign is a separate check.
  These transfers used local ZIPs. They do not test a public download.

## Reading a reload

Two local PIE pairs used listen and editor-dedicated modes with the
dressed 756-actor level. Each test sampled 13 states on each screen.
At 100% the listen players saw 29 and 27 kept after different bursts.
In each topology a double tap on each rifle discarded 28 rounds.
The server logs matched all four readouts. Both players saw **P** after
rebinding at 75%. A hit interrupted both reloads. After the brief
message both returned to normal with their rounds intact. An empty
reload changed 0/58 to 30/28 without reporting lost ammunition.

[Check the 150% controller prompt at Security](FirstLight/86-Security-Reload.png)
and [the interruption after damage](FirstLight/87-Interrupted.png).
The pictures include the editor frame. See the [repeat procedure](../EDITOR_HANDOFF.md#check-the-reload-at-security).

## One rescue and a second trip

The packaged listen run `Coop_28ad17ac6dd346bda4e5f5bbe71c8333`
used two 1280 × 720 windows on one PC. Host HUD scale and guest UI
scale were both 150%. The test triggered an injury after the card,
stabilized and revived the patient, then forced a replacement.
The clock remained at zero for 122.01 seconds. Both players crossed
the unlocked door. Together they cleared three guards, took opposite
outside lanes and agreed on report `BC167EE2`.

The counterattack cost 10 supplies once, leaving 70. The connected
restart returned the host with 82 HP and 80 reserve rounds and the
guest with 37.9 HP and 82 reserve. They held for eight seconds after
the second wave. [The guest reached shelter first](FirstLight/89-Guest-Waits.png).
Both returned with two support survivors. The [shared report](FirstLight/90-Korona-Report.png)
matched at `733EE340`, turn two, 191 merit. Both processes stopped.

Two fresh pairs reopened copies of the host checkpoints. The pending
report returned with the original hash and both players acknowledged it
in `Recovery_b373e2d62a6b433eb475b8703335a204`. The checkpoint
after acknowledgment passed in `Recovery_e46d64efb59d426b9fb1db0b315ec368`.

The [hold notice](FirstLight/88-Hold-Before.png) crosses the reload
and medical panels. The guest's unlock message grazes the stamina
backdrop. Recheck both before offering this candidate to players.

## Rendering and performance

D3D12, RTX 5060 Ti, driver 621.47, i9-14900K. Each run used one
offscreen 1920 × 1080 process, eight route steps and 1,800 frames.
The script discarded the first 180 frames and excluded diagnostic
samples. Times are in milliseconds. The last two columns show the
fifth percentile of desired texture data resident and the fraction
of frames with incoming texture data.

| Run | Local ID | Frame p95 | Frame p99 | GPU p95 | Over 33 ms | Primitives p95 | Resident | Pending |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Epic, first | 20261231-190810-55deb07b | 20.35 | 21.79 | 17.63 | 0 | 1,181,916 | 92.53% | 24.83% |
| Epic, repeat | 20261231-190905-0b999d35 | 17.27 | 19.30 | 15.48 | 0 | 1,183,655 | 92.02% | 25.26% |
| Lower requested, still Epic | 20261231-190944-01a2fdb7 | 13.21 | 15.17 | 11.68 | 0 | 1,183,685 | 93.12% | 24.83% |
| Lower confirmed | 20261231-191143-ec9a76b0 | 10.11 | 11.23 | 8.26 | 1 | 1,172,040 | 91.60% | 24.83% |

The lower request initially left all quality groups at 3. The
[performance script](../../Scripts/Test-BrokenHorizonPerformance.ps1)
now issues its overrides after game settings initialize. Both CSV
queries confirmed eight groups at 1, foliage and shading at 3, and
75% screen percentage. This is a diagnostic mix. The game menu
preset may differ. No player setting or threshold was changed.

**All four comparisons failed the full provisional budget.** Peak
actor count was 807 against 500. Primitive count, texture residency
and pending requests remained outside the original limits. Short
single-process runs cannot establish remote multiplayer performance.

## Repeat on a disposable installation

Use the matching source revision. Set `$Game` to the extracted
Windows directory. Use a fresh profile and keep each run ID.

```powershell
.\Tools\BuildEditor.ps1
.\Tools\Validate.ps1 -RequireTests
.\Tools\PackageDevelopment.ps1 -ArchiveDirectory $FreshDirectory
.\Tools\TestFirstLightCoop.ps1 -PackageRoot $Game -Topology Listen -Casualty -FinishDefense -MaxPlayerAHUDScale
.\Scripts\Test-BrokenHorizonPerformance.ps1 -Runtime Packaged -PackageRoot $Game -Rendered -RenderOffscreen -Traversal
.\Scripts\Test-BrokenHorizonPerformance.ps1 -Runtime Packaged -PackageRoot $Game -Rendered -RenderOffscreen -Traversal -LowerTier
```

Keep the local Fab packages and the dressed map private. A fresh
public checkout uses the baseline map until the [local setup](FirstLight_Fab.md)
has been applied. The test archive contains cooked game content only.
