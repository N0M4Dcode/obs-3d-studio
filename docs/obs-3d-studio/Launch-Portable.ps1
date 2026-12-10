$ErrorActionPreference = 'Stop'
$repo = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$root = Join-Path $repo 'portable-baseline'
$exe = Join-Path $root 'bin\64bit\obs64.exe'
if (-not (Test-Path $exe)) { throw 'Build and stage the baseline first.' }
if (-not (Test-Path "$root\portable_mode.txt")) { throw 'Portable marker missing; refusing launch.' }
# An explicit portable flag plus marker and working directory prevent normal profile use.
Start-Process -FilePath $exe -WorkingDirectory (Split-Path $exe) -ArgumentList '--portable','--safe-mode','--disable-updater' -WindowStyle Normal
