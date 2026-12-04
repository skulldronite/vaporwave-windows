# Builds Vaporwave with CMake + Ninja + MSVC.
#   powershell -ExecutionPolicy Bypass -File build.ps1                  # Release
#   powershell -ExecutionPolicy Bypass -File build.ps1 -Config Debug
#   powershell -ExecutionPolicy Bypass -File build.ps1 -Clean           # delete the build folder for that config first
# Output: build\<config>\Vaporwave.exe. Every warning is an error (/W4 /WX), so a successful build has none.

[CmdletBinding()]
param(
    [ValidateSet('Release', 'Debug')]
    [string]$Config = 'Release',
    [ValidateSet('x64', 'arm64')]
    [string]$Architecture = 'x64',
    [switch]$Clean
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$root = $PSScriptRoot
$preset = $Config.ToLowerInvariant()
if ($Architecture -eq 'arm64') { $preset += '-arm64' }
$buildDir = Join-Path $root "build\$preset"

# Visual Studio ships its own older CMake and Ninja and puts them first on PATH when its environment loads, so the
# installed ones are resolved before that happens and then called by full path.
function Resolve-BuildTool([string]$name) {
    $cmd = Get-Command "$name.exe" -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
    if (-not $cmd) { throw "$name.exe was not found on PATH." }
    if ($cmd.Source -like '*\Microsoft Visual Studio\*') {
        throw "$name.exe resolves to the copy bundled with Visual Studio ($($cmd.Source)). Put the installed $name " +
              'first on PATH, or run this script from a normal (non-developer) PowerShell window.'
    }
    return $cmd.Source
}
$cmake = Resolve-BuildTool 'cmake'
$ninja = Resolve-BuildTool 'ninja'

. (Join-Path $root 'tools\VsEnv.ps1') -Architecture $Architecture

if ($Clean -and (Test-Path -LiteralPath $buildDir)) {
    $resolvedBuild = (Resolve-Path -LiteralPath $buildDir).Path
    $allowedRoot = [IO.Path]::GetFullPath((Join-Path $root 'build')) + [IO.Path]::DirectorySeparatorChar
    if (-not $resolvedBuild.StartsWith($allowedRoot, [StringComparison]::OrdinalIgnoreCase)) {
        throw 'Refusing to clean a directory outside the project build folder.'
    }
    Remove-Item -LiteralPath $buildDir -Recurse -Force
}

Push-Location $root
try {
    # Rediscover every tool from the selected environment; an old cache can retain a different SDK/linker.
    # Ninja still reuses compatible outputs, so this does not remove the build directory.
    & $cmake --fresh --preset $preset "-DCMAKE_MAKE_PROGRAM=$ninja"
    if ($LASTEXITCODE -ne 0) { throw "CMake configure failed (exit code $LASTEXITCODE)." }

    & $cmake --build --preset $preset
    if ($LASTEXITCODE -ne 0) { throw "Build failed (exit code $LASTEXITCODE)." }
}
finally {
    Pop-Location
}

Write-Host "Built $(Join-Path $buildDir 'Vaporwave.exe')"
