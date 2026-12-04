# Fetches the PCL commit pinned in repo.cfg into .\PCL (ignored by git).
param([string] $Dir)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'config.ps1')
$cfg = @{}
Read-Cfg (Join-Path $repoRoot 'repo.cfg') $cfg
if (-not $Dir) { $Dir = Join-Path $repoRoot 'PCL' }
if (Test-Path (Join-Path $Dir 'include\pcl')) { Write-Host "[pcl] already present at $Dir"; return }
git init -q $Dir
git -C $Dir config core.autocrlf false
git -C $Dir remote add origin $cfg.PCL_REPO
git -C $Dir fetch -q --depth 1 origin $cfg.PCL_SHA
if ($LASTEXITCODE -ne 0) { throw "fetch_pcl.ps1: git fetch failed" }
git -C $Dir checkout -q FETCH_HEAD
Write-Host "[pcl] ready; read its license: $Dir\LICENSE"
