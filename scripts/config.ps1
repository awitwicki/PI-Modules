# Dot-sourced by the other scripts. $repoRoot, Read-Cfg and Get-Module:
# repo.cfg overridden by the module.cfg of one module.
$repoRoot = Split-Path -Parent $PSScriptRoot

function Read-Cfg([string] $Path, [hashtable] $Into) {
    Get-Content $Path | ForEach-Object {
        if ($_ -match '^([A-Z_]+)="([^"]*)"') { $Into[$Matches[1]] = $Matches[2] }
    }
}

# Get-PiModule <Name | directory>: a name means modules\<Name>.
function Get-PiModule([string] $Module) {
    if (-not $Module) { throw "module name expected, e.g. -Module Repatch" }
    $dir = $null
    if (Test-Path (Join-Path $Module 'module.cfg')) { $dir = (Resolve-Path $Module).Path }
    elseif (Test-Path (Join-Path $repoRoot "modules\$Module\module.cfg")) { $dir = Join-Path $repoRoot "modules\$Module" }
    else { throw "no such module: $Module" }
    $cfg = @{}
    Read-Cfg (Join-Path $repoRoot 'repo.cfg') $cfg
    Read-Cfg (Join-Path $dir 'module.cfg') $cfg
    $cfg['MODULE_DIR'] = $dir
    return $cfg
}
