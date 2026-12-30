param(
    [Parameter(Mandatory = $true)]
    [ValidateSet('SouthBridge','EasternDepot')]
    [string]$Site,
    [Parameter(Mandatory = $true, ParameterSetName = 'NewOrder')]
    [ValidatePattern('^Defense_[A-Fa-f0-9]{32}$')]
    [Alias('FromBridge','FromDepot')]
    [string]$FromVictory,
    [Parameter(Mandatory = $true, ParameterSetName = 'Resume')]
    [ValidatePattern('^Defense_[A-Fa-f0-9]{32}$')]
    [string]$FromRefit,
    [Parameter(Mandatory = $true, ParameterSetName = 'Result')]
    [ValidatePattern('^Defense_[A-Fa-f0-9]{32}$')]
    [string]$FromDefenseReport,
    [Parameter(ParameterSetName = 'NewOrder')]
    [switch]$SkipRefit,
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

$depot = $Site -eq 'EasternDepot'
if ($depot) {
    $label = 'Eastern Depot'
    $probe = 'DepotDefense'
    $tag = 'BH_TEST_DEPOT_DEFENSE'
    $service = 'BH_DEPOT_RESUPPLY'
    $resultName = 'eastern_depot'
    $staging = 'EasternDepot'
    $previous = 'Fifth'
    $wins = 6
}
else {
    $label = 'South Bridge'
    $probe = 'BridgeDefense'
    $tag = 'BH_TEST_BRIDGE_DEFENSE'
    $service = 'BH_BRIDGE_RESUPPLY'
    $resultName = 'south_bridge'
    $staging = 'KoronaCrossroads'
    $previous = 'Third'
    $wins = 4
}

function Get-BHPreparedDefenseState {
    param([string[]]$Events, [string]$Stage, [string]$Log)

    $row = @($Events -match "$tag phase=$Stage ")
    if ($row.Count -ne 1 -or $row[0] -notmatch "phase=$Stage (operation=(\S+) .*support=(\d+) .*\bsuccess=1\b.*)$") {
        throw "Missing verified $Stage in $Log"
    }
    $fields = $Matches[1].Trim()
    $order = $Matches[2]
    $count = [int]$Matches[3]
    $remaining = 0.0
    $waveCount = 3
    $perWave = 3
    if ($Stage -in 'prepare','paid','refit','resume') {
        $used = [int]($Stage -in 'refit','resume')
        $crates = 1 - $used
        if ($fields -notmatch "sector=$Site type=2 route=B source=$staging enemy=\S+ .*wave=0 waiting=1 hostiles=0 support=2 remaining=([0-9.]+) saved=[0-9.]+ used=$used crates=$crates ") {
            throw "Wrong route, squad, preparation time or crate at $Stage in $Log"
        }
        $remaining = [double]$Matches[1]
        if ($depot) {
            if ($fields -notmatch ' waves=([34]) per_wave=2\b') { throw "Unexpected depot wave package at $Stage in $Log" }
            $waveCount = [int]$Matches[1]
            $perWave = 2
        }
        if ($remaining -le 0 -or $remaining -gt 20) { throw "Invalid countdown at $Stage in $Log" }
        $fields = $fields -replace ' remaining=\S+ saved=\S+ ', ' '
    }
    elseif ($fields -notmatch "completed=$wins successful=$wins .*success=1 ") {
        throw "Expected victory $wins at $Stage in $Log"
    }
    if ($fields -notmatch '\bturn=(\d+) ') { throw "Missing campaign turn at $Stage in $Log" }
    $turn = $Matches[1]
    $area = if ($depot) { 'BHFirstLightDepot' } else { 'BHFirstLightBridge' }
    $conditions = @($Events | ForEach-Object {
        if ($_ -match "BH_SITE_CONDITIONS site=$area\S* turn=$turn (phase=\d+ weather=\d+)") { $Matches[1] }
    } | Sort-Object -Unique)
    if ($conditions.Count -ne 1) { throw "Missing or inconsistent turn $turn weather at $Stage in $Log" }
    $inventory = @($Events | ForEach-Object {
        if ($_ -match "phase=inventory stage=$Stage (health=.*keycard=1)\s*$") { $Matches[1] }
    })
    $roster = @($Events | ForEach-Object {
        if ($_ -match "phase=survivor stage=$Stage (actor=.*)$") { $Matches[1].Trim() }
    } | Sort-Object)
    if ($inventory.Count -ne 1 -or $roster.Count -ne $count) { throw "Missing inventory or soldier at $Stage in $Log" }
    return [pscustomobject]@{
        Order = $order
        Remaining = $remaining
        Waves = $waveCount
        PerWave = $perWave
        Signature = $fields + ' ' + $conditions[0] + ' ' + $inventory[0] + ' ' + ($roster -join ' ')
    }
}

function Invoke-BHPreparedDefensePhase {
    param([string]$Source, [ValidateSet('Prepare','Defend','Report')][string]$Phase)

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
        "-abslog=$log", "-ExecCmds=BH.Test$probe"
    )
    $loads = 1
    switch ($Phase) {
        'Prepare' {
            $arguments += '-seconds=130'
            $frames = @($previous,'Orders','Prepare','Paid','Station','Refit')
            $detail = "${resultName}_refit"
            if ($SkipRefit) {
                $arguments += "-BH${probe}SkipRefit"
                $frames = @($previous,'Orders','Prepare','Paid','Skip')
                $detail = "${resultName}_skipped"
            }
            $loads = 2
        }
        'Defend' {
            $arguments += @("-BH${probe}Resume",'-seconds=215')
            $frames = @('Resume','Wave1','Wave2','Wave3','Hold','Report')
            $detail = "${resultName}_defended"
        }
        'Report' {
            $arguments += @("-BH${probe}Report",'-seconds=100')
            $frames = @('ColdReport','NextOrders')
            $detail = "${resultName}_defense_restored"
        }
    }

    Write-Host "Testing $label defense $Phase from $Source. Log is $log"
    $run = Start-BHProcessWithTimeout -FilePath $editor -Arguments $arguments -TimeoutMinutes 5 -StdOutPath "$prefix.stdout.log" -StdErrPath "$prefix.stderr.log"
    Write-Host ('"{0}" {1}' -f $editor, $run.ArgumentLine)
    if ($run.TimedOut) { throw "Timed out during $Phase. See $log" }
    $events = @(Select-String -LiteralPath $log -Pattern "$tag |$service |BH_SITE_CONDITIONS |BH_WAR_EVENT .*type=Counteroffensive |BH_WAR_OPERATION_COMMITTED |BH_CHECKPOINT_LOAD_FINISHED |BH_OPERATION_(RAPID_INSERTION|SUPPLY_COMMITTED|DEFENSE_HOLD_CONFIRMED|RESULT_CHECKPOINT_SAVED|CASUALTIES_APPLIED|FORCE_SHORTFALL|UNIT_SPAWN_EXHAUSTED)|Mission victory applied to war sector |: Error:|Fatal error:|Ensure condition failed:" |
        ForEach-Object { $_.Line })
    $events -notmatch 'phase=(sample|search) ' | ForEach-Object { Write-Host $_ }
    $result = @($events -match "$tag result=")
    if ($run.ExitCode -ne 0 -or ($events -match ': Error:|Fatal error:|Ensure condition failed:|BH_OPERATION_(FORCE_SHORTFALL|UNIT_SPAWN_EXHAUSTED)') -or
        $result.Count -ne 1 -or $result[0] -notmatch "result=success detail=$detail\b" -or
        @($events -match 'BH_CHECKPOINT_LOAD_FINISHED ').Count -ne $loads -or
        @($events -match 'BH_CHECKPOINT_LOAD_FINISHED .*result=0 ').Count -ne $loads) {
        throw "Unreal exit $($run.ExitCode). Expected $loads successful loads and one $detail result in $log"
    }
    foreach ($marker in 'BH_WAR_OPERATION_COMMITTED ', 'BH_OPERATION_SUPPLY_COMMITTED ', 'BH_OPERATION_RAPID_INSERTION result=success') {
        if (@($events -match $marker).Count -ne [int]($Phase -eq 'Prepare')) { throw "Unexpected count for $marker in $log" }
    }
    if (@($events -match "$service ").Count -ne [int]($Phase -eq 'Prepare' -and !$SkipRefit)) {
        throw "Unexpected resupply count in $log"
    }
    foreach ($marker in 'Mission victory applied to war sector ', 'BH_OPERATION_RESULT_CHECKPOINT_SAVED', 'BH_OPERATION_CASUALTIES_APPLIED ') {
        if (@($events -match $marker).Count -ne [int]($Phase -eq 'Defend')) { throw "Unexpected count for $marker in $log" }
    }
    $first = $null
    $last = $null
    if ($Phase -eq 'Prepare') {
        $prior = $wins - 1
        if (!($events -match "phase=$previous .*completed=$prior successful=$prior .*success=1 ") -or
            !($events -match "phase=orders sector=$Site type=2 source=$staging cost=10\.00 ") -or
            !($events -match "BH_OPERATION_SUPPLY_COMMITTED source=$staging target=$Site cost=10\.0 ")) {
            throw "Missing paid order in $log"
        }
        $initial = Get-BHPreparedDefenseState $events prepare $log
        $first = Get-BHPreparedDefenseState $events paid $log
        if ($initial.Signature -cne $first.Signature -or $first.Remaining -gt $initial.Remaining + 0.25) {
            throw "Changed paid order, roster or preparation clock in $log"
        }
        if ($SkipRefit) {
            $before = @($events -match 'phase=skip_before ')
            if ($before.Count -ne 1 -or $before[0] -notmatch 'phase=skip_before remaining=\S+ supply=([0-9.]+) support=2 kit=1 roster=1') {
                throw "Missing pre-wave supplies in $log"
            }
            $balance = [regex]::Escape($Matches[1])
            if ((!$depot -and $Matches[1] -ne '43.00') -or
                !($events -match "phase=skip supply=$balance hostiles=$($first.PerWave) crates=0 used=0")) {
                throw "Unspent supply or closed crate missing when combat began in $log"
            }
        }
        else {
            if (!($events -match "$service cost=[0-9.]+ .*serviced=[12] rounds=[1-9]\d* saved=1") -or
                !($events -match 'phase=station actor=\S+ needy=[12] ')) { throw "Missing paid squad resupply in $log" }
            $last = Get-BHPreparedDefenseState $events refit $log
            if ($first.Order -cne $last.Order -or $last.Remaining -gt $first.Remaining + 0.25) {
                throw "Changed order or reset the preparation clock during resupply in $log"
            }
        }
    }
    elseif ($Phase -eq 'Defend') {
        $first = Get-BHPreparedDefenseState $events resume $log
        $last = Get-BHPreparedDefenseState $events report $log
        $waves = ''
        for ($n = 1; $n -le $first.Waves; ++$n) {
            $waves += "phase=wave wave=$n living=$($first.PerWave) .*"
            if ($n -lt $first.Waves) { $waves += "phase=waiting wave=$n living=0 .*" }
            if ($n -gt 3) { $frames += "Wave$n" }
        }
        $waves += "phase=hold wave=$($first.Waves) .*BH_OPERATION_DEFENSE_HOLD_CONFIRMED sector=$Site duration=8\.0 .*Mission victory applied to war sector $Site "
        if ($last.Order -cne $first.Order -or ($events -join ' ') -notmatch $waves) { throw "Missing waves or $label hold in $log" }
    }
    else {
        $first = Get-BHPreparedDefenseState $events cold_report $log
        if ($depot) {
            if (!($events -match 'phase=next_orders sector=\S+ ')) { throw "Missing next orders in $log" }
        }
        elseif (!($events -match 'phase=next_orders sector=EasternDepot type=1 source=\S+ cost=10\.00 .*turn=4 ')) {
            throw "Expected the next attack after breaking the bridge sweep in $log"
        }
    }
    if ($depot -and ($events -match 'BH_WAR_EVENT .*type=Counteroffensive ')) {
        throw "The defense repeated a counteroffensive charge in $log"
    }
    foreach ($frame in $frames) {
        $file = Get-Item -LiteralPath (Join-Path $dir "$frame.png")
        if ($file.Length -eq 0) { throw "Empty frame at $($file.FullName)" }
    }
    Write-Host "Screenshots are in $dir"
    return [pscustomobject]@{ Id = $id; First = $first; Last = $last; Log = $log }
}

if ($PSCmdlet.ParameterSetName -eq 'Result') {
    $restored = Invoke-BHPreparedDefensePhase $FromDefenseReport Report
    Write-Host "Victory $wins restored in $($restored.Id). Strategic Command reopened." -ForegroundColor Green
    return
}
if ($PSCmdlet.ParameterSetName -eq 'NewOrder') {
    $prepared = Invoke-BHPreparedDefensePhase $FromVictory Prepare
    if ($SkipRefit) {
        Write-Host 'First wave arrived with the crate closed and all local supplies unspent.' -ForegroundColor Green
        return
    }
    $FromRefit = $prepared.Id
}
$played = Invoke-BHPreparedDefensePhase $FromRefit Defend
if ($PSCmdlet.ParameterSetName -eq 'NewOrder' -and ($prepared.Last.Signature -cne $played.First.Signature -or
    $played.First.Remaining -gt $prepared.Last.Remaining + 0.25)) {
    throw "The refit changed after restart. Compare $($prepared.Log) and $($played.Log)"
}
$restored = Invoke-BHPreparedDefensePhase $played.Id Report
if ($played.Last.Signature -cne $restored.First.Signature) {
    throw "The $label debrief changed after restart. Compare $($played.Log) and $($restored.Log)"
}
Write-Host "$label held. Paid resupply, the squad and campaign result $wins survived restart." -ForegroundColor Green
