# Final local audit. Run only after implementation and after restoring installed Git hooks.
[CmdletBinding()]
param([string]$EvidenceDir = '', [switch]$IncludeArm64, [switch]$IncludeIntegration)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
if (-not $EvidenceDir) {
    $EvidenceDir = Join-Path $env:TEMP ('vaporwave-audit-' + [DateTime]::UtcNow.ToString('yyyyMMdd-HHmmss'))
}
New-Item -ItemType Directory -Path $EvidenceDir -Force | Out-Null
$results = [Collections.Generic.List[object]]::new()
function Invoke-AuditStep([string]$Name, [string]$Command, [string[]]$Arguments) {
    $log = Join-Path $EvidenceDir ($Name + '.log')
    & $Command @Arguments *> $log
    $code = $LASTEXITCODE
    $results.Add([pscustomobject]@{ name = $Name; exit = $code; log = $log })
    Write-Host "$Name : exit $code; $log"
    return $code -eq 0
}
Push-Location $root
try {
    $powershell = (Get-Command powershell.exe -ErrorAction Stop).Source
    $cmake = (Get-Command cmake.exe -ErrorAction Stop).Source
    foreach ($config in 'Release', 'Debug') {
        $built = Invoke-AuditStep ($config + '-build') $powershell @(
            '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', (Join-Path $root 'build.ps1'), '-Config', $config)
        if ($built) {
            $buildDir = Join-Path $root ('build\' + $config.ToLowerInvariant())
            [void](Invoke-AuditStep ($config + '-tests') $cmake @('--build', $buildDir, '--target', 'test'))
        } else {
            $results.Add([pscustomobject]@{ name = $config + '-tests'; exit = -1; log = 'Blocked by failed build' })
        }
    }
    [void](Invoke-AuditStep 'full-analysis' $powershell @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File',
        (Join-Path $root 'tools\lint\Invoke-ClangTidy.ps1')))
    $testArguments = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File',
        (Join-Path $root 'tools\release\Test-Installation.ps1'))
    if ($IncludeIntegration) { $testArguments += '-IncludeIntegration' }
    [void](Invoke-AuditStep 'installation' $powershell $testArguments)
    if ($IncludeArm64) {
        [void](Invoke-AuditStep 'ARM64-build' $powershell @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File',
            (Join-Path $root 'build.ps1'), '-Architecture', 'arm64'))
    }
} finally {
    Pop-Location
    $failed = @($results | Where-Object { $_.exit -ne 0 })
    @{ checks = $results.ToArray(); failedChecks = $failed.Count; complete = $failed.Count -eq 0;
       limitations = 'Manual GUI, real hardware, signing and all-file hooks are recorded separately.' } |
        ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $EvidenceDir 'results.json') -Encoding UTF8
}
if ($failed.Count -gt 0) { throw "$($failed.Count) audit checks failed. Correct all findings before repeating." }
Write-Host '0 failed automated checks in this audit. Review separately recorded coverage before release.'
