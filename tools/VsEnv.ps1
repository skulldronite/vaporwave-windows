# Loads the x64-hosted MSVC environment for x64 or ARM64 into the current PowerShell session.
# Dot-source it:   . "$PSScriptRoot\tools\VsEnv.ps1"
# It finds Visual Studio (or its Build Tools) with vswhere, so no install path is hard-coded.
# Only environment variables are changed; the caller's preference variables and strict mode are left alone.

param(
    [ValidateSet('x64', 'arm64')]
    [string]$Architecture = 'x64'
)

function Import-VsDevEnvironment([string]$TargetArchitecture) {
    Set-StrictMode -Version Latest
    $ErrorActionPreference = 'Stop'

    $expected = '\Hostx64\' + $TargetArchitecture + '\cl.exe'
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (-not (Test-Path -LiteralPath $vswhere)) {
        throw "vswhere.exe not found at '$vswhere'. Install Visual Studio 2026 Build Tools (C++ workload)."
    }

    $install = & $vswhere -latest -version '[18.12,)' -products '*' `
        -requires 'Microsoft.VisualStudio.Component.VC.Tools.x86.x64' `
        -property installationPath
    if (-not $install) {
        throw 'Visual Studio 2026 18.12 or newer stable Build Tools with C++ x64 tools are required.'
    }

    $vcvars = Join-Path $install 'VC\Auxiliary\Build\vcvarsall.bat'
    if (-not (Test-Path -LiteralPath $vcvars)) {
        throw "vcvarsall.bat not found at '$vcvars'."
    }

    $target = if ($TargetArchitecture -eq 'arm64') { 'amd64_arm64' } else { 'amd64' }
    # Use the fixed vcvars argument, never user-provided shell text.
    $lines = & cmd.exe /d /s /c "`"$vcvars`" $target 10.0.28000.0 >nul 2>&1 && set"
    if ($LASTEXITCODE -ne 0) {
        throw "MSVC environment for $TargetArchitecture failed (exit $LASTEXITCODE). Install its C++ tools."
    }
    foreach ($line in $lines) {
        $eq = $line.IndexOf('=')
        if ($eq -gt 0) {
            Set-Item -LiteralPath "env:$($line.Substring(0, $eq))" -Value $line.Substring($eq + 1)
        }
    }

    $compiler = Get-Command cl.exe -ErrorAction SilentlyContinue
    if (-not $compiler) {
        throw 'The MSVC environment was loaded but cl.exe is still not on PATH.'
    }
    if (-not $compiler.Source.EndsWith($expected, [StringComparison]::OrdinalIgnoreCase) -or
        $env:VSCMD_ARG_TGT_ARCH -ne $TargetArchitecture) {
        throw "The $TargetArchitecture C++ compiler is unavailable. Install its Visual Studio build tools."
    }
    if ([version]$env:VCToolsVersion -lt [version]'14.52' -or $env:WindowsSDKVersion -ne '10.0.28000.0\') {
        throw 'MSVC 14.52 or newer and Windows SDK 10.0.28000.0 are required.'
    }
}

Import-VsDevEnvironment -TargetArchitecture $Architecture
