param(
    [string]$ProjectRoot,
    [string]$EngineRoot,
    [switch]$ThroughCombat,
    [switch]$ThroughAssault,
    [switch]$ThroughDebrief,
    [switch]$ThroughContinuation
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"
. (Join-Path $PSScriptRoot "BH.Common.ps1")

$root = Resolve-BHProjectRoot -ProjectRoot $ProjectRoot -StartPath $PSScriptRoot
$project = Get-BHUProject -ProjectRoot $root
$engine = Resolve-BHEngineRoot -EngineRoot $EngineRoot -ProjectRoot $root -UProject $project
$editor = Join-Path $engine "Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$id = "Deployment_" + [Guid]::NewGuid().ToString("N")
$userDir = Join-Path $root "Saved\TestUsers\$id"
$prefix = Join-Path (Get-BHLogRoot -ProjectRoot $root) $id
$log = "$prefix.log"

# Exercise the default map selection with a fresh profile. No fixture commits
# an operation, forces a route, or changes the player before the input check.
$arguments = @(
    $project.FullName, "/Game/BrokenHorizon/Maps/L_FirstLight_Graybox",
    "-game", "-RenderOffscreen", "-windowed", "-ResX=1280", "-ResY=720",
    "-NoSound", "-NoSplash", "-unattended", "-NoP4", "-NoSteam", "-NoLiveCoding",
    # Each isolated user directory starts with a cold asset registry.
    "-ARDiscoverThreads=1", "-ARGatherThreads=1",
    "-DisablePython", "-stdout", "-FullStdOutLogOutput",
    "-BHTestSaveSlotSuffix=$id", "-UserDir=$userDir", "-abslog=$log",
    "-ExecCmds=BH.TestAttackDeployment"
)
$captures = @("Deployment.png", "Combat.png", "Keycard.png", "Access.png")
$promptStages = @('keycard')
$timeoutMinutes = 3
if ($ThroughContinuation) { $ThroughDebrief = $true }
if ($ThroughDebrief) { $ThroughAssault = $true }
if ($ThroughCombat -or $ThroughAssault) {
    $arguments += "-BHAttackBreach"
    $promptStages += @('locked','open')
    $captures += @("Locked.png", "Door.png", "Engagement.png")
    if ($ThroughAssault) {
        $arguments += "-BHCompoundAssault"
        $captures += "Assault.png"
        if ($ThroughDebrief) {
            $arguments += "-BHCompoundDebrief"
            $captures += @("Securing.png", "Return.png", "Debrief.png", "Restored.png")
            $timeoutMinutes = 5
            if ($ThroughContinuation) {
                $arguments += @("-BHCampaignContinuation", "-seconds=310")
                $captures += @("Command.png", "Next.png", "Resumed.png")
                $timeoutMinutes = 6
            }
            else { $arguments += "-seconds=260" }
        }
        else {
            $arguments += "-seconds=150"
        }
    }
    else {
        $arguments += "-seconds=115"
    }
}
else {
    $arguments += "-seconds=90"
}
Write-Host "Testing First Light deployment through game input. Log is $log"
$run = Start-BHProcessWithTimeout -FilePath $editor -Arguments $arguments -TimeoutMinutes $timeoutMinutes -StdOutPath "$prefix.stdout.log" -StdErrPath "$prefix.stderr.log"
Write-Host ('"{0}" {1}' -f $editor, $run.ArgumentLine)
if ($run.TimedOut) { throw "Deployment timed out. See $log" }

$events = @(Select-String -LiteralPath $log -Pattern 'BH_TEST_ATTACK_DEPLOYMENT |BH_WAR_OPERATION_COMMITTED |BH_OPERATION_SUPPLY_COMMITTED |BH_OPERATION_AUTHORED_SITE |BH_OPERATION_AUTHORED_GARRISON_TRACKED |BH_OPERATION_CHECKPOINT |BH_OPERATION_HOSTILE_CASUALTY |BH_OPERATION_OBJECTIVE_SECURED |BH_OPERATION_RETURN_(STARTED|COMPLETE) |BH_OPERATION_RESULT_CHECKPOINT_SAVED|Mission victory applied to war sector |BH_CHECKPOINT_LOAD_FINISHED ')
# Keep per-second position samples in the Unreal log for diagnosing stalls.
$events | Where-Object { $_.Line -notmatch 'phase=squad actor=\S+ event=sample\b' } |
    ForEach-Object { Write-Host $_.Line }
if ($run.ExitCode -ne 0) { throw "Unreal exited with code $($run.ExitCode). See $prefix.stderr.log and $log" }
$results = @($events | Where-Object { $_.Line -match 'BH_TEST_ATTACK_DEPLOYMENT result=' })
if ($results.Count -ne 1 -or $results[0].Line -notmatch 'BH_TEST_ATTACK_DEPLOYMENT result=success\b') {
    throw "Expected one successful deployment result. Check the Editor build and $log"
}
foreach ($stage in $promptStages) {
    if (@($events | Where-Object { $_.Line -match "BH_TEST_ATTACK_DEPLOYMENT phase=prompt stage=$stage visible=1 match=1 " }).Count -ne 1) {
        throw "Missing or duplicate $stage interaction prompt evidence in $log"
    }
}
$commits = @($events | Where-Object { $_.Line -match 'BH_WAR_OPERATION_COMMITTED ' })
$orders = if ($ThroughContinuation) { 2 } else { 1 }
if ($commits.Count -ne $orders -or $commits[0].Line -notmatch 'sector=KoronaCrossroads type=1\b') {
    throw "Expected $orders order(s) starting with the Korona Crossroads attack. See $log"
}
$charges = @($events | Where-Object { $_.Line -match 'BH_OPERATION_SUPPLY_COMMITTED ' })
if ($charges.Count -ne $orders -or $charges[0].Line -notmatch 'source=WesternFOB target=KoronaCrossroads cost=10\.0\b.*remaining=70\.0\b') {
    throw "Expected one 10-supply charge from the starting Western FOB stock of 80. See $log"
}
foreach ($pattern in @(
    'BH_OPERATION_AUTHORED_SITE family=Attack variation=A_Baseline\b',
    'BH_OPERATION_AUTHORED_GARRISON_TRACKED members=[1-9]\d*\b',
    'BH_OPERATION_CHECKPOINT sector=KoronaCrossroads wave=1\b.*hostiles=[1-9]\d*\b'
)) {
    if (-not ($events | Where-Object { $_.Line -match $pattern })) {
        throw "Missing Attack A evidence for $pattern in $log"
    }
}
if (Select-String -LiteralPath $log -Pattern ': Error:|Fatal error:|Ensure condition failed:' -Quiet) {
    throw "Unreal logged an error during deployment. See $log"
}
if ($ThroughCombat -or $ThroughAssault) {
    # An old Editor build can still pass the shorter deployment probe.
    $phases = ($events | ForEach-Object { $_.Line }) -join " "
    if ($phases -notmatch 'phase=access\b.*phase=locked\b.*phase=door\b.*phase=crossing\b.*phase=engagement\b.*down=1\b.*result=success\b') {
        throw "Missing ordered keycard, door, crossing or combat evidence. See $log"
    }
    $checkpoints = @($events | Where-Object {
        $_.Line -match 'BH_OPERATION_CHECKPOINT sector=KoronaCrossroads wave=1\b' -and
        (!$ThroughContinuation -or $_.LineNumber -lt $commits[1].LineNumber)
    })
    $shot = $events | Where-Object { $_.Line -match 'phase=firing\b' } | Select-Object -First 1
    if (!$shot -or $shot.Line -notmatch '\brifle=(?!None\b)(\S+)') {
        throw "Missing the local rifle name for the garrison engagement. See $log"
    }
    $rifle = [regex]::Escape($Matches[1])
    $loss = $events | Where-Object {
        $_.LineNumber -gt $shot.LineNumber -and
        $_.Line -match "BH_OPERATION_HOSTILE_CASUALTY target=KoronaCrossroads\b.*casualties=[1-9]\d*\b.*causer=$rifle(\s|$)"
    } | Select-Object -First 1
    if (!$loss -or $checkpoints[-1].LineNumber -le $loss.LineNumber -or
        $checkpoints[0].Line -notmatch 'hostiles=(\d+)\b') {
        throw "Missing a saved wave-one checkpoint after the player's rifle kill. See $log"
    }
    $startingCount = [int]$Matches[1]
    if ($checkpoints[-1].Line -notmatch 'hostiles=(\d+)\b' -or [int]$Matches[1] -ge $startingCount) {
        throw "Expected fewer defenders in the checkpoint after combat. See $log"
    }
}
if ($ThroughAssault) {
    # Each original follower has to pass the open door and reach the far
    # side on foot. Two samples of the same soldier cannot satisfy this.
    $detail = if ($ThroughContinuation) { 'campaign_continuation' } elseif ($ThroughDebrief) { 'attack_a_debrief' } else { 'attack_a_assault' }
    if ($results[0].Line -notmatch "detail=korona_$detail\b" -or
        $phases -notmatch 'phase=assault\b.*inside=2 cleared=1 wave=2 living=[1-9]\d*\b') {
        throw "Missing the completed squad assault in wave two. See $log"
    }
    $inside = @($events | ForEach-Object {
        if ($_.Line -match 'phase=squad actor=(\S+) event=inside\b.*alive=1 grounded=1 crossed=1 inside=1\b') {
            $Matches[1]
        }
    } | Sort-Object -Unique)
    if ($inside.Count -ne 2) { throw "Expected two distinct squadmates inside the compound. See $log" }
    foreach ($soldier in $inside) {
        $actor = [regex]::Escape($soldier)
        if ($phases -notmatch "phase=door\b.*phase=squad_crossing actor=$actor .*open=1 .*occupied=0 valid=1\b.*phase=squad actor=$actor event=inside\b") {
            throw "Missing passage through the open security door for $soldier. See $log"
        }
    }
    if ($phases -notmatch 'BH_OPERATION_CHECKPOINT sector=KoronaCrossroads wave=1 waiting=1 hostiles=0\b.*BH_OPERATION_CHECKPOINT sector=KoronaCrossroads wave=2 waiting=0 hostiles=[1-9]\d*\b') {
        throw "Expected the cleared first wave and live second wave to be saved in order. See $log"
    }
}
if ($ThroughDebrief) {
    $victories = @($events | Where-Object { $_.Line -match 'Mission victory applied to war sector ' })
    if ($victories.Count -ne 1 -or $victories[0].Line -notmatch 'sector KoronaCrossroads ') {
        throw "Expected exactly one Korona Crossroads victory. See $log"
    }
    if (@($events | Where-Object { $_.Line -match 'BH_OPERATION_RESULT_CHECKPOINT_SAVED' }).Count -ne 1) {
        throw "Expected one terminal save across the original and restored debrief. See $log"
    }
    # Check each milestone in order, including the saved return and terminal checkpoints.
    $after = 0
    $milestones = @(
        'phase=assault\b',
        'BH_OPERATION_CHECKPOINT sector=KoronaCrossroads wave=2 waiting=1 hostiles=0\b',
        'phase=wave3 wave=3 living=[1-9]\d*\b',
        'phase=securing wave=3 living=0\b',
        'BH_OPERATION_OBJECTIVE_SECURED sector=KoronaCrossroads duration=8\.0\b',
        'BH_OPERATION_RETURN_STARTED sector=KoronaCrossroads support=2\b',
        'BH_OPERATION_CHECKPOINT sector=KoronaCrossroads wave=3 waiting=0 hostiles=0 support=2 returning=1\b',
        'BH_OPERATION_RETURN_COMPLETE sector=KoronaCrossroads players=1 support=2\b',
        'Mission victory applied to war sector KoronaCrossroads ',
        'BH_OPERATION_RESULT_CHECKPOINT_SAVED',
        'phase=debrief .*success=1 mission=1 war=1 save=1 support=2 friendly_losses=0 .*living=0 wave=3\b',
        'phase=reload_debrief\b',
        'BH_CHECKPOINT_LOAD_FINISHED .*result=0\b',
        'phase=restored .*success=1 same_game=1 new_world=1 mission=1 message=1 widget=1 war=1 .*directors=0\b'
    )
    if ($ThroughContinuation) {
        if (@($events | Where-Object { $_.Line -match 'BH_CHECKPOINT_LOAD_FINISHED ' }).Count -ne 2) {
            throw "Expected exactly two completed checkpoint loads. See $log"
        }
        if ($commits[1].Line -notmatch 'BH_WAR_OPERATION_COMMITTED id=(\S+) .*sector=(\S+) type=(\d+) staging=(\S+)') {
            throw "Missing next order details. See $log"
        }
        $nextID = [regex]::Escape($Matches[1])
        $target = [regex]::Escape($Matches[2])
        $type = $Matches[3]
        $source = [regex]::Escape($Matches[4])
        if ($commits[0].Line -match "id=$nextID\b" -or $nextID -eq 'None') {
            throw "Next order needs a distinct identity. See $log"
        }
        $milestones += @(
            "phase=command sector=$target type=$type source=$source .*support=2 field=0\b",
            'BH_OPERATION_AUTHORED_SITE family=Defense variation=A_Counterattack\b',
            "BH_WAR_OPERATION_COMMITTED id=$nextID\b",
            "BH_OPERATION_SUPPLY_COMMITTED source=$source target=$target\b",
            "phase=next operation=$nextID sector=$target type=$type source=$source .*support=2 field=0 .*directors=1 success=1 .*hostiles=2 wave=1 waves=3 grounded=1 .*compound=1\b",
            "phase=reload_next operation=$nextID\b",
            'BH_CHECKPOINT_LOAD_FINISHED .*result=0\b',
            "phase=resumed operation=$nextID sector=$target type=$type source=$source .*support=2 field=0 .*directors=1 success=1 .*hostiles=2 wave=1 waves=3 grounded=1 .*compound=1\b",
            'result=success detail=korona_campaign_continuation\b'
        )
    }
    else { $milestones += 'result=success detail=korona_attack_a_debrief\b' }
    foreach ($pattern in $milestones) {
        $event = $events | Where-Object { $_.LineNumber -gt $after -and $_.Line -match $pattern } | Select-Object -First 1
        if (!$event) { throw "Missing or out of order after line $after [$pattern]. See $log" }
        $after = $event.LineNumber
    }
}
foreach ($name in $captures) {
    $capture = Get-Item -LiteralPath (Join-Path $userDir $name)
    if ($capture.Length -eq 0) { throw "Empty screenshot at $($capture.FullName)" }
    Write-Host "Review $($capture.FullName)"
}
if ($ThroughContinuation) {
    # Launch another process with just the active save. No prior game instance,
    # secondary slot or local profile can supply missing state.
    $coldID = "Deployment_" + [Guid]::NewGuid().ToString("N")
    $coldDir = Join-Path $root "Saved\TestUsers\$coldID"
    $coldSlots = Join-Path $coldDir "Saved\SaveGames"
    $coldLog = "$prefix.Cold.log"
    New-Item -ItemType Directory -Path $coldSlots | Out-Null
    Copy-Item -LiteralPath (Join-Path $userDir "Saved\SaveGames\BrokenHorizon_Checkpoint_$id.sav") -Destination (Join-Path $coldSlots "BrokenHorizon_Checkpoint_$coldID.sav")
    $coldArguments = @($arguments | ForEach-Object {
        if ($_ -like '-UserDir=*') { "-UserDir=$coldDir" }
        elseif ($_ -like '-BHTestSaveSlotSuffix=*') { "-BHTestSaveSlotSuffix=$coldID" }
        elseif ($_ -like '-abslog=*') { "-abslog=$coldLog" }
        elseif ($_ -like '-seconds=*') { '-seconds=85' }
        else { $_ }
    })
    $coldArguments += '-BHCampaignColdResume'
    Write-Host "Verifying the same operation after a restart. Log is $coldLog"
    $coldRun = Start-BHProcessWithTimeout -FilePath $editor -Arguments $coldArguments -TimeoutMinutes 2 -StdOutPath "$prefix.Cold.stdout.log" -StdErrPath "$prefix.Cold.stderr.log"
    Write-Host ('"{0}" {1}' -f $editor, $coldRun.ArgumentLine)
    if ($coldRun.TimedOut -or $coldRun.ExitCode -ne 0) { throw "Cold load failed. See $coldLog" }
    $coldEvents = @(Select-String -LiteralPath $coldLog -Pattern 'BH_TEST_ATTACK_DEPLOYMENT |BH_CHECKPOINT_LOAD_FINISHED ')
    $coldEvents | ForEach-Object { Write-Host $_.Line }
    $coldPhases = ($coldEvents | ForEach-Object { $_.Line }) -join ' '
    $resumedOrder = @($events | ForEach-Object {
        if ($_.Line -match 'phase=resumed (operation=.*? directors=1 success=1)\b') { $Matches[1] }
    })
    if ($coldPhases -notmatch "phase=cold_start operation=$nextID\b.*BH_CHECKPOINT_LOAD_FINISHED .*result=0\b.*result=success detail=korona_cold_resume\b" -or
        $resumedOrder.Count -ne 1 -or !$coldPhases.Contains("phase=cold " + $resumedOrder[0]) -or
        (Select-String -LiteralPath $coldLog -Pattern 'BH_OPERATION_SUPPLY_COMMITTED |BH_WAR_OPERATION_COMMITTED |Mission victory applied to war sector |: Error:|Fatal error:|Ensure condition failed:' -Quiet)) {
        throw "Expected the original defense order without a new purchase or victory. See $coldLog"
    }
    $before = @($events | ForEach-Object {
        if ($_.Line -match 'phase=(inventory|carry) stage=resumed (.*)$') { $Matches[2] }
    })
    $afterRestart = @($coldEvents | ForEach-Object {
        if ($_.Line -match 'phase=(inventory|carry) stage=cold (.*)$') { $Matches[2] }
    })
    if ($before.Count -ne 3 -or $afterRestart.Count -ne 3 -or (Compare-Object $before $afterRestart)) {
        throw "Player or squad changed after restart. Compare $log and $coldLog"
    }
    $coldCapture = Get-Item -LiteralPath (Join-Path $coldDir 'Cold.png')
    if ($coldCapture.Length -eq 0) { throw "Empty screenshot at $($coldCapture.FullName)" }
    Write-Host "Review $($coldCapture.FullName)"
    Write-Host "Campaign continued through both reloads and a fresh game process." -ForegroundColor Green
}
elseif ($ThroughDebrief) {
    Write-Host "Attack A secured, squad returned and debrief saved." -ForegroundColor Green
}
elseif ($ThroughAssault) {
    Write-Host "Attack A compound assault passed." -ForegroundColor Green
}
else {
    Write-Host "Attack A deployment passed." -ForegroundColor Green
}
