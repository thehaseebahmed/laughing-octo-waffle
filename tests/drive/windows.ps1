# Runs the real program on Windows, takes pictures of it and drives it with real key events.
param([string]$Bin, [string]$Out)
$ErrorActionPreference = "Stop"
New-Item -ItemType Directory -Force $Out | Out-Null
$Out = (Resolve-Path $Out).Path; $Bin = (Resolve-Path $Bin).Path
Add-Type -AssemblyName System.Windows.Forms, System.Drawing
Add-Type @'
using System; using System.Text; using System.Runtime.InteropServices;
public static class Win {
    [DllImport("user32.dll")] public static extern void keybd_event(byte vk, byte scan, uint flags, UIntPtr extra);
    [DllImport("user32.dll")] public static extern void mouse_event(uint flags, int x, int y, int data, UIntPtr extra);
    [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern IntPtr FindWindowW(string cls, string title);
    [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr w);
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr w, out Rect r);
    public struct Rect { public int Left, Top, Right, Bottom; }
}
'@
function Fail($why) { Write-Output "FAILED: $why"; Get-Content "$Out\log.txt" -ErrorAction SilentlyContinue; if (!$app.HasExited) { $app.Kill() }; exit 1 }
function Press([byte]$vk) { [Win]::keybd_event($vk, 0, 0, [UIntPtr]::Zero); [Win]::keybd_event($vk, 0, 2, [UIntPtr]::Zero); Start-Sleep -Milliseconds 150 }

function Screen() {
    $b = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
    $shot = New-Object System.Drawing.Bitmap $b.Width, $b.Height
    [System.Drawing.Graphics]::FromImage($shot).CopyFromScreen($b.Location, [System.Drawing.Point]::Empty, $b.Size)
    $shot
}

$before = Screen

# Starts the program and waits for its panel.
function Open-Panel([string[]]$with) {
    $start = @{ FilePath = $Bin; RedirectStandardError = "$Out\log.txt"; RedirectStandardOutput = "$Out\answer.txt"; PassThru = $true; NoNewWindow = $true }
    if ($with) { $start.ArgumentList = $with }
    $script:app = Start-Process @start
    $null = $app.Handle  # without this, PowerShell forgets the exit code
    $script:win = [IntPtr]::Zero
    for ($i = 0; $i -lt 100; $i++) {
        $script:win = [Win]::FindWindowW("BloodUiWindowClass", "Orlok")
        if ($win -ne [IntPtr]::Zero -and [Win]::IsWindowVisible($win)) { break }
        Start-Sleep -Milliseconds 100
    }
    if ($win -eq [IntPtr]::Zero) { Fail "the panel never appeared" }
    Start-Sleep 1
}
function Ended($how) {
    if (-not $app.WaitForExit(5000)) { Fail "$how did not close it" }
    if ($app.ExitCode -ne 0) { Fail "it ended with code $($app.ExitCode)" }
}
function Shot($name) { Start-Sleep -Milliseconds 400; $s = Screen; $s.Save("$Out\$name.png"); $s }

Open-Panel demo
$shot = Shot "1-open"
$r = New-Object Win+Rect
$null = [Win]::GetWindowRect($win, [ref]$r)
"$($r.Right - $r.Left) x $($r.Bottom - $r.Top) at $($r.Left),$($r.Top)" | Tee-Object "$Out\window.txt"
if (($r.Right - $r.Left) -ne 750 -or ($r.Bottom - $r.Top) -ne 475) { Fail "wrong size" }
$work = [System.Windows.Forms.Screen]::PrimaryScreen.WorkingArea
if ([Math]::Abs($r.Left - ($work.Width - 750) / 2) -gt 1 -or [Math]::Abs($r.Top - $work.Height * 0.18) -gt 1) { Fail "not centred and 18% down" }
if ([Win]::GetForegroundWindow() -ne $win) { Fail "the panel has no keyboard focus" }
# What was on the screen before still shows at the panel's square corners, so they are round.
foreach ($at in @(@(2, 2), @(747, 2), @(2, 472), @(747, 472))) {
    $x = $r.Left + $at[0]; $y = $r.Top + $at[1]
    if ($shot.GetPixel($x, $y) -ne $before.GetPixel($x, $y)) { Fail "something fills the panel's corner at $x,$y" }
}
# The mouse: rows light up under it, and the wheel scrolls.
$null = [Win]::SetCursorPos($r.Left + 300, $r.Top + 180); Start-Sleep -Milliseconds 100
$null = [Win]::SetCursorPos($r.Left + 320, $r.Top + 186)
$null = Shot "2-hover"
for ($i = 0; $i -lt 3; $i++) { [Win]::mouse_event(0x0800, 0, 0, -120, [UIntPtr]::Zero); Start-Sleep -Milliseconds 100 }
$null = Shot "3-scrolled"
$null = [Win]::SetCursorPos(5, 5)
# The keyboard: search, move, open the actions, close them, and open what is selected.
Press 0x43; Press 0x41; Press 0x28
$null = Shot "4-search"
[Win]::keybd_event(0x11, 0, 0, [UIntPtr]::Zero); Press 0x4B; [Win]::keybd_event(0x11, 0, 2, [UIntPtr]::Zero)
$null = Shot "5-actions"
Press 0x1B; Press 0x0D
Ended "Return"
if ((Get-Content "$Out\answer.txt") -notcontains "app.Calendar") { Get-Content "$Out\answer.txt"; Fail "Return did not open what was selected" }

# The icon that Explorer and the taskbar show.
$icon = [System.Drawing.Icon]::ExtractAssociatedIcon($Bin).ToBitmap()
$icon.Save("$Out\icon.png")
$red = 0
for ($x = 0; $x -lt $icon.Width; $x++) { for ($y = 0; $y -lt $icon.Height; $y++) { $p = $icon.GetPixel($x, $y); if ($p.R -gt 180 -and $p.G -lt 80 -and $p.B -lt 100) { $red++ } } }
if ($red -lt 100) { Fail "the program does not have its icon ($red red pixels)" }

# Real apps.
& $Bin apps | Out-File -Encoding utf8 "$Out\apps.txt"
Get-Content "$Out\apps.txt" | Select-Object -First 60
if (-not (Select-String -Quiet "^Notepad`t" "$Out\apps.txt")) { Fail "it did not find Notepad" }
$running = @(Get-Process notepad -ErrorAction SilentlyContinue).Count
Open-Panel
foreach ($key in 0x4E, 0x4F, 0x54, 0x45, 0x50, 0x41, 0x44) { Press $key }
$null = Shot "6-apps"
Press 0x0D
Ended "Opening an app"
for ($i = 0; $i -lt 50 -and @(Get-Process notepad -ErrorAction SilentlyContinue).Count -le $running; $i++) { Start-Sleep -Milliseconds 100 }
if (@(Get-Process notepad -ErrorAction SilentlyContinue).Count -le $running) { Fail "Notepad did not open" }
Start-Sleep 1
$null = Shot "7-opened"
Stop-Process -Name notepad -ErrorAction SilentlyContinue

# Icons that Windows draws.
Open-Panel
foreach ($key in 0x57, 0x49, 0x4E) { Press $key }
$null = Shot "8-icon"
Press 0x1B; Press 0x1B
Ended "Escape"

Open-Panel
Press 0x1B
Ended "Escape"
Write-Output "drove the real window: opens, takes focus, hovers, scrolls, searches, opens a menu, runs a row, finds and opens an app, closes on Escape"
