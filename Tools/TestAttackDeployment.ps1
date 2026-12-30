param(
    [string]$ProjectRoot,
    [string]$EngineRoot,
    [switch]$ThroughCombat,
    [switch]$ThroughAssault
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
    "-DisablePython", "-stdout", "-FullStdOutLogOutput",
    "-BHTestSaveSlotSuffix=$id", "-UserDir=$userDir", "-abslog=$log",
    "-ExecCmds=BH.TestAttackDeployment"
)
$captures = @("Deployment.png", "Combat.png", "Access.png")
if ($ThroughCombat -or $ThroughAssault) {
    $arguments += "-BHAttackBreach"
    $captures += @("Locked.png", "Door.png", "Engagement.png")
    if ($ThroughAssault) {
        $arguments += @("-BHCompoundAssault", "-seconds=150")
        $captures += "Assault.png"
    }
    else {
        $arguments += "-seconds=115"
    }
}
else {
    $arguments += "-seconds=90"
}
Write-Host "Testing First Light deployment through game input. Log is $log"
$run = Start-BHProcessWithTimeout -FilePath $editor -Arguments $arguments -TimeoutMinutes 3 -StdOutPath "$prefix.stdout.log" -StdErrPath "$prefix.stderr.log"
Write-Host ('"{0}" {1}' -f $editor, $run.ArgumentLine)
if ($run.TimedOut) { throw "Deployment timed out. See $log" }

$events = @(Select-String -LiteralPath $log -Pattern 'BH_TEST_ATTACK_DEPLOYMENT |BH_WAR_OPERATION_COMMITTED |BH_OPERATION_SUPPLY_COMMITTED |BH_OPERATION_AUTHORED_SITE |BH_OPERATION_AUTHORED_GARRISON_TRACKED |BH_OPERATION_CHECKPOINT |BH_OPERATION_HOSTILE_CASUALTY ')
# Keep per-second position samples in the Unreal log for diagnosing stalls.
$events | Where-Object { $_.Line -notmatch 'phase=squad actor=\S+ event=sample\b' } |
    ForEach-Object { Write-Host $_.Line }
if ($run.ExitCode -ne 0) { throw "Unreal exited with code $($run.ExitCode). See $prefix.stderr.log and $log" }
$results = @($events | Where-Object { $_.Line -match 'BH_TEST_ATTACK_DEPLOYMENT result=' })
if ($results.Count -ne 1 -or $results[0].Line -notmatch 'BH_TEST_ATTACK_DEPLOYMENT result=success\b') {
    throw "Expected one successful deployment result. Check the Editor build and $log"
}
$commits = @($events | Where-Object { $_.Line -match 'BH_WAR_OPERATION_COMMITTED ' })
if ($commits.Count -ne 1 -or $commits[0].Line -notmatch 'sector=KoronaCrossroads type=1\b') {
    throw "Expected a single Attack commitment at Korona Crossroads. See $log"
}
$charges = @($events | Where-Object { $_.Line -match 'BH_OPERATION_SUPPLY_COMMITTED ' })
if ($charges.Count -ne 1 -or $charges[0].Line -notmatch 'source=WesternFOB target=KoronaCrossroads cost=10\.0\b.*remaining=70\.0\b') {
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
    $checkpoints = @($events | Where-Object { $_.Line -match 'BH_OPERATION_CHECKPOINT sector=KoronaCrossroads wave=1\b' })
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
    if ($results[0].Line -notmatch 'detail=korona_attack_a_assault\b' -or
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
foreach ($name in $captures) {
    $capture = Get-Item -LiteralPath (Join-Path $userDir $name)
    if ($capture.Length -eq 0) { throw "Empty screenshot at $($capture.FullName)" }
    Write-Host "Review $($capture.FullName)"
}
if ($ThroughAssault) {
    Write-Host "Attack A compound assault passed." -ForegroundColor Green
}
else {
    Write-Host "Attack A deployment passed." -ForegroundColor Green
}
