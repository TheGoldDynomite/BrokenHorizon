param([Parameter(Mandatory = $true)][string]$ManifestRoot)

# Keep explicit -EngineRoot handling in callers, including their packaged-only paths.
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path -Parent $PSScriptRoot
. (Join-Path $projectRoot 'Tools\BH.Common.ps1')
if (Test-BHEngineRoot -Candidate $ManifestRoot) {
    return $ManifestRoot
}
Resolve-BHEngineRoot -ProjectRoot $projectRoot -UProject (Get-BHUProject -ProjectRoot $projectRoot)
