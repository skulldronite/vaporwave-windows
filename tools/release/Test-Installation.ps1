# Maintained isolated installation regression suite. No app is launched or default association changed.
[CmdletBinding()]
param([switch]$IncludeIntegration)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'Installation.ps1')
$work = Join-Path $env:TEMP ('vaporwave-install-test-' + [guid]::NewGuid().ToString('N'))
$package = Join-Path $work 'package'
$target = Join-Path $work 'installed'
New-Item -ItemType Directory -Path $package -Force | Out-Null
$count = 0
$original = $null
$sentinel = $null
function Assert-True([bool]$Condition, [string]$Message) {
    if (-not $Condition) { throw "Installation assertion failed: $Message" }
    $script:count++
}
function Expect-Failure([scriptblock]$Action, [string]$Message) {
    $failed = $false
    try { & $Action | Out-Null } catch { $failed = $true }
    Assert-True $failed $Message
}
function Write-Manifest {
    $files = @(Get-ChildItem -LiteralPath $package -File | Where-Object { $_.Name -ne 'package.json' } |
        ForEach-Object { @{ path = $_.Name; sha256 = (Get-FileHash -LiteralPath $_.FullName).Hash } })
    @{ schema = 1; product = 'Vaporwave'; version = '1.0.0'; architecture = 'x64'; files = $files } |
        ConvertTo-Json -Depth 5 | Set-Content -LiteralPath (Join-Path $package 'package.json') -Encoding UTF8
}
try {
    if ($IncludeIntegration) {
        $sentinel = Set-InstallRegistryString 'Software\RegisteredApplications' 'Vaporwave' 'VaporwaveFixtureBaseline'
    }
    foreach ($name in 'Install.ps1', 'Uninstall.ps1', 'Installation.ps1') {
        Copy-Item -LiteralPath (Join-Path $PSScriptRoot $name) -Destination $package
    }
    Set-Content -LiteralPath (Join-Path $package 'Vaporwave.exe') -Value 'Not executable: isolated payload fixture.'
    Write-Manifest
    $arguments = @{ InstallDir = $target; NoIntegration = (-not $IncludeIntegration) }
    & (Join-Path $package 'Install.ps1') @arguments
    if ($IncludeIntegration) {
        $registered = Get-RegistryData 'Software\RegisteredApplications' 'Vaporwave'
        Assert-True ($registered.value -eq 'Software\Vaporwave\Capabilities') 'installer registers its capabilities'
    }
    Assert-True (Test-Path -LiteralPath (Join-Path $target 'installation.json')) 'installation records ownership'
    Set-Content -LiteralPath (Join-Path $target 'keep-music.txt') -Value 'Unowned fixture must survive.'
    & (Join-Path $package 'Install.ps1') @arguments
    $backups = @(Get-ChildItem -LiteralPath $work -Directory -Filter 'Vaporwave-backup-*')
    Assert-True ($backups.Count -eq 1) 'upgrade preserves an unowned file in a backup'
    Assert-True (Test-Path -LiteralPath (Join-Path $backups[0].FullName 'keep-music.txt')) 'backup retains extra file'
    $exe = Join-Path $target 'Vaporwave.exe'
    $original = [IO.File]::ReadAllBytes($exe)
    Set-Content -LiteralPath $exe -Value 'Changed fixture'
    Expect-Failure { & (Join-Path $target 'Uninstall.ps1') } 'changed payload stops uninstall'
    Expect-Failure { & (Join-Path $package 'Install.ps1') @arguments } 'changed payload stops upgrade'
    Assert-True (Test-Path -LiteralPath (Join-Path $target 'installation.json')) 'failed operations retain ownership'
    [IO.File]::WriteAllBytes($exe, $original)
    Set-Content -LiteralPath (Join-Path $target 'keep-music.txt') -Value 'Unowned fixture'
    & (Join-Path $target 'Uninstall.ps1')
    if ($IncludeIntegration) {
        $registered = Get-RegistryData 'Software\RegisteredApplications' 'Vaporwave'
        Assert-True ($registered.value -eq 'VaporwaveFixtureBaseline') 'upgrade and uninstall preserve prior values'
        Restore-InstallationRegistry @($sentinel)
        $sentinel = $null
    }
    Assert-True (Test-Path -LiteralPath (Join-Path $target 'keep-music.txt')) 'uninstall preserves unowned content'
    Assert-True (-not (Test-Path -LiteralPath $exe)) 'uninstall removes its own payload'
    Expect-Failure { & (Join-Path $package 'Install.ps1') @arguments } 'nonempty unowned folder rejected'
    Expect-Failure { Get-PayloadPath $package '..\escape.txt' } 'payload traversal rejected'
    Expect-Failure { Get-PayloadPath $package 'file.txt:stream' } 'alternate data stream rejected'
    Set-Content -LiteralPath (Join-Path $package 'Vaporwave.exe') -Value 'Tampered package'
    $arguments.InstallDir = Join-Path $work 'tampered'
    Expect-Failure { & (Join-Path $package 'Install.ps1') @arguments } 'package hash mismatch rejected'
    Assert-True (-not (Test-Path -LiteralPath $arguments.InstallDir)) 'tampered package never installed'
    Write-Host "$count installation assertions, 0 failures"
} finally {
    # If an integration test fails, uninstall before deleting its private files so registry rollback remains possible.
    if (Test-Path -LiteralPath (Join-Path $target 'installation.json')) {
        if ($null -ne $original) {
            [IO.File]::WriteAllBytes((Join-Path $target 'Vaporwave.exe'), $original)
        }
        & (Join-Path $target 'Uninstall.ps1')
    }
    if ($null -ne $sentinel) { Restore-InstallationRegistry @($sentinel) }
    Remove-OwnedTree $work ([IO.Path]::GetFullPath($env:TEMP))
}
