[CmdletBinding(DefaultParameterSetName='Play')]
param(
    [string]$ProjectRoot,
    [string]$EngineRoot,
    [string]$PackageRoot,
    [switch]$MaxPlayerAHUDScale,
    [Parameter(ParameterSetName='Play')]
    [ValidateSet('Dedicated','Listen')][string]$Topology = 'Dedicated',
    [Parameter(ParameterSetName='Play')][switch]$Casualty,
    [Parameter(ParameterSetName='Play')][switch]$ContinueDefense,
    [Parameter(ParameterSetName='Play')][switch]$FinishDefense,
    [Parameter(Mandatory,ParameterSetName='Resume')]
    [ValidatePattern('^Coop_[0-9a-f]{32}$')][string]$ResumeFrom,
    [Parameter(ParameterSetName='Resume')]
    [ValidateSet('Pending','Acknowledged')][string]$Checkpoint = 'Pending'
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'BH.Common.ps1')

$root = Resolve-BHProjectRoot -ProjectRoot $ProjectRoot -StartPath $PSScriptRoot
$project = Get-BHUProject -ProjectRoot $root
$logs = Get-BHLogRoot -ProjectRoot $root
$resume = $PSCmdlet.ParameterSetName -eq 'Resume'
if ($resume) { $Topology = 'Listen' }
if ($FinishDefense) { $ContinueDefense = $true }
if ($ContinueDefense -and $Topology -ne 'Listen') { throw 'ContinueDefense needs -Topology Listen.' }

# Each rendered process verifies its profile against its own ProjectDir.
$clientRoot = $root
$editor = $null
$game = $null
if ($PackageRoot) {
    $archive = if ([IO.Path]::IsPathRooted($PackageRoot)) { $PackageRoot } else { Join-Path $root $PackageRoot }
    $clientRoot = (Resolve-Path -LiteralPath (Join-Path $archive 'BrokenHorizon')).ProviderPath
    $game = Join-Path $clientRoot 'Binaries\Win64\BrokenHorizon.exe'
    if (!(Test-Path -LiteralPath $game -PathType Leaf)) { throw "Missing Win64 Development executable $game" }
}
# Dedicated uses an Editor server even when both client executables are packaged.
if (!$game -or $Topology -eq 'Dedicated') {
    $engine = Resolve-BHEngineRoot -EngineRoot $EngineRoot -ProjectRoot $root -UProject $project
    $editor = Join-Path $engine 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
}
if ($resume) {
    $source = Get-Content -Raw -LiteralPath (Join-Path $logs "$ResumeFrom.json") | ConvertFrom-Json
    if ($source.run -cne $ResumeFrom -or $source.topology -ne 'Listen' -or $source.result -ne 'Passed' -or
        ($source.PSObject.Properties['scenario'] -and $source.scenario -notin 'Route','RescueRoute') -or
        !$source.PSObject.Properties['debriefHash'] -or !$source.PSObject.Properties['pendingReport'] -or
        $source.serverRole -ne 'A' -or !$source.roles.A.stopped -or !$source.roles.B.stopped) {
        throw 'Use a completed, passing listen run with an isolated host profile.'
    }
    $oldHost = "$($ResumeFrom)_A"
    $oldProfile = Join-Path $clientRoot "Saved\TestUsers\$oldHost"
    if ($source.roles.A.profile -ne $oldProfile) {
        throw 'Use the same Editor project or -PackageRoot that produced the listen checkpoint.'
    }
    $slot = if ($Checkpoint -eq 'Pending') { 'BeforeContinue.sav' }
            elseif ($source.PSObject.Properties['continueDefense'] -and $source.continueDefense) { 'BeforeDefense.sav' }
            else { "Saved\SaveGames\BrokenHorizon_Checkpoint_$oldHost.sav" }
    $path = Join-Path $oldProfile $slot
    if (!(Test-Path -LiteralPath $path -PathType Leaf)) {
        throw "Missing $slot for $ResumeFrom. Run -Topology Listen to capture both checkpoints."
    }
    $restoreFile = Get-Item -LiteralPath $path
    if (!$restoreFile.Length) { throw "Invalid checkpoint $slot" }
}
$prefix = if ($resume) { 'Recovery_' } else { 'Coop_' }
$run = $prefix + [Guid]::NewGuid().ToString('N')
$roles = [ordered]@{}
$processes = @{}
$serverRole = if ($Topology -eq 'Listen') { 'A' } else { 'Host' }
$summary = [ordered]@{
    run=$run; topology=$Topology; serverRole=$serverRole
    maxPlayerAHUDScale=[bool]$MaxPlayerAHUDScale
    continueDefense=[bool]$ContinueDefense; finishDefense=[bool]$FinishDefense
    scenario=$(if ($resume) { 'Recovery' } elseif ($Casualty) { 'RescueRoute' } else { 'Route' })
    runtime=$(if (!$game) { 'Editor' } elseif ($Topology -eq 'Listen') { 'Packaged' } else { 'EditorServerPackagedClients' })
    result='Failed'; roles=$roles; failure=''; cleanupErrors=@()
}

# Pick an unused local game port. Do not join, advertise or contact an external session.
$socket = [Net.Sockets.UdpClient]::new([Net.IPEndPoint]::new([Net.IPAddress]::Loopback, 0))
try { $port = $socket.Client.LocalEndPoint.Port } finally { $socket.Dispose() }
$summary['port'] = $port

function Start-BHCoopRole {
    param([string]$Role)
    $suffix = if (!$resume) { $Role } elseif ($Role -eq 'A') { 'Host' } else { 'Client' }
    $id = "$($run)_$suffix"
    $packaged = $game -and $Role -ne 'Host'
    $executable = if ($packaged) { $game } else { $editor }
    $profileRoot = if ($packaged) { $clientRoot } else { $root }
    $directory = Join-Path $profileRoot "Saved\TestUsers\$id"
    $log = Join-Path $logs "$id.log"
    New-Item -ItemType Directory -Path $directory | Out-Null
    if ($resume -and $Role -eq 'A') {
        $saves = Join-Path $directory 'Saved\SaveGames'
        New-Item -ItemType Directory -Path $saves | Out-Null
        Copy-Item -LiteralPath $restoreFile.FullName -Destination (Join-Path $saves "BrokenHorizon_Checkpoint_$id.sav")
    }
    $map = '/Game/BrokenHorizon/Maps/L_FirstLight_Graybox'
    $address = if ($Role -ne $serverRole) { "127.0.0.1:$port" }
               elseif ($Topology -eq 'Listen') { "$($map)?listen" }
               else { $map }
    $arguments = @()
    if (!$packaged) { $arguments += $project.FullName }
    $arguments += @(
        $address, "-abslog=$log", "-UserDir=$directory", "-BHTestSaveSlotSuffix=$id",
        '-unattended', '-NoSound', '-NoSplash', '-NoP4', '-NoSteam', '-NoLiveCoding', '-DisablePython',
        '-ARDiscoverThreads=1', '-ARGatherThreads=1', '-multihome=127.0.0.1', '-ForceLogFlush',
        '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False'
    )
    if ($Role -eq 'Host') {
        $arguments += @('-server', '-NullRHI', "-port=$port")
        if ($Casualty) {
            $arguments += @('-BHFirstLightRole=Host', '-ExecCmds=BH.TestFirstLightCasualty')
            if ($game) {
                $profiles = Join-Path $clientRoot 'Saved\TestUsers'
                $arguments += "-BHFirstLightClientProfiles=$profiles"
            }
        }
    } else {
        # The two game views share one GPU. These overrides apply only to these processes.
        if ($Role -eq $serverRole) { $arguments += @('-BHFirstLightListen', "-port=$port") }
        $overrides = '-ini:Engine:[SystemSettings]:r.Nanite.Streaming.StreamingPoolSize=128,[SystemSettings]:r.RayTracing=0'
        if ($Role -eq 'B') { $overrides += ',[/Script/Engine.UserInterfaceSettings]:ApplicationScale=1.5' }
        if ($Role -eq 'A' -and $MaxPlayerAHUDScale) { $arguments += '-BHTestHUDScale=1.5' }
        if ($ContinueDefense) { $arguments += '-BHContinueDefense' }
        if ($FinishDefense) { $arguments += '-BHFinishDefense' }
        $probe = if ($resume) { 'BH.TestFirstLightRecovery' }
                 elseif ($Casualty) { 'BH.TestFirstLightCasualty' }
                 else { 'BH.TestFirstLightCoop' }
        if ($resume -and $Checkpoint -eq 'Acknowledged') { $arguments += '-BHRecoveryAcknowledged' }
        $arguments += @('-game', '-RenderOffscreen', '-windowed', '-ForceRes', '-ResX=1280', '-ResY=720',
            $overrides, "-BHFirstLightRole=$Role", "-ExecCmds=$probe")
    }
    $line = ($arguments | ForEach-Object { ConvertTo-BHCommandLineArgument $_ }) -join ' '
    Write-Host ('"{0}" {1}' -f $executable, $line)
    $process = Start-Process -FilePath $executable -ArgumentList $line -WindowStyle Hidden -PassThru
    $processes[$Role] = $process
    $roles[$Role] = [ordered]@{
        log=$log; profile=$directory; executable=$executable
        processId=$process.Id; arguments=$arguments; stopped=$false
    }
}

function Wait-BHCoopMarker {
    param([string]$Role, [string]$Marker, [int]$Seconds)
    $deadline = [DateTime]::UtcNow.AddSeconds($Seconds)
    do {
        foreach ($key in $roles.Keys) {
            $path = $roles[$key].log
            $text = if (Test-Path -LiteralPath $path -PathType Leaf) { Get-Content -Raw -LiteralPath $path } else { '' }
            if ($text -match 'BH_TEST_FIRST_LIGHT_(?:COOP|RECOVERY|CASUALTY) [^\r\n]*result=failure[^\r\n]*|Fatal error:|Unhandled Exception:|Ensure condition failed:|Assertion failed:|NetworkFailure:|TravelFailure:|BH_OPERATION_RESULT_CONTINUE_BLOCKED|BH_POST_OPERATION_FREE_ROAM_CHECKPOINT_FAILED|Checkpoint save failed') {
                throw "Failure in $path $($Matches[0])"
            }
            if ($processes[$key].HasExited) { throw "Unexpected exit for $key. See $path" }
            if ($key -eq $Role -and $text -match $Marker) { return }
        }
        Start-Sleep -Milliseconds 500
    } while ([DateTime]::UtcNow -lt $deadline)
    throw "Timed out waiting for $Marker in $($roles[$Role].log)"
}

function Assert-BHCoopScene {
    param([string]$Log, [string]$Role, [string]$Stage)
    if ($Log -notmatch "role=$Role phase=scene stage=$Stage count=1 owner=\S+ local=1 hidden=0 visible=1 sky=1 post=1 rally=1 security=1\b") {
        throw "Missing local sky or route signs for $Role during $Stage."
    }
}

function Start-BHCoopPeers {
    Start-BHCoopRole $serverRole
    Wait-BHCoopMarker $serverRole 'BH_WAR_GAME_STATE_READY' 120
    if ($Topology -eq 'Dedicated') {
        # The server can bind before startup finishes. Wait until its game loop can service the first handshake.
        Wait-BHCoopMarker Host 'LogInit: Display: Engine is initialized\. Leaving FEngineLoop::Init' 120
        Start-BHCoopRole A
        Wait-BHCoopMarker A 'BH_WAR_SNAPSHOT_APPLIED' 120
    }
    Start-BHCoopRole B
    Wait-BHCoopMarker B 'BH_WAR_SNAPSHOT_APPLIED' 120
}

function Test-BHCoopRoute {
    Start-BHCoopPeers
    if ($Casualty) { Assert-BHCoopCasualty }
    if ($Topology -eq 'Listen') {
        # Keep the original serialized result alongside the later acknowledged slot.
        Wait-BHCoopMarker A 'BH_OPERATION_RESULT_CHECKPOINT_SAVED' 230
        $save = Join-Path $roles.A.profile "Saved\SaveGames\BrokenHorizon_Checkpoint_$($run)_A.sav"
        $pending = Join-Path $roles.A.profile 'BeforeContinue.sav'
        Copy-Item -LiteralPath $save -Destination $pending
        if ((Select-String -LiteralPath $roles.A.log -Pattern 'BH_OPERATION_RESULT_CHECKPOINT_CONFIRMED' -Quiet) -or
            !(Get-Item -LiteralPath $pending).Length) {
            throw 'The pending report was not captured before Continue.'
        }
        $summary['pendingReport'] = $pending
        if ($ContinueDefense) {
            Wait-BHCoopMarker A '(?s)BH_OPERATION_RESULT_CHECKPOINT_CONFIRMED.*BH_OPERATION_RESULT_CHECKPOINT_CONFIRMED' 60
            Copy-Item -LiteralPath $save -Destination (Join-Path $roles.A.profile 'BeforeDefense.sav')
            if (Select-String -LiteralPath $roles.A.log -Pattern 'BH_WAR_OPERATION_COMMITTED' -Quiet) {
                throw 'Deployment preceded the acknowledged save capture.'
            }
        }
    }
    $playSeconds = if ($FinishDefense) { 450 } else { 270 }
    foreach ($role in 'A','B') {
        Wait-BHCoopMarker $role "BH_TEST_FIRST_LIGHT_COOP role=$role result=success\b" $playSeconds
    }
    $server = Get-Content -Raw -LiteralPath $roles[$serverRole].log
    $completeServerLog = $server
    if ($ContinueDefense) {
        $boundary = $server.IndexOf('BH_TEST_FIRST_LIGHT_COOP role=A phase=defense_order ')
        if ($boundary -lt 0) { throw 'Missing end of the four-objective route.' }
        $server = $server.Substring(0, $boundary)
    }
    if ($server -match 'BH_TEST_FIRST_LIGHT_PLAYABLE_ROUTE|BH_WAR_OPERATION_COMMITTED|BH_OPERATION_RESULT_CONTINUE_BLOCKED|War turn \d+ complete\.') {
        throw 'Expected the four-objective First Light route without an automatic strategic turn.'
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
    # A field replacement also uses a shelter slot. Only count the two
    # returns from extraction when checking the survivors at Command.
    $route = $server
    if ($Casualty) {
        $respawn = [regex]::Match($server, 'BH_MULTIPLAYER_FIELD_RESPAWN\b')
        if (!$respawn.Success -or $respawn.Index -le $events[0].Index -or $respawn.Index -ge $events[1].Index) {
            throw 'Expected one field replacement between card pickup and the Security door.'
        }
        $route = $server.Substring($respawn.Index + $respawn.Length)
    }
    $returns = [regex]::Matches($route, 'BH_FIRST_LIGHT_RETURN player=(\S+) location=')
    $atHome = @($returns | ForEach-Object { $_.Groups[1].Value } | Sort-Object -Unique)
    if ($returns.Count -ne 2 -or $atHome.Count -ne 2 -or
        $server -match 'BH_FIRST_LIGHT_RETURN_BLOCKED' -or
        $route -match 'BH_PLAYER_CASUALTY state=incapacitated|BH_MULTIPLAYER_FIELD_RESPAWN\b' -or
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
        if ($Casualty) {
            $clock = [regex]::Match($client, "BH_TEST_FIRST_LIGHT_COOP role=$role phase=clock_held elapsed=([\d.]+) interval=([\d.]+) accumulator=0\.0+ turn=0\b")
            if (!$clock.Success -or [double]$clock.Groups[1].Value -le [double]$clock.Groups[2].Value) {
                throw "Expected turn zero and no clock drift past the old strategic interval for $role"
            }
            $summary["clockHeldSeconds$role"] = [double]$clock.Groups[1].Value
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
        if ($client -match 'BH_TEST_FIRST_LIGHT_PLAYABLE_ROUTE|BH_TEST_FIRST_LIGHT_COOP .*result=failure|No owning connection.*ServerStopAllActions' -or
            (!$ContinueDefense -and $client -match 'BH_WAR_OPERATION_COMMITTED')) {
            throw "Invalid co-op evidence for $role"
        }
        Assert-BHCoopScene $client $role 'start'
        Assert-BHCoopScene $client $role 'extraction'
        if ($client -notmatch "role=$role phase=pad_ready views=2\b") {
            throw "Player $role entered extraction before both rally views were captured."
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
        if ($client -notmatch "role=$role phase=combat_prompt visible=[01] close_door=0 transport=0 checkpoint=0\b") {
            throw "A routine interaction hint was not cleared during live fire on $role"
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
    if ($ContinueDefense) { Assert-BHCoopDefense $completeServerLog }
}

function Assert-BHCoopDefense {
    param([string]$ServerLog)
    $orders = [regex]::Matches($ServerLog, 'BH_WAR_OPERATION_COMMITTED id=(\S+) target_id=\S+ sector=KoronaCrossroads type=2 staging=(\S+)')
    # Loading a paid order can publish its original ID again. Only the supply ledger charges it.
    $debits = [regex]::Matches($ServerLog, 'BH_OPERATION_SUPPLY_COMMITTED source=(\S+) target=KoronaCrossroads cost=([\d.]+) tactical_cost=[\d.-]+ remaining=([\d.]+)')
    if (!$orders.Count -or $orders.Count -ne [regex]::Matches($ServerLog, 'BH_WAR_OPERATION_COMMITTED ').Count -or
        $debits.Count -ne 1 -or [regex]::Matches($ServerLog, 'BH_OPERATION_SUPPLY_COMMITTED ').Count -ne 1 -or
        [regex]::Matches($ServerLog, 'BH_DEPLOYMENT_CHECKPOINT_COMMITTED sector=KoronaCrossroads type=2').Count -ne 1 -or
        [regex]::Matches($ServerLog, 'BH_SQUAD_DEFENSE_RESTORED guests=1').Count -ne 1 -or
        $ServerLog -notmatch 'BH_CHECKPOINT_LOAD_FINISHED [^\r\n]*reason=applied\b') {
        throw 'Expected one paid defense, one applied host checkpoint and one restored teammate.'
    }
    $operation = $orders[0].Groups[1].Value
    $id = [regex]::Escape($operation)
    foreach ($event in $orders) {
        if ($event.Groups[1].Value -ne $operation -or $event.Groups[2].Value -ne $debits[0].Groups[1].Value) {
            throw 'Travel replaced the paid operation or changed its staging base.'
        }
    }
    if ($ServerLog -notmatch "BH_SQUAD_DEFENSE_SAVED order=$id guests=1\b" -or
        $ServerLog -notmatch "role=A phase=restart operation=$id\b") { throw 'Expected the original squad order at restart.' }

    $kits = [regex]::Matches($ServerLog, 'BH_SQUAD_DEFENSE_MEMBER stage=(deploy|restore) player=\S+ (hp=[\d.]+ ammo=\d+ reserve=\d+ dressings=\d+ medkits=\d+)')
    if ($kits.Count -ne 2 -or $kits[0].Groups[1].Value -ne 'deploy' -or $kits[1].Groups[1].Value -ne 'restore' -or
        $kits[0].Groups[2].Value -cne $kits[1].Groups[2].Value) { throw 'The authority did not restore the original guest kit.' }

    $completed = if ($FinishDefense) { 'first_light_return' } else { 'first_light_defense' }
    $members = @{}
    foreach ($role in 'A','B') {
        $log = Get-Content -Raw -LiteralPath $roles[$role].log
        $prefix = "BH_TEST_FIRST_LIGHT_COOP role=$role phase="
        $start = [regex]::Match($log, "$prefix" + 'defense_order player=(-?\d+) peer=(-?\d+) source=(\S+) before=([\d.]+) cost=([\d.]+) turn=1 (hp=[\d.]+ ammo=\d+ reserve=\d+ dressings=\d+ medkits=\d+)')
        if (!$start.Success -or $start.Groups[3].Value -ne $orders[0].Groups[2].Value) { throw "Missing squad order on $role" }
        $player = $start.Groups[1].Value
        $peer = $start.Groups[2].Value
        $source = [regex]::Escape($start.Groups[3].Value)
        $cost = [decimal]$start.Groups[5].Value
        $balance = [decimal]$start.Groups[4].Value - $cost
        $kit = [regex]::Escape($start.Groups[6].Value)
        if ([math]::Abs([double]$debits[0].Groups[2].Value - $cost) -gt 0.051 -or
            [math]::Abs([double]$debits[0].Groups[3].Value - $balance) -gt 0.051) {
            throw 'Deployment ledger and the staging supply balance disagree.'
        }
        $members[$role] = [ordered]@{ player=$player; peer=$peer; gear=$start.Groups[6].Value }
        foreach ($step in 'defense','defense_restored') {
            $sample = [regex]::Match($log, "$prefix$step operation=$id player=$player peer=$peer source=$source supply=([\d.]+) turn=1 wave=0 living=0 grounded=1 continuity=1 $kit\b")
            if (!$sample.Success -or $cost -le 0 -or [decimal]$sample.Groups[1].Value -ne $balance) {
                throw "Wrong placement, equipment or supply balance at $step on $role."
            }
        }
        if ($log -notmatch ($prefix + 'defense_walk distance_cm=[\d.]+ grounded=1 controls=1\b') -or
            $log -notmatch ($prefix + "defense_contact operation=$id wave=1 living=[1-9]\d*\b") -or
            $log -notmatch "role=$role result=success detail=$completed\b") {
            throw "Missing post-travel movement or first contact on $role"
        }
        foreach ($name in 'Defense','DefenseRestored','DefenseWalk','DefenseContact') {
            if (!(Get-Item -LiteralPath (Join-Path $roles[$role].profile "$name.png")).Length) { throw "Empty $name on $role" }
        }
    }
    if ($members.A.player -ne $members.B.peer -or $members.B.player -ne $members.A.peer -or
        $members.A.gear -ceq $members.B.gear) { throw 'Both original operators must retain distinct kits.' }
    $summary['defense'] = [ordered]@{ operation=$operation; cost=$cost; remaining=$balance; members=$members }
    if ($FinishDefense) { Assert-BHCoopReturn $ServerLog $operation }
}

function Assert-BHCoopReturn {
    param([string]$ServerLog, [string]$Operation)
    $id = [regex]::Escape($Operation)
    $start = $ServerLog.IndexOf("role=A phase=defense_contact operation=$Operation ")
    if ($start -lt 0) { throw 'Missing combat after the checkpoint.' }
    $fight = $ServerLog.Substring($start)
    foreach ($event in 'BH_OPERATION_DEFENSE_HOLD_CONFIRMED sector=KoronaCrossroads ',
        'BH_OPERATION_RETURN_STARTED sector=KoronaCrossroads ',
        'BH_OPERATION_RETURN_COMPLETE sector=KoronaCrossroads players=2 ',
        'BH_SHARED_OBJECTIVE_COMPLETED objective=EliminateGuard players=2 ',
        'BH_OPERATION_RESULT_CHECKPOINT_SAVED\b') {
        if ([regex]::Matches($fight, $event).Count -ne 1) { throw "Expected a single $event" }
    }
    if ([regex]::Matches($fight, 'BH_OPERATION_RESULT_CHECKPOINT_CONFIRMED\b').Count -ne 2 -or
        $fight.IndexOf('BH_OPERATION_RETURN_COMPLETE') -ge $fight.IndexOf('BH_OPERATION_RESULT_CHECKPOINT_SAVED')) {
        throw 'Expected one result after regrouping and two acknowledgements.'
    }

    $outcome = $null
    $shots = 0
    $hits = 0
    foreach ($role in 'A','B') {
        $log = Get-Content -LiteralPath $roles[$role].log -Raw
        $prefix = "BH_TEST_FIRST_LIGHT_COOP role=$role phase=defense_"
        foreach ($sample in 'wave wave=2 living=[1-9]\d*','wait wave=1 living=0','hold wave=\d+ progress=',
            'return players=2 staged=0','crossing [^\r\n]*grounded=1 open=1','regroup players=2 staged=1 report=0') {
            if ($log -notmatch ($prefix + $sample)) { throw "Missing $sample on $role" }
        }
        $combat = [regex]::Match($log, $prefix + 'return [^\r\n]*spent=(\d+) hits=(\d+) kills=\d+')
        if (!$combat.Success) { throw "Missing combat counts on $role" }
        $shots += [int]$combat.Groups[1].Value
        $hits += [int]$combat.Groups[2].Value
        $report = [regex]::Match($log, $prefix + "report operation=$id turn=(\d+) hash=([A-F0-9]{8}) completed=2 successful=2 merit=(\d+)")
        $orders = [regex]::Match($log, $prefix + 'orders turn=(\d+) sector=(\S+) type=(\d+) merit=(\d+)')
        if (!$report.Success -or !$orders.Success -or $report.Groups[1].Value -ne $orders.Groups[1].Value -or
            [int]$report.Groups[1].Value -lt 2 -or $report.Groups[3].Value -ne $orders.Groups[4].Value -or
            $orders.Groups[2].Value -eq 'None' -or [int]$orders.Groups[3].Value -lt 1) {
            throw "Expected a second victory and next priority on $role"
        }
        $result = [ordered]@{
            turn=[int]$report.Groups[1].Value; hash=$report.Groups[2].Value; merit=[int]$report.Groups[3].Value
            sector=$orders.Groups[2].Value; type=[int]$orders.Groups[3].Value
        }
        if ($outcome -and ($result | ConvertTo-Json -Compress) -cne ($outcome | ConvertTo-Json -Compress)) {
            throw 'The two defense reports or the next orders disagree.'
        }
        $outcome = $result
        foreach ($name in 'DefenseWave2','DefenseHold','DefenseReturn','DefenseRegroup','DefenseReport','DefenseOrders') {
            if (!(Get-Item -LiteralPath (Join-Path $roles[$role].profile "$name.png")).Length) { throw "Empty $name on $role" }
        }
    }
    if ($shots -le 0 -or $hits -le 0) { throw 'Players must shoot and hit the counterattack force.' }
    $outcome['shots'] = $shots
    $outcome['hits'] = $hits
    $summary['returnToStaging'] = $outcome
}

function Assert-BHCoopCasualty {
    $prefix = 'BH_TEST_FIRST_LIGHT_CASUALTY'
    foreach ($role in $roles.Keys) {
        Wait-BHCoopMarker $role "$prefix role=$role result=success detail=first_light_casualty\b" 190
    }
    $server = Get-Content -Raw -LiteralPath $roles[$serverRole].log
    $sequence = [regex]::Matches($server, 'BH_PLAYER_CASUALTY state=(\w+)|BH_MULTIPLAYER_FIELD_RESPAWN\b')
    $states = ($sequence | ForEach-Object { if ($_.Groups[1].Success) { $_.Groups[1].Value } else { 'respawn' } }) -join ','
    if ($states -cne 'incapacitated,stabilized,revived,respawn' -or
        $server -notmatch 'BH_PLAYER_CASUALTY state=revived reviver=\S+ health=35\.0\b' -or
        $server -notmatch 'BH_MULTIPLAYER_FIELD_RESPAWN sector=None anchor=FirstLightShelter saved=1\b') {
        throw "Expected one stabilization, revive at 35 HP and saved field respawn. Got $states"
    }
    foreach ($role in $roles.Keys) {
        $log = Get-Content -Raw -LiteralPath $roles[$role].log
        if ($log -notmatch "$prefix role=$role phase=respawn hp=100\.0 [^\r\n]*grounded=1\b" -or
            $log -notmatch "$prefix role=$role phase=recovered [^\r\n]*grounded=1 objective=UnlockSecurityDoor card=1 turn=0\b" -or
            $log -match 'BH_TEST_FIRST_LIGHT_PLAYABLE_ROUTE|BH_WAR_OPERATION_COMMITTED|BH_OPERATION_RESULT_CHECKPOINT_SAVED|Mission victory applied|No owning connection|Attempting to move a fully simulated skeletal mesh|: Error:') {
            throw "Invalid shelter recovery, mission change or runtime error for $role"
        }
    }
    $hits = [regex]::Matches($server, "$prefix role=$serverRole phase=hit index=(\d+)\b")
    if (($hits | ForEach-Object { $_.Groups[1].Value }) -join ',' -cne '1,2') {
        throw 'Only the server should apply two controlled hits in sequence.'
    }
    foreach ($role in 'A','B') {
        $log = Get-Content -Raw -LiteralPath $roles[$role].log
        $mode = if ($role -eq $serverRole) { 'listen authority=1' } else { 'client authority=0' }
        if ($log -notmatch "$prefix role=$role phase=network mode=$mode\b" -or
            $log -notmatch "$prefix role=$role phase=peer visible=1\b") {
            throw "Wrong network role or invisible teammate for $role"
        }
        $views = @('Start', 'Staged', 'Revived', 'PostRecovery')
        if ($role -eq 'B') {
            $views += @('Down','Stabilize','Revive','Standing')
            $aid = [regex]::Matches($log, "$prefix role=B phase=aid action=(\w+) held=[\d.]+ key=\S+ prompt=1\b")
            if ((($aid | ForEach-Object { $_.Groups[1].Value }) -join ',') -cne 'stabilize,revive' -or
                $log -notmatch "$prefix role=B phase=stabilized hp=1\.0 seconds=0\.0 dressings=2 medkits=2\b" -or
                $log -notmatch "$prefix role=B phase=revived hp=35\.0 dressings=2 medkits=1\b") {
                throw 'Expected visible prompts and one dressing and medkit spent by B via Interact.'
            }
        } else {
            $views += 'Keycard'
        }
        foreach ($image in $views) {
            $file = Get-Item -LiteralPath (Join-Path $roles[$role].profile "$image.png")
            if (!$file.Length) { throw "Empty view $file" }
        }
    }
    $summary['casualtyStates'] = $states
}

function Test-BHCoopRecovery {
    $summary['sourceRun'] = $ResumeFrom
    $summary['checkpoint'] = $Checkpoint
    $ack = [int]($Checkpoint -eq 'Acknowledged')
    $hash = if ($ack) { '00000000' } else { $source.debriefHash }
    $screen = if ($ack) { 'Roam' } else { 'Report' }
    $detail = if ($ack) { 'first_light_acknowledged' } else { 'first_light_restored' }
    $prefix = 'BH_TEST_FIRST_LIGHT_RECOVERY'
    if ($hash -cnotmatch '^[A-F0-9]{8}$') { throw "Unexpected report hash for $ResumeFrom" }

    # Wait for the host to apply the checkpoint in a new world before allowing a late join.
    Start-BHCoopRole A
    Wait-BHCoopMarker A "$prefix role=A phase=restored ack=$ack turn=1 merit=94\b" 150
    Start-BHCoopRole B
    Wait-BHCoopMarker B 'BH_WAR_SNAPSHOT_APPLIED' 120
    foreach ($role in 'A','B') {
        Wait-BHCoopMarker $role "$prefix role=$role result=success detail=$detail\b" 165
    }

    $server = Get-Content -Raw -LiteralPath $roles.A.log
    $ackCount = [regex]::Matches($server, 'BH_OPERATION_RESULT_CHECKPOINT_CONFIRMED').Count
    if ($server -notmatch "phase=restored ack=$ack turn=1 merit=94 [^\r\n]*card=1 hash=$hash\b" -or
        $ackCount -ne (2 * (1 - $ack))) {
        throw 'Host save, report or acknowledgement count changed across restart.'
    }
    foreach ($role in 'A','B') {
        $log = Get-Content -Raw -LiteralPath $roles[$role].log
        if ($log -match 'Mission victory applied|BH_OPERATION_RESULT_CHECKPOINT_SAVED|BH_WAR_OPERATION_COMMITTED|BH_SHARED_OBJECTIVE_COMPLETED|BH_TEST_FIRST_LIGHT_PLAYABLE_ROUTE|BH_CHECKPOINT_RECOVERY loading backup|No owning connection|: Error:') {
            throw "Unexpected progression, fallback or network error on $role"
        }
        $authority = [int]($role -eq 'A')
        $done = if ($ack) { 0 } else { 4 }
        $scene = "$prefix role=$role phase=world authority=$authority opening=\d+ active_opening=0 reserve=\d+ active_reserve=0 " +
            "unlocked=1 pickups=0 card=1 current=None completed=$done supply=54\.50 turn=1\b"
        if ($log -notmatch $scene) { throw "The captured compound changed for player $role." }
        $expected = if ($ack) { 'roam report=0 turn=1' } else { "report completed=4 turn=1 hash=$hash" }
        if ($log -notmatch "$prefix role=$role phase=$expected\b" -or
            $log -notmatch "$prefix role=$role phase=command turn=1 completed=1 successful=1 merit=94 recovered=4\.5\b") {
            throw "Player $role did not keep the expected report and single campaign result."
        }
        if ($log -notmatch "$prefix role=$role phase=field controls=1 grounded=1 distance_cm=([\d.]+) hud=1 turn=1 merit=94\b" -or
            [double]$Matches[1] -lt 35) {
            throw "Player $role could not return to the field and walk."
        }
        Assert-BHCoopScene $log $role 'field'
        foreach ($image in $screen,'Command','Field') {
            $file = Get-Item -LiteralPath (Join-Path $roles[$role].profile "$image.png")
            if (!$file.Length) { throw "Empty recovery view $file" }
        }
    }
    $summary['debriefHash'] = $hash
    $summary['acknowledgements'] = $ackCount
}

try {
    if ($resume) { Test-BHCoopRecovery }
    else { Test-BHCoopRoute }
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
