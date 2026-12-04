# Build and exercise the production targets with clang-cl, /O2 and ThinLTO.
[CmdletBinding()]
param([string]$BuildDir = '', [int]$Jobs = 2)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
. (Join-Path $PSScriptRoot 'lint\QualityEnvironment.ps1')
if (-not $BuildDir) { $BuildDir = Join-Path $root 'build\llvm-release' }
$cmake = (Get-Command cmake.exe -CommandType Application -ErrorAction Stop | Select-Object -First 1).Source
$ninja = (Get-Command ninja.exe -CommandType Application -ErrorAction Stop | Select-Object -First 1).Source
$clang = (Get-Command clang-cl.exe -CommandType Application -ErrorAction Stop | Select-Object -First 1).Source
$llvm = Split-Path -Parent $clang
. (Join-Path $PSScriptRoot 'VsEnv.ps1')

& $cmake --fresh -S $root -B $BuildDir -G Ninja "-DCMAKE_MAKE_PROGRAM=$ninja" `
    "-DCMAKE_C_COMPILER=$llvm\clang-cl.exe" "-DCMAKE_CXX_COMPILER=$llvm\clang-cl.exe" `
    "-DCMAKE_LINKER=$llvm\lld-link.exe" "-DCMAKE_AR=$llvm\llvm-lib.exe" `
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_SCAN_FOR_MODULES=OFF `
    -DCMAKE_INTERPROCEDURAL_OPTIMIZATION=ON
if ($LASTEXITCODE -ne 0) { throw "LLVM configuration failed (exit $LASTEXITCODE)." }
& $cmake --build $BuildDir --parallel $Jobs -- -k 0
if ($LASTEXITCODE -ne 0) { throw "LLVM Release build failed (exit $LASTEXITCODE)." }
& $cmake --build $BuildDir --target test
if ($LASTEXITCODE -ne 0) { throw "LLVM Release tests failed (exit $LASTEXITCODE)." }
