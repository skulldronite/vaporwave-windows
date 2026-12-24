# Runs clang-tidy with the project's .clang-tidy on first-party C++ sources (used by pre-commit and by hand).
#   powershell -ExecutionPolicy Bypass -File tools\lint\Invoke-ClangTidy.ps1                 # every source
#   powershell -ExecutionPolicy Bypass -File tools\lint\Invoke-ClangTidy.ps1 app\ui\Shell.cpp
# A header has no compile command of its own, so when a header is passed every source is checked: headers are analysed
# through the sources that include them. Configures build\lint without link-time code generation before analysis.
# Exit code 0 only when clang-tidy reports nothing at all (every finding is an error, see WarningsAsErrors).

[CmdletBinding()]
param(
    [Parameter(ValueFromRemainingArguments = $true)]
    [string[]]$Files = @()
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

# Third-party code is never analysed, even when one of its files is named by hand.
if ($Files.Count -gt 0) {
    $Files = @($Files | Where-Object { $_ -notmatch '(^|[\\/])third_party[\\/]' })
    if ($Files.Count -eq 0) { exit 0 }
}

$root = Resolve-Path (Join-Path $PSScriptRoot '..\..')
$database = Join-Path $root 'build\lint'
. (Join-Path $PSScriptRoot 'QualityEnvironment.ps1')

# The installed LLVM, resolved before the MSVC environment can put anything else first on PATH.
$clangTidy = Get-Command 'clang-tidy.exe' -CommandType Application -ErrorAction SilentlyContinue |
    Select-Object -First 1
if (-not $clangTidy) { throw 'clang-tidy.exe was not found on PATH.' }
$runner = Join-Path (Split-Path -Parent $clangTidy.Source) 'run-clang-tidy'
if (-not (Test-Path -LiteralPath $runner)) { throw "run-clang-tidy was not found next to '$($clangTidy.Source)'." }
$python = Get-Command 'python.exe' -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
if (-not $python) { throw 'python.exe was not found on PATH (run-clang-tidy is a Python script).' }

$cmake = (Get-Command 'cmake.exe' -CommandType Application -ErrorAction Stop | Select-Object -First 1).Source
$ninja = (Get-Command 'ninja.exe' -CommandType Application -ErrorAction Stop | Select-Object -First 1).Source

# clang-tidy reads the MSVC and Windows SDK include paths from the same environment the compiler uses.
. (Join-Path $root 'tools\VsEnv.ps1')

Push-Location $root
try {
    & $cmake --preset lint "-DCMAKE_MAKE_PROGRAM=$ninja"
    if ($LASTEXITCODE -ne 0) { throw "Lint configuration failed (exit code $LASTEXITCODE)." }
}
finally {
    Pop-Location
}

$firstParty = '^(?!.*[\\/]third_party[\\/]).*[\\/](app|src|tools|tests)[\\/].*\.cpp$'
$sources = @($Files | Where-Object { $_ -match '\.(cpp|cc|cxx)$' })
$headers = @($Files | Where-Object { $_ -match '\.(h|hpp)$' })
if ($Files.Count -eq 0 -or $headers.Count -gt 0) {
    $filters = @($firstParty)
}
elseif ($sources.Count -gt 0) {
    # run-clang-tidy matches each argument as a regular expression against the database's absolute paths.
    $filters = @($sources | ForEach-Object {
        $relativePath = [regex]::Escape(($_ -replace '[\\/]', '/')).Replace('/', '[\\/]')
        '.*[\\/]' + $relativePath + '$'
    })
}
else {
    exit 0   # nothing that clang-tidy checks
}

& $python.Source -I $runner -clang-tidy-binary $clangTidy.Source -p $database -quiet `
    -j $env:NUMBER_OF_PROCESSORS @filters
exit $LASTEXITCODE
