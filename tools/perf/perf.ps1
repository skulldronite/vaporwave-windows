# Frame-rate regression run. Opens the real app on a scratch copy of a library, scrolls the Tracks page, opens and
# closes Now Playing and its queue panel, and records every frame Windows composes for the primary monitor
# (framerec.exe, Windows.Graphics.Capture). Fails when a scenario drops under its limits.
#   powershell -ExecutionPolicy Bypass -File tools\perf\perf.ps1 [-DataDir <folder>] [-MinFps 100] [-MaxGapMs 40]
# -DataDir holds library_cache.json and state.json; they are copied, never changed (default: the user's own data).
# The app is kept on top so the changes recorded are its own. Only "changed / not changed" is kept, no pictures.
# Build first (powershell -ExecutionPolicy Bypass -File build.ps1): this uses build\release\Vaporwave.exe and
# build\release\tools\framerec.exe.
[CmdletBinding()]
param(
    [string]$DataDir = (Join-Path $env:LOCALAPPDATA 'Vaporwave'),
    # screen changes per second while an animation or scroll runs (display at 144 Hz)
    [double]$MinFps = 100,
    # longest gap between two changes inside a scenario
    [double]$MaxGapMs = 40
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$root = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..\..')).Path
$release = Join-Path $root 'build\release'
$exe = Join-Path $release 'Vaporwave.exe'
$recorderExe = Join-Path $release 'tools\framerec.exe'
foreach ($tool in $exe, $recorderExe) {
    if (-not (Test-Path -LiteralPath $tool -PathType Leaf)) { throw "$tool is missing. Run build.ps1 first." }
}

# A fresh scratch copy of the data, so the run never changes the user's library or settings and nothing is left
# over from an earlier run.
$work = Join-Path $env:TEMP 'vw-perf'
$data = Join-Path $work 'data'
$csv = Join-Path $work 'frames.csv'
if (Test-Path -LiteralPath $data) { Remove-Item -LiteralPath $data -Recurse -Force }
if (Test-Path -LiteralPath $csv) { Remove-Item -LiteralPath $csv -Force }
New-Item -ItemType Directory -Path $data -Force | Out-Null
foreach ($file in 'library_cache.json', 'state.json') {
    $source = Join-Path $DataDir $file
    if (Test-Path -LiteralPath $source -PathType Leaf) { Copy-Item -LiteralPath $source -Destination $data }
}
$env:VAPORWAVE_DATA_DIR = $data
$env:VW_NOREG = '1'

Add-Type -AssemblyName UIAutomationClient, UIAutomationTypes
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class VwPerfInput {
    public const uint WM_MOUSEWHEEL = 0x020A;
    [DllImport("user32.dll")]
    public static extern bool PostMessage(IntPtr window, uint message, IntPtr wParam, IntPtr lParam);
    // lParam of a mouse message: screen x in the low word, y in the high word
    public static IntPtr Point(int x, int y) { return (IntPtr)((y << 16) | (x & 0xFFFF)); }
    // wParam of WM_MOUSEWHEEL: the signed wheel delta in the high word
    public static IntPtr WheelDelta(int delta) { return (IntPtr)((long)(ushort)(short)delta << 16); }
}
'@

# Milliseconds on the performance counter: the same clock framerec writes into the CSV.
function Get-NowMs { [Diagnostics.Stopwatch]::GetTimestamp() * 1000.0 / [Diagnostics.Stopwatch]::Frequency }

function Find-Element([string]$Name) {
    $condition = [System.Windows.Automation.PropertyCondition]::new(
        [System.Windows.Automation.AutomationElement]::NameProperty, $Name)
    return $script:ui.FindFirst([System.Windows.Automation.TreeScope]::Descendants, $condition)
}

function Invoke-Element([string]$Name) {
    $element = Find-Element $Name
    if ($null -eq $element) { throw "The app has no element named '$Name'." }
    $element.GetCurrentPattern([System.Windows.Automation.InvokePattern]::Pattern).Invoke()
}

function Wait-MainWindow([System.Diagnostics.Process]$Process, [int]$TimeoutMs) {
    $deadline = (Get-NowMs) + $TimeoutMs
    while ((Get-NowMs) -lt $deadline) {
        $Process.Refresh()
        if ($Process.HasExited) { throw "Vaporwave exited during start-up (exit code $($Process.ExitCode))." }
        if ($Process.MainWindowHandle -ne [IntPtr]::Zero) { return $Process.MainWindowHandle }
        Start-Sleep -Milliseconds 100
    }
    throw "Vaporwave did not open its window within $TimeoutMs ms."
}

$scenarios = [System.Collections.Generic.List[object]]::new()
function Measure-Scenario([string]$Name, [scriptblock]$Action, [int]$SettleMs) {
    $from = Get-NowMs
    & $Action
    Start-Sleep -Milliseconds $SettleMs
    $scenarios.Add([pscustomobject]@{ Name = $Name; From = $from; To = (Get-NowMs) })
}

$recordSeconds = 30
$recorder = Start-Process -FilePath $recorderExe -ArgumentList $recordSeconds, "`"$csv`"" -PassThru -WindowStyle Hidden
# Reading Handle keeps the process handle open; without it ExitCode can be empty once the process has exited.
$null = $recorder.Handle
$app = $null
try {
    Start-Sleep -Milliseconds 800
    $app = Start-Process -FilePath $exe -ArgumentList '--noleave', '--topmost' -PassThru
    $null = $app.Handle
    $window = Wait-MainWindow $app 15000
    Start-Sleep -Seconds 3  # the library loads and the first frames settle
    $script:ui = [System.Windows.Automation.AutomationElement]::FromHandle($window)

    if ($null -ne (Find-Element 'Play')) { Invoke-Element 'Play' }
    Start-Sleep -Milliseconds 1500
    Measure-Scenario 'scroll Tracks' {
        $bounds = $script:ui.Current.BoundingRectangle
        $point = [VwPerfInput]::Point([int]($bounds.X + 600), [int]($bounds.Y + 400))
        $wheel = [VwPerfInput]::WheelDelta(-120)
        $end = (Get-NowMs) + 3000
        while ((Get-NowMs) -lt $end) {
            [VwPerfInput]::PostMessage($window, [VwPerfInput]::WM_MOUSEWHEEL, $wheel, $point) | Out-Null
            Start-Sleep -Milliseconds 30
        }
    } 300
    Measure-Scenario 'open Now Playing' { Invoke-Element 'Open the full-screen player' } 700
    Measure-Scenario 'queue panel opens' { Invoke-Element 'Queue and lyrics' } 700
    Measure-Scenario 'queue panel closes' { Invoke-Element 'Queue and lyrics' } 700
    Measure-Scenario 'close Now Playing' { Invoke-Element 'Close the full-screen player' } 500

    # Close the app the normal way (it saves into the scratch data folder), then let the recorder finish.
    $app.CloseMainWindow() | Out-Null
    if (-not $app.WaitForExit(10000)) { throw 'Vaporwave did not close within 10 s.' }
    if (-not $recorder.WaitForExit(($recordSeconds + 10) * 1000)) { throw 'framerec did not finish recording.' }
    if ($recorder.ExitCode -ne 0) { throw "framerec failed (exit code $($recorder.ExitCode))." }
}
finally {
    if ($null -ne $app -and -not $app.HasExited) { Stop-Process -Id $app.Id -Force }
    if (-not $recorder.HasExited) { Stop-Process -Id $recorder.Id -Force }
}

$rows = @(Import-Csv -LiteralPath $csv | ForEach-Object {
        [pscustomobject]@{ T = [double]$_.t_ms; Changed = [int]$_.changed }
    })
$format = '{0,-22} {1,6:N0} changes/s  median gap {2,5:N1} ms  worst {3,6:N1} ms  {4}'
$failed = $false
foreach ($s in $scenarios) {
    $changes = @($rows | Where-Object { $_.Changed -eq 1 -and $_.T -ge $s.From -and $_.T -le $s.To } |
            ForEach-Object { $_.T })
    if ($changes.Count -lt 3) {
        Write-Host ('{0,-22} no screen changes recorded' -f $s.Name) -ForegroundColor Red
        $failed = $true
        continue
    }
    $gaps = @(@(for ($i = 1; $i -lt $changes.Count; ++$i) { $changes[$i] - $changes[$i - 1] }) | Sort-Object)
    $activeSeconds = ($changes[-1] - $changes[0]) / 1000.0
    $fps = if ($activeSeconds -gt 0) { ($changes.Count - 1) / $activeSeconds } else { 0 }
    $worst = $gaps[-1]
    $median = $gaps[[int][Math]::Floor($gaps.Count / 2)]
    $ok = $fps -ge $MinFps -and $worst -le $MaxGapMs
    $verdict = if ($ok) { 'ok' } else { 'FAIL' }
    $colour = if ($ok) { 'Green' } else { 'Red' }
    Write-Host ($format -f $s.Name, $fps, $median, $worst, $verdict) -ForegroundColor $colour
    if (-not $ok) { $failed = $true }
}
if ($failed) { exit 1 }
exit 0
