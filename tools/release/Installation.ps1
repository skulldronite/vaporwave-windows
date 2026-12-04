Import-Module (Join-Path $PSHOME 'Modules\Microsoft.PowerShell.Utility') -ErrorAction Stop
# Shared installation helpers. All filesystem and registry operations are constrained to owned entries.
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

function Get-InstallPath([string]$Path) {
    $full = [IO.Path]::GetFullPath($Path).TrimEnd([IO.Path]::DirectorySeparatorChar)
    if ($full -eq [IO.Path]::GetPathRoot($full).TrimEnd('\') -or
        $full -eq [IO.Path]::GetFullPath($env:USERPROFILE).TrimEnd('\') -or
        $full -eq [IO.Path]::GetFullPath($env:LOCALAPPDATA).TrimEnd('\')) {
        throw 'Choose a dedicated installation folder, never a drive or profile root.'
    }
    return $full
}

function Get-PayloadPath([string]$Root, [string]$Relative) {
    if ([IO.Path]::IsPathRooted($Relative) -or $Relative.Contains(':')) { throw 'Absolute payload path rejected.' }
    $base = [IO.Path]::GetFullPath($Root).TrimEnd('\')
    if ((Test-Path -LiteralPath $base) -and
        ((Get-Item -LiteralPath $base -Force).Attributes -band [IO.FileAttributes]::ReparsePoint)) {
        throw 'The payload root must not be a link.'
    }
    $full = [IO.Path]::GetFullPath((Join-Path $base $Relative))
    if (-not $full.StartsWith($base + '\', [StringComparison]::OrdinalIgnoreCase)) {
        throw 'Payload path escapes its installation folder.'
    }
    $parent = $full
    while ($parent.Length -gt $base.Length) {
        if ((Test-Path -LiteralPath $parent) -and
            ((Get-Item -LiteralPath $parent -Force).Attributes -band [IO.FileAttributes]::ReparsePoint)) {
            throw 'Payload files and directories must not be links.'
        }
        $parent = Split-Path -Parent $parent
    }
    return $full
}

function Remove-OwnedTree([string]$Path, [string]$Parent) {
    $full = [IO.Path]::GetFullPath($Path)
    $allowed = [IO.Path]::GetFullPath($Parent).TrimEnd('\') + '\'
    if (-not $full.StartsWith($allowed, [StringComparison]::OrdinalIgnoreCase)) {
        throw 'Refusing removal outside the verified installation parent.'
    }
    if ((Get-Item -LiteralPath $full -Force).Attributes -band [IO.FileAttributes]::ReparsePoint) {
        throw 'Refusing recursive removal of a linked installation.'
    }
    if (@(Get-ChildItem -LiteralPath $full -Recurse -Force | Where-Object {
        $_.Attributes -band [IO.FileAttributes]::ReparsePoint
    }).Count -gt 0) { throw 'Refusing recursive removal through linked contents.' }
    Remove-Item -LiteralPath $full -Recurse -Force
}

function Set-InstallRegistryString([string]$Key, [string]$Name, [string]$Value) {
    $existing = [Microsoft.Win32.Registry]::CurrentUser.OpenSubKey($Key)
    $oldValue = $null
    $oldKind = 'String'
    $existed = $false
    if ($null -ne $existing) {
        try {
            $existed = $Name -in $existing.GetValueNames()
            if ($existed) {
                $oldKind = $existing.GetValueKind($Name).ToString()
                $oldValue = $existing.GetValue($Name, $null,
                    [Microsoft.Win32.RegistryValueOptions]::DoNotExpandEnvironmentNames)
            }
        } finally { $existing.Dispose() }
    }
    $entry = @{ key = $Key; name = $Name; expected = $Value; existed = $existed;
                oldKind = $oldKind; oldValue = $oldValue }
    $target = [Microsoft.Win32.Registry]::CurrentUser.CreateSubKey($Key)
    try { $target.SetValue($Name, $Value, [Microsoft.Win32.RegistryValueKind]::String) }
    finally { $target.Dispose() }
    return [pscustomobject]$entry
}

function Register-Installation([string]$Directory, [string]$Version, $Previous) {
    $command = '"' + (Join-Path $Directory 'Vaporwave.exe') + '" "%1"'
    $prog = 'Software\Classes\Vaporwave.AudioFile'
    $caps = 'Software\Vaporwave\Capabilities'
    $uninstall = 'Software\Microsoft\Windows\CurrentVersion\Uninstall\Vaporwave'
    $items = [Collections.Generic.List[object]]::new()
    $items.Add(@($prog, '', 'Audio file'))
    $items.Add(@(($prog + '\shell\open\command'), '', $command))
    $items.Add(@(($prog + '\DefaultIcon'), '', ('"' + (Join-Path $Directory 'Vaporwave.exe') + '",0')))
    $items.Add(@($caps, 'ApplicationName', 'Vaporwave'))
    $items.Add(@($caps, 'ApplicationDescription', 'A music player for your own audio files'))
    $items.Add(@('Software\RegisteredApplications', 'Vaporwave', $caps))
    $items.Add(@($uninstall, 'DisplayName', 'Vaporwave'))
    $items.Add(@($uninstall, 'DisplayVersion', $Version))
    $items.Add(@($uninstall, 'InstallLocation', $Directory))
    $items.Add(@($uninstall, 'UninstallString', ('powershell.exe -NoProfile -ExecutionPolicy Bypass -File "' +
        (Join-Path $Directory 'Uninstall.ps1') + '"')))
    foreach ($extension in '.mp3', '.flac', '.wav', '.m4a', '.ogg', '.aac', '.mp4', '.wma', '.oga') {
        $items.Add(@(($caps + '\FileAssociations'), $extension, 'Vaporwave.AudioFile'))
        $items.Add(@(('Software\Classes\' + $extension + '\OpenWithProgids'), 'Vaporwave.AudioFile', ''))
    }
    $written = [Collections.Generic.List[object]]::new()
    $baseline = [Collections.Generic.List[object]]::new()
    try {
        foreach ($item in $items) {
            $old = $null
            if ($null -ne $Previous) {
                $old = @($Previous.registry | Where-Object { $_.key -eq $item[0] -and $_.name -eq $item[1] }) |
                    Select-Object -First 1
            }
            if ($null -ne $old) {
                $current = [Microsoft.Win32.Registry]::CurrentUser.OpenSubKey($old.key)
                if ($null -ne $current) {
                    try {
                        $value = $current.GetValue($old.name, $null)
                        if ($null -ne $value -and $value -ne $old.expected) {
                            throw 'An installation registry value changed; preserve it before upgrading.'
                        }
                    } finally { $current.Dispose() }
                }
            }
            $entry = Set-InstallRegistryString $item[0] $item[1] $item[2]
            $written.Add($entry)
            if ($null -eq $old) { $baseline.Add($entry) }
            else {
                $baseline.Add([pscustomobject]@{ key = $entry.key; name = $entry.name; expected = $entry.expected;
                    existed = $old.existed; oldKind = $old.oldKind; oldValue = $old.oldValue })
            }
        }
    } catch {
        Restore-InstallationRegistry $written.ToArray()
        throw
    }
    return [pscustomobject]@{ entries = $baseline.ToArray(); rollback = $written.ToArray() }
}

function Test-OwnedRegistryEntry($Entry) {
    $names = @{
        'Software\Classes\Vaporwave.AudioFile' = @('')
        'Software\Classes\Vaporwave.AudioFile\shell\open\command' = @('')
        'Software\Classes\Vaporwave.AudioFile\DefaultIcon' = @('')
        'Software\Vaporwave\Capabilities' = @('ApplicationName', 'ApplicationDescription')
        'Software\RegisteredApplications' = @('Vaporwave')
        'Software\Microsoft\Windows\CurrentVersion\Uninstall\Vaporwave' =
            @('DisplayName', 'DisplayVersion', 'InstallLocation', 'UninstallString')
    }
    $extensions = @('.mp3', '.flac', '.wav', '.m4a', '.ogg', '.aac', '.mp4', '.wma', '.oga')
    if ($Entry.key -eq 'Software\Vaporwave\Capabilities\FileAssociations') {
        return $Entry.name -in $extensions
    }
    foreach ($extension in $extensions) {
        if ($Entry.key -eq "Software\Classes\$extension\OpenWithProgids") {
            return $Entry.name -eq 'Vaporwave.AudioFile'
        }
    }
    return $names.ContainsKey($Entry.key) -and $Entry.name -in $names[$Entry.key]
}

function Get-RegistryData([string]$Key, [string]$Name) {
    $record = [pscustomobject]@{ exists = $false; kind = ''; value = $null }
    $handle = [Microsoft.Win32.Registry]::CurrentUser.OpenSubKey($Key)
    if ($null -eq $handle) { return $record }
    try {
        if ($Name -in $handle.GetValueNames()) {
            $record.exists = $true
            $record.kind = $handle.GetValueKind($Name).ToString()
            $record.value = $handle.GetValue($Name, $null,
                [Microsoft.Win32.RegistryValueOptions]::DoNotExpandEnvironmentNames)
        }
    } finally { $handle.Dispose() }
    return $record
}

function Get-OriginalRegistryData($Entry) {
    $record = [pscustomobject]@{ exists = [bool]$Entry.existed; kind = ''; value = $null }
    if (-not $record.exists) { return $record }
    $kind = [Microsoft.Win32.RegistryValueKind][Enum]::Parse(
        [Microsoft.Win32.RegistryValueKind], $Entry.oldKind)
    $record.kind = $kind.ToString()
    $record.value = switch ($kind) {
        'DWord' { [int]$Entry.oldValue }
        'QWord' { [long]$Entry.oldValue }
        'None' { ,([byte[]]$Entry.oldValue) }
        'Binary' { ,([byte[]]$Entry.oldValue) }
        'MultiString' { ,([string[]]$Entry.oldValue) }
        'String' { [string]$Entry.oldValue }
        'ExpandString' { [string]$Entry.oldValue }
        default { throw 'Unsupported original registry value kind.' }
    }
    return $record
}

function Test-SameRegistryData($Actual, $Expected) {
    if ($Actual.exists -ne $Expected.exists) { return $false }
    if (-not $Actual.exists) { return $true }
    if ($Actual.kind -ne $Expected.kind) { return $false }
    $actualJson = ConvertTo-Json -InputObject $Actual.value -Depth 10 -Compress
    $expectedJson = ConvertTo-Json -InputObject $Expected.value -Depth 10 -Compress
    return $actualJson -ceq $expectedJson
}

function Restore-InstallationRegistry([object[]]$Entries) {
    # Validate every original type and current value before making any changes. A retry can safely
    # resume a partially completed rollback: values already equal to the baseline need no write.
    $changes = [Collections.Generic.List[object]]::new()
    foreach ($entry in $Entries) {
        if (-not (Test-OwnedRegistryEntry $entry)) { throw 'Unexpected registry entry in installation manifest.' }
        $original = Get-OriginalRegistryData $entry
        $current = Get-RegistryData $entry.key $entry.name
        $expected = [pscustomobject]@{ exists = $true; kind = 'String'; value = [string]$entry.expected }
        if (Test-SameRegistryData $current $original) { continue }
        if (-not (Test-SameRegistryData $current $expected)) {
            throw "Registry entry changed since installation; preserved: $($entry.key)"
        }
        $changes.Add([pscustomobject]@{ entry = $entry; original = $original })
    }
    foreach ($change in $changes) {
        $entry = $change.entry
        $original = $change.original
        $key = [Microsoft.Win32.Registry]::CurrentUser.OpenSubKey($entry.key, $true)
        if ($null -eq $key) { throw 'Registry key disappeared during rollback; retry after resolving the change.' }
        try {
            if ($original.exists) {
                $kind = [Microsoft.Win32.RegistryValueKind][Enum]::Parse(
                    [Microsoft.Win32.RegistryValueKind], $original.kind)
                $key.SetValue($entry.name, $original.value, $kind)
            } else { $key.DeleteValue($entry.name, $false) }
        } finally { $key.Dispose() }
    }
}
