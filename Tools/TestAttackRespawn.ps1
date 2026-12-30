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
$logs = Get-BHLogRoot -ProjectRoot $root
$id = "Attack_" + [Guid]::NewGuid().ToString("N")
$userDir = Join-Path $root "Saved\TestUsers\$id"
$prefix = Join-Path $logs $id
$log = "$prefix.log"

# Use a fresh user directory and slot suffix even if a previous run crashed.
$arguments = @(
    $project.FullName, "/Game/BrokenHorizon/Maps/L_FirstLight_Graybox",
    "-game", "-NullRHI", "-NoSound", "-NoSplash", "-unattended", "-NoP4",
    "-NoSteam", "-NoLiveCoding", "-DisablePython", "-stdout", "-FullStdOutLogOutput",
    "-BHTestCommitPriorityOperation", "-BHTestOperationType=Attack",
    "-BHTestForceAttackTarget", "-BHTestBeginCommittedOperation",
    "-BHTestSaveSlotSuffix=$id", "-UserDir=$userDir", "-abslog=$log",
    "-ExecCmds=BH.TestAttackRespawn", "-seconds=30"
)
Write-Host "Running Attack A recovery check. Log is $log"
$run = Start-BHProcessWithTimeout -FilePath $editor -Arguments $arguments -TimeoutMinutes 3 -StdOutPath "$prefix.stdout.log" -StdErrPath "$prefix.stderr.log"
Write-Host ('"{0}" {1}' -f $editor, $run.ArgumentLine)
if ($run.TimedOut) { throw "Attack A test timed out. See $log" }
if ($run.ExitCode -ne 0) { throw "Unreal exited with code $($run.ExitCode). See $prefix.stderr.log and $log" }

# A normal exit from the engine time limit alone does not prove recovery.
$events = @(Select-String -LiteralPath $log -Pattern 'BH_TEST_ATTACK_RESPAWN |BH_OPERATION_RAPID_REDEPLOYMENT ')
$events | ForEach-Object { Write-Host $_.Line }
$results = @($events | Where-Object { $_.Line -match 'BH_TEST_ATTACK_RESPAWN result=' })
if ($results.Count -ne 1 -or $results[0].Line -notmatch 'BH_TEST_ATTACK_RESPAWN result=success\b') {
    throw "Expected one successful respawn result. Check the Editor build and $log"
}
if (-not (Select-String -LiteralPath $log -SimpleMatch 'BH_OPERATION_AUTHORED_SITE family=Attack variation=A_Baseline' -Quiet)) {
    throw "The authored Attack A site was not confirmed. See $log"
}
# The character can also recover in place if it cannot find a safe insertion.
$phases = ($events | ForEach-Object { $_.Line }) -join " "
if ($phases -notmatch 'phase=dead\b.*BH_OPERATION_RAPID_REDEPLOYMENT result=success\b.*phase=recovery\b') {
    throw "No successful redeployment between death and recovery. See $log"
}
Write-Host "Attack A respawn passed." -ForegroundColor Green
