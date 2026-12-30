param(
    [Parameter(Mandatory = $true, ParameterSetName = 'NewOrder')]
    [ValidatePattern('^Defense_[a-fA-F0-9]{32}$')]
    [string]$FromDepotDefense,
    [Parameter(Mandatory = $true, ParameterSetName = 'Combat')]
    [ValidatePattern('^Defense_[a-fA-F0-9]{32}$')]
    [string]$FromRefit,
    [Parameter(Mandatory = $true, ParameterSetName = 'Report')]
    [ValidatePattern('^Defense_[a-fA-F0-9]{32}$')]
    [string]$FromVictory,
    [Parameter(Mandatory = $true, ParameterSetName = 'Transmit')]
    [ValidatePattern('^Defense_[a-fA-F0-9]{32}$')]
    [string]$FromRadio,
    [Parameter(Mandatory = $true, ParameterSetName = 'Epilogue')]
    [ValidatePattern('^Defense_[a-fA-F0-9]{32}$')]
    [string]$FromEpilogue,
    [Parameter(Mandatory = $true, ParameterSetName = 'Home')]
    [ValidatePattern('^Defense_[a-fA-F0-9]{32}$')]
    [string]$FromHome,
    [Parameter(ParameterSetName = 'NewOrder')]
    [Parameter(ParameterSetName = 'Combat')]
    [Parameter(ParameterSetName = 'Transmit')]
    [switch]$ThroughRecovery,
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

function Get-BHPassState {
    param([string[]]$Events, [string]$Stage, [string]$Log)

    $row = @($Events -match "BH_TEST_NORTH_PASS phase=$Stage ")
    if ($row.Count -ne 1 -or $row[0] -notmatch "phase=$Stage (operation=(\S+) .*?turn=(\d+) .*?merit=(\d+) .*?support=(\d+).*)$") {
        throw "Missing $Stage record in $Log"
    }
    $fields = $Matches[1].Trim()
    $order = $Matches[2]
    $turn = [int]$Matches[3]
    $merit = [int]$Matches[4]
    $count = [int]$Matches[5]
    $waves = 0
    if ($Stage -in 'deploy','paid','refit','resume') {
        $used = [int]($Stage -in 'refit','resume')
        $cases = 1 - $used
        if ($fields -notmatch "sector=NorthPass type=1 route=A source=\S+ .*wave=1 hostiles=[3-6] support=2 used=$used crates=$cases .*success=1 stock=1 site=1 saved=1 budget=1 waves=([23]) per_wave=[23]") {
            throw "Missing paid order, roster, supplies or ground check at $Stage in $Log"
        }
        $waves = [int]$Matches[1]
    }
    elseif ($Stage -in 'radio','radio_restored','recovered') {
        if ($fields -notmatch 'living=0 .*progress=8\.00 ready=1 ') { throw "Radio unavailable at $Stage in $Log" }
    }
    elseif ($Stage -eq 'sixth') {
        if ($fields -notmatch 'completed=6 successful=6 .*success=1 resolved=0 ') { throw "Expected a sixth win in $Log" }
    }
    elseif ($Stage -in 'victory','cold_victory') {
        if ($fields -notmatch 'completed=7 successful=7 .*success=1 resolved=1 ') { throw "Victory missing at $Stage in $Log" }
    }
    else {
        $map = [int]($Stage -eq 'epilogue')
        if ($fields -notmatch "completed=7 successful=7 .*acknowledged=1 map=$map committed=0") {
            throw "Wrong post-campaign state at $Stage in $Log"
        }
        $fields = $fields -replace ' map=[01] ', ' '
    }
    $inventory = @($Events | ForEach-Object {
        if ($_ -match "phase=inventory stage=$Stage (health=.*keycard=1)\s*$") { $Matches[1] }
    })
    $roster = @($Events | ForEach-Object {
        if ($_ -match "phase=survivor stage=$Stage (actor=.*)$") { $Matches[1].Trim() }
    } | Sort-Object)
    # A casualty on the active radio checkpoint may still have an incapacitated record.
    if ($inventory.Count -ne 1 -or $roster.Count -lt $count -or $roster.Count -gt 2 -or
        ($Stage -notin 'radio','radio_restored','recovered' -and $roster.Count -ne $count)) {
        throw "Incomplete loadout at $Stage in $Log"
    }
    $kit = $inventory[0] + ' ' + ($roster -join ' ')
    return [pscustomobject]@{
        Order = $order; Turn = $turn; Merit = $merit; Waves = $waves
        Kit = $kit; Signature = $fields + ' ' + $kit
    }
}

function Get-BHShelterSectors {
    param([string[]]$Events, [string]$Stage, [string]$Log)
    $rows = @($Events | ForEach-Object {
        if ($_ -match "phase=sector stage=$Stage (sector=\S+ owner=\d+ supply=\d+\.\d+)\s*$") { $Matches[1] }
    } | Sort-Object -Unique)
    if ($rows.Count -ne 6) { throw "Incomplete sector balances at $Stage in $Log" }
    return ($rows -join ' ')
}

function Invoke-BHPassPhase {
    param([string]$Source, [ValidateSet('Enter','Fight','Recover','Transmit','Report','Epilogue','Home')][string]$Phase)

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
        "-abslog=$log", '-ExecCmds=BH.TestNorthPass'
    )
    $loads = 1
    switch ($Phase) {
        'Enter' {
            $arguments += '-seconds=130'
            $frames = @('Sixth','Orders','Selected','Deploy','Paid','Station','Refit')
            $detail = 'north_pass_refit'
            $loads = 2
        }
        'Fight' {
            $arguments += @('-BHNorthPassResume','-seconds=240')
            $frames = @('Resume','Approach','Smoke','Flank','Hold','Radio')
            $detail = 'north_pass_radio_ready'
        }
        'Recover' {
            $arguments += @('-BHNorthPassRecovery','-seconds=120')
            $frames = @('RadioRestored','Death','Recovered')
            $detail = 'north_pass_recovered'
        }
        'Transmit' {
            $arguments += @('-BHNorthPassTransmit','-seconds=120')
            $frames = @('RadioRestored','Transmit','Victory')
            $detail = 'north_pass_victory'
        }
        'Report' {
            $arguments += @('-BHNorthPassReport','-seconds=100')
            $frames = @('ColdVictory','Epilogue')
            $detail = 'north_pass_acknowledged'
        }
        'Epilogue' {
            $arguments += @('-BHNorthPassEpilogue','-seconds=100')
            $frames = @('FreeRoam','ReturnMap','Blocked','SaveRefused','Home')
            $detail = 'north_pass_home'
        }
        'Home' {
            $arguments += @('-BHNorthPassHome','-seconds=100')
            $frames = @('ColdHome','HomeMap','Walk')
            $detail = 'north_pass_home_restored'
        }
    }
    Write-Host "Testing North Pass $Phase from $Source. Log is $log"
    $run = Start-BHProcessWithTimeout -FilePath $editor -Arguments $arguments -TimeoutMinutes 5 -StdOutPath "$prefix.stdout.log" -StdErrPath "$prefix.stderr.log"
    Write-Host ('"{0}" {1}' -f $editor, $run.ArgumentLine)
    if ($run.TimedOut) { throw "Timed out during $Phase. See $log" }
    $events = @(Select-String -LiteralPath $log -Pattern 'BH_TEST_NORTH_PASS |BH_PASS_SITE |BH_SHELTER_RETURN |BH_SMOKE_THROWN |BH_SMOKE_GRENADE_EXPLODED |BH_PASS_RESUPPLY |BH_PASS_RADIO_READY |BH_PASS_TRANSMITTED |BH_CAMPAIGN_EPILOGUE_ENTERED |BH_WAR_EVENT .*type=CampaignVictory |BH_WAR_OPERATION_COMMITTED |BH_CHECKPOINT_LOAD_FINISHED |BH_OPERATION_(RAPID_INSERTION|RAPID_REDEPLOYMENT|RECOVERY_CHECKPOINT|SUPPLY_COMMITTED|OBJECTIVE_SECURED|RESULT_CHECKPOINT_SAVED|CASUALTIES_APPLIED|FORCE_SHORTFALL|UNIT_SPAWN_EXHAUSTED)|Mission victory applied to war sector |: Error:|Fatal error:|Ensure condition failed:|M_BH_.*missing usage flag InstancedStaticMeshes' |
        ForEach-Object { $_.Line })
    $events -notmatch 'phase=(sample|search|aim|guard|ally) ' | ForEach-Object { Write-Host $_ }
    $result = @($events -match 'BH_TEST_NORTH_PASS result=')
    if ($run.ExitCode -ne 0 -or ($events -match ': Error:|Fatal error:|Ensure condition failed:|BH_OPERATION_(FORCE_SHORTFALL|UNIT_SPAWN_EXHAUSTED)|missing usage flag InstancedStaticMeshes') -or
        $result.Count -ne 1 -or $result[0] -notmatch "result=success detail=$detail\b" -or
        @($events -match 'BH_CHECKPOINT_LOAD_FINISHED ').Count -ne $loads -or
        @($events -match 'BH_CHECKPOINT_LOAD_FINISHED .*result=0 ').Count -ne $loads -or
        ($Phase -ne 'Home' -and !($events -match 'BH_PASS_SITE '))) {
        throw "Unreal exit $($run.ExitCode). Expected $loads successful loads and one $detail in $log"
    }
    foreach ($marker in 'BH_WAR_OPERATION_COMMITTED ', 'BH_OPERATION_SUPPLY_COMMITTED ', 'BH_OPERATION_RAPID_INSERTION result=success', 'BH_PASS_RESUPPLY ') {
        if (@($events -match $marker).Count -ne [int]($Phase -eq 'Enter')) { throw "Unexpected count for $marker in $log" }
    }
    foreach ($marker in 'BH_PASS_TRANSMITTED ', 'Mission victory applied to war sector NorthPass ', 'BH_OPERATION_RESULT_CHECKPOINT_SAVED',
        'BH_OPERATION_CASUALTIES_APPLIED ', 'BH_WAR_EVENT .*type=CampaignVictory ') {
        if (@($events -match $marker).Count -ne [int]($Phase -eq 'Transmit')) { throw "Unexpected count for $marker in $log" }
    }
    foreach ($marker in 'BH_OPERATION_RAPID_REDEPLOYMENT ', 'BH_OPERATION_RECOVERY_CHECKPOINT ', 'phase=dead ') {
        if (@($events -match $marker).Count -ne [int]($Phase -eq 'Recover')) {
            throw "Unexpected count for $marker in $log"
        }
    }
    if (@($events -match 'BH_PASS_RADIO_READY ').Count -ne [int]($Phase -in 'Fight','Recover','Transmit')) {
        throw "Incorrect radio availability in $log"
    }
    if ($Phase -in 'Transmit','Report','Epilogue') {
        $views = if ($Phase -eq 'Report') { 2 } else { 1 }
        if (@($events -match 'phase=facing .*smoke=0 success=1').Count -ne $views) {
            throw "The restored player does not face the desk with the saved inventory in $log"
        }
    }
    # Only the epilogue probe intentionally blocks the floor, refuses a
    # checkpoint write for one key press and then repeats the trip normally.
    foreach ($resultType in 'blocked','failed','success') {
        if (@($events -match "BH_SHELTER_RETURN result=$resultType\b").Count -ne [int]($Phase -eq 'Epilogue')) {
            throw "Unexpected shelter travel at $Phase in $log"
        }
    }
    $last = $null
    $sectors = $null
    switch ($Phase) {
        'Enter' {
            $sixth = Get-BHPassState $events sixth $log
            $first = Get-BHPassState $events deploy $log
            $paid = Get-BHPassState $events paid $log
            $last = Get-BHPassState $events refit $log
            if (!($events -match 'phase=orders sector=SouthBridge type=2 ') -or
                !($events -match 'phase=selected sector=NorthPass type=1 source=\S+ cost=10\.00 ') -or
                !($events -match 'BH_OPERATION_SUPPLY_COMMITTED source=\S+ target=NorthPass cost=10\.0 ') -or
                !($events -match 'BH_OPERATION_RAPID_INSERTION result=success distance_m=36\.0 ') -or
                !($events -match 'BH_PASS_RESUPPLY .*serviced=[12] rounds=[1-9]\d* saved=1') -or
                $first.Order -eq $sixth.Order -or $first.Merit -ne $sixth.Merit -or $first.Kit -cne $sixth.Kit -or
                $first.Signature -cne $paid.Signature -or $last.Order -cne $paid.Order) {
                throw "The selected order, loadout, squad or supply transaction changed in $log"
            }
        }
        'Fight' {
            $first = Get-BHPassState $events resume $log
            $last = Get-BHPassState $events radio $log
            foreach ($marker in 'BH_SMOKE_THROWN remaining=0', 'BH_SMOKE_GRENADE_EXPLODED ', 'phase=smoke before=1 after=0 obscured=1 ', 'phase=rally .*smoke=1 ') {
                if (@($events -match $marker).Count -ne 1) { throw "Smoke use or sight check missing in $log" }
            }
            if (!($events -match 'phase=inventory stage=radio .* smoke=0 ')) { throw "Smoke count changed in $log" }
            $sequence = 'phase=wave wave=1 living=[3-6] '
            for ($i = 2; $i -le $first.Waves; $i++) {
                $frames += "Wave$i"
                $sequence += ".*phase=waiting wave=$($i - 1) living=0 .*phase=wave wave=$i living=[23] "
            }
            $sequence += ".*phase=hold wave=$($first.Waves) .*BH_OPERATION_OBJECTIVE_SECURED sector=NorthPass .*BH_PASS_RADIO_READY restored=0 "
            if ($last.Order -cne $first.Order -or $last.Merit -ne $first.Merit -or ($events -join ' ') -notmatch $sequence -or
                !($events -match 'phase=nav left=1 right=1') -or !($events -match 'phase=screen .*grounded=1') -or
                !($events -match 'phase=cover_check left=1 right=1') -or
                 !($events -match 'phase=flank lane=right grounded=1 ') -or
                !($events -match 'phase=kill actor=\S+ .*marker=1')) { throw "Missing approach, combat or checkpoint hold in $log" }
        }
        'Recover' {
            $first = Get-BHPassState $events radio_restored $log
            $last = Get-BHPassState $events recovered $log
            # Only player health resets. The armor field anchors this change
            # to the player's inventory so a surviving ally cannot be healed.
            $restored = $first.Signature -replace ' health=[0-9.]+ armor=', ' health=100.00 armor='
            $sequence = 'BH_PASS_RADIO_READY restored=1 .*phase=radio_restored .*phase=dead .*controls=0 depleted=[01] overlay=1' +
                '.*BH_OPERATION_RAPID_REDEPLOYMENT result=success distance_m=36\.0 ' +
                '.*BH_OPERATION_RECOVERY_CHECKPOINT sector=NorthPass saved=1' +
                '.*phase=reinsertion stage=recovered distance_m=36\.0 grounded=1 controls=1 saved=1 health=100\.00 overlay=0'
            if ($restored -cne $last.Signature -or ($events -join ' ') -notmatch $sequence) {
                throw "The recovered position, squad, equipment or paid order did not persist in $log"
            }
        }
        'Transmit' {
            $first = Get-BHPassState $events radio_restored $log
            $last = Get-BHPassState $events victory $log
            if ($ThroughRecovery -or ($events -match 'phase=reinsertion stage=radio_restored ')) {
                $frames += 'ReturnLane'
                $sequence = 'phase=reinsertion stage=radio_restored distance_m=36\.0 grounded=1 controls=1 saved=1 health=100\.00 overlay=0' +
                    '.*phase=radio_walk grounded=1 screen=1 .*phase=transmit actor='
                if (($events -join ' ') -notmatch $sequence -or ($events -match 'BH_SMOKE_THROWN ')) {
                    throw "The recovered operator did not return on foot from the saved insertion in $log"
                }
            }
            if ($first.Order -cne $last.Order -or $last.Merit -le $first.Merit -or
                ($events -join ' ') -notmatch 'BH_PASS_RADIO_READY restored=1 .*phase=transmit actor=.*BH_PASS_TRANSMITTED ') {
                throw "Restored radio or victory report did not match the order in $log"
            }
        }
        'Report' {
            $first = Get-BHPassState $events cold_victory $log
            $last = Get-BHPassState $events epilogue $log
            foreach ($key in 'F6','F7') {
                if (@($events -match "phase=terminal_key key=$key .*committed=0 unchanged=1").Count -ne 1) {
                    throw "The post-campaign map accepted a change from $key in $log"
                }
            }
            if ($first.Order -cne $last.Order -or $first.Merit -ne $last.Merit -or $first.Kit -cne $last.Kit -or
                !($events -match 'BH_CAMPAIGN_EPILOGUE_ENTERED strategic_map=1')) {
                throw "The final roster or command map changed during acknowledgement in $log"
            }
        }
        'Epilogue' {
            $first = Get-BHPassState $events free_roam $log
            $last = Get-BHPassState $events home $log
            $sectors = Get-BHShelterSectors $events home $log
            $sequence = 'BH_CAMPAIGN_EPILOGUE_ENTERED strategic_map=0 .*phase=free_roam ' +
                '.*BH_SHELTER_RETURN result=blocked .*phase=return_blocked map=1 same_location=1 same_save=1 ' +
                '.*BH_SHELTER_RETURN result=failed .*phase=return_failed map=1 same_location=1 same_save=1 overlap=1 ' +
                '.*BH_SHELTER_RETURN result=success .*saved=1 .*phase=shelter stage=home grounded=1 saved=1 controls=1 '
            if ($first.Signature -cne $last.Signature -or $sectors -cne (Get-BHShelterSectors $events free_roam $log) -or
                ($events -join ' ') -notmatch $sequence) {
                throw "Shelter return, rollback or retry changed the campaign, squad or kit in $log"
            }
        }
        'Home' {
            $first = Get-BHPassState $events cold_home $log
            $sectors = Get-BHShelterSectors $events cold_home $log
            if (($events -join ' ') -notmatch 'BH_CAMPAIGN_EPILOGUE_ENTERED strategic_map=0 .*phase=shelter stage=cold_home grounded=1 saved=1 controls=1 .*phase=return_ignored map=1 same_location=1 same_save=1') {
                throw "The shelter did not restore or allowed a second return in $log"
            }
        }
    }
    if ($Phase -in 'Epilogue','Home') {
        $stage = if ($Phase -eq 'Epilogue') { 'home' } else { 'cold_home' }
        $members = @($events -match "phase=survivor stage=$stage ").Count
        if (@($events -match "phase=shelter_scene stage=$stage members=$members sky=1 floor=1 post=1").Count -ne 1) {
            throw "Shelter presentation or survivor count did not match at $stage in $log"
        }
        if ($Phase -eq 'Home' -and !($events -match 'phase=walk grounded=1 same_save=1 distance_cm=1\d\d\.\d')) {
            throw "The player could not walk from the restored checkpoint in $log"
        }
    }
    foreach ($frame in $frames) {
        $file = Get-Item -LiteralPath (Join-Path $dir "$frame.png")
        if ($file.Length -eq 0) { throw "Empty frame at $($file.FullName)" }
    }
    Write-Host "Screenshots are in $dir"
    return [pscustomobject]@{ Id = $id; First = $first; Last = $last; Log = $log; Sectors = $sectors }
}

$stages = 'Enter','Fight','Transmit','Report','Epilogue','Home'
$start = switch ($PSCmdlet.ParameterSetName) {
    'NewOrder' { 0 }
    'Combat' { 1 }
    'Transmit' { 2 }
    'Report' { 3 }
    'Epilogue' { 4 }
    'Home' { 5 }
}
$source = @($FromDepotDefense, $FromRefit, $FromRadio, $FromVictory, $FromEpilogue, $FromHome)[$start]
if ($ThroughRecovery) {
    # This option is available only before transmission. The same source
    # profile now enters Recover before Transmit.
    $stages = 'Enter','Fight','Recover','Transmit','Report','Epilogue','Home'
}
$previous = $null
for ($i = $start; $i -lt $stages.Count; $i++) {
    $current = Invoke-BHPassPhase $source $stages[$i]
    if ($previous -and ($current.First.Signature -cne $previous.Last.Signature -or
        ($previous.Sectors -and $previous.Sectors -cne $current.Sectors))) {
        throw "The primary checkpoint changed at $($stages[$i]). Compare $($previous.Log) and $($current.Log)"
    }
    $source = $current.Id
    $previous = $current
}
Write-Host "North Pass verified through return to staging and reload. All six sectors friendly, $($current.First.Merit) merit." -ForegroundColor Green
