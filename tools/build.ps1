# Configures, builds and tests with the local toolchain from setup_windows.ps1.
param([string]$Config = 'Release', [switch]$NoTests, [string]$BuildDir = 'build')
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$deps = Join-Path $root '.deps'
if (-not (Test-Path "$deps\gcc\mingw64\bin\g++.exe")) { throw 'Run tools\setup_windows.ps1 first.' }
$env:PATH = "$deps\gcc\mingw64\bin;$deps\glslang\bin;$deps\pytools\ninja\data\scripts;$deps\pytools\bin;$env:PATH"
$cmake = "$deps\pytools\cmake\data\bin\cmake.exe"
$ninja = (Get-ChildItem "$deps\pytools" -Recurse -Filter ninja.exe | Select-Object -First 1).FullName
$prefix = "$deps\sdl3\SDL3-3.4.22\x86_64-w64-mingw32;$deps\glm\glm"
$build = Join-Path $root $BuildDir

& $cmake -S $root -B $build -G Ninja "-DCMAKE_MAKE_PROGRAM=$ninja" "-DCMAKE_BUILD_TYPE=$Config" `
    "-DCMAKE_CXX_COMPILER=$deps/gcc/mingw64/bin/g++.exe" "-DCMAKE_C_COMPILER=$deps/gcc/mingw64/bin/gcc.exe" `
    "-DCMAKE_PREFIX_PATH=$prefix"
if ($LASTEXITCODE -ne 0) { throw 'configure failed' }
& $cmake --build $build
if ($LASTEXITCODE -ne 0) { throw 'build failed' }
if (-not $NoTests) {
    & "$deps\pytools\cmake\data\bin\ctest.exe" --test-dir $build --output-on-failure -j 4
    if ($LASTEXITCODE -ne 0) { throw 'tests failed' }
}
