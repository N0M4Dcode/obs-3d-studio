$ErrorActionPreference = 'Stop'
$repo = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vs) { throw 'Visual Studio C++ tools were not found.' }
$cmake = Join-Path $vs 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
if (-not (Test-Path $cmake)) { throw 'Visual Studio CMake was not found.' }
Push-Location $repo
try {
    & git diff --quiet 33.0.3 -- . ':!docs/obs-3d-studio'
    if ($LASTEXITCODE) { throw 'Source differs from stable 33.0.3. Use Build-3D-Prototype.ps1 for feature builds; the baseline folder must stay unmodified.' }
    & git submodule update --init --recursive
    if ($LASTEXITCODE) { throw 'Submodule initialization failed.' }
    & $cmake --preset windows-x64
    if ($LASTEXITCODE) { throw 'Configuration failed.' }
    & $cmake --build --preset windows-x64 --parallel 4 -- /nodeReuse:false
    if ($LASTEXITCODE) { throw 'Compilation failed.' }
    & $cmake --install build_x64 --config RelWithDebInfo --prefix "$repo\portable-baseline"
    if ($LASTEXITCODE) { throw 'Portable staging failed.' }
    New-Item -ItemType File -Path "$repo\portable-baseline\portable_mode.txt" -Force | Out-Null
    New-Item -ItemType File -Path "$repo\portable-baseline\disable_updater.txt" -Force | Out-Null
    Write-Output "Staged baseline in $repo\portable-baseline. Launch only with Launch-Portable.ps1."
} finally { Pop-Location }
