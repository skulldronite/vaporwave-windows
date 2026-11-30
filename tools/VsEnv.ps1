# Loads the 64-bit MSVC build environment (the same variables vcvars64.bat sets) into the current PowerShell session.
# Dot-source it:   . "$PSScriptRoot\tools\VsEnv.ps1"
# It finds Visual Studio (or its Build Tools) with vswhere, so no install path is hard-coded.
# Only environment variables are changed; the caller's preference variables and strict mode are left alone.

function Import-VsDevEnvironment {
    Set-StrictMode -Version Latest
    $ErrorActionPreference = 'Stop'

    if ($env:VSCMD_ARG_TGT_ARCH -eq 'x64' -and (Get-Command cl.exe -ErrorAction SilentlyContinue)) {
        return   # already inside an x64 developer environment
    }

    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (-not (Test-Path -LiteralPath $vswhere)) {
        throw "vswhere.exe not found at '$vswhere'. Install Visual Studio 2022 or its Build Tools (C++ workload)."
    }

    $install = & $vswhere -latest -products '*' -requires 'Microsoft.VisualStudio.Component.VC.Tools.x86.x64' `
        -property installationPath
    if (-not $install) {
        throw 'No Visual Studio installation with the C++ x64 build tools was found.'
    }

    $vcvars = Join-Path $install 'VC\Auxiliary\Build\vcvars64.bat'
    if (-not (Test-Path -LiteralPath $vcvars)) {
        throw "vcvars64.bat not found at '$vcvars'."
    }

    # Run vcvars64 in cmd and copy every resulting variable into this session.
    $lines = & cmd.exe /d /s /c "`"$vcvars`" >nul 2>&1 && set"
    if ($LASTEXITCODE -ne 0) {
        throw "vcvars64.bat failed with exit code $LASTEXITCODE."
    }
    foreach ($line in $lines) {
        $eq = $line.IndexOf('=')
        if ($eq -gt 0) {
            Set-Item -LiteralPath "env:$($line.Substring(0, $eq))" -Value $line.Substring($eq + 1)
        }
    }

    if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) {
        throw 'The MSVC environment was loaded but cl.exe is still not on PATH.'
    }
}

Import-VsDevEnvironment
