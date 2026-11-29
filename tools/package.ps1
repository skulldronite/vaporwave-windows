# Makes a portable zip of the release build: Vaporwave.exe and the fonts next to it. Build first (bash build.sh).
$ErrorActionPreference = 'Stop'
$root = Resolve-Path "$PSScriptRoot\.."
$rel = "$root\build\Release"
if (-not (Test-Path "$rel\Vaporwave.exe")) { throw 'Build the Release x64 configuration first.' }
$stage = "$root\build\package\Vaporwave"
Remove-Item "$root\build\package" -Recurse -Force -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force $stage | Out-Null
Copy-Item "$rel\Vaporwave.exe" $stage
if (Test-Path "$rel/assets") { Copy-Item "$rel/assets" $stage -Recurse }
$zip = "$root\build\Vaporwave-portable.zip"
Remove-Item $zip -Force -ErrorAction SilentlyContinue
Compress-Archive -Path $stage -DestinationPath $zip
"{0}  {1:N1} MB" -f $zip, ((Get-Item $zip).Length / 1MB)
