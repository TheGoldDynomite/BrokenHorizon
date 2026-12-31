# Broken Horizon — Codex Kit

## Installed version

`2.0.1` — 2026-08-14

## Installed capabilities

- Root, source, docs, and tooling `AGENTS.md` instruction layers.
- Eight project-scoped Codex agents.
- Persistent project state, architecture, decision, roadmap, handoff, and test documents.
- Unreal Engine discovery from project association, registry, Launcher metadata, environment variables, and common install paths.
- Incremental editor build command.
- Headless automation test command with a distinct no-tests result.
- `Tools/TestFirstLightCoop.ps1` runs two offscreen Editor game views
  on loopback. With `-Topology Dedicated` (default), both players join
  a separate server. With `-Topology Listen`, player A hosts and B joins.
  Use `-EngineRoot` or `-ProjectRoot` to override discovery. Each process
  gets a new profile under `Saved/TestUsers`. Both views use 1280 × 720,
  a 128 MB Nanite pool and ray tracing disabled for this run only. Player
  B uses 150% application scale to exercise scrolling. The wrapper checks
  network roles, recovery amounts, shared results and return to shelter.
  `Saved/Logs/Codex/Coop_*.json` records process arguments and profile
  paths for the screenshots.
  Use `-MaxPlayerAHUDScale` to test player A at the maximum in-game
  HUD scale instead of the default. It passes `-BHTestHUDScale=1.5`
  only to A. Player B keeps the separate 150% application scale.
  This works on a fresh run or restart without writing user settings.
- Add `-Casualty` to start the First Light medical check. For example,
  run `Tools/TestFirstLightCoop.ps1 -Topology Listen -Casualty` and
  repeat with `-Topology Dedicated`. The server applies two controlled
  hits to A. B must aim, read the treatment prompts and use Interact.
  After the respawn both wait until server time passes the default
  two-minute strategic interval. They must still be on turn zero.
  They continue through Security to extraction and Command.
  A passing listen run with
  `scenario=RescueRoute` or `scenario=Route` supplies both checkpoints
  for `-ResumeFrom`.
- Add `-ContinueDefense` to a `-Topology Listen` run to take both players
  into the next mission. It also works with `-Casualty`. The host orders
  the Korona defense in Command, restarts the checkpoint and waits for
  the teammate to cross the perimeter. The run keeps `BeforeDefense.sav`
  as the acknowledged checkpoint for a separate `-ResumeFrom` replay.
- Use `-Topology Listen -FinishDefense` for the full round trip.
  It includes `-ContinueDefense`. The players hold Comms, return
  through Security and wait for separate arrivals at the shelter.
  Look for `returnToStaging` in the run summary.
- Add `-PackageRoot <test-copy>` to run both views from a local Win64
  Development build. Use a disposable copy of the folder containing
  `BrokenHorizon.exe` and `BrokenHorizon/Binaries/Win64`. Test profiles,
  images and saves go into the copy under `BrokenHorizon/Saved/TestUsers`.
  The run summary stays in the checkout. With `-Topology Listen` both
  processes are packaged. With `-Topology Dedicated` an Editor server
  hosts two packaged clients. Use the same `-PackageRoot` for the
  initial listen run and its restart checks.
- `Tools/TestFirstLightCoop.ps1 -ResumeFrom Coop_<id> -Checkpoint Pending`
  uses a copy of the result taken before either participant continued.
  Run it again with `-Checkpoint Acknowledged` to use the post-report save.
  Supply the run ID of a passing `-Topology Listen` check from the same
  checkout. Each replay creates fresh host and client profiles, loads the
  checkpoint in the host, then connects the guest. Look for
  `Saved/Logs/Codex/Recovery_*.json` and both roles' screenshots.
  Only isolated host test saves are accepted. A new guest is checked
  against shared mission state. The host is checked against the saved kit.
- `Scripts/Test-BrokenHorizonFirstLightMultiplayer.ps1` supports an
  optional `-EngineRoot` for the Editor host and clients. It keeps the
  manifest default when omitted. This separate headless fixture checks
  loot, owner HUD, a fresh join and a single campaign result.
- `Scripts/Test-BrokenHorizonDefenseAMultiplayer.ps1` accepts the same
  `-EngineRoot` override. The host and two clients stay on loopback.
  This controlled regression checks Defense A deployment, objective
  presentation and Continue. Use `-Rendered` for offscreen captures.
- Standalone Attack A checks for rendered deployment via
  `Tools/TestAttackDeployment.ps1` and respawn via `Tools/TestAttackRespawn.ps1`.
  Add `-ThroughCombat` to the deployment command to continue from the admin
  pickup through the security door and engage a first-wave defender.
  Use `-ThroughAssault` to include that route, both squadmates crossing
  the open doorway, the first wave clearing and reinforcements arriving.
  Use `-ThroughDebrief` to continue through both reinforcement waves,
  the compound hold, the walk back to staging and the saved result.
  Use `-ThroughContinuation` to reload the result, continue into command,
  deploy on the recommended order, load the active checkpoint again and
  verify it in a separate game process.
  Use `Tools/TestCounterattack.ps1 -FromDeployment Deployment_<guid>`
  with that run's main profile to defend the compound, reload between
  waves, and compare the second debrief and command screen after restart.
  Use `Tools/TestSouthBridge.ps1 -FromDefense Defense_<guid>` with the
  first defense profile that saved a victory with both soldiers. This
  verifies the paid Route B order, restart and road crossing. Add
  `-ThroughAssault` to play the covered walkway, west bank and third
  debrief in two more processes. To replay just the assault and debrief,
  use `-FromPaid Defense_<guid>` with the profile containing `Paid.png`.
  Run `Tools/TestBridgeDefense.ps1 -FromBridge Defense_<guid>` using
  the third victory profile with the original unacknowledged report.
  Use `-SkipRefit` to check the first wave with the crate left unused.
  Use `-FromRefit Defense_<guid>` with the profile containing `Refit.png`
  to replay the defense and report from that checkpoint.
  Use `-FromDefenseReport Defense_<guid>` with the fourth victory profile
  containing `Report.png` to recheck command after a fresh launch.
  Run `Tools/TestEasternDepot.ps1 -FromBridgeDefense Defense_<guid>`
  with the same unacknowledged fourth report to launch the assault.
  Use `-FromRefit Defense_<guid>` with the depot's `Refit.png` profile
  for combat and cold report, or `-FromDepotReport Defense_<guid>`
  with the fifth victory profile for the restart check alone.
  Run `Tools/TestDepotDefense.ps1 -FromDepot Defense_<guid>` with
  that fifth victory to prepare, defend and reopen the sixth report.
  The depot and bridge defense scripts both support `-SkipRefit`,
  `-FromRefit` and `-FromDefenseReport`. They share the profile,
  event and screenshot checks in `Tools/BH.PreparedDefense.ps1`.
  Run `Tools/TestNorthPass.ps1 -FromDepotDefense Defense_<guid>`
  with the sixth report. The script selects the pass, deploys, fights,
  reloads before transmission and checks victory, the return to
  staging and the restored shelter on separate launches. Use
  `-FromRefit`, `-FromRadio`, `-FromVictory`, `-FromEpilogue`
  or `-FromHome` with the corresponding test profile to resume.
  Add `-ThroughRecovery` with `-FromDepotDefense`, `-FromRefit` or
  `-FromRadio` to test death at the held post and a fresh restart
  at the insertion before walking back to the radio.
  See `Docs/TEST_MATRIX.md` for engine selection, isolation and pass criteria.
- `Tools/TestSoloCampaign.ps1` drives the real title screen, deploys at
  Korona, returns to command and continues from the checkpoint. Use
  `-Case Resume -SoloSource Solo_<guid>` to reopen in a new process.
  Use `-Case New -CheckPickup` to take ammunition from the placed
  case, check that a second use grants nothing and reopen the saved
  order. Run Resume on that profile to check it after a full restart.
  Test a withdrawal with `-Case Withdraw -SoloSource Solo_<new>`.
  Use that run as the source for `-Case FailedReport` and the
  FailedReport run as the source for `-Case Resume`. This checks
  the decision, the saved report and the next order on three launches.
  `-Case Backup` takes a valid solo source and tests backup recovery.
  `-Case WrongMap` checks that a world-map primary cannot replace
  the only valid solo backup during that recovery.
  `-Case Invalid` tests two unreadable files. Supply `-HostedSource`
  with any case to protect an existing hosted campaign during the run.
  Use `-Case Debrief -SoloSource Deployment_<guid>` to open the first
  Korona report and pay for its defense. Use `-Case Victory -SoloSource
  Defense_<guid>` to acknowledge the final unreviewed North Pass report.
  Sources must be isolated `Solo_<guid>`, `Deployment_<guid>` or
  `Defense_<guid>` profiles. Each launch gets its own user and save slots.
  Optional `-Width` and `-Height` default to 1280 by 720. The standard
  `-EngineRoot` and `-ProjectRoot` overrides apply.
- Git change review with whitespace/conflict-marker checks, generated-output protection, and JSON summaries.
- Full validation gate and JSON summaries.
- Development packaging command.
- Git initialization, Unreal ignore rules, Git LFS rules, and tracked-generated-file warnings.
- Project Doctor environment report.

## Logs

Commands write timestamped logs and latest-result JSON files under:

```text
Saved\Logs\Codex
```

## Exit-code conventions

- `0`: success.
- `1`: failure or blocker.
- `2`: no matching automation tests, or an optional setup capability is unavailable.
- `124`: spawned Unreal test process timed out.

## Safety

The kit never performs clean builds, deletes caches, commits, pushes, upgrades the engine, changes plugins, or edits binary Unreal assets automatically.
