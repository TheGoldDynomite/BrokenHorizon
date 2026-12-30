param(
    [Parameter(Mandatory = $true)]
    [ValidatePattern('^Deployment_[A-Fa-f0-9]{32}$')]
    [string]$FromDeployment,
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
$testRoot = Join-Path $root 'Saved\TestUsers'
$logRoot = Get-BHLogRoot -ProjectRoot $root

function Invoke-BHCounterattackPhase {
    param([string]$Source, [switch]$Cold)

    # Only the primary checkpoint crosses process boundaries. No backup,
    # profile settings or player save can supply missing state to the fixture.
    $id = 'Defense_' + [Guid]::NewGuid().ToString('N')
    $dir = Join-Path $testRoot $id
    $saves = Join-Path $dir 'Saved\SaveGames'
    $prefix = Join-Path $logRoot $id
    $log = "$prefix.log"
    $sourceFile = Join-Path $testRoot "$Source\Saved\SaveGames\BrokenHorizon_Checkpoint_$Source.sav"
    if (!(Test-Path -LiteralPath $sourceFile -PathType Leaf)) { throw "Missing campaign checkpoint at $sourceFile" }
    New-Item -ItemType Directory -Path $saves | Out-Null
    Copy-Item -LiteralPath $sourceFile -Destination (Join-Path $saves "BrokenHorizon_Checkpoint_$id.sav")

    $arguments = @(
        $project.FullName, '/Game/BrokenHorizon/Maps/L_FirstLight_Graybox',
        '-game', '-RenderOffscreen', '-windowed', '-ResX=1280', '-ResY=720',
        '-NoSound', '-NoSplash', '-unattended', '-NoP4', '-NoSteam', '-NoLiveCoding',
        # Each isolated user directory starts with a cold asset registry.
        '-ARDiscoverThreads=1', '-ARGatherThreads=1',
        '-DisablePython', '-stdout', '-FullStdOutLogOutput',
        "-BHTestSaveSlotSuffix=$id", "-UserDir=$dir", "-abslog=$log", '-ExecCmds=BH.TestCounterattack'
    )
    if ($Cold) {
        $arguments += @('-BHDefenseReportOnly', '-seconds=90')
        $captures = @('ColdReport', 'Orders')
        $stages = @('cold_report', 'orders')
        $expectedLoads = 1
        $detail = 'korona_counterattack_orders'
        $timeout = 2
    }
    else {
        $arguments += '-seconds=160'
        $captures = @('Defense', 'Waiting', 'Reinforcements', 'Hold', 'Report', 'RestoredReport')
        $stages = @('report', 'restored')
        $expectedLoads = 3
        $detail = 'korona_counterattack'
        $timeout = 3
    }

    Write-Host "Playing $Source in a clean profile. Log is $log"
    $run = Start-BHProcessWithTimeout -FilePath $editor -Arguments $arguments -TimeoutMinutes $timeout -StdOutPath "$prefix.stdout.log" -StdErrPath "$prefix.stderr.log"
    Write-Host ('"{0}" {1}' -f $editor, $run.ArgumentLine)
    if ($run.TimedOut) { throw "Counterattack timed out. See $log" }
    $events = @(Select-String -LiteralPath $log -Pattern 'BH_TEST_COUNTERATTACK |BH_CHECKPOINT_LOAD_FINISHED |BH_OPERATION_(HOSTILE_CASUALTY|CASUALTIES_APPLIED|SUPPORT_CASUALTY|RESULT_CHECKPOINT_SAVED|DEFENSE_HOLD_CONFIRMED)|Mission victory applied to war sector ' |
        ForEach-Object { $_.Line })
    $events -notmatch 'phase=sample ' | ForEach-Object { Write-Host $_ }
    if ($run.ExitCode -ne 0 -or (Select-String -LiteralPath $log -Pattern 'BH_OPERATION_SUPPLY_COMMITTED |BH_WAR_OPERATION_COMMITTED |: Error:|Fatal error:|Ensure condition failed:' -Quiet)) {
        throw "Unreal exit $($run.ExitCode), errors, or a duplicate deployment. See $log"
    }
    $results = @($events -match 'BH_TEST_COUNTERATTACK result=')
    if ($results.Count -ne 1 -or $results[0] -notmatch "result=success detail=$detail operation=(\S+) " -or
        @($events -match 'BH_CHECKPOINT_LOAD_FINISHED ').Count -ne $expectedLoads -or
        @($events -match 'BH_CHECKPOINT_LOAD_FINISHED .*result=0 ').Count -ne $expectedLoads) {
        throw "Expected $expectedLoads successful loads and one $detail result. See $log"
    }
    $operation = $Matches[1]
    $expectedResults = if ($Cold) { 0 } else { 1 }
    foreach ($marker in 'BH_OPERATION_RESULT_CHECKPOINT_SAVED', 'BH_OPERATION_CASUALTIES_APPLIED ', 'Mission victory applied to war sector KoronaCrossroads ') {
        if (@($events -match $marker).Count -ne $expectedResults) { throw "Unexpected count for $marker in $log" }
    }
    if (!$Cold) {
        $timeline = $events -join ' '
        $waves = 'phase=wave wave=1 living=2 .*phase=waiting wave=1 living=0 .*phase=reload_wait wave=1 .*phase=resumed_wait wave=1 living=0 .*phase=wave wave=2 living=2 .*phase=waiting wave=2 living=0 .*phase=wave wave=3 living=2 .*phase=hold wave=3 .*BH_OPERATION_DEFENSE_HOLD_CONFIRMED .*phase=secured .*progress=8\.00 .*kill=1\b'
        if ($timeline -notmatch $waves -or $timeline -notmatch 'phase=kill actor=\S+ rifle=(?!None\b)(\S+) marker=1 ') {
            throw "Missing wave, reload, rifle hit or center hold evidence in $log"
        }
        $rifle = [regex]::Escape($Matches[1])
        if (!($events -match "BH_OPERATION_HOSTILE_CASUALTY target=KoronaCrossroads source=SouthBridge .*applied=1 causer=$rifle\b")) {
            throw "No player rifle casualty charged to South Bridge in $log"
        }
    }
    foreach ($capture in $captures) {
        $file = Get-Item -LiteralPath (Join-Path $dir "$capture.png")
        if ($file.Length -eq 0) { throw "Empty screenshot at $($file.FullName)" }
    }
    Write-Host "Frames saved in $dir"

    $before = $null
    foreach ($stage in $stages) {
        $report = @($events -match "BH_TEST_COUNTERATTACK phase=$stage ")
        if ($report.Count -ne 1 -or $report[0] -notmatch "phase=$stage (operation=$operation turn=\d+ completed=2 successful=2 .*support=(\d+) .*success=1 .*active_guards=0)\s*$") {
            throw "Missing verified $stage for $operation in $log"
        }
        $summary = $Matches[1]
        $count = [int]$Matches[2]
        $inventory = @($events | ForEach-Object {
            if ($_ -match "phase=inventory stage=$stage (health=.*keycard=1)\s*$") { $Matches[1] }
        })
        $survivors = @($events | ForEach-Object {
            if ($_ -match "phase=survivor stage=$stage (actor=.*)$") { $Matches[1] }
        } | Sort-Object)
        $state = $summary + ' ' + ($inventory -join ' ') + ' ' + ($survivors -join ' ')
        if ($inventory.Count -ne 1 -or $survivors.Count -ne $count -or ($null -ne $before -and $state -cne $before)) {
            throw "Campaign, inventory or survivor mismatch at $stage in $log"
        }
        $before = $state
    }
    return [pscustomobject]@{ Id = $id; State = $before; Log = $log }
}

$played = Invoke-BHCounterattackPhase -Source $FromDeployment
$restart = Invoke-BHCounterattackPhase -Source $played.Id -Cold
if ($played.State -cne $restart.State) {
    throw "The second debrief changed after restart. Compare $($played.Log) and $($restart.Log)"
}
Write-Host 'Korona held through all three waves. Campaign and survivor records matched through restart and command.' -ForegroundColor Green
