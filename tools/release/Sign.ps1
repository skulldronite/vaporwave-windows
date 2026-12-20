# Signs only an explicit staging directory, using an existing code-signing certificate.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Directory,
    [Parameter(Mandatory)][ValidatePattern('^[A-Fa-f0-9]{40}$')][string]$CertificateThumbprint,
    [Parameter(Mandatory)][string]$TimestampServer
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$timestamp = [uri]$TimestampServer
if (-not $timestamp.IsAbsoluteUri -or $timestamp.Scheme -ne 'https') {
    throw 'A trusted HTTPS timestamp server is required for release signing.'
}
$certificate = Get-Item -LiteralPath "Cert:\CurrentUser\My\$CertificateThumbprint"
if (-not $certificate.HasPrivateKey -or $certificate.NotAfter -le (Get-Date) -or
    @($certificate.EnhancedKeyUsageList | Where-Object { $_.ObjectId -eq '1.3.6.1.5.5.7.3.3' }).Count -eq 0) {
    throw 'An unexpired certificate with a private key and code-signing usage is required.'
}
$files = Get-ChildItem -LiteralPath $Directory -Recurse -File | Where-Object { $_.Extension -in '.exe', '.dll', '.ps1' }
foreach ($file in $files) {
    $signature = Set-AuthenticodeSignature -LiteralPath $file.FullName -Certificate $certificate `
        -HashAlgorithm SHA256 -TimestampServer $TimestampServer
    if ($signature.Status -ne 'Valid') { throw "Signing failed for $($file.Name): $($signature.Status)" }
}
