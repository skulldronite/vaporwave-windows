# Use the supported native parser with standard-library and Windows API models.
[CmdletBinding()]
param([string]$EvidenceDir = '')

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..\..')).Path
. (Join-Path $PSScriptRoot 'QualityEnvironment.ps1')
if (-not $EvidenceDir) {
    $EvidenceDir = Join-Path $env:TEMP ('vaporwave-cppcheck-' + [guid]::NewGuid().ToString('N'))
}
$cppcheck = (Get-Command cppcheck.exe -CommandType Application -ErrorAction Stop | Select-Object -First 1).Source
$cmake = (Get-Command cmake.exe -CommandType Application -ErrorAction Stop | Select-Object -First 1).Source
$ninja = (Get-Command ninja.exe -CommandType Application -ErrorAction Stop | Select-Object -First 1).Source
$python = (Get-Command python.exe -CommandType Application -ErrorAction Stop | Select-Object -First 1).Source
. (Join-Path $root 'tools\VsEnv.ps1')
New-Item -ItemType Directory -Path $EvidenceDir -Force | Out-Null
Push-Location $root
try {
    & $cmake --preset lint "-DCMAKE_MAKE_PROGRAM=$ninja"
    if ($LASTEXITCODE -ne 0) { throw "Cppcheck configuration failed (exit $LASTEXITCODE)." }
    & $python -I (Join-Path $PSScriptRoot 'cppcheck_project.py') `
        --database (Join-Path $root 'build\lint\compile_commands.json') `
        --output (Join-Path $EvidenceDir 'compile_commands.json')
    if ($LASTEXITCODE -ne 0) { throw "Cppcheck database preparation failed (exit $LASTEXITCODE)." }
    & $python -I (Join-Path $PSScriptRoot 'run_cppcheck.py') `
        --cppcheck $cppcheck --evidence $EvidenceDir
    $code = $LASTEXITCODE
    if ($code -ne 0) { throw "Cppcheck failed (exit $code). Evidence: $EvidenceDir" }
} finally {
    Pop-Location
}
