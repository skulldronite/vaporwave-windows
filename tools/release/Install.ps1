# Per-user installation. No elevation, machine registry or default-app override.
[CmdletBinding()]
param(
    [string]$InstallDir = (Join-Path $env:LOCALAPPDATA 'Programs\Vaporwave'),
    [switch]$NoIntegration
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'Installation.ps1')
$destination = Get-InstallPath $InstallDir
$package = Get-Content -LiteralPath (Join-Path $PSScriptRoot 'package.json') -Raw | ConvertFrom-Json
if ($package.product -ne 'Vaporwave' -or $package.schema -ne 1) { throw 'Unknown package manifest.' }
if ($destination -eq [IO.Path]::GetFullPath($PSScriptRoot)) { throw 'Install outside the extracted package.' }
$statePath = Join-Path $destination 'installation.json'
$previous = $null
if (Test-Path -LiteralPath $destination) {
    if ((Get-Item -LiteralPath $destination).Attributes -band [IO.FileAttributes]::ReparsePoint) {
        throw 'The installation directory must not be a link.'
    }
    if (Test-Path -LiteralPath $statePath) {
        $previous = Get-Content -LiteralPath $statePath -Raw | ConvertFrom-Json
        if ($previous.product -ne 'Vaporwave' -or $previous.directory -ne $destination) {
            throw 'This folder belongs to a different installation.'
        }
        if ($previous.integrated -and $NoIntegration) {
            throw 'An integrated installation must be upgraded with integration enabled.'
        }
        foreach ($file in $previous.files) {
            $path = Get-PayloadPath $destination $file.path
            if ((Test-Path -LiteralPath $path) -and
                (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash -ne $file.sha256) {
                throw "Existing file changed; preserve it before upgrading: $($file.path)"
            }
        }
    } elseif (@(Get-ChildItem -LiteralPath $destination -Force).Count -gt 0) {
        throw 'Refusing to overwrite a nonempty folder without an installation manifest.'
    }
}
$parent = Split-Path -Parent $destination
New-Item -ItemType Directory -Path $parent -Force | Out-Null
$stage = Join-Path $parent ('Vaporwave-stage-' + [guid]::NewGuid().ToString('N'))
$backup = Join-Path $parent ('Vaporwave-backup-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $stage | Out-Null
$registry = @()
$rollback = @()
$committed = $false
try {
    foreach ($file in $package.files) {
        $source = Get-PayloadPath $PSScriptRoot $file.path
        if ((Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash -ne $file.sha256) {
            throw "Package content does not match its manifest: $($file.path)"
        }
        $target = Get-PayloadPath $stage $file.path
        New-Item -ItemType Directory -Path (Split-Path -Parent $target) -Force | Out-Null
        Copy-Item -LiteralPath $source -Destination $target
    }
    if (Test-Path -LiteralPath $destination) { Move-Item -LiteralPath $destination -Destination $backup }
    Move-Item -LiteralPath $stage -Destination $destination
    try {
        if (-not $NoIntegration) {
            $registration = Register-Installation $destination $package.version $previous
            $registry = @($registration.entries)
            $rollback = @($registration.rollback)
        }
        $state = @{ schema = 1; product = 'Vaporwave'; directory = $destination; files = $package.files;
                    registry = $registry; integrated = (-not $NoIntegration) }
        $state | ConvertTo-Json -Depth 10 | Set-Content -LiteralPath $statePath -Encoding UTF8
        $committed = $true
    } catch {
        Restore-InstallationRegistry $rollback
        Remove-OwnedTree $destination $parent
        if (Test-Path -LiteralPath $backup) { Move-Item -LiteralPath $backup -Destination $destination }
        throw
    }
} finally {
    if (Test-Path -LiteralPath $stage) { Remove-OwnedTree $stage $parent }
    if ($committed -and (Test-Path -LiteralPath $backup)) {
        # Preserve files not listed by the old installer rather than deleting a user's additions.
        $extras = @(Get-ChildItem -LiteralPath $backup -Recurse -File | Where-Object {
            $relative = $_.FullName.Substring($backup.Length + 1).Replace('\', '/')
            $relative -ne 'installation.json' -and ($null -eq $previous -or $relative -notin $previous.files.path)
        })
        if ($extras.Count -eq 0) { Remove-OwnedTree $backup $parent }
        else { Write-Host "Previous unowned files preserved at $backup" }
    }
}
Write-Host "Installed Vaporwave at $destination. Choose defaults in Windows Settings if desired."
