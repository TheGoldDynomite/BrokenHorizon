param(
    [Parameter(Mandatory = $true, ParameterSetName = 'NewOrder')]
    [ValidatePattern('^Defense_[a-fA-F0-9]{32}$')]
    [string]$FromBridgeDefense,
    [Parameter(Mandatory = $true, ParameterSetName = 'Combat')]
    [ValidatePattern('^Defense_[a-fA-F0-9]{32}$')]
    [string]$FromRefit,
    [Parameter(Mandatory = $true, ParameterSetName = 'FifthResult')]
    [ValidatePattern('^Defense_[a-fA-F0-9]{32}$')]
    [string]$FromDepotReport,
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
$profilePattern = '^Defense_[a-fA-F0-9]{32}$'

function Get-BHDepotCheckpoint {
    param([string[]]$Events, [string]$Stage, [string]$Log)

    $row = @($Events -match "BH_TEST_EASTERN_DEPOT phase=$Stage ")
    if ($row.Count -ne 1 -or $row[0] -notmatch "phase=$Stage (operation=(\S+) .*support=(\d+) .*\bsuccess=1\b.*)$") {
        throw "Missing successful $Stage record in $Log"
    }
    $fields = $Matches[1].Trim()
    $order = $Matches[2]
    $count = [int]$Matches[3]
    if ($Stage -in 'deploy','paid','refit','resume') {
        $used = [int]($Stage -in 'refit','resume')
        $cases = 1 - $used
        if ($fields -notmatch "sector=EasternDepot type=1 route=B source=DovrenVillage turn=4 .*wave=1 hostiles=4 support=2 used=$used crates=$cases ") {
            throw "Unexpected order, troops or case at $Stage in $Log"
        }
    }
    elseif ($fields -notmatch 'turn=(\d+) completed=5 successful=5 ' -or [int]$Matches[1] -lt 5) {
        throw "Fifth victory missing at $Stage in $Log"
    }
    $inventory = @($Events | ForEach-Object {
        if ($_ -match "phase=inventory stage=$Stage (health=.*keycard=1)\s*$") { $Matches[1] }
    })
    $roster = @($Events | ForEach-Object {
        if ($_ -match "phase=survivor stage=$Stage (actor=.*)$") { $Matches[1].Trim() }
    } | Sort-Object)
    if ($inventory.Count -ne 1 -or $roster.Count -ne $count) { throw "Incomplete loadout at $Stage in $Log" }
    return [pscustomobject]@{
        Order = $order
        Signature = $fields + ' ' + $inventory[0] + ' ' + ($roster -join ' ')
    }
}

function Invoke-BHDepotPhase {
    param([string]$Source, [ValidateSet('Enter','Fight','Report')][string]$Phase)

    if ($Source -notmatch $profilePattern) { throw 'An isolated campaign profile is required' }
    # Only an isolated test profile can be used as input. A fresh directory
    # and the primary save are the entire state available to each process.
    $id = 'Defense_' + [Guid]::NewGuid().ToString('N')
    $dir = Join-Path $profiles $id
    $saves = Join-Path $dir 'Saved\SaveGames'
    $sourceSave = Join-Path $profiles "$Source\Saved\SaveGames\BrokenHorizon_Checkpoint_$Source.sav"
    if (!(Test-Path -LiteralPath $sourceSave -PathType Leaf)) { throw "Missing checkpoint at $sourceSave" }
    New-Item -ItemType Directory -Path $saves | Out-Null
    Copy-Item -LiteralPath $sourceSave -Destination (Join-Path $saves "BrokenHorizon_Checkpoint_$id.sav")
    $prefix = Join-Path $logs $id
    $log = "$prefix.log"
    $arguments = @(
        $project.FullName, '/Game/BrokenHorizon/Maps/L_FirstLight_Graybox',
        '-game', '-RenderOffscreen', '-windowed', '-ResX=1280', '-ResY=720', '-NoSound', '-NoSplash',
        '-unattended', '-NoP4', '-NoSteam', '-NoLiveCoding', '-ARDiscoverThreads=1', '-ARGatherThreads=1',
        '-DisablePython', '-stdout', '-FullStdOutLogOutput', "-BHTestSaveSlotSuffix=$id", "-UserDir=$dir",
        "-abslog=$log", '-ExecCmds=BH.TestEasternDepot'
    )
    $loads = 1
    switch ($Phase) {
        'Enter' {
            $arguments += '-seconds=130'
            $frames = @('Fourth','Orders','Deploy','Paid','Station','Refit')
            $detail = 'eastern_depot_refit'
            $loads = 2
        }
        'Fight' {
            $arguments += @('-BHDepotResume','-seconds=215')
            $frames = @('Resume','Approach','Flank','Wave2','Wave3','Hold','Report')
            $detail = 'eastern_depot_secured'
        }
        'Report' {
            $arguments += @('-BHDepotReport','-seconds=100')
            $frames = @('ColdReport','NextOrders')
            $detail = 'eastern_depot_restored'
        }
    }

    Write-Host "Testing Eastern Depot $Phase from $Source. Log is $log"
    $run = Start-BHProcessWithTimeout -FilePath $editor -Arguments $arguments -TimeoutMinutes 5 -StdOutPath "$prefix.stdout.log" -StdErrPath "$prefix.stderr.log"
    Write-Host ('"{0}" {1}' -f $editor, $run.ArgumentLine)
    if ($run.TimedOut) { throw "Timed out during $Phase. See $log" }
    $events = @(Select-String -LiteralPath $log -Pattern 'BH_TEST_EASTERN_DEPOT |BH_FIRST_LIGHT_DEPOT |BH_WAR_EVENT .*type=(Counteroffensive |SectorLost sector=NorthPass )|BH_SMOKE_THROWN |BH_SMOKE_GRENADE_EXPLODED |BH_DEPOT_RESUPPLY |BH_WAR_OPERATION_COMMITTED |BH_CHECKPOINT_LOAD_FINISHED |BH_OPERATION_(RAPID_INSERTION|SUPPLY_COMMITTED|OBJECTIVE_SECURED|RESULT_CHECKPOINT_SAVED|CASUALTIES_APPLIED|FORCE_SHORTFALL|UNIT_SPAWN_EXHAUSTED)|Mission victory applied to war sector |: Error:|Fatal error:|Ensure condition failed:|M_BH_.*missing usage flag InstancedStaticMeshes' |
        ForEach-Object { $_.Line })
    $events -notmatch 'phase=(sample|search|aim|guard|ally) ' | ForEach-Object { Write-Host $_ }
    $result = @($events -match 'BH_TEST_EASTERN_DEPOT result=')
    if ($run.ExitCode -ne 0 -or ($events -match ': Error:|Fatal error:|Ensure condition failed:|BH_OPERATION_(FORCE_SHORTFALL|UNIT_SPAWN_EXHAUSTED)|missing usage flag InstancedStaticMeshes') -or
        $result.Count -ne 1 -or $result[0] -notmatch "result=success detail=$detail\b" -or
        @($events -match 'BH_CHECKPOINT_LOAD_FINISHED ').Count -ne $loads -or
        @($events -match 'BH_CHECKPOINT_LOAD_FINISHED .*result=0 ').Count -ne $loads -or
        !($events -match 'BH_FIRST_LIGHT_DEPOT ')) {
        throw "Unreal exit $($run.ExitCode). Expected $loads successful loads and one $detail in $log"
    }
    foreach ($marker in 'BH_WAR_OPERATION_COMMITTED ', 'BH_OPERATION_SUPPLY_COMMITTED ', 'BH_OPERATION_RAPID_INSERTION result=success', 'BH_DEPOT_RESUPPLY ') {
        if (@($events -match $marker).Count -ne [int]($Phase -eq 'Enter')) { throw "Unexpected count for $marker in $log" }
    }
    foreach ($marker in 'Mission victory applied to war sector ', 'BH_OPERATION_RESULT_CHECKPOINT_SAVED', 'BH_OPERATION_CASUALTIES_APPLIED ') {
        if (@($events -match $marker).Count -ne [int]($Phase -eq 'Fight')) { throw "Unexpected count for $marker in $log" }
    }
    # A longer assault can leave time for the enemy to take North Pass.
    # The depot only triggers a counteroffensive if it was their last sector.
    $passLost = $events -match 'BH_WAR_EVENT .*type=SectorLost sector=NorthPass '
    $expectedResponse = [int]($Phase -eq 'Fight' -and !$passLost)
    if (@($events -match 'BH_WAR_EVENT .*type=Counteroffensive ').Count -ne $expectedResponse -or
        ($expectedResponse -and !($events -match 'type=Counteroffensive sector=EasternDepot '))) {
        throw "Unexpected counteroffensive in $log"
    }
    $last = $null
    if ($Phase -eq 'Enter') {
        if (!($events -match 'phase=fourth .*completed=4 successful=4 .*success=1 ') -or
            !($events -match 'phase=orders sector=EasternDepot type=1 source=DovrenVillage cost=10\.00 supply=55\.00 ') -or
            !($events -match 'BH_OPERATION_SUPPLY_COMMITTED source=DovrenVillage target=EasternDepot cost=10\.0 ') -or
            !($events -match 'BH_OPERATION_RAPID_INSERTION result=success distance_m=32\.0 ') -or
            !($events -match 'BH_DEPOT_RESUPPLY cost=\S+ before=45\.00 .*serviced=[12] rounds=90 saved=1') -or
            !($events -match 'phase=station actor=\S+ needy=[12] ')) { throw "Missing order or resupply in $log" }
        $initial = Get-BHDepotCheckpoint $events deploy $log
        $first = Get-BHDepotCheckpoint $events paid $log
        $last = Get-BHDepotCheckpoint $events refit $log
        if ($initial.Signature -cne $first.Signature -or $first.Order -cne $last.Order) {
            throw "Changed order or roster in $log"
        }
    }
    elseif ($Phase -eq 'Fight') {
        $first = Get-BHDepotCheckpoint $events resume $log
        $last = Get-BHDepotCheckpoint $events report $log
        $screen = @($events -match 'phase=smoke before=1 after=0 obscured=1 ')
        if ($screen.Count) { $frames += 'Smoke' }
        if ($screen.Count -gt 1 -or @($events -match 'phase=rally .* smoke=1 ').Count -ne $screen.Count -or
            @($events -match 'BH_SMOKE_THROWN ').Count -ne $screen.Count -or
            @($events -match 'BH_SMOKE_GRENADE_EXPLODED ').Count -ne $screen.Count -or
            ($screen.Count -and !($events -match 'phase=inventory stage=report .* smoke=0 '))) {
            throw "Smoke use or saved count changed in $log"
        }
        $waves = 'phase=wave wave=1 living=4 .*phase=waiting wave=1 living=0 .*phase=wave wave=2 living=2 .*phase=waiting wave=2 living=0 .*phase=wave wave=3 living=2 .*phase=hold wave=3 .*BH_OPERATION_OBJECTIVE_SECURED sector=EasternDepot .*Mission victory applied to war sector EasternDepot '
        if ($last.Order -cne $first.Order -or ($events -join ' ') -notmatch $waves -or
            !($events -match 'phase=nav left=1 right=1') -or !($events -match 'phase=flank lane=right grounded=1 ') -or
            !($events -match 'phase=kill actor=\S+ .*marker=1')) { throw "Missing crossing, rifle hit or freight yard hold in $log" }
    }
    else {
        $first = Get-BHDepotCheckpoint $events cold_report $log
        if (!($events -match 'phase=next_orders sector=')) { throw "Strategic Command did not reopen in $log" }
    }
    foreach ($frame in $frames) {
        $file = Get-Item -LiteralPath (Join-Path $dir "$frame.png")
        if ($file.Length -eq 0) { throw "Empty frame at $($file.FullName)" }
    }
    Write-Host "Screenshots are in $dir"
    return [pscustomobject]@{ Id = $id; First = $first; Last = $last; Log = $log }
}

if ($PSCmdlet.ParameterSetName -eq 'FifthResult') {
    $restored = Invoke-BHDepotPhase $FromDepotReport Report
    Write-Host "Fifth victory restored in $($restored.Id)." -ForegroundColor Green
    return
}
if ($PSCmdlet.ParameterSetName -eq 'NewOrder') {
    $prepared = Invoke-BHDepotPhase $FromBridgeDefense Enter
    $FromRefit = $prepared.Id
}
$played = Invoke-BHDepotPhase $FromRefit Fight
if ($PSCmdlet.ParameterSetName -eq 'NewOrder' -and $prepared.Last.Signature -cne $played.First.Signature) {
    throw "The paid checkpoint changed after restart. Compare $($prepared.Log) and $($played.Log)"
}
$restored = Invoke-BHDepotPhase $played.Id Report
if ($played.Last.Signature -cne $restored.First.Signature) {
    throw "The fifth result changed after restart. Compare $($played.Log) and $($restored.Log)"
}
Write-Host 'Eastern Depot secured. Deployment, resupply and fifth campaign result survived restart.' -ForegroundColor Green
