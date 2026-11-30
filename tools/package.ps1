# Makes a portable zip of the release build: Vaporwave.exe and the fonts it loads from the assets folder next to it.
#   powershell -ExecutionPolicy Bypass -File tools\package.ps1
# Build first (powershell -ExecutionPolicy Bypass -File build.ps1). Output: build\Vaporwave-portable.zip, holding a
# Vaporwave folder with the exe and its assets.
[CmdletBinding()]
param()

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$root = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
$release = Join-Path $root 'build\release'
$exe = Join-Path $release 'Vaporwave.exe'
$assets = Join-Path $release 'assets'
if (-not (Test-Path -LiteralPath $exe -PathType Leaf)) {
    throw "There is no release build at $exe. Run build.ps1 first."
}
if (-not (Test-Path -LiteralPath $assets -PathType Container)) {
    throw "The fonts folder $assets is missing, so the app could not draw its text. Run build.ps1 again."
}

$packageDir = Join-Path $root 'build\package'
$stage = Join-Path $packageDir 'Vaporwave'
$zip = Join-Path $root 'build\Vaporwave-portable.zip'

# Start from nothing so no file from an earlier package ends up in this one.
if (Test-Path -LiteralPath $packageDir) { Remove-Item -LiteralPath $packageDir -Recurse -Force }
if (Test-Path -LiteralPath $zip) { Remove-Item -LiteralPath $zip -Force }

New-Item -ItemType Directory -Path $stage -Force | Out-Null
Copy-Item -LiteralPath $exe -Destination $stage
Copy-Item -LiteralPath $assets -Destination $stage -Recurse
Compress-Archive -LiteralPath $stage -DestinationPath $zip

'{0}  {1:N1} MB' -f $zip, ((Get-Item -LiteralPath $zip).Length / 1MB)
