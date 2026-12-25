# Installs what pack-release.sh made as a person would, with the pasted line, then updates it, spoils it and removes it.
# It puts Orlok among the real programs of this person, so it only runs in CI.
# usage: windows.ps1 -Release DIR -Out DIR -With powershell|pwsh
param([Parameter(Mandatory)][string]$Release, [Parameter(Mandatory)][string]$Out, [string]$With = 'powershell')
$ErrorActionPreference = 'Stop'
if (-not $env:CI) { Write-Output "not on a person's own computer"; exit 0 }
Set-Location "$PSScriptRoot\..\.."
$null = New-Item -ItemType Directory -Force $Out; $Out = (Resolve-Path $Out).Path
$work = Join-Path $env:TEMP "orlok-install-test-$With"
foreach ($d in 'good', 'bad', 'empty') { $null = New-Item -ItemType Directory -Force "$work\$d" }
Copy-Item "$Release\Orlok-*.zip", install.ps1, install.sh "$work\good"
$sums = Get-ChildItem "$work\good" -File | Where-Object Name -ne SHA256SUMS.txt | ForEach-Object { "$((Get-FileHash $_).Hash.ToLower())  $($_.Name)" }
[IO.File]::WriteAllText("$work\good\SHA256SUMS.txt", ($sums -join "`n") + "`n")
Copy-Item "$work\good\*" "$work\bad"
Get-ChildItem "$work\bad\Orlok-*.zip" | ForEach-Object { Add-Content $_ 'x' }

$port = if ($With -eq 'pwsh') { 8794 } else { 8793 }
$server = Start-Process python -ArgumentList '-m', 'http.server', $port, '--bind', '127.0.0.1', '--directory', "`"$work`"" -PassThru -WindowStyle Hidden
$at = "http://127.0.0.1:$port"
$script:said = ''
function Fail($why) { Write-Output "FAILED: $why"; Write-Output $script:said; Stop-Process -Id $server.Id -ErrorAction SilentlyContinue; exit 1 }
for ($i = 0; $i -lt 50; $i++) { try { $null = Invoke-WebRequest -UseBasicParsing "$at/good/SHA256SUMS.txt"; break } catch { Start-Sleep -Milliseconds 200 } }

$dir = "$env:LOCALAPPDATA\Programs\Orlok"; $exe = "$dir\orlok.exe"
$link = "$env:APPDATA\Microsoft\Windows\Start Menu\Programs\Orlok.lnk"
$listed = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\Orlok'
if (Test-Path $exe) { Fail 'there is an Orlok already' }

# What a person pastes, in a window of its own as they have it: no profile of ours, and the policy that Windows has.
function Paste($where, $quiet = '') {
    $env:ORLOK_FROM = "$at/$where"; $env:ORLOK_QUIET = $quiet
    $log = "$work\said.txt"
    $p = Start-Process $With -ArgumentList '-NoProfile', '-NonInteractive', '-Command', "`"irm $at/good/install.ps1 | iex`"" -Wait:$false -PassThru -NoNewWindow -RedirectStandardOutput $log -RedirectStandardError "$log.err"
    $null = $p.Handle # or the code is lost
    if (-not $p.WaitForExit(120000)) { Fail 'it did not end' }
    $script:said = (Get-Content -Raw $log, "$log.err") -join "`n"
    $p.ExitCode -eq 0
}
function Running { @(Get-Process orlok -ErrorAction SilentlyContinue) }
function Wait-For($what, $why) { for ($i = 0; $i -lt 100; $i++) { if (& $what) { return }; Start-Sleep -Milliseconds 100 }; Fail $why }

Write-Output "-- $With $(& $With -NoProfile -Command '$PSVersionTable.PSVersion.ToString()'): nothing happens with a wrong file or no release"
if (Paste 'bad') { Fail 'it installed a file with a wrong checksum' }
if ($script:said -notmatch 'is not what the release') { Fail 'it did not say what is wrong' }
if (Paste 'empty') { Fail 'it went on without a release' }
if (Test-Path $dir) { Fail 'something was installed after all' }

Write-Output '-- the first time: it is there and open'
if (-not (Paste 'good')) { Fail 'it did not install' }
Write-Output $script:said
Wait-For { (Running).Count -eq 1 } 'it did not start'
if ((Running)[0].Path -ne $exe) { Fail "another copy runs: $((Running)[0].Path)" }
# What a browser marks as a download is what SmartScreen warns about. This shows whether the script's files are marked.
$marked = @(Get-ChildItem $dir -Recurse -File | Where-Object { Get-Item $_.FullName -Stream Zone.Identifier -ErrorAction SilentlyContinue })
Write-Output "files marked as downloaded: $($marked.Count)"
if ($marked.Count) { Fail 'Windows would warn about it' }
if (-not (Test-Path $link)) { Fail 'it is not in the Start menu' }
if ((New-Object -ComObject WScript.Shell).CreateShortcut($link).TargetPath -ne $exe) { Fail 'the Start menu opens something else' }
Start-Sleep 3
Add-Type -AssemblyName System.Windows.Forms, System.Drawing
$b = [Windows.Forms.Screen]::PrimaryScreen.Bounds; $shot = New-Object Drawing.Bitmap $b.Width, $b.Height
[Drawing.Graphics]::FromImage($shot).CopyFromScreen($b.Location, [Drawing.Point]::Empty, $b.Size); $shot.Save("$Out\60-installed-$With.png")

Write-Output '-- again: an update, which keeps the settings'
$settings = (& $exe settings | Out-String).Trim(); Wait-For { Test-Path $settings } 'it wrote no settings'
$before = (Running)[0].Id; Set-Content "$dir\from-before.txt" 'old'
if (-not (Paste 'good')) { Fail 'it did not update' }
if ($script:said -notmatch 'with your shortcut and settings') { Fail 'it did not see that this is an update' }
Wait-For { (Running).Count -eq 1 } 'it did not start again'
if ((Running)[0].Id -eq $before) { Fail 'the old one still runs' }
if (-not (Test-Path $settings)) { Fail 'it lost the settings' }
if (Test-Path "$dir\from-before.txt") { Fail 'a file of the old version stayed' }

Write-Output '-- removed, as Installed apps does it'
$line = (Get-ItemProperty $listed).UninstallString; Write-Output $line
$env:ORLOK_FROM = ''
cmd /c "$line"
if ($LASTEXITCODE) { Fail 'it did not uninstall' }
if ((Running).Count) { Fail 'it still runs' }
foreach ($p in $dir, $link, $listed) { if (Test-Path $p) { Fail "it left $p" } }
if (-not (Test-Path $settings)) { Fail 'it took the settings too' }
Remove-Item -LiteralPath (Split-Path $settings) -Recurse -Force
Stop-Process -Id $server.Id -ErrorAction SilentlyContinue
Write-Output "installer with ${With}: all steps passed"
exit 0
