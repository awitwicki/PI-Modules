<#
.SYNOPSIS
Builds one module (Windows, x64): fetches and builds PCL once, builds the
core, tests and module and runs ctest.

.EXAMPLE
.\build.ps1 -Module Repatch
.\build.ps1 -Module Repatch -NoModule     # core and tests only, no PCL
#>
param(
    [Parameter(Mandatory = $true)] [string] $Module,
    [string] $PclPath,
    [switch] $NoModule,
    [switch] $DebugBuild,
    [switch] $Clean
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'scripts\config.ps1')
$cfg = Get-PiModule $Module
$dir = $cfg.MODULE_DIR
$config = if ($DebugBuild) { 'Debug' } else { 'Release' }
$cmakeArgs = @("-DCMAKE_BUILD_TYPE=$config")

if (-not $NoModule) {
    if (-not $PclPath) { $PclPath = $env:PCLDIR }
    if (-not $PclPath) {
        $PclPath = Join-Path $repoRoot 'PCL'
        & (Join-Path $repoRoot 'scripts\fetch_pcl.ps1') -Dir $PclPath
    }
    $PclPath = (Resolve-Path $PclPath).Path
    & (Join-Path $repoRoot 'scripts\build_pcl.ps1') -PclDir $PclPath
    $cmakeArgs += @("-DBUILD_MODULE=ON", "-DPCL_DIR=$PclPath")
} else {
    $cmakeArgs += "-DBUILD_MODULE=OFF"
}

$buildDir = Join-Path $dir 'build'
if ($Clean -and (Test-Path $buildDir)) { Remove-Item $buildDir -Recurse -Force }
cmake -S $dir -B $buildDir -G "Visual Studio 17 2022" -A x64 @cmakeArgs
if ($LASTEXITCODE -ne 0) { throw "cmake configure failed" }
cmake --build $buildDir --config $config --parallel
if ($LASTEXITCODE -ne 0) { throw "build failed" }
ctest --test-dir $buildDir --output-on-failure --build-config $config
if ($LASTEXITCODE -ne 0) { throw "tests failed" }

if (-not $NoModule) {
    $out = Join-Path $dir "bin\windows\x64\$($cfg.MODULE_NAME)-pxm.dll"
    if (-not (Test-Path $out)) { throw "module not found at $out" }
    Write-Host "[OK] module: $out"
    Write-Host "Next: scripts\sign.ps1 -Module $($cfg.MODULE_NAME) -XsskFile <key outside the repo>"
}
