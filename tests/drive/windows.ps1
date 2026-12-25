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
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern IntPtr FindWindowW(string cls, string title);
    [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr w);
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr w, out Rect r);
    public struct Rect { public int Left, Top, Right, Bottom; }
}
'@
function Fail($why) { Write-Output "FAILED: $why"; Get-Content "$Out\log.txt" -ErrorAction SilentlyContinue; if (!$app.HasExited) { $app.Kill() }; exit 1 }
function Press([byte]$vk) { [Win]::keybd_event($vk, 0, 0, [UIntPtr]::Zero); [Win]::keybd_event($vk, 0, 2, [UIntPtr]::Zero) }

function Screen() {
    $b = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
    $shot = New-Object System.Drawing.Bitmap $b.Width, $b.Height
    [System.Drawing.Graphics]::FromImage($shot).CopyFromScreen($b.Location, [System.Drawing.Point]::Empty, $b.Size)
    $shot
}

$before = Screen
$app = Start-Process -FilePath $Bin -RedirectStandardError "$Out\log.txt" -PassThru -NoNewWindow
$null = $app.Handle  # without this, PowerShell forgets the exit code
$win = [IntPtr]::Zero
for ($i = 0; $i -lt 100; $i++) {
    $win = [Win]::FindWindowW("BloodUiWindowClass", "Waffle")
    if ($win -ne [IntPtr]::Zero -and [Win]::IsWindowVisible($win)) { break }
    Start-Sleep -Milliseconds 100
}
if ($win -eq [IntPtr]::Zero) { Fail "the panel never appeared" }
Start-Sleep 1
$shot = Screen
$shot.Save("$Out\open.png")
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
Press 0x1B
if (-not $app.WaitForExit(5000)) { Fail "Escape did not close it" }
if ($app.ExitCode -ne 0) { Fail "it ended with code $($app.ExitCode)" }
Write-Output "drove the real window: opens, takes focus, closes on Escape"
