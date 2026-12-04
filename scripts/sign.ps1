<#
.SYNOPSIS
Signs a module with your PixInsight developer key. Close PixInsight first.

.EXAMPLE
scripts\sign.ps1 -Module Repatch -XsskFile C:\keys\key.xssk
#>
param(
    [Parameter(Mandatory = $true)] [string] $Module,
    [string] $XsskFile = $env:XSSK_FILE,
    [string] $ModuleFile,
    [string] $PixInsight = "$env:ProgramFiles\PixInsight\bin\PixInsight.exe"
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'config.ps1')
$cfg = Get-PiModule $Module
if (-not $ModuleFile) { $ModuleFile = Join-Path $cfg.MODULE_DIR "bin\windows\x64\$($cfg.MODULE_NAME)-pxm.dll" }
if (-not $XsskFile -or -not (Test-Path $XsskFile)) { throw "signing key not found; pass -XsskFile <path>" }
if (-not (Test-Path $ModuleFile)) { throw "module not found: $ModuleFile" }
if (-not (Test-Path $PixInsight)) { throw "PixInsight not found: $PixInsight" }
$xsgn = [IO.Path]::ChangeExtension($ModuleFile, '.xsgn')
$started = Get-Date
$secure = Read-Host "Password for $(Split-Path -Leaf $XsskFile)" -AsSecureString
$plain = [Runtime.InteropServices.Marshal]::PtrToStringBSTR(
    [Runtime.InteropServices.Marshal]::SecureStringToBSTR($secure))
# PixInsight.exe is a GUI binary: wait explicitly and judge by the output file.
Start-Process -Wait -FilePath $PixInsight -ArgumentList @(
    "--sign-module-file=`"$ModuleFile`"", "--xssk-file=`"$XsskFile`"",
    "--xssk-password=`"$plain`"", "--no-splash")
$plain = $null
Start-Sleep -Seconds 2
if (-not (Test-Path $xsgn) -or (Get-Item $xsgn).LastWriteTime -lt $started) { throw "signing did not produce $xsgn" }
Write-Host "[OK] signature: $xsgn"
