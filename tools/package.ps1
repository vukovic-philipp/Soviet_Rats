# Collects a self-contained copy of the built game in dist\SovietRats and zips it.
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$bin = Join-Path $root 'build\bin'
if (-not (Test-Path "$bin\SovietRats.exe")) { throw 'Build first: tools\build.ps1' }
$out = Join-Path $root 'dist\SovietRats'
if (Test-Path $out) { Remove-Item -Recurse -Force $out -Confirm:$false }
New-Item -ItemType Directory -Force "$out\shaders" | Out-Null
Copy-Item "$bin\SovietRats.exe", "$bin\SDL3.dll" $out
Copy-Item -Recurse "$bin\shaders\compiled" "$out\shaders\compiled"
Copy-Item -Recurse (Join-Path $root 'assets') "$out\assets"
Copy-Item (Join-Path $root 'README.md') $out
$strip = Join-Path $root '.deps\gcc\mingw64\bin\strip.exe'
if (Test-Path $strip) { & $strip "$out\SovietRats.exe" }
Compress-Archive -Force -Path $out -DestinationPath (Join-Path $root 'dist\SovietRats-windows.zip')
Write-Host "Packaged: dist\SovietRats-windows.zip"
