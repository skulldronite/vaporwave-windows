# Removes only installed payload files. Music, preferences and changed files are preserved.
[CmdletBinding()]
param()
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'Installation.ps1')
$root = Get-InstallPath $PSScriptRoot
$statePath = Join-Path $root 'installation.json'
$state = Get-Content -LiteralPath $statePath -Raw | ConvertFrom-Json
if ($state.schema -ne 1 -or $state.product -ne 'Vaporwave' -or $state.directory -ne $root) {
    throw 'No matching Vaporwave installation manifest.'
}
foreach ($file in $state.files) {
    $path = Get-PayloadPath $root $file.path
    if (Test-Path -LiteralPath $path) {
        if ((Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash -ne $file.sha256) {
            throw "Installed file changed; preserved everything. Resolve before uninstalling: $($file.path)"
        }
    }
}
Restore-InstallationRegistry @($state.registry)
$directories = [Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
foreach ($file in $state.files) {
    $path = Get-PayloadPath $root $file.path
    $directory = Split-Path -Parent $path
    while ($directory.Length -gt $root.Length) {
        [void]$directories.Add($directory)
        $directory = Split-Path -Parent $directory
    }
    if (Test-Path -LiteralPath $path) { Remove-Item -LiteralPath $path -Force }
}
Remove-Item -LiteralPath $statePath
foreach ($directory in ($directories | Sort-Object Length -Descending)) {
    if ((Test-Path -LiteralPath $directory) -and @(Get-ChildItem -LiteralPath $directory -Force).Count -eq 0) {
        Remove-Item -LiteralPath $directory
    }
}
if (@(Get-ChildItem -LiteralPath $root -Force).Count -eq 0) { Remove-Item -LiteralPath $root }
Write-Host 'Vaporwave uninstalled. Music and application preferences were retained.'
