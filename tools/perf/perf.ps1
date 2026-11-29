# Frame-rate regression run: opens the real app on a test library, scrolls the Tracks page, opens / closes Now Playing and the
# queue panel, records every frame Windows composes (framerec.exe, Windows.Graphics.Capture) and fails when a scenario drops
# under its limit.
#   powershell -ExecutionPolicy Bypass -File tools\perf\perf.ps1 [-DataDir <folder with library_cache.json + state.json>] [-MinFps 100]
# The window is kept on top and only its own region of the primary monitor is recorded as "changed / not changed" (no pictures kept).
param(
    [string]$DataDir = "$env:LOCALAPPDATA\Vaporwave",
    [double]$MinFps = 100,                       # screen changes per second while an animation / scroll runs (display at 144 Hz)
    [double]$MaxGapMs = 40                       # longest gap between two changes inside a scenario
)
$ErrorActionPreference = 'Stop'
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$root = Resolve-Path "$here\..\.."
$exe = "$root\build\Release\Vaporwave.exe"
$work = Join-Path $env:TEMP 'vw-perf'
New-Item -ItemType Directory -Force $work | Out-Null

# a scratch copy of the data so the run never changes the user's library or settings
$data = "$work\data"
New-Item -ItemType Directory -Force $data | Out-Null
foreach ($f in 'library_cache.json', 'state.json') { if (Test-Path "$DataDir\$f") { Copy-Item "$DataDir\$f" $data -Force } }
$env:VAPORWAVE_DATA_DIR = $data
$env:VW_NOREG = '1'

# build the recorder once
$rec = "$here\framerec.exe"
if (-not (Test-Path $rec)) {
    $vcvars = 'C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat'
    cmd /c "`"$vcvars`" >nul && cd /d `"$here`" && cl /nologo /O2 /EHsc /std:c++17 /await- framerec.cpp /link user32.lib /out:framerec.exe" | Out-Null
}

Add-Type -AssemblyName UIAutomationClient, UIAutomationTypes
Add-Type -TypeDefinition @'
using System; using System.Runtime.InteropServices;
public static class PF {
  [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
  public static IntPtr Pt(int x, int y) { return (IntPtr)((y << 16) | (x & 0xFFFF)); }
}
'@
function NowMs { [Diagnostics.Stopwatch]::GetTimestamp() * 1000.0 / [Diagnostics.Stopwatch]::Frequency }

$csv = "$work\frames.csv"
$recProc = Start-Process $rec -ArgumentList 30, "`"$csv`"" -PassThru -WindowStyle Hidden
Start-Sleep -Milliseconds 800
$p = Start-Process $exe -ArgumentList '--noleave', '--topmost' -PassThru
Start-Sleep -Seconds 4
$p.Refresh(); $h = $p.MainWindowHandle
$ui = [System.Windows.Automation.AutomationElement]::FromHandle($h)
function Find($name) { $ui.FindFirst([System.Windows.Automation.TreeScope]::Descendants, (New-Object System.Windows.Automation.PropertyCondition([System.Windows.Automation.AutomationElement]::NameProperty, $name))) }
function Invoke($name) { $e = Find $name; if ($e) { $e.GetCurrentPattern([System.Windows.Automation.InvokePattern]::Pattern).Invoke() } else { throw "no element named '$name'" } }

$scenarios = @()
function Scenario($name, [scriptblock]$act, [int]$ms) {
    $t0 = NowMs
    & $act
    Start-Sleep -Milliseconds $ms
    $script:scenarios += [pscustomobject]@{ Name = $name; From = $t0; To = NowMs }
}

if (Find 'Play') { Invoke 'Play' }
Start-Sleep -Milliseconds 1500
Scenario 'scroll Tracks' {
    $r = New-Object System.Windows.Rect
    $rect = $ui.Current.BoundingRectangle
    $pt = [PF]::Pt(600, 400)
    $end = (NowMs) + 3000
    while ((NowMs) -lt $end) { [PF]::PostMessage($h, 0x20A, [IntPtr]((-120 -band 0xFFFF) -shl 16), [PF]::Pt([int]($rect.X + 600), [int]($rect.Y + 400))) | Out-Null; Start-Sleep -Milliseconds 30 }
} 300
Scenario 'open Now Playing' { Invoke 'Open the full-screen player' } 700
Scenario 'queue panel opens' { Invoke 'Queue and lyrics' } 700
Scenario 'queue panel closes' { Invoke 'Queue and lyrics' } 700
Scenario 'close Now Playing' { Invoke 'Close the full-screen player' } 500
Stop-Process -Id $p.Id
$recProc.WaitForExit(40000) | Out-Null

$rows = Import-Csv $csv | ForEach-Object { [pscustomobject]@{ t = [double]$_.t_ms; c = [int]$_.changed } }
$fail = $false
foreach ($s in $scenarios) {
    $ch = @($rows | Where-Object { $_.c -eq 1 -and $_.t -ge $s.From -and $_.t -le $s.To } | ForEach-Object { $_.t })
    if ($ch.Count -lt 3) { Write-Host ("{0,-22} no screen changes recorded" -f $s.Name) -ForegroundColor Red; $fail = $true; continue }
    $gaps = @(for ($i = 1; $i -lt $ch.Count; ++$i) { $ch[$i] - $ch[$i - 1] }) | Sort-Object
    $activeSec = ($ch[-1] - $ch[0]) / 1000.0
    $fps = if ($activeSec -gt 0) { ($ch.Count - 1) / $activeSec } else { 0 }
    $worst = $gaps[-1]; $median = $gaps[[int]($gaps.Count / 2)]
    $ok = $fps -ge $MinFps -and $worst -le $MaxGapMs
    Write-Host ("{0,-22} {1,6:N0} changes/s  median gap {2,5:N1} ms  worst {3,6:N1} ms  {4}" -f $s.Name, $fps, $median, $worst, $(if ($ok) { 'ok' } else { 'FAIL' })) -ForegroundColor $(if ($ok) { 'Green' } else { 'Red' })
    if (-not $ok) { $fail = $true }
}
exit $(if ($fail) { 1 } else { 0 })
