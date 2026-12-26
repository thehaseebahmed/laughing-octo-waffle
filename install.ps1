# Installs Orlok for the person who runs it, on Windows. Run it again to update.
#
#   irm https://orlok.thehaseebahmed.com/install.ps1 | iex
#
# It needs no administrator. Windows lists Orlok under Installed apps, where it can be removed. Settings stay.
# $env:ORLOK_FROM is another place to download from, and with $env:ORLOK_QUIET = 1 it does not open Orlok.
param([switch]$Uninstall)

# A block of its own, so that nothing here changes the window it was pasted into, and half a download does nothing.
& {
    param([bool]$Uninstall)
    $ErrorActionPreference = 'Stop'
    $ProgressPreference = 'SilentlyContinue' # the bar makes downloads many times slower in Windows PowerShell
    $from = if ($env:ORLOK_FROM) { $env:ORLOK_FROM } else { 'https://github.com/thehaseebahmed/laughing-octo-waffle/releases/latest/download' }
    $dir = Join-Path $env:LOCALAPPDATA 'Programs\Orlok'
    $exe = Join-Path $dir 'orlok.exe'
    $link = Join-Path $env:APPDATA 'Microsoft\Windows\Start Menu\Programs\Orlok.lnk'
    $listed = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\Orlok'

    function Get-File($name, $to) { Invoke-WebRequest -UseBasicParsing -Uri "$from/$name" -OutFile $to }

    # These two do without PowerShell's own commands for it: a Windows PowerShell that was started from PowerShell 7 has neither.
    function Get-Sum($file) {
        $sha = [Security.Cryptography.SHA256]::Create(); $stream = [IO.File]::OpenRead($file)
        try { ([BitConverter]::ToString($sha.ComputeHash($stream)) -replace '-', '').ToLower() } finally { $stream.Dispose(); $sha.Dispose() }
    }
    function Expand-Zip($file, $to) {
        Add-Type -AssemblyName System.IO.Compression.FileSystem
        [IO.Compression.ZipFile]::ExtractToDirectory($file, $to)
    }

    function Get-Running {
        $session = (Get-Process -Id $PID).SessionId
        @(Get-Process -Name orlok -ErrorAction SilentlyContinue | Where-Object { $_.SessionId -eq $session })
    }

    # Asks the running copy to end, and waits for it.
    function Stop-Orlok($program) {
        if ((Get-Running).Count -eq 0) { return }
        & $program quit | Out-Null
        for ($i = 0; $i -lt 50; $i++) { if ((Get-Running).Count -eq 0) { return }; Start-Sleep -Milliseconds 100 }
        throw 'Orlok is still running. Quit it from its icon beside the clock, then run this again.'
    }

    if ($Uninstall) {
        if (-not (Test-Path $exe)) { throw "There is no Orlok in $dir." }
        $settings = Split-Path ((& $exe settings | Out-String).Trim())
        Stop-Orlok $exe
        & $exe unhook | Out-Null
        Remove-Item -LiteralPath $dir -Recurse -Force
        if (Test-Path $link) { Remove-Item -LiteralPath $link -Force }
        if (Test-Path $listed) { Remove-Item -LiteralPath $listed -Recurse -Force }
        Write-Host "Removed Orlok. Your settings are still in $settings"
        return
    }

    if (-not [Environment]::Is64BitOperatingSystem) { throw 'Orlok needs 64-bit Windows.' }
    [Net.ServicePointManager]::SecurityProtocol = [Net.ServicePointManager]::SecurityProtocol -bor [Net.SecurityProtocolType]::Tls12
    $work = Join-Path ([IO.Path]::GetTempPath()) ('orlok-' + [Guid]::NewGuid().ToString('N'))
    $null = New-Item -ItemType Directory -Path $work
    try {
        try { Get-File 'SHA256SUMS.txt' "$work\sums.txt" } catch { throw "There is no release to download at $from. $($_.Exception.Message)" }
        $sums = @{}
        foreach ($line in Get-Content "$work\sums.txt") { if ($line -match '^([0-9a-f]{64}) [ *]([0-9A-Za-z._-]+)$') { $sums[$Matches[2]] = $Matches[1] } }
        $zip = @($sums.Keys | Where-Object { $_ -match '^Orlok-[0-9A-Za-z.]+-windows-x64\.zip$' })[0]
        if (-not $zip) { throw 'The newest release has nothing for Windows.' }
        $version = $zip -replace '^Orlok-', '' -replace '-windows-x64\.zip$', ''
        Write-Host "Downloading Orlok $version"
        # This script comes along, to remove Orlok later.
        foreach ($name in $zip, 'install.ps1') {
            Get-File $name "$work\$name"
            if ((Get-Sum "$work\$name") -ne $sums[$name]) { throw "$name is not what the release says it is, so nothing was installed." }
        }
        Expand-Zip "$work\$zip" "$work\new"
        $new = "$work\new\Orlok"
        Copy-Item -LiteralPath "$work\install.ps1" -Destination $new
        if ((& "$new\orlok.exe" --version | Out-String).Trim() -ne "orlok $version") { throw 'Windows did not let Orlok start, so it was not installed. Where Smart App Control is on, it refuses programs that are not signed.' }

        $first = -not (Test-Path $exe)
        $others = @(Get-Running | ForEach-Object { if ($_.Path) { Split-Path $_.Path } } | Where-Object { $_ -ne $dir })
        Stop-Orlok "$new\orlok.exe"
        $null = New-Item -ItemType Directory -Force -Path (Split-Path $dir)
        # The old one waits in the work folder until the new one is there.
        if (Test-Path $dir) { Move-Item -LiteralPath $dir -Destination "$work\old" }
        try { Copy-Item -LiteralPath $new -Destination $dir -Recurse }
        catch {
            if (Test-Path "$work\old") { Copy-Item -Path "$work\old\*" -Destination $dir -Recurse -Force }
            throw
        }

        $shell = New-Object -ComObject WScript.Shell
        $s = $shell.CreateShortcut($link)
        $s.TargetPath = $exe; $s.WorkingDirectory = $dir; $s.Description = 'Open apps from the keyboard'
        $s.Save()
        $null = New-Item -Path $listed -Force
        $size = [int]((Get-ChildItem -LiteralPath $dir -Recurse -File | Measure-Object -Property Length -Sum).Sum / 1KB)
        $words = @{
            DisplayName = 'Orlok'; DisplayVersion = $version; DisplayIcon = $exe; InstallLocation = $dir; Publisher = 'Orlok (not signed)'
            UninstallString = "powershell.exe -NoProfile -ExecutionPolicy Bypass -File `"$dir\install.ps1`" -Uninstall"
        }
        foreach ($k in $words.Keys) { $null = New-ItemProperty -Path $listed -Name $k -Value $words[$k] -Force }
        foreach ($k in @{ EstimatedSize = $size; NoModify = 1; NoRepair = 1 }.GetEnumerator()) { $null = New-ItemProperty -Path $listed -Name $k.Key -Value $k.Value -PropertyType DWord -Force }

        Write-Host "Installed Orlok $version in $dir"
        foreach ($o in $others) { Write-Host "There is another copy of Orlok in $o. This one does not need it." }
        if ($env:ORLOK_QUIET) { return }
        # With its welcome the first time, and quietly after that.
        if ($first -and -not $others) {
            Start-Process -FilePath $exe
            Write-Host 'Orlok is open. Its window asks which shortcut you want.'
        } else {
            Start-Process -FilePath $exe -ArgumentList 'start'
            Write-Host 'Orlok is running, with your shortcut and settings.'
        }
    } finally {
        Remove-Item -LiteralPath $work -Recurse -Force -ErrorAction SilentlyContinue
    }
} ([bool]$Uninstall)
