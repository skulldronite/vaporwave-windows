# Final local audit. Run only after implementation and after restoring installed Git hooks.
[CmdletBinding()]
param([string]$EvidenceDir = '', [switch]$IncludeArm64, [switch]$IncludeIntegration,
      [switch]$ReleaseOnly)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
. (Join-Path $PSScriptRoot 'lint\QualityEnvironment.ps1')
if (-not $EvidenceDir) {
    $EvidenceDir = Join-Path $env:TEMP ('vaporwave-audit-' + [DateTime]::UtcNow.ToString('yyyyMMdd-HHmmss'))
}
New-Item -ItemType Directory -Path $EvidenceDir -Force | Out-Null
$results = [Collections.Generic.List[object]]::new()
$completed = $false
$resultsPath = Join-Path $EvidenceDir 'results.json'
@{ checks = @(@{ name = 'audit-completion'; exit = -1; log = 'Audit still running or interrupted.' });
   failedChecks = 1; complete = $false } |
    ConvertTo-Json -Depth 6 | Set-Content -LiteralPath $resultsPath -Encoding UTF8
function Invoke-AuditStep([string]$Name, [string]$Command, [string[]]$Arguments) {
    $log = Join-Path $EvidenceDir ($Name + '.log')
    $result = [pscustomobject]@{ name = $Name; exit = -1; log = $log }
    $results.Add($result)
    $preference = $ErrorActionPreference
    try {
        $native = Get-Command $Command -CommandType Application -ErrorAction Stop | Select-Object -First 1
        # Windows PowerShell turns native stderr into error records. Preserve it in the log and wait
        # for the real exit code instead of aborting collection at the first redirected diagnostic.
        $ErrorActionPreference = 'Continue'
        & $native.Source @Arguments *> $log
        $result.exit = if ($null -eq $LASTEXITCODE) { -1 } else { $LASTEXITCODE }
    } catch {
        $_ | Out-String | Add-Content -LiteralPath $log
    } finally {
        $ErrorActionPreference = $preference
    }
    Write-Host "$Name : exit $($result.exit); $log"
    return $result.exit -eq 0
}
Push-Location $root
try {
    $powershell = (Get-Command powershell.exe -ErrorAction Stop).Source
    $cmake = (Get-Command cmake.exe -ErrorAction Stop).Source
    $configurations = if ($ReleaseOnly) { @('Release') } else { @('Release', 'Debug') }
    foreach ($config in $configurations) {
        $built = Invoke-AuditStep ($config + '-build') $powershell @(
            '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', (Join-Path $root 'build.ps1'), '-Config', $config)
        if ($built) {
            $buildDir = Join-Path $root ('build\' + $config.ToLowerInvariant())
            [void](Invoke-AuditStep ($config + '-tests') $cmake @('--build', $buildDir, '--target', 'test'))
        } else {
            $results.Add([pscustomobject]@{ name = $config + '-tests'; exit = -1; log = 'Blocked by failed build' })
        }
    }
    # Every installed gate runs once: this includes full clang-tidy, Cppcheck and LLVM Release/LTO.
    [void](Invoke-AuditStep 'all-file-hooks' 'python' @('-I', (Join-Path $root 'tools\lint\run_all_hooks.py')))
    $testArguments = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File',
        (Join-Path $root 'tools\release\Test-Installation.ps1'))
    if ($IncludeIntegration) { $testArguments += '-IncludeIntegration' }
    [void](Invoke-AuditStep 'installation' $powershell $testArguments)
    if ($IncludeArm64 -and -not $ReleaseOnly) {
        [void](Invoke-AuditStep 'ARM64-build' $powershell @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File',
            (Join-Path $root 'build.ps1'), '-Architecture', 'arm64'))
    }
    $completed = $true
} finally {
    Pop-Location
    if (-not $completed) {
        $results.Add([pscustomobject]@{ name = 'audit-completion'; exit = -1; log = 'Audit interrupted.' })
    }
    $failed = @($results | Where-Object { $_.exit -ne 0 })
    @{ checks = $results.ToArray(); failedChecks = $failed.Count; complete = $completed -and $failed.Count -eq 0;
       limitations = 'Manual GUI, real hardware and signing are recorded separately.' } |
        ConvertTo-Json -Depth 6 | Set-Content -LiteralPath $resultsPath -Encoding UTF8
}
if ($failed.Count -gt 0) { throw "$($failed.Count) audit checks failed. Correct all findings before repeating." }
Write-Host '0 failed automated checks in this audit. Review separately recorded coverage before release.'
