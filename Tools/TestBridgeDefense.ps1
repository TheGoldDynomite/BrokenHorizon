param(
    [Parameter(Mandatory = $true, ParameterSetName = 'NewOrder')]
    [ValidatePattern('^Defense_[A-Fa-f0-9]{32}$')]
    [string]$FromBridge,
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

# All phases run against copies in distinct, isolated game profiles.
& (Join-Path $PSScriptRoot 'BH.PreparedDefense.ps1') -Site SouthBridge @PSBoundParameters
