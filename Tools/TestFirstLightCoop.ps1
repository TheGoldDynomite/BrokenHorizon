[CmdletBinding()]
param(
    [string]$ProjectRoot,
    [string]$EngineRoot,
    [ValidateSet('Dedicated','Listen')][string]$Topology = 'Dedicated'
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'BH.Common.ps1')

$root = Resolve-BHProjectRoot -ProjectRoot $ProjectRoot -StartPath $PSScriptRoot
$project = Get-BHUProject -ProjectRoot $root
$engine = Resolve-BHEngineRoot -EngineRoot $EngineRoot -ProjectRoot $root -UProject $project
$editor = Join-Path $engine 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$logs = Get-BHLogRoot -ProjectRoot $root
$run = 'Coop_' + [Guid]::NewGuid().ToString('N')
$roles = [ordered]@{}
$processes = @{}
$serverRole = if ($Topology -eq 'Listen') { 'A' } else { 'Host' }
$summary = [ordered]@{
    run=$run; topology=$Topology; serverRole=$serverRole
    result='Failed'; roles=$roles; failure=''; cleanupErrors=@()
}

# Pick an unused local game port. Do not join, advertise or contact an external session.
$socket = [Net.Sockets.UdpClient]::new([Net.IPEndPoint]::new([Net.IPAddress]::Loopback, 0))
try { $port = $socket.Client.LocalEndPoint.Port } finally { $socket.Dispose() }
$summary['port'] = $port

function Start-BHCoopRole {
    param([string]$Role)
    $id = "$($run)_$Role"
    $directory = Join-Path $root "Saved\TestUsers\$id"
    $log = Join-Path $logs "$id.log"
    New-Item -ItemType Directory -Path $directory | Out-Null
    $map = '/Game/BrokenHorizon/Maps/L_FirstLight_Graybox'
    $address = if ($Role -ne $serverRole) { "127.0.0.1:$port" }
               elseif ($Topology -eq 'Listen') { "$($map)?listen" }
               else { $map }
    $arguments = @(
        $project.FullName, $address, "-abslog=$log", "-UserDir=$directory", "-BHTestSaveSlotSuffix=$id",
        '-unattended', '-NoSound', '-NoSplash', '-NoP4', '-NoSteam', '-NoLiveCoding', '-DisablePython',
        '-ARDiscoverThreads=1', '-ARGatherThreads=1', '-multihome=127.0.0.1', '-ForceLogFlush',
        '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False'
    )
    if ($Role -eq 'Host') {
        $arguments += @('-server', '-NullRHI', "-port=$port")
    } else {
        # The two game views share one GPU. These overrides apply only to these processes.
        if ($Role -eq $serverRole) { $arguments += @('-BHFirstLightListen', "-port=$port") }
        $overrides = '-ini:Engine:[SystemSettings]:r.Nanite.Streaming.StreamingPoolSize=128,[SystemSettings]:r.RayTracing=0'
        if ($Role -eq 'B') { $overrides += ',[/Script/Engine.UserInterfaceSettings]:ApplicationScale=1.5' }
        $arguments += @('-game', '-RenderOffscreen', '-windowed', '-ForceRes', '-ResX=1280', '-ResY=720',
            $overrides, "-BHFirstLightRole=$Role", '-ExecCmds=BH.TestFirstLightCoop')
    }
    $line = ($arguments | ForEach-Object { ConvertTo-BHCommandLineArgument $_ }) -join ' '
    Write-Host ('"{0}" {1}' -f $editor, $line)
    $process = Start-Process -FilePath $editor -ArgumentList $line -WindowStyle Hidden -PassThru
    $processes[$Role] = $process
    $roles[$Role] = [ordered]@{ log=$log; profile=$directory; processId=$process.Id; arguments=$arguments; stopped=$false }
}

function Wait-BHCoopMarker {
    param([string]$Role, [string]$Marker, [int]$Seconds)
    $deadline = [DateTime]::UtcNow.AddSeconds($Seconds)
    do {
        foreach ($key in $roles.Keys) {
            $path = $roles[$key].log
            $text = if (Test-Path -LiteralPath $path -PathType Leaf) { Get-Content -Raw -LiteralPath $path } else { '' }
            if ($text -match 'BH_TEST_FIRST_LIGHT_COOP [^\r\n]*result=failure[^\r\n]*|Fatal error:|Unhandled Exception:|Ensure condition failed:|Assertion failed:|NetworkFailure:|TravelFailure:|BH_OPERATION_RESULT_CONTINUE_BLOCKED|BH_POST_OPERATION_FREE_ROAM_CHECKPOINT_FAILED|Checkpoint save failed') {
                throw "Failure in $path $($Matches[0])"
            }
            if ($processes[$key].HasExited) { throw "Unexpected exit for $key. See $path" }
            if ($key -eq $Role -and $text -match $Marker) { return }
        }
        Start-Sleep -Milliseconds 500
    } while ([DateTime]::UtcNow -lt $deadline)
    throw "Timed out waiting for $Marker in $($roles[$Role].log)"
}

try {
    Start-BHCoopRole $serverRole
    Wait-BHCoopMarker $serverRole 'BH_WAR_GAME_STATE_READY' 120
    if ($Topology -eq 'Dedicated') {
        Start-BHCoopRole A
        Wait-BHCoopMarker A 'BH_WAR_SNAPSHOT_APPLIED' 120
    }
    Start-BHCoopRole B
    Wait-BHCoopMarker B 'BH_WAR_SNAPSHOT_APPLIED' 120
    foreach ($role in 'A','B') {
        Wait-BHCoopMarker $role "BH_TEST_FIRST_LIGHT_COOP role=$role result=success\b" 270
    }
    $server = Get-Content -Raw -LiteralPath $roles[$serverRole].log
    if ($server -match 'BH_TEST_FIRST_LIGHT_PLAYABLE_ROUTE|BH_WAR_OPERATION_COMMITTED|BH_OPERATION_RESULT_CONTINUE_BLOCKED') {
        throw 'Expected the unmodified four-objective First Light route.'
    }
    if ([regex]::Matches($server, 'BH_SHARED_KEYCARD_COLLECTED id=RedKeycard players=2\b').Count -ne 1) {
        throw 'Expected one shared pickup with two recipients.'
    }
    $events = [regex]::Matches($server, 'BH_SHARED_OBJECTIVE_COMPLETED objective=(\w+) players=2 initiator=\S+ result=success')
    $order = ($events | ForEach-Object { $_.Groups[1].Value }) -join ','
    if ($order -cne 'FindRedKeycard,UnlockSecurityDoor,EliminateGuard,ReachExtraction') {
        throw "Unexpected two-player objective sequence $order"
    }
    $outcomes = [regex]::Matches($server, 'Mission victory applied to war sector (\w+) on turn (\d+) ')
    if ($outcomes.Count -ne 1 -or $outcomes[0].Groups[1].Value -ne 'KoronaCrossroads' -or
        $outcomes[0].Groups[2].Value -ne '1' -or
        [regex]::Matches($server, 'BH_OPERATION_RESULT_CHECKPOINT_SAVED').Count -ne 1) {
        throw 'One extraction must advance one turn and write one result checkpoint.'
    }
    $summary['sector'] = $outcomes[0].Groups[1].Value
    $returns = [regex]::Matches($server, 'BH_FIRST_LIGHT_RETURN player=(\S+) location=')
    $atHome = @($returns | ForEach-Object { $_.Groups[1].Value } | Sort-Object -Unique)
    if ($returns.Count -ne 2 -or $atHome.Count -ne 2 -or
        $server -match 'BH_FIRST_LIGHT_RETURN_BLOCKED|BH_PLAYER_CASUALTY state=incapacitated' -or
        $server.Substring($outcomes[0].Index) -match 'BH_ARMORED_THREAT_FIRE') {
        throw 'Expected both survivors to reach staging and remain safe in command.'
    }
    $summary['returnedPlayers'] = $atHome
    if ([regex]::Matches($server, 'BH_OPERATION_RESULT_CHECKPOINT_CONFIRMED').Count -ne 2) {
        throw 'Both players must acknowledge the report once on the server.'
    }
    $reportHash = $null
    foreach ($role in 'A','B') {
        $client = Get-Content -Raw -LiteralPath $roles[$role].log
        $mode = if ($role -eq $serverRole) { 'listen authority=1' } else { 'client authority=0' }
        if ($client -notmatch "BH_TEST_FIRST_LIGHT_COOP role=$role phase=network mode=$mode local=1 loopback=1 peers=1\b") {
            throw "Unexpected network role for $role in $Topology"
        }
        if ($client -notmatch "BH_TEST_FIRST_LIGHT_COOP role=$role phase=recovery losses=3 recovered=4\.5 events=1 ledger=1 report=1\b") {
            throw "The ledger, event and report must agree on 4.5 supply for $role"
        }
        $reportLine = [regex]::Match($client, "BH_TEST_FIRST_LIGHT_COOP role=$role phase=debrief turn=1 hash=([0-9A-F]{8}) completed=4\b")
        if (!$reportLine.Success -or ($reportHash -and $reportLine.Groups[1].Value -cne $reportHash)) {
            throw "The report for $role is missing or differs between players."
        }
        $reportHash = $reportLine.Groups[1].Value
        $continueKey = if ($role -eq 'A') { 'Enter' } else { 'M' }
        if ($client -notmatch "BH_TEST_FIRST_LIGHT_COOP role=$role phase=command turn=1 key=$continueKey\b") {
            throw "Missing command acknowledgement on turn one for $role"
        }
        if ($client -match 'BH_TEST_FIRST_LIGHT_PLAYABLE_ROUTE|BH_WAR_OPERATION_COMMITTED|BH_TEST_FIRST_LIGHT_COOP .*result=failure|No owning connection.*ServerStopAllActions') {
            throw "Invalid co-op evidence for $role"
        }
        foreach ($stage in 'ready','crossing','fire','reload','pad','staging','debrief','scroll','command','safe') {
            if ($client -notmatch "BH_TEST_FIRST_LIGHT_COOP role=$role phase=$stage\b") { throw "Missing $stage for $role" }
        }
        foreach ($completed in 0..3) {
            if ($client -notmatch "role=$role phase=objective_layout completed=$completed [^\r\n]*contained=1") {
                throw "Objective $completed overflowed or was missing on $role"
            }
        }
        if ($client -notmatch "role=$role phase=prompt_layout [^\r\n]*below=1") {
            throw "Prompt overlapped the aiming point on $role"
        }
        if ($role -eq 'B' -and ($client -notmatch 'role=B phase=scroll [^\r\n]*exercised=1' -or
            !(Get-Item -LiteralPath (Join-Path $roles[$role].profile 'DebriefEnd.png')).Length)) {
            throw 'The enlarged report must be readable by scrolling through the full text.'
        }
        $interaction = if ($role -eq 'A') { 'Keycard' } else { 'Door' }
        foreach ($image in 'Start',$interaction,'Combat','Extraction','Debrief','Command') {
            $file = Get-Item -LiteralPath (Join-Path $roles[$role].profile "$image.png")
            if (!$file.Length) { throw "Empty view $file" }
        }
    }
    $summary['debriefHash'] = $reportHash
    $summary.result = 'Passed'
} catch {
    $summary.failure = $_.Exception.Message
    throw
} finally {
    # Retain logs, test saves and screenshots. Close only processes created by this run.
    foreach ($key in 'B','A','Host') {
        if (!$processes.ContainsKey($key)) { continue }
        $process = $processes[$key]
        try {
            if (!$process.HasExited) { $process.Kill() }
            if (!$process.WaitForExit(15000)) { throw "$key did not exit" }
            $roles[$key].stopped = $true
        } catch {
            $summary.cleanupErrors += $_.Exception.Message
            $summary.result = 'Failed'
        } finally { $process.Dispose() }
    }
    $report = Join-Path $logs "$run.json"
    $summary | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath $report -Encoding UTF8
    Write-Host "First Light co-op $Topology $($summary.result). See $report"
    if ($summary.cleanupErrors.Count) { throw ($summary.cleanupErrors -join ', ') }
}
