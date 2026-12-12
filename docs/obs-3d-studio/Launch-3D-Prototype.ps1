$ErrorActionPreference = 'Stop'
$repo = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$root = Join-Path $repo 'portable-3d'
$exe = Join-Path $root 'bin\64bit\obs64.exe'
if (-not (Test-Path $exe)) { throw 'Build and stage the 3D prototype first; see environment-prototype.md.' }
if (-not (Test-Path "$root\portable_mode.txt")) { throw 'Portable marker missing; refusing launch.' }
Start-Process -FilePath $exe -WorkingDirectory (Split-Path $exe) -ArgumentList '--portable','--safe-mode','--disable-updater' -WindowStyle Normal
