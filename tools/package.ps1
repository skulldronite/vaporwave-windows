# Builds a portable/installable bundle from an existing build; never rebuilds or publishes it.
[CmdletBinding()]
param(
    [ValidateSet('x64', 'arm64')]
    [string]$Architecture = 'x64',
    [string]$OutputDir = '',
    [string]$CertificateThumbprint = '',
    [string]$TimestampServer = '',
    [switch]$RequireSigned
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
$preset = if ($Architecture -eq 'arm64') { 'release-arm64' } else { 'release' }
$release = Join-Path $root "build\$preset"
$exe = Join-Path $release 'Vaporwave.exe'
if (-not (Test-Path -LiteralPath $exe -PathType Leaf)) { throw "Build $preset before packaging." }
if ([string]::IsNullOrWhiteSpace($OutputDir)) { $OutputDir = Join-Path $root 'build\packages' }
$output = [IO.Path]::GetFullPath($OutputDir)
New-Item -ItemType Directory -Path $output -Force | Out-Null
$stageRoot = Join-Path $env:TEMP ('vaporwave-package-' + [guid]::NewGuid().ToString('N'))
$stage = Join-Path $stageRoot 'Vaporwave'
New-Item -ItemType Directory -Path $stage | Out-Null
try {
    Copy-Item -LiteralPath $exe -Destination $stage
    Copy-Item -LiteralPath (Join-Path $release 'mp3lame.dll') -Destination $stage
    Copy-Item -LiteralPath (Join-Path $root 'LICENSE') -Destination $stage
    $assets = Join-Path $stage 'assets'
    New-Item -ItemType Directory -Path $assets | Out-Null
    foreach ($font in 'vw_icons.ttf', 'alex_brush.ttf') {
        Copy-Item -LiteralPath (Join-Path $release "assets\$font") -Destination $assets
    }
    foreach ($script in 'Install.ps1', 'Uninstall.ps1', 'Installation.ps1') {
        Copy-Item -LiteralPath (Join-Path $PSScriptRoot "release\$script") -Destination $stage
    }
    $notices = Join-Path $stage 'licenses'
    New-Item -ItemType Directory -Path $notices | Out-Null
    Copy-Item -Path (Join-Path $release 'licenses\*') -Destination $notices -Recurse -Force
    $licenses = @{
        'json-LICENSE.MIT' = 'third_party\json\LICENSE.MIT'
        'signalsmith-stretch-LICENSE.txt' = 'third_party\signalsmith-stretch\LICENSE.txt'
        'signalsmith-linear-LICENSE.txt' = 'third_party\signalsmith-linear\LICENSE.txt'
        'stb-LICENSE.txt' = 'third_party\stb\LICENSE'
    }
    foreach ($name in $licenses.Keys) {
        Copy-Item -LiteralPath (Join-Path $root $licenses[$name]) -Destination (Join-Path $notices $name)
    }
    Copy-Item -LiteralPath (Join-Path $root 'third_party\taglib-2.3.2.tar.gz') -Destination $notices
    Copy-Item -LiteralPath (Join-Path $root 'assets\licenses\taglib-NOTICE.txt') -Destination $notices
    foreach ($notice in 'alex-brush-OFL.txt', 'material-icons-LICENSE.txt', 'vaporwave-icons-NOTICE.txt') {
        Copy-Item -LiteralPath (Join-Path $root "assets\licenses\$notice") -Destination $notices
    }
    $miniaudio = [IO.File]::ReadAllText((Join-Path $root 'third_party\miniaudio\miniaudio.h'))
    $licenseStart = $miniaudio.LastIndexOf('This software is available as a choice of the following licenses.')
    if ($licenseStart -lt 0) { throw 'The bundled miniaudio license block is missing.' }
    $miniaudio.Substring($licenseStart).TrimEnd("*", "/", "`r", "`n") |
        Set-Content -LiteralPath (Join-Path $notices 'miniaudio-LICENSE.txt') -Encoding UTF8
    $readme = Join-Path $root 'RELEASE.md'
    if (-not (Test-Path -LiteralPath $readme -PathType Leaf)) { $readme = Join-Path $root 'README.md' }
    Copy-Item -LiteralPath $readme -Destination (Join-Path $stage 'README.txt')
    Copy-Item -LiteralPath (Join-Path $root 'docs\INPUT-TESTING.md') -Destination (Join-Path $stage 'Input Testing.txt')
    if ($CertificateThumbprint) {
        & (Join-Path $PSScriptRoot 'release\Sign.ps1') -Directory $stage `
            -CertificateThumbprint $CertificateThumbprint -TimestampServer $TimestampServer
    }
    if ($RequireSigned -or $CertificateThumbprint) {
        $signedFiles = Get-ChildItem -LiteralPath $stage -Recurse -File |
            Where-Object { $_.Extension -in '.exe', '.dll', '.ps1' }
        foreach ($file in $signedFiles) {
            $signature = Get-AuthenticodeSignature -LiteralPath $file.FullName
            if ($signature.Status -ne 'Valid') { throw "Invalid or absent release signature: $($file.Name)" }
        }
    }
    $files = @(Get-ChildItem -LiteralPath $stage -Recurse -File | Sort-Object FullName | ForEach-Object {
        @{ path = $_.FullName.Substring($stage.Length + 1).Replace('\', '/');
           sha256 = (Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash.ToLowerInvariant() }
    })
    $manifest = @{ schema = 1; product = 'Vaporwave'; version = '1.0.0'; architecture = $Architecture;
                   signed = [bool]($RequireSigned -or $CertificateThumbprint); files = $files }
    $manifest | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath (Join-Path $stage 'package.json') -Encoding UTF8
    $archive = Join-Path $output "Vaporwave-1.0.0-$Architecture.zip"
    $temporaryArchive = Join-Path $stageRoot 'bundle.zip'
    Compress-Archive -LiteralPath $stage -DestinationPath $temporaryArchive
    Move-Item -LiteralPath $temporaryArchive -Destination $archive -Force
    $hash = (Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash.ToLowerInvariant()
    "$hash  $([IO.Path]::GetFileName($archive))" | Set-Content -LiteralPath ($archive + '.sha256') -Encoding ascii
    Write-Host "Created $archive"
} finally {
    . (Join-Path $PSScriptRoot 'release\Installation.ps1')
    Remove-OwnedTree $stageRoot ([IO.Path]::GetFullPath($env:TEMP))
}
