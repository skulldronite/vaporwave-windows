Import-Module (Join-Path $PSHOME 'Modules\Microsoft.PowerShell.Utility') -ErrorAction Stop
# Select the stable portable tools in already-running hosts with an older inherited PATH.
$qualityTools = Join-Path $env:USERPROFILE 'Tools'
$qualityPaths = @(
    (Join-Path $qualityTools 'cmake-4.5.1-windows-x86_64\bin'),
    (Join-Path $qualityTools 'LLVM-23.1.7\bin'),
    (Join-Path $qualityTools 'Cppcheck-2.22.0')
)
$env:Path = ($qualityPaths -join ';') + ';' + $env:Path
