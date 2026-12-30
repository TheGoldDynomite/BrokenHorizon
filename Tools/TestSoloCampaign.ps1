param(
    [ValidateSet('New','Resume','Backup','WrongMap','Invalid','Debrief','Victory','Withdraw','FailedReport')]
    [string]$Case = 'New',
    [switch]$CheckPickup,
    [ValidatePattern('^(Defense|Deployment|Solo)_[a-fA-F0-9]{32}$')]
    [string]$SoloSource,
    [ValidatePattern('^(Defense|Deployment|Solo)_[a-fA-F0-9]{32}$')]
    [string]$HostedSource,
    [ValidateRange(800,3840)][int]$Width = 1280,
    [ValidateRange(600,2160)][int]$Height = 720,
    [string]$ProjectRoot,
    [string]$EngineRoot
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'BH.Common.ps1')

$root = Resolve-BHProjectRoot -ProjectRoot $ProjectRoot -StartPath $PSScriptRoot
$project = Get-BHUProject -ProjectRoot $root
$engine = Resolve-BHEngineRoot -EngineRoot $EngineRoot -ProjectRoot $root -UProject $project
$editor = Join-Path $engine 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$profiles = Join-Path $root 'Saved\TestUsers'
$logs = Get-BHLogRoot -ProjectRoot $root
$Case = @('New','Resume','Backup','WrongMap','Invalid','Debrief','Victory','Withdraw','FailedReport') -eq $Case | Select-Object -First 1
if ($CheckPickup -and $Case -ne 'New') { throw 'Use -CheckPickup with -Case New only.' }
$report = $Case -in 'Debrief','Victory','FailedReport'
$recover = $Case -in 'Backup','WrongMap'
$fromPrimary = $report -or $Case -in 'Resume','Withdraw'
if ([bool]$SoloSource -ne ($fromPrimary -or $recover)) {
    throw 'Provide -SoloSource for all cases except New and Invalid. Use -Case New to create an isolated profile.'
}

function Get-BHSoloFixture {
    param([string]$Source)
    $slot = if ($Source -like 'Solo_*') { 'Solo' } else { 'Checkpoint' }
    $file = Join-Path $profiles "$Source\Saved\SaveGames\BrokenHorizon_$($slot)_$Source.sav"
    if (!(Test-Path -LiteralPath $file -PathType Leaf)) { throw "Missing fixture at $file" }
    return $file
}

# All writes go to a new, throwaway user. The game also requires both the
# exact profile path and matching random slot suffix before accepting input.
$id = 'Solo_' + [Guid]::NewGuid().ToString('N')
$dir = Join-Path $profiles $id
$saves = Join-Path $dir 'Saved\SaveGames'
New-Item -ItemType Directory -Path $saves | Out-Null
$primary = Join-Path $saves "BrokenHorizon_Solo_$id.sav"
$backup = Join-Path $saves "BrokenHorizon_Solo_Backup_$id.sav"
$protected = @{}
foreach ($slot in 'Checkpoint','Checkpoint_Backup') {
    $path = Join-Path $saves "BrokenHorizon_$($slot)_$id.sav"
    if ($HostedSource) {
        Copy-Item -LiteralPath (Get-BHSoloFixture $HostedSource) -Destination $path
        $protected[$path] = (Get-FileHash -LiteralPath $path).Hash
    } else {
        $protected[$path] = $null
    }
}
if ($fromPrimary) {
    Copy-Item -LiteralPath (Get-BHSoloFixture $SoloSource) -Destination $primary
} elseif ($recover) {
    Copy-Item -LiteralPath (Get-BHSoloFixture $SoloSource) -Destination $backup
    $protected[$backup] = (Get-FileHash -LiteralPath $backup).Hash
    # WrongMap creates a readable world-map save through Unreal after isolation is verified.
    if ($Case -eq 'Backup') { [IO.File]::WriteAllBytes($primary, [byte[]](0, 0, 0, 0)) }
} elseif ($Case -eq 'Invalid') {
    [IO.File]::WriteAllBytes($primary, [byte[]](0, 0, 0, 0))
    [IO.File]::WriteAllBytes($backup, [byte[]](0, 0, 0, 0, 0))
    foreach ($path in $primary,$backup) { $protected[$path] = (Get-FileHash -LiteralPath $path).Hash }
}

$prefix = Join-Path $logs $id
$log = "$prefix.log"
$arguments = @(
    $project.FullName, '/Game/BrokenHorizon/Maps/L_MainMenu',
    '-game', '-RenderOffscreen', '-windowed', '-ForceRes', "-ResX=$Width", "-ResY=$Height",
    '-NoSound', '-NoSplash', '-unattended', '-NoP4', '-NoSteam', '-NoLiveCoding',
    '-ARDiscoverThreads=1', '-ARGatherThreads=1', '-DisablePython', '-stdout', '-FullStdOutLogOutput',
    "-BHTestSaveSlotSuffix=$id", "-UserDir=$dir", "-abslog=$log", "-BHTestSoloCase=$Case",
    '-ExecCmds=BH.TestSoloCampaign', '-seconds=140'
)
if ($CheckPickup) { $arguments += '-BHTestSoloPickup' }
Write-Host "Testing solo $Case in $dir. Log is $log"
$run = Start-BHProcessWithTimeout -FilePath $editor -Arguments $arguments -TimeoutMinutes 4 -StdOutPath "$prefix.stdout.log" -StdErrPath "$prefix.stderr.log"
Write-Host ('"{0}" {1}' -f $editor, $run.ArgumentLine)
if ($run.TimedOut) { throw "Solo $Case timed out. See $log" }
$events = @(Select-String -LiteralPath $log -Pattern 'BH_TEST_SOLO_MENU |BH_KORONA_CORRIDOR |M_BH_Keycard.*missing usage flag Nanite|BH_SOLO_|BH_CHECKPOINT_(HEALED|LOAD_FINISHED) |BH_OPERATION_(FAILED|WITHDRAWN|RESULT_CHECKPOINT_SAVED)\b|BH_WAR_OPERATION_COMMITTED |BH_OPERATION_SUPPLY_COMMITTED |Mission victory applied to war sector |: Error:|Fatal error:|Ensure condition failed:|Assertion failed:' |
    ForEach-Object { $_.Line })
$events | ForEach-Object { Write-Host $_ }
foreach ($path in $protected.Keys) {
    $after = if (Test-Path -LiteralPath $path -PathType Leaf) { (Get-FileHash -LiteralPath $path).Hash }
    if ($after -ne $protected[$path]) { throw "Unexpected change to $path" }
}
$result = @($events -match 'BH_TEST_SOLO_MENU result=')
if ($run.ExitCode -ne 0 -or ($events -match ': Error:|Fatal error:|Ensure condition failed:|Assertion failed:|BH_SOLO_LOAD_FAILED|M_BH_Keycard.*missing usage flag Nanite') -or
    $result.Count -ne 1 -or $result[0] -notmatch "result=success case=$Case detail=solo_$Case\b") {
    throw "Unreal exit $($run.ExitCode) or solo $Case failure. See $log"
}

if (($events -match 'phase=scene stage=resumed site=(pass|depot|bridge) ') -and ($events -match 'BH_KORONA_CORRIDOR ')) {
    throw "Built the staging area during a remote checkpoint restore in $log"
}

if ($CheckPickup -and (
    @($events -match 'phase=pickup id=FirstLightAmmoSupply .*consumed=1').Count -ne 1 -or
    @($events -match 'phase=supplies stage=resumed placed=4 consumed=1 ').Count -ne 1)) {
    throw "Missing one-use ammunition pickup or restore evidence in $log"
}

$retry = $Case -eq 'FailedReport' -and ($events -match 'phase=command case=FailedReport sector=KoronaCrossroads type=1 ')
if (($Case -eq 'Withdraw' -or $retry) -and
    @($events -match "phase=garrison case=$Case .*wave=1 consumed=1 success=1 inconsistent=0").Count -ne 1) {
    throw "Expected one verified Korona assault garrison in $log"
}

$frames = @('Menu')
$phases = @('menu')
if ($Case -eq 'WrongMap') { $phases += 'wrong_map' }
if ($Case -eq 'New') {
    $frames += @('FirstLight','Order','Returned')
    $phases += @('first_light','order','returned')
}
if ($Case -eq 'Invalid') {
    $phases += 'invalid'
} elseif ($Case -eq 'FailedReport') {
    $frames += @('Failed','Command','Next')
    $phases += @('failed','command','debit','next')
} elseif ($report) {
    $frames += @('Debrief','Command')
    $phases += @('debrief','command')
    if ($Case -eq 'Debrief') {
        $frames += 'Defense'
        $phases += @('defense','debit')
    }
} else {
    $frames += 'Resumed'
    $phases += 'resumed'
    if ($Case -eq 'Withdraw') {
        $frames += @('Confirm','Failed')
        $phases += @('confirm','failed')
    }
    if (!(Test-Path -LiteralPath $primary -PathType Leaf)) { throw "No solo primary at $primary" }
}
foreach ($phase in $phases) {
    if (@($events -match "BH_TEST_SOLO_MENU phase=$phase case=$Case ").Count -ne 1) { throw "Missing or duplicate $phase in $log" }
}
foreach ($frame in $frames) {
    $png = Get-Item -LiteralPath (Join-Path $dir "$frame.png")
    if ($png.Length -lt 1024) { throw "Incomplete screenshot at $png" }
}
$new = [int]($Case -eq 'New')
$continue = [int]($Case -ne 'Invalid')
foreach ($marker in 'BH_SOLO_TRAVEL','BH_SOLO_READY') {
    if (@($events -match "$marker continue=0 ").Count -ne $new -or
        @($events -match "$marker continue=1 ").Count -ne $continue) { throw "Unexpected $marker count in $log" }
}
$withdraw = [int]($Case -eq 'Withdraw')
$orders = $new + [int]($Case -in 'Debrief','FailedReport')
$enabled = 4 + [int][bool]$HostedSource + $continue
if (@($events -match "BH_TEST_SOLO_MENU phase=hit_test stage=menu enabled=$enabled clear=1").Count -ne 1 -or
    @($events -match "BH_TEST_SOLO_MENU phase=hit_test stage=returned enabled=$enabled clear=1").Count -ne $new -or
    @($events -match 'BH_TEST_SOLO_MENU phase=menu_clock stage=menu .*frozen=1').Count -ne 1 -or
    @($events -match 'BH_TEST_SOLO_MENU phase=menu_clock stage=returned .*frozen=1').Count -ne $new -or
    @($events -match 'BH_CHECKPOINT_LOAD_FINISHED ').Count -ne $continue -or
    @($events -match 'BH_CHECKPOINT_LOAD_FINISHED .*result=0 ').Count -ne $continue -or
    @($events -match 'BH_CHECKPOINT_HEALED source=backup .*result=success').Count -ne [int]$recover -or
    ($events -match 'Mission victory applied to war sector ') -or
    @($events -match 'BH_OPERATION_WITHDRAWN ').Count -ne $withdraw -or
    @($events -match 'BH_OPERATION_FAILED ').Count -ne $withdraw -or
    @($events -match 'BH_OPERATION_RESULT_CHECKPOINT_SAVED\b').Count -ne $withdraw -or
    @($events -match 'BH_WAR_OPERATION_COMMITTED ').Count -ne $orders -or
    @($events -match 'BH_OPERATION_SUPPLY_COMMITTED ').Count -ne $orders) {
    throw "Unexpected checkpoint or order events in $log"
}
Write-Host "Solo $Case passed. Isolated profile $id"
