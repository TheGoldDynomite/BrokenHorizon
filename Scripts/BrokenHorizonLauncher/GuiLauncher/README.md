# Broken Horizon Launcher for Windows

Extract `BrokenHorizonLauncher-Win64.zip` into a folder outside the game install.
Open `BrokenHorizonLauncher.exe`, choose **Install game**, then **Play**.
The launcher includes the .NET runtime. The Unreal game may require its own
prerequisites. The EXE also works without the optional configuration file.

## Updates and recovery

- The launcher checks [GitHub Releases](https://github.com/TheGoldDynomite/BrokenHorizon/releases)
  on startup and when you select **Check for updates**. The first install always
  waits for a click. Later downloads start automatically unless you clear
  **Update automatically**. Play always requires a click.
- The packaged `launcher-config.json` sets the initial `AutoUpdate` preference.
  A player's saved choice takes precedence. Old fixed download URLs are ignored.
- Updates use the complete game archive. The SHA-256 digest from GitHub identifies
  the build even when a tag or filename is reused. A legacy GUI install without
  the new receipt will download once. Retrying resumes partial transfers when
  supported. Select **Play installed version** to play after a failed check.
- The install folder is `%LOCALAPPDATA%\BrokenHorizon\Game`. Keep space for the
  downloaded ZIP, unpacked game, and existing install. The launcher copies local
  Saved folders into the new build, leaves user-profile saves outside Game alone,
  and retains the last installation in `LauncherBackup`. The next startup restores
  that backup if the game directory disappeared during the swap.
- This launcher updates the game. Replace the launcher itself manually when a
  new launcher is distributed.

## Publishing a game build

Publish a stable release in `TheGoldDynomite/BrokenHorizon` and mark it latest.
Attach **BrokenHorizon-Win64.zip**. The existing
`BrokenHorizon-FirstLight-Development.zip` and versioned names such as
`BrokenHorizon-v1.2.3-Win64.zip` are supported. Attach only one intended game
package per release. Keep the launcher ZIP named `BrokenHorizonLauncher-Win64.zip`.
If the latest release contains only a launcher, the updater searches the 30
most recent releases for a stable game. Drafts and prereleases are excluded.
A missing GitHub SHA-256 digest prevents installation.

Zip the complete packaged Windows folder, preserving the bootstrap
`BrokenHorizon.exe`, `BrokenHorizon/Binaries/Win64/BrokenHorizon*.exe`,
`BrokenHorizon/Content/Paks/*.pak` and all other Unreal runtime files.
Do not attach the source tree as a game build. Only distribute assets you
have permission to redistribute.

## Build and verify

Run these from the repository root on Windows with a .NET 8-compatible SDK.

```powershell
.\Scripts\BrokenHorizonLauncher\GuiLauncher\Build-GuiLauncher.ps1
dotnet run --project .\Scripts\BrokenHorizonLauncher\Tests\LauncherTests.csproj -c Release
dotnet run --project .\Scripts\BrokenHorizonLauncher\Tests\LauncherTests.csproj -c Release -- --live
```

The build writes the EXE and shareable ZIP to `Builds/Launcher/GUI`.
The first test uses synthetic packages. The optional live test downloads
and validates the current game in a disposable temporary directory. Neither
test starts the game or modifies a player's installation.
