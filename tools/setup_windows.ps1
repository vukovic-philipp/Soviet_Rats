# Downloads a self-contained toolchain and the libraries into .deps\ (no admin rights needed).
# Needs: git, python (for the cmake/ninja wheels). Safe to run again; finished parts are skipped.
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$deps = Join-Path $root '.deps'
$dl = Join-Path $deps '_dl'
New-Item -ItemType Directory -Force $dl | Out-Null

function Get-Archive($name, $url, $marker) {
    $dest = Join-Path $deps $name
    if (Test-Path (Join-Path $dest $marker)) { Write-Host "[skip] $name"; return }
    $file = Join-Path $dl (Split-Path $url -Leaf)
    Write-Host "[get ] $url"
    & curl.exe -L --fail --retry 3 -sS -o $file $url
    if ($LASTEXITCODE -ne 0) { throw "download failed: $url" }
    Write-Host "       sha256 $((Get-FileHash $file -Algorithm SHA256).Hash.ToLower())"
    New-Item -ItemType Directory -Force $dest | Out-Null
    & "$env:SystemRoot\System32\tar.exe" -xf $file -C $dest
    if ($LASTEXITCODE -ne 0) { throw "extract failed: $file" }
    Remove-Item $file -Confirm:$false
}

$gcc = 'https://github.com/brechtsanders/winlibs_mingw/releases/download/16.2.0posix-23.1.3-14.0.0-ucrt-r3/winlibs-x86_64-posix-seh-gcc-16.2.0-mingw-w64ucrt-14.0.0-r3.zip'
Get-Archive 'gcc' $gcc 'mingw64\bin\g++.exe'
Get-Archive 'glslang' 'https://github.com/KhronosGroup/glslang/releases/download/16.7.0/glslang-16.7.0-windows-x86_64-release.zip' 'bin\glslang.exe'
Get-Archive 'sdl3' 'https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-devel-3.4.22-mingw.zip' 'SDL3-3.4.22\x86_64-w64-mingw32\bin\SDL3.dll'
Get-Archive 'glm' 'https://github.com/g-truc/glm/releases/download/1.0.3/glm-1.0.3.zip' 'glm\CMakeLists.txt'

if (-not (Test-Path "$deps\pytools\cmake")) {
    & python -m pip install --disable-pip-version-check --target "$deps\pytools" 'cmake==4.5.2' 'ninja==1.13.2'
    if ($LASTEXITCODE -ne 0) { throw 'pip install failed' }
}
if (-not (Test-Path "$deps\JoltPhysics\Build\CMakeLists.txt")) {
    & git clone --quiet --depth 1 --branch v5.7.0 https://github.com/jrouwe/JoltPhysics "$deps\JoltPhysics"
    if ($LASTEXITCODE -ne 0) { throw 'git clone JoltPhysics failed' }
}
Write-Host 'Toolchain ready. Next: powershell -ExecutionPolicy Bypass -File tools\build.ps1'
