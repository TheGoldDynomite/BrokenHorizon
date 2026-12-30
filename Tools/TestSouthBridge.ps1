param(
    [Parameter(Mandatory = $true, ParameterSetName = 'Deploy')]
    [ValidatePattern('^Defense_[A-Fa-f0-9]{32}$')]
    [string]$FromDefense,
    [Parameter(ParameterSetName = 'Deploy')]
    [switch]$ThroughAssault,
    [Parameter(Mandatory = $true, ParameterSetName = 'Resume')]
    [ValidatePattern('^Defense_[A-Fa-f0-9]{32}$')]
    [string]$FromPaid,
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

function Invoke-BHBridgePhase {
    param([string]$Source, [ValidateSet('Deploy','Road','Assault','Report')][string]$Phase)

    # The debrief probe accepts only Defense_ test slots. Each process
    # receives one copy of the primary save and no other player data.
    $id = 'Defense_' + [Guid]::NewGuid().ToString('N')
    $dir = Join-Path $testRoot $id
    $saves = Join-Path $dir 'Saved\SaveGames'
    $prefix = Join-Path $logRoot $id
    $log = "$prefix.log"
    $inputSave = Join-Path $testRoot "$Source\Saved\SaveGames\BrokenHorizon_Checkpoint_$Source.sav"
    if (!(Test-Path -LiteralPath $inputSave -PathType Leaf)) { throw "No campaign checkpoint at $inputSave" }
    New-Item -ItemType Directory -Path $saves | Out-Null
    Copy-Item -LiteralPath $inputSave -Destination (Join-Path $saves "BrokenHorizon_Checkpoint_$id.sav")
    $arguments = @(
        $project.FullName, '/Game/BrokenHorizon/Maps/L_FirstLight_Graybox',
        '-game', '-RenderOffscreen', '-windowed', '-ResX=1280', '-ResY=720',
        '-NoSound', '-NoSplash', '-unattended', '-NoP4', '-NoSteam', '-NoLiveCoding',
        '-ARDiscoverThreads=1', '-ARGatherThreads=1', '-DisablePython', '-stdout', '-FullStdOutLogOutput',
        "-BHTestSaveSlotSuffix=$id", "-UserDir=$dir", "-abslog=$log", '-ExecCmds=BH.TestCounterattack',
        '-BHSouthBridge'
    )
    $assault = $Phase -eq 'Assault'
    $report = $Phase -eq 'Report'
    $crossing = $assault -or $Phase -eq 'Road'
    $loads = 1
    $debits = 0
    $stages = @()
    $reports = @()
    if ($assault -or $report) { $arguments += '-BHBridgeAssault' }
    if ($crossing) {
        $arguments += '-BHBridgeColdResume'
        $frames = @('Resume','Crossing')
        $detail = 'south_bridge_crossed'
        $stages = @('resume')
        if ($assault) {
            $frames += @('Pickup','Wave2','Wave3','Secure','BridgeReport')
            $detail = 'south_bridge_secured'
            $reports = @('bridge_report')
        }
    }
    elseif ($report) {
        $arguments += '-BHDefenseReportOnly'
        $frames = @('ColdBridgeReport','BridgeOrders')
        $reports = @('cold_bridge_report','bridge_orders')
        $detail = 'south_bridge_restored'
    }
    else {
        $arguments += '-BHDefenseReportOnly'
        $frames = @('ColdReport','Orders','Bridge','Paid')
        $detail = 'south_bridge_paid'
        $stages = @('bridge','paid')
        $loads = 2
        $debits = 1
    }
    if ($assault) { $arguments += '-seconds=215' } else { $arguments += '-seconds=160' }
    Write-Host "Testing South Bridge $Phase from $Source. Log is $log"
    $run = Start-BHProcessWithTimeout -FilePath $editor -Arguments $arguments -TimeoutMinutes 5 -StdOutPath "$prefix.stdout.log" -StdErrPath "$prefix.stderr.log"
    Write-Host ('"{0}" {1}' -f $editor, $run.ArgumentLine)
    if ($run.TimedOut) { throw "South Bridge timed out. See $log" }
    $events = @(Select-String -LiteralPath $log -Pattern 'BH_TEST_COUNTERATTACK |BH_CHECKPOINT_LOAD_FINISHED |BH_FIRST_LIGHT_BRIDGE |BH_OPERATION_(RAPID_INSERTION|SUPPLY_COMMITTED|FORCE_SHORTFALL|UNIT_SPAWN_EXHAUSTED|RESULT_CHECKPOINT_SAVED|CASUALTIES_APPLIED|OBJECTIVE_SECURED)|BH_WAR_OPERATION_COMMITTED |Mission victory applied to war sector |: Error:|Fatal error:|Ensure condition failed:|M_BH_.*missing usage flag InstancedStaticMeshes' |
        ForEach-Object { $_.Line })
    $events -notmatch 'phase=(sample|search|escort) ' | ForEach-Object { Write-Host $_ }
    if ($run.ExitCode -ne 0 -or ($events -match ': Error:|Fatal error:|Ensure condition failed:|BH_OPERATION_(FORCE_SHORTFALL|UNIT_SPAWN_EXHAUSTED)|missing usage flag InstancedStaticMeshes')) {
        throw "Unreal exit $($run.ExitCode), errors, fallback materials or missing forces. See $log"
    }
    $results = @($events -match 'BH_TEST_COUNTERATTACK result=')
    if ($results.Count -ne 1 -or $results[0] -notmatch "result=success detail=$detail\b" -or
        @($events -match 'BH_CHECKPOINT_LOAD_FINISHED ').Count -ne $loads -or
        @($events -match 'BH_CHECKPOINT_LOAD_FINISHED .*result=0 ').Count -ne $loads) {
        throw "Expected $loads successful loads and one $detail result. See $log"
    }
    foreach ($marker in 'BH_OPERATION_SUPPLY_COMMITTED ', 'BH_WAR_OPERATION_COMMITTED ', 'BH_OPERATION_RAPID_INSERTION result=success') {
        if (@($events -match $marker).Count -ne $debits) { throw "Unexpected count for $marker in $log" }
    }
    foreach ($marker in 'BH_OPERATION_RESULT_CHECKPOINT_SAVED', 'BH_OPERATION_CASUALTIES_APPLIED ', 'Mission victory applied to war sector ') {
        if (@($events -match $marker).Count -ne [int]$assault) { throw "Unexpected count for $marker in $log" }
    }
    if ($crossing) {
        $lane = if ($assault) { 'walkway' } else { 'road' }
        if (!($events -match 'phase=nav road=1 walkway=1 road_clear=1 walkway_clear=1') -or
            !($events -match "phase=crossing .*grounded=1 deck=1 lane=$lane samples=[1-9]\d*")) {
            throw "Missing navigation or movement evidence in $log"
        }
    }
    elseif ($report) {
        if (!($events -match 'phase=recommended sector=\S+ type=\d+ turn=\d+')) {
            throw "Strategic Command did not resume in $log"
        }
    }
    elseif (!($events -match 'phase=bridge_order sector=SouthBridge type=1 ') -or
        !($events -match 'BH_OPERATION_SUPPLY_COMMITTED source=WesternFOB target=SouthBridge cost=10\.0 ') -or
        !($events -match 'BH_WAR_OPERATION_COMMITTED .*sector=SouthBridge type=1 staging=WesternFOB') -or
        ($events -match 'Mission victory applied to war sector ')) {
        throw "Expected one new South Bridge order from Western FOB and no repeated victory. See $log"
    }

    if ($assault) {
        $timeline = $events -join ' '
        if ($events -match 'phase=medical ') { $frames += 'Medical' }
        $waves = 'phase=wave wave=1 living=4 .*phase=waiting wave=1 living=0 .*phase=wave wave=2 living=2 .*phase=waiting wave=2 living=0 .*phase=wave wave=3 living=2 .*phase=hold wave=3 .*BH_OPERATION_OBJECTIVE_SECURED sector=SouthBridge .*Mission victory applied to war sector SouthBridge '
        $allies = @($events | ForEach-Object {
            if ($_ -match 'phase=bridge_ally actor=(\S+) lane=(road|walkway) grounded=1 deck=1 samples=[1-9]\d*') { $Matches[1] }
        } | Sort-Object -Unique)
        if ($allies.Count -lt 1 -or $timeline -notmatch $waves -or $timeline -notmatch 'phase=kill actor=\S+ rifle=(?!None\b)\S+ marker=1 ' -or
            $timeline -notmatch 'phase=salvage actor=\S+ before=(\d+) after=(\d+) consumed=1 wave=[12] waiting=1' -or
            [int]$Matches[2] -le [int]$Matches[1]) {
            throw "Missing squad traversal, attack waves, rifle hit, ammunition recovery or west bank hold in $log"
        }
    }
    $comparison = $null
    $outcome = $null
    foreach ($stage in ($stages + $reports)) {
        $row = @($events -match "BH_TEST_COUNTERATTACK phase=$stage ")
        $terminal = $reports -contains $stage
        $fields = if ($terminal) {
            'operation=\S+ turn=\d+ completed=3 successful=3 .*support=(\d+) .*success=1 .*screen=1 manifest=1 outcomes=1 summaries=1'
        } else {
            'operation=\S+ sector=SouthBridge type=1 route=B .*completed=2 successful=2 .*wave=1 hostiles=4 support=(2) directors=1 success=1 grounded=3 .*waves=3 per_wave=2'
        }
        if ($row.Count -ne 1 -or $row[0] -notmatch "phase=$stage ($fields)\s*$") { throw "Missing $stage evidence in $log" }
        $order = $Matches[1].Trim()
        $count = [int]$Matches[2]
        $inventory = @($events | ForEach-Object {
            if ($_ -match "phase=inventory stage=$stage (health=.*keycard=1)\s*$") { $Matches[1] }
        })
        $roster = @($events | ForEach-Object {
            if ($_ -match "phase=survivor stage=$stage (actor=.*)$") { $Matches[1].Trim() }
        } | Sort-Object -Unique)
        $state = $order + ' ' + ($inventory -join ' ') + ' ' + ($roster -join ' ')
        $prior = if ($terminal) { $outcome } else { $comparison }
        if ($inventory.Count -ne 1 -or $roster.Count -ne $count -or ($null -ne $prior -and $prior -cne $state)) {
            throw "Campaign, inventory or roster changed at $stage in $log"
        }
        if ($terminal) { $outcome = $state } else { $comparison = $state }
    }
    foreach ($frame in $frames) {
        $file = Get-Item -LiteralPath (Join-Path $dir "$frame.png")
        if ($file.Length -eq 0) { throw "Empty screenshot at $($file.FullName)" }
    }
    Write-Host "Frames saved in $dir"
    return [pscustomobject]@{ Id = $id; State = $comparison; Outcome = $outcome; Log = $log }
}

if ($PSCmdlet.ParameterSetName -eq 'Deploy') {
    $paid = Invoke-BHBridgePhase -Source $FromDefense -Phase Deploy
    $cold = Invoke-BHBridgePhase -Source $paid.Id -Phase Road
    if ($cold.State -cne $paid.State) { throw "Deployment changed after restart. Compare $($paid.Log) and $($cold.Log)" }
    Write-Host 'South Bridge deployment, roster, navigation and road crossing verified after restart.' -ForegroundColor Green
    if (!$ThroughAssault) { return }
    $FromPaid = $paid.Id
}
$played = Invoke-BHBridgePhase -Source $FromPaid -Phase Assault
if ($PSCmdlet.ParameterSetName -eq 'Deploy' -and $played.State -cne $paid.State) { throw "Deployment changed before assault. See $($played.Log)" }
$restart = Invoke-BHBridgePhase -Source $played.Id -Phase Report
if ($played.Outcome -cne $restart.Outcome) { throw "Third debrief changed after restart. Compare $($played.Log) and $($restart.Log)" }
Write-Host 'South Bridge secured. Campaign, inventory and survivors matched through restart and command.' -ForegroundColor Green
