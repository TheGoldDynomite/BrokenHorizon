param(
    [string]$ProjectRoot,
    [string]$EngineRoot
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
    "-ExecCmds=BH.TestAttackDeployment", "-seconds=90"
)
Write-Host "Testing First Light deployment through game input. Log is $log"
$run = Start-BHProcessWithTimeout -FilePath $editor -Arguments $arguments -TimeoutMinutes 3 -StdOutPath "$prefix.stdout.log" -StdErrPath "$prefix.stderr.log"
Write-Host ('"{0}" {1}' -f $editor, $run.ArgumentLine)
if ($run.TimedOut) { throw "Deployment timed out. See $log" }

$events = @(Select-String -LiteralPath $log -Pattern 'BH_TEST_ATTACK_DEPLOYMENT |BH_WAR_OPERATION_COMMITTED |BH_OPERATION_SUPPLY_COMMITTED |BH_OPERATION_AUTHORED_SITE |BH_OPERATION_AUTHORED_GARRISON_TRACKED |BH_OPERATION_CHECKPOINT ')
$events | ForEach-Object { Write-Host $_.Line }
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
foreach ($name in 'Deployment.png', 'Combat.png', 'Access.png') {
    $capture = Get-Item -LiteralPath (Join-Path $userDir $name)
    if ($capture.Length -eq 0) { throw "Empty screenshot at $($capture.FullName)" }
    Write-Host "Review $($capture.FullName)"
}
Write-Host "Attack A deployment passed." -ForegroundColor Green
