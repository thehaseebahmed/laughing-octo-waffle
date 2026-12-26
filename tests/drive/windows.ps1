# Runs the real program on Windows, takes pictures of it and drives it with real key events.
param([string]$Bin, [string]$Out)
$ErrorActionPreference = "Stop"
New-Item -ItemType Directory -Force $Out | Out-Null
$Out = (Resolve-Path $Out).Path; $Bin = (Resolve-Path $Bin).Path
# A program of our own for .json files, which copies what it is given. Real ones can take minutes to start here.
$ours = "HKCU:\Software\Classes\OrlokTest.json", "HKCU:\Software\Classes\.json"
if (Test-Path $ours[1]) { Write-Output "this account has its own program for .json files, and this test would replace it"; exit 1 }
$null = New-Item -Force "$($ours[0])\shell\open\command" -Value "$env:ComSpec /c copy /y `"%1`" `"$Out\opened.json`""
$null = New-Item $ours[1] -Value "OrlokTest.json"
Add-Type -AssemblyName System.Windows.Forms, System.Drawing
Add-Type @'
using System; using System.Text; using System.Runtime.InteropServices;
public static class Win {
    [DllImport("shell32.dll")] public static extern void SHChangeNotify(int what, uint flags, IntPtr a, IntPtr b);
    [DllImport("user32.dll")] public static extern void keybd_event(byte vk, byte scan, uint flags, UIntPtr extra);
    [DllImport("user32.dll")] public static extern void mouse_event(uint flags, int x, int y, int data, UIntPtr extra);
    [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern IntPtr FindWindowW(string cls, string title);
    [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr w, uint message, IntPtr a, IntPtr b);
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr w);
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr w);
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr w, out Rect r);
    [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr w, ref Spot p);
    public struct Rect { public int Left, Top, Right, Bottom; }
    public struct Spot { public int X, Y; }
}
'@
[Win]::SHChangeNotify(0x08000000, 0, [IntPtr]::Zero, [IntPtr]::Zero) # Programs for files have changed.
function Fail($why) { Write-Output "FAILED: $why"; Remove-Item -Recurse $ours -ErrorAction SilentlyContinue; Get-Content "$Out\log.txt" -ErrorAction SilentlyContinue; if (!$app.HasExited) { $app.Kill() }; exit 1 }
function Press([byte]$vk) { [Win]::keybd_event($vk, 0, 0, [UIntPtr]::Zero); [Win]::keybd_event($vk, 0, 2, [UIntPtr]::Zero); Start-Sleep -Milliseconds 150 }

function Screen() {
    $b = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
    $shot = New-Object System.Drawing.Bitmap $b.Width, $b.Height
    [System.Drawing.Graphics]::FromImage($shot).CopyFromScreen($b.Location, [System.Drawing.Point]::Empty, $b.Size)
    $shot
}

$before = Screen
# A folder of its own, so nothing of the person's is touched.
$env:APPDATA = "$Out\appdata"
Remove-Item -Recurse $env:APPDATA -ErrorAction SilentlyContinue; New-Item -ItemType Directory $env:APPDATA | Out-Null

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
# As above, for the steps that type into it. Windows decides whether a program that a script starts
# may take the keyboard, and now and then it says no: then click the panel, as a person would.
# That it takes the keyboard by itself is checked on the first start and with the shortcut.
function Open-To-Type([string[]]$with) {
    Open-Panel $with
    if ([Win]::GetForegroundWindow() -eq $win) { return }
    Write-Output "Windows kept the keyboard from this start, so clicking the panel"
    Click-In $win 300 24
    if ([Win]::GetForegroundWindow() -ne $win) { $null = Shot "failed"; Fail "the panel has no keyboard focus, even after a click" }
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
if (-not (Select-String -Quiet "^Display`tms-settings:display$" "$Out\apps.txt")) { Get-Content "$Out\apps.txt" | Select-Object -First 80; Fail "it did not find the Display settings page" }
$running = @(Get-Process notepad -ErrorAction SilentlyContinue).Count

# From here on it is the resident copy.
function On-Screen { $script:win -ne [IntPtr]::Zero -and [Win]::IsWindowVisible($script:win) }
# Waits until it is shown with the keyboard, or hidden with the keyboard back at $other.
function Sees($shown, $why) {
    for ($i = 0; $i -lt 30; $i++) {
        $front = [Win]::GetForegroundWindow()
        if ((On-Screen) -eq $shown -and $front -eq $(if ($shown) { $script:win } else { $script:other })) { return }
        Start-Sleep -Milliseconds 100
    }
    $null = Shot "failed"
    Fail "$why (shown $(On-Screen), front $front, panel $script:win, other $script:other)"
}
function Summon {
    [Win]::keybd_event(0x12, 0, 0, [UIntPtr]::Zero); Press 0x20; [Win]::keybd_event(0x12, 0, 2, [UIntPtr]::Zero)
    Start-Sleep -Milliseconds 150
}

# Give another app the keyboard, to see that it gets it back.
$since = Get-Date
Start-Process "$env:WINDIR\System32\notepad.exe"
for ($i = 0; $i -lt 50 -and [Win]::FindWindowW("Notepad", [NullString]::Value) -eq [IntPtr]::Zero; $i++) { Start-Sleep -Milliseconds 100 }
Start-Sleep 1
$script:other = [Win]::FindWindowW("Notepad", [NullString]::Value)
if ($other -eq [IntPtr]::Zero) { Fail "Notepad did not start, so there is nothing to compare with" }
function Click-In($window, $x, $y) {
    $r = New-Object Win+Rect
    $null = [Win]::GetWindowRect($window, [ref]$r)
    $null = [Win]::SetCursorPos($r.Left + $x, $(if ($y -lt 0) { $r.Bottom } else { $r.Top }) + $y); Start-Sleep -Milliseconds 100
    [Win]::mouse_event(2, 0, 0, 0, [UIntPtr]::Zero); [Win]::mouse_event(4, 0, 0, 0, [UIntPtr]::Zero)
    Start-Sleep -Milliseconds 300
}
$null = [Win]::SetForegroundWindow($other)
# Windows leaves it behind the window it was started from, so click its title.
Click-In $other 200 12
if ([Win]::GetForegroundWindow() -ne $other) { $null = Shot "failed"; Fail "Notepad did not come to the front, so there is nothing to compare with" }

Remove-Item "$Out\log.txt" -ErrorAction SilentlyContinue
$script:app = Start-Process $Bin -ArgumentList start -RedirectStandardError "$Out\log.txt" -RedirectStandardOutput "$Out\answer.txt" -PassThru -NoNewWindow
$null = $app.Handle
for ($i = 0; $i -lt 100 -and -not (Select-String -Quiet "ready, press alt\+space" "$Out\log.txt" -ErrorAction SilentlyContinue); $i++) { Start-Sleep -Milliseconds 100 }
if (-not (Select-String -Quiet "ready, press alt\+space" "$Out\log.txt")) { Fail "it did not get ready" }
$script:win = [Win]::FindWindowW("BloodUiWindowClass", "Orlok")
Sees $false "start showed the panel, or took the keyboard"
foreach ($i in 1..4) {
    Summon; Sees $true "the shortcut did not open it, time $i"
    if ($i -lt 4) { Press 0x58; Summon; Sees $false "the shortcut did not hide it and give the keyboard back, time $i" }
}
$null = Shot "9-summoned"
foreach ($key in 0x57, 0x49, 0x4E) { Press $key }
$null = Shot "8-icon"
Press 0x1B; Press 0x1B
Sees $false "Escape did not hide it and give the keyboard back"

# Another copy hands over what it was asked and ends.
& $Bin toggle; if ($LASTEXITCODE -ne 0) { Fail "toggle found no running copy" }
Sees $true "toggle did not open it"
& $Bin; if ($LASTEXITCODE -ne 0) { Fail "a second copy did not hand over" }
Start-Sleep -Milliseconds 500; Sees $true "opening it again hid it"
& $Bin toggle; Sees $false "toggle did not hide it"

# Open an app from there. It hides, the app opens, and it is still ready.
Summon; Sees $true "the shortcut did not open it before an app"
foreach ($key in 0x4E, 0x4F, 0x54, 0x45, 0x50, 0x41, 0x44) { Press $key }
$null = Shot "6-apps"
Press 0x0D
for ($i = 0; $i -lt 50 -and @(Get-Process notepad -ErrorAction SilentlyContinue).Count -lt $running + 2; $i++) { Start-Sleep -Milliseconds 100 }
if (@(Get-Process notepad -ErrorAction SilentlyContinue).Count -lt $running + 2) { Fail "Notepad did not open" }
if (On-Screen) { Fail "opening an app did not hide it" }
Start-Sleep 1
$null = Shot "7-opened"
$script:other = [Win]::GetForegroundWindow()
Summon; Sees $true "the shortcut did not open it over the app"

# A click elsewhere hides it, and the clicked window keeps the keyboard.
# The panel covers the title of this one, so the click is on its bottom edge.
Click-In $other 200 -14
Sees $false "a click elsewhere did not hide it, or the clicked window lost the keyboard"
Get-Process notepad -ErrorAction SilentlyContinue | Where-Object { $_.StartTime -ge $since } | Stop-Process

# System settings pages: type display, take a picture, press Return, and check Settings is in front.
Summon; Sees $true "the shortcut did not open it before settings page"
[System.Windows.Forms.SendKeys]::SendWait("display"); Start-Sleep -Milliseconds 500
$null = Shot "70-settings-page"
Press 0x0D
$settingsWin = [IntPtr]::Zero
for ($i = 0; $i -lt 150; $i++) {
    $settingsWin = [Win]::FindWindowW("ApplicationFrameWindow", "Settings")
    if (-not (On-Screen) -and $settingsWin -ne [IntPtr]::Zero -and [Win]::GetForegroundWindow() -eq $settingsWin) { break }
    Start-Sleep -Milliseconds 100
}
if ((On-Screen) -or $settingsWin -eq [IntPtr]::Zero -or [Win]::GetForegroundWindow() -ne $settingsWin) { $null = Shot "failed"; Fail "Settings did not open in front (shown $(On-Screen), front $([Win]::GetForegroundWindow()), settings $settingsWin)" }
Start-Sleep 1
$null = Shot "71-settings-opened"
Get-Process SystemSettings -ErrorAction SilentlyContinue | Stop-Process -ErrorAction SilentlyContinue

# The tray icon. Windows 11 keeps new ones behind the arrow, so open that and click the icon there.
Add-Type -AssemblyName UIAutomationClient, UIAutomationTypes
# The first button of the taskbar, or of what the arrow opens, whose name begins with $name.
function Find-Button($class, $name) {
    for ($i = 0; $i -lt 30; $i++) {
        $names = @()
        $holder = [Win]::FindWindowW($class, [NullString]::Value)
        if ($holder -ne [IntPtr]::Zero) {
            $all = [System.Windows.Automation.AutomationElement]::FromHandle($holder).FindAll([System.Windows.Automation.TreeScope]::Descendants, [System.Windows.Automation.Condition]::TrueCondition)
            foreach ($one in $all) { $names += $one.Current.Name; if ($one.Current.Name -like "$name*" -and $one.Current.BoundingRectangle.Width -gt 0) { return $one.Current.BoundingRectangle } }
        }
        Start-Sleep -Milliseconds 200
    }
    $null = Shot "failed"
    Fail "there is no $name in $class, only: $(($names | Where-Object { $_ }) -join ', ')"
}
function Click-Button($at, $down) {
    $null = [Win]::SetCursorPos($at.X + $at.Width / 2, $at.Y + $at.Height / 2); Start-Sleep -Milliseconds 200
    [Win]::mouse_event($down, 0, 0, 0, [UIntPtr]::Zero); [Win]::mouse_event($down * 2, 0, 0, 0, [UIntPtr]::Zero)
    Start-Sleep -Milliseconds 700
}
function Find-Icon {
    # It may still be open from the last time, and then the arrow would close it.
    $open = [Win]::FindWindowW("TopLevelWindowForOverflowXamlIsland", [NullString]::Value)
    if ($open -eq [IntPtr]::Zero -or -not [Win]::IsWindowVisible($open)) { Click-Button (Find-Button "Shell_TrayWnd" "Show Hidden Icons") 2 }
    Find-Button "TopLevelWindowForOverflowXamlIsland" "Orlok"
}
$at = Find-Icon
$null = Shot "11-tray"
Click-Button $at 2
Sees $true "a click on the tray icon did not open it"
Press 0x1B; Start-Sleep -Milliseconds 300
if (On-Screen) { Fail "Escape did not hide it after the tray icon" }
Click-Button (Find-Icon) 8
$null = Shot "12-tray-menu"
Press 0x26; Press 0x0D  # up to the last row, Quit
Ended "Quit in the tray menu"

# It remembers a favorite after a restart.
Open-To-Type
foreach ($key in 0x4E, 0x4F, 0x54, 0x45, 0x50, 0x41, 0x44) { Press $key }
[Win]::keybd_event(0x11, 0, 0, [UIntPtr]::Zero); [Win]::keybd_event(0x10, 0, 0, [UIntPtr]::Zero); Press 0x46
[Win]::keybd_event(0x10, 0, 2, [UIntPtr]::Zero); [Win]::keybd_event(0x11, 0, 2, [UIntPtr]::Zero); Start-Sleep -Milliseconds 200
$null = Shot "13-favorite"
& $Bin quit; Ended "quit"
if (-not (Select-String -Quiet "notepad" "$env:APPDATA\Orlok\memory.json")) { Fail "the favorite was not written down" }
Open-To-Type
$null = Shot "13-remembered"
$count = @(Get-Process notepad -ErrorAction SilentlyContinue).Count
[Win]::keybd_event(0x11, 0, 0, [UIntPtr]::Zero); Press 0x31; [Win]::keybd_event(0x11, 0, 2, [UIntPtr]::Zero)
for ($i = 0; $i -lt 50 -and @(Get-Process notepad -ErrorAction SilentlyContinue).Count -le $count; $i++) { Start-Sleep -Milliseconds 100 }
if (@(Get-Process notepad -ErrorAction SilentlyContinue).Count -le $count) { Fail "the digit did not open the favorite after a restart" }
Get-Process notepad -ErrorAction SilentlyContinue | Where-Object { $_.StartTime -ge $since } | Stop-Process
& $Bin quit; Ended "quit"

# A calculation: its answer goes to the clipboard.
Open-To-Type
[System.Windows.Forms.SendKeys]::SendWait("{(}1249 - 20{%}{)} * 3"); Start-Sleep -Milliseconds 300
$null = Shot "14-calculator"
[System.Windows.Forms.SendKeys]::SendWait("^{ENTER}"); Start-Sleep -Milliseconds 200
[System.Windows.Forms.SendKeys]::SendWait(" / 2"); Start-Sleep -Milliseconds 200; Press 0x0D
Start-Sleep -Milliseconds 500
if ((Get-Clipboard) -ne "1498.8") { Fail "the clipboard has '$(Get-Clipboard)' and not the answer" }
& $Bin quit; Ended "quit"
Open-To-Type
[System.Windows.Forms.SendKeys]::SendWait("6 ft 2 in to cm"); Start-Sleep -Milliseconds 300
$null = Shot "15-units"
Press 0x0D; Start-Sleep -Milliseconds 500
if ((Get-Clipboard) -ne "187.96 cm") { Fail "the clipboard has '$(Get-Clipboard)' and not the length" }
& $Bin quit; Ended "quit"
Open-To-Type
[System.Windows.Forms.SendKeys]::SendWait("today {+} 3 weeks"); Start-Sleep -Milliseconds 300
$null = Shot "16-date"
Press 0x0D; Start-Sleep -Milliseconds 500
$day = (Get-Date).AddDays(21)
$want = $day.ToString($(if ($day.Year -eq (Get-Date).Year) { "d MMMM" } else { "d MMMM, yyyy" }), [cultureinfo]::InvariantCulture)
if ((Get-Clipboard) -ne $want) { Fail "the clipboard has '$(Get-Clipboard)' and not $want" }
& $Bin quit; Ended "quit"
Open-To-Type
[System.Windows.Forms.SendKeys]::SendWait("5pm london in tokyo"); Start-Sleep -Milliseconds 300
$null = Shot "17-world"
Press 0x0D; Start-Sleep -Milliseconds 500
$london = [TimeZoneInfo]::FindSystemTimeZoneById("GMT Standard Time")
$five = [TimeZoneInfo]::ConvertTime([DateTime]::UtcNow, [TimeZoneInfo]::Utc, $london).Date.AddHours(17)
$want = [TimeZoneInfo]::ConvertTime($five, $london, [TimeZoneInfo]::FindSystemTimeZoneById("Tokyo Standard Time")).ToString("h:mm", [cultureinfo]::InvariantCulture)
if ((Get-Clipboard) -ne "$want AM" -and (Get-Clipboard) -ne "0$want") { Fail "the clipboard has '$(Get-Clipboard)' and not $want" }
& $Bin quit; Ended "quit"
# The rates go in that folder too. Only here: with it, the runs above never wrote the favorite down.
$own = $env:LOCALAPPDATA; $env:LOCALAPPDATA = "$Out\appdata\local"
Open-To-Type @("--rates", "file:///$("$PSScriptRoot/rates.json".Replace("\", "/"))")
[System.Windows.Forms.SendKeys]::SendWait("20 eur to pounds"); Start-Sleep -Milliseconds 1500
$null = Shot "18-money"
Press 0x0D; Start-Sleep -Milliseconds 500
if ((Get-Clipboard) -ne "18.75 GBP") { Fail "the clipboard has '$(Get-Clipboard)' and not the pounds" }
if (-not (Test-Path "$env:LOCALAPPDATA\Orlok\rates.json")) { Fail "the rates were not kept" }
& $Bin quit; Ended "quit"
$env:LOCALAPPDATA = $own
Open-To-Type
[System.Windows.Forms.SendKeys]::SendWait("monthly payment on 200000 over 30 years at 4{%}"); Start-Sleep -Milliseconds 400
$null = Shot "19-loan"
Press 0x0D; Start-Sleep -Milliseconds 500
if ((Get-Clipboard) -ne "954.8305909") { Fail "the clipboard has '$(Get-Clipboard)' and not the payment" }
& $Bin quit; Ended "quit"
# A colour that is typed: a card with its swatch, and its actions copy it in another notation.
Open-To-Type
[System.Windows.Forms.SendKeys]::SendWait("#FF5733"); Start-Sleep -Milliseconds 400
$null = Shot "46-colour"
[System.Windows.Forms.SendKeys]::SendWait("^k"); Start-Sleep -Milliseconds 300
[System.Windows.Forms.SendKeys]::SendWait("hsl"); Start-Sleep -Milliseconds 300
Press 0x0D; Start-Sleep -Milliseconds 500
if ((Get-Clipboard) -ne "hsl(10.6deg, 100%, 60%)") { Fail "the clipboard has '$(Get-Clipboard)' and not the colour as hsl()" }
& $Bin quit; Ended "quit"
# The history of answers is a screen of its own, with a way back.
function Chord([byte[]]$hold, [byte]$key) { foreach ($h in $hold) { [Win]::keybd_event($h, 0, 0, [UIntPtr]::Zero) }; Press $key; foreach ($h in $hold) { [Win]::keybd_event($h, 0, 2, [UIntPtr]::Zero) }; Start-Sleep -Milliseconds 200 }
function Open-History { Open-To-Type; [System.Windows.Forms.SendKeys]::SendWait("calculator history"); Start-Sleep -Milliseconds 300; Press 0x0D; Start-Sleep -Milliseconds 300; if (-not (On-Screen)) { Fail "the history did not open inside the launcher" } }
Open-To-Type
[System.Windows.Forms.SendKeys]::SendWait("6 * 7"); Start-Sleep -Milliseconds 300; Press 0x0D; Start-Sleep -Milliseconds 500
if ((Get-Clipboard) -ne "42") { Fail "the clipboard has '$(Get-Clipboard)' and not 42" }
$note = [Win]::FindWindowW("BloodUiWindowClass", "Orlok Notice")
if ($note -eq [IntPtr]::Zero -or -not [Win]::IsWindowVisible($note)) { Fail "nothing said that it was copied" }
if ([Win]::GetForegroundWindow() -eq $note) { Fail "the notice took the keyboard" }
$null = Shot "29-notice"
Start-Sleep -Milliseconds 2500
if ([Win]::FindWindowW("BloodUiWindowClass", "Orlok Notice") -ne [IntPtr]::Zero) { Fail "the notice stayed" }
& $Bin quit; Ended "quit"
Open-History
$null = Shot "26-history"
Press 0x28; Press 0x0D; Start-Sleep -Milliseconds 500
if ((Get-Clipboard) -ne "954.8305909") { Fail "the clipboard has '$(Get-Clipboard)' and not the earlier answer" }
& $Bin quit; Ended "quit"
Open-History
[System.Windows.Forms.SendKeys]::SendWait("zzzz"); $null = Shot "27-history-nothing"
Press 0x1B; if (-not (On-Screen)) { Fail "Escape hid the history instead of clearing its search" }
Press 0x1B; if (-not (On-Screen)) { Fail "Escape hid the history instead of going back" }
$null = Shot "28-history-back"
# The launcher still has its own search, which goes first.
Press 0x1B; if (-not (On-Screen)) { Fail "going back lost what was typed in the launcher" }
Press 0x1B; Start-Sleep -Milliseconds 300; if (On-Screen) { Fail "Escape did not hide the launcher after the history" }
& $Bin quit; Ended "quit"
# Deleting everything asks first, and Return is a no.
$memory = "$env:APPDATA\Orlok\memory.json"
Open-History
[System.Windows.Forms.SendKeys]::SendWait("^+x"); $null = Shot "30-question"
if (-not (Select-String -Quiet '"question":"6' $memory)) { Get-Content $memory; Fail "the history is not in its file" }
Press 0x0D; Start-Sleep -Milliseconds 400
if (-not (Select-String -Quiet '"question":"6' $memory)) { Fail "Return deleted the history without a yes" }
[System.Windows.Forms.SendKeys]::SendWait("^+x"); Start-Sleep -Milliseconds 200; Press 0x09; Press 0x0D; Start-Sleep -Milliseconds 400
if (Select-String -Quiet '"question":"6' $memory) { Fail "the history is still there after a yes" }
$null = Shot "31-history-deleted"
# Pasting: a window of another program that writes down what is pasted into it.
@"
Add-Type -AssemblyName System.Windows.Forms
`$form = New-Object System.Windows.Forms.Form; `$form.Text = 'Paper'; `$form.TopMost = `$true
`$box = New-Object System.Windows.Forms.TextBox; `$box.Multiline = `$true; `$box.Dock = 'Fill'; `$form.Controls.Add(`$box)
`$box.Add_TextChanged({ [System.IO.File]::WriteAllText('$Out\paper.txt', `$box.Text) })
`$form.Add_Shown({ `$form.Activate() })
[System.Windows.Forms.Application]::Run(`$form)
"@ | Set-Content "$Out\paper.ps1"
Remove-Item "$Out\paper.txt" -ErrorAction SilentlyContinue
& $Bin quit; Ended "quit"
$paper = Start-Process powershell -ArgumentList "-NoProfile", "-ExecutionPolicy", "Bypass", "-File", "`"$Out\paper.ps1`"" -NoNewWindow -PassThru
for ($i = 0; $i -lt 200; $i++) { $page = [Win]::FindWindowW([NullString]::Value, "Paper"); if ($page -ne [IntPtr]::Zero -and [Win]::IsWindowVisible($page)) { break }; Start-Sleep -Milliseconds 100 }
if ($page -eq [IntPtr]::Zero -or -not [Win]::IsWindowVisible($page)) { $null = Shot "failed"; Fail "there is no window to paste into" }
Start-Sleep -Milliseconds 500; Click-In $page 100 100
if ([Win]::GetForegroundWindow() -ne $page) { $null = Shot "failed"; Fail "the window to paste into has no keyboard" }
Open-To-Type
[System.Windows.Forms.SendKeys]::SendWait("6 * 8"); Start-Sleep -Milliseconds 300; Chord 0x12 0x0D
for ($i = 0; $i -lt 30 -and -not (Test-Path "$Out\paper.txt"); $i++) { Start-Sleep -Milliseconds 100 }
$null = Shot "32-pasted"
if (-not (Test-Path "$Out\paper.txt") -or (Get-Content "$Out\paper.txt") -ne "48") { Fail "nothing was pasted, or something else: $(Get-Content "$Out\paper.txt" -ErrorAction SilentlyContinue). The clipboard has '$(Get-Clipboard)'" }
# The clipboard history: what other programs copied, newest first, and never a secret.
$clips = "$env:APPDATA\Orlok\clipboard.jsonl"
function Kept($what) {
    for ($i = 0; $i -lt 40; $i++) { if (Select-String -Quiet -SimpleMatch $what $clips -ErrorAction SilentlyContinue) { return }; Start-Sleep -Milliseconds 100 }
    Get-Content $clips; Fail "'$what' is not in the clipboard history"
}
function Reopen { Summon; for ($i = 0; $i -lt 30 -and -not ((On-Screen) -and [Win]::GetForegroundWindow() -eq $script:win); $i++) { Start-Sleep -Milliseconds 100 }; if (-not (On-Screen)) { $null = Shot "failed"; Fail "it did not open again" } }
Kept '"text":"48"'
Set-Clipboard "first from outside"; Kept "first from outside"
Set-Clipboard "https://example.com/second"; Kept "com/second"
$data = New-Object System.Windows.Forms.DataObject
$data.SetText("hunter2"); $data.SetData("ExcludeClipboardContentFromMonitorProcessing", (New-Object System.IO.MemoryStream (, [byte[]](0, 0, 0, 0))))
[System.Windows.Forms.Clipboard]::SetDataObject($data, $true)
if ((Get-Clipboard) -ne "hunter2") { Fail "nothing was copied as a password manager does it" }
Start-Sleep -Milliseconds 800
if (Select-String -Quiet "hunter2" $clips) { Fail "a password was kept" }
Reopen; [System.Windows.Forms.SendKeys]::SendWait("clipboard history"); Start-Sleep -Milliseconds 300; Press 0x0D; $null = Shot "33-clipboard"
# Control and N moves down as the down arrow does.
Chord 0x11 0x4E; Press 0x0D; Start-Sleep 1; $null = Shot "34-clipboard-pasted"
if ((Get-Content "$Out\paper.txt") -ne "48first from outside") { Fail "the app has '$(Get-Content "$Out\paper.txt")' and not the second newest copy too" }
# Tab opens it too, with what is typed.
Reopen; [System.Windows.Forms.SendKeys]::SendWait("second"); Start-Sleep -Milliseconds 300; Press 0x09; Chord 0x11 0xBE; $null = Shot "35-clipboard-pin"
if ((Select-String "com/second" $clips | Select-Object -Last 1).Line -match '"pinned":0') { Fail "it was not pinned" }
1..4 | ForEach-Object { Press 0x1B }
# Emoji: found by name and pasted, then first of those that are used often, and pinned also after a restart.
$rocket = [char]::ConvertFromUtf32(0x1F680)
function Open-Emoji { Reopen; [System.Windows.Forms.SendKeys]::SendWait("search emoji"); Start-Sleep -Milliseconds 300; Press 0x0D; Start-Sleep -Milliseconds 500 }
function Arrived($what) {
    for ($i = 0; $i -lt 30; $i++) { if ((Get-Content "$Out\paper.txt" -Encoding utf8) -ceq "48first from outside$what") { return }; Start-Sleep -Milliseconds 100 }
    $null = Shot "failed"; Fail "the app has '$(Get-Content "$Out\paper.txt" -Encoding utf8)' and not '$what' at its end"
}
function Pinned($why) { if (-not (Select-String -Quiet -SimpleMatch ('"emoji_pins":["' + $rocket + '"]') $memory -Encoding utf8)) { Get-Content $memory; Fail $why } }
Open-Emoji; $null = Shot "60-emoji"
[System.Windows.Forms.SendKeys]::SendWait("rocket"); Start-Sleep -Milliseconds 400; $null = Shot "61-emoji-search"
Press 0x0D; Arrived $rocket
Open-Emoji; $null = Shot "62-emoji-used"
Chord 0x11 0xBE; Start-Sleep -Milliseconds 300; Pinned "the rocket was not used or not pinned"
1..3 | ForEach-Object { Press 0x1B }
& $Bin quit; Ended "quit"; Click-In $page 100 100
Open-To-Type; Press 0x1B
Open-Emoji; $null = Shot "63-emoji-pinned"
Press 0x0D; Arrived "$rocket$rocket"; Pinned "the pin is gone after a restart"
$paper.Kill()
function Until-True($test, $why) { for ($i = 0; $i -lt 100; $i++) { if (& $test) { return }; Start-Sleep -Milliseconds 100 }; $null = Shot "failed"; Fail $why }
# A picture: kept with a small copy, and put back on the clipboard byte for byte.
$bitmap = New-Object System.Drawing.Bitmap 900, 500
$brush = New-Object System.Drawing.Drawing2D.LinearGradientBrush ((New-Object System.Drawing.Point 0, 0), (New-Object System.Drawing.Point 900, 0), [System.Drawing.Color]::FromArgb(59, 111, 224), [System.Drawing.Color]::FromArgb(232, 116, 59))
[System.Drawing.Graphics]::FromImage($bitmap).FillRectangle($brush, 0, 0, 900, 500)
$bitmap.Save("$Out\copied.png", [System.Drawing.Imaging.ImageFormat]::Png)
$png = [System.IO.File]::ReadAllBytes("$Out\copied.png")
$data = New-Object System.Windows.Forms.DataObject
$data.SetData("PNG", (New-Object System.IO.MemoryStream (, $png)))
# The watcher may have the clipboard open for a moment, so it is tried again.
[System.Windows.Forms.Clipboard]::SetDataObject($data, $true, 20, 100)
Until-True { Select-String -Quiet -Pattern '"picture":"[0-9a-f]' $clips -ErrorAction SilentlyContinue } "a copied picture was not kept"
Until-True { (Get-ChildItem "$env:APPDATA\Orlok\clips\*-small.png" -ErrorAction SilentlyContinue).Count -gt 0 } "the picture has no small copy"
Reopen; Press 0x09; Start-Sleep -Milliseconds 600; $null = Shot "47-clipboard-image"
Chord 0x11 0x0D; Start-Sleep -Milliseconds 800
$back = [System.Windows.Forms.Clipboard]::GetData("PNG")
if (-not $back -or -not [System.Linq.Enumerable]::SequenceEqual([byte[]]$back.ToArray(), [byte[]]$png)) { Fail "the clipboard does not have the picture that was copied" }
# A file, as Explorer copies it: kept by its path, put back as a file, and when it is gone that is said.
$report = "$Out\Quarterly Report.txt"; Set-Content $report "quarterly"; $report = (Resolve-Path $report).Path
$drop = New-Object System.Collections.Specialized.StringCollection; $null = $drop.Add($report)
$data = New-Object System.Windows.Forms.DataObject; $data.SetFileDropList($drop)
[System.Windows.Forms.Clipboard]::SetDataObject($data, $true, 20, 100)
Kept "Quarterly Report.txt"
if (Select-String -Quiet -CaseSensitive -SimpleMatch "quarterly" $clips) { Fail "what is in a copied file was kept" }
Reopen; Press 0x09; Start-Sleep -Milliseconds 500; $null = Shot "48-clipboard-file"
Chord 0x11 0x0D; Start-Sleep -Milliseconds 800
$files = [System.Windows.Forms.Clipboard]::GetFileDropList()
if ($files.Count -ne 1 -or $files[0] -ne $report) { Fail "the clipboard has '$files' and not the file" }
Remove-Item $report
Reopen; Press 0x09; Start-Sleep -Milliseconds 300; Chord 0x11 0x0D; Start-Sleep -Milliseconds 400
$note = [Win]::FindWindowW("BloodUiWindowClass", "Orlok Notice")
if ($note -eq [IntPtr]::Zero -or -not [Win]::IsWindowVisible($note)) { $null = Shot "failed"; Fail "nothing said that the file is gone" }
$null = Shot "49-file-gone"
# Files: Return switches the search on, the list is made, and what it finds opens or goes to the trash.
function Finder { Reopen; [System.Windows.Forms.SendKeys]::SendWait("search files"); Start-Sleep -Milliseconds 300; Press 0x0D; Start-Sleep -Milliseconds 300 }
$docs = "$Out\docs"; New-Item -ItemType Directory -Force "$docs\letters" | Out-Null; $docs = (Resolve-Path $docs).Path
1..9 | ForEach-Object { Set-Content "$docs\letters\letter $_.txt" $_ }; Set-Content "$docs\Quarterly Report.txt" "quarterly"
$photo = New-Object System.Drawing.Bitmap 640, 360; [System.Drawing.Graphics]::FromImage($photo).Clear([System.Drawing.Color]::FromArgb(60, 140, 200)); $photo.Save("$docs\Holiday Photo.png", [System.Drawing.Imaging.ImageFormat]::Png)
$file = & $Bin settings; $s = Get-Content -Raw $file | ConvertFrom-Json; $s.fileSearch.scopes = @($docs); $s | ConvertTo-Json -Depth 8 | Set-Content -Encoding utf8 $file
Start-Sleep -Milliseconds 600
$index = "$env:LOCALAPPDATA\Orlok\files.index"
if (Test-Path $index) { Fail "it made a list although the search is off" }
Finder; $null = Shot "36-files-off"; Press 0x0D; Until-True { Test-Path $index } "Return did not switch the search on"
[System.Windows.Forms.SendKeys]::SendWait("quarterly"); Start-Sleep -Milliseconds 700; $null = Shot "37-files"
$found = & $Bin files quarterly; if ($found -ne "$docs\Quarterly Report.txt") { Fail "it found '$found'" }
Press 0x0D; Until-True { Get-Process notepad -ErrorAction SilentlyContinue | Where-Object MainWindowTitle -like "Quarterly Report*" } "the file did not open"
$null = Shot "38-file-opened"; Get-Process notepad | Where-Object MainWindowTitle -like "Quarterly Report*" | Stop-Process
# An app that runs: its actions quit it.
Start-Sleep -Milliseconds 500; Start-Process "$env:WINDIR\System32\notepad.exe"
Until-True { Get-Process notepad -ErrorAction SilentlyContinue | Where-Object MainWindowHandle -ne 0 } "Notepad did not open to be quit"
Reopen; [System.Windows.Forms.SendKeys]::SendWait("notepad"); Start-Sleep -Milliseconds 500; Chord 0x11 0x4B; Start-Sleep -Milliseconds 300; $null = Shot "54-app-actions"
Press 0x1B; Chord 0x11, 0x10 0x51
Until-True { -not (Get-Process notepad -ErrorAction SilentlyContinue) } "Quit did not end Notepad"
Finder; [System.Windows.Forms.SendKeys]::SendWait("letter 7"); Start-Sleep -Milliseconds 500; Chord 0x11 0x58; Start-Sleep -Milliseconds 300; $null = Shot "39-files-trash"
if (-not (Test-Path "$docs\letters\letter 7.txt")) { Fail "it went to the trash without a yes" }
Press 0x09; Press 0x0D; Until-True { -not (Test-Path "$docs\letters\letter 7.txt") } "it did not go to the trash"
# A folder opens in the Explorer, not in an editor.
1..4 | ForEach-Object { Press 0x1B }
Finder; [System.Windows.Forms.SendKeys]::SendWait("letters"); Start-Sleep -Milliseconds 500; Press 0x0D
Until-True { (New-Object -ComObject Shell.Application).Windows() | Where-Object { $_.LocationURL -like "*/docs/letters" } } "the folder did not open"
(New-Object -ComObject Shell.Application).Windows() | Where-Object { $_.LocationURL -like "*/docs/letters" } | ForEach-Object { $_.Quit() }
# A picture file shows itself in the preview, and the small copy goes when the screen closes.
$previews = "$env:LOCALAPPDATA\Orlok\previews"
Finder; [System.Windows.Forms.SendKeys]::SendWait("holiday")
Until-True { (Get-ChildItem "$previews\preview-*.png" -ErrorAction SilentlyContinue).Count -gt 0 } "the picture file has no preview"
Start-Sleep -Milliseconds 500; $null = Shot "53-file-preview"
1..4 | ForEach-Object { Press 0x1B }
Until-True { (Get-ChildItem "$previews\preview-*.png" -ErrorAction SilentlyContinue).Count -eq 0 } "the preview stayed after the screen closed"
# A file is copied as itself, and with that setting on the launcher finds files too.
Finder; [System.Windows.Forms.SendKeys]::SendWait("quarterly"); Start-Sleep -Milliseconds 700; Chord 0x11 0x43
Until-True { $f = [System.Windows.Forms.Clipboard]::GetFileDropList(); $f.Count -eq 1 -and $f[0] -eq "$docs\Quarterly Report.txt" } "the clipboard does not have the file"
$s = Get-Content -Raw $file | ConvertFrom-Json; $s.fileSearch | Add-Member -NotePropertyName showInLauncher -NotePropertyValue $true -Force; $s | ConvertTo-Json -Depth 8 | Set-Content -Encoding utf8 $file
Start-Sleep -Milliseconds 600
Reopen; [System.Windows.Forms.SendKeys]::SendWait("quarterly"); Start-Sleep -Milliseconds 700; $null = Shot "52-launcher-files"; Press 0x0D
Until-True { Get-Process notepad -ErrorAction SilentlyContinue | Where-Object MainWindowTitle -like "Quarterly Report*" } "a file in the launcher did not open"
Get-Process notepad | Where-Object MainWindowTitle -like "Quarterly Report*" | Stop-Process
# Quicklinks: one made in the form asks for its value and opens in the browser.
$links = "$env:APPDATA\Orlok\quicklinks.json"
Reopen; [System.Windows.Forms.SendKeys]::SendWait("new quicklink"); Start-Sleep -Milliseconds 300; Press 0x0D; Start-Sleep -Milliseconds 300
[System.Windows.Forms.SendKeys]::SendWait("https://example.com/?q={{}argument{}}"); Press 0x09; [System.Windows.Forms.SendKeys]::SendWait("Example Page"); Start-Sleep -Milliseconds 200; $null = Shot "40-quicklink-form"
Press 0x0D; Until-True { Select-String -Quiet "Example Page" $links -ErrorAction SilentlyContinue } "the quicklink was not written down"
1..2 | ForEach-Object { Press 0x1B }
Reopen; [System.Windows.Forms.SendKeys]::SendWait("example page"); Start-Sleep -Milliseconds 300; Press 0x09; [System.Windows.Forms.SendKeys]::SendWait("a b&c"); Start-Sleep -Milliseconds 200; $null = Shot "41-quicklink-value"
Press 0x0D; Until-True { Get-Process msedge, firefox, chrome -ErrorAction SilentlyContinue } "no browser opened"
Start-Sleep 3; $null = Shot "42-quicklink-opened"
Get-Process msedge, firefox, chrome -ErrorAction SilentlyContinue | Stop-Process -ErrorAction SilentlyContinue
# Calendar: the .ics address in the settings, served here, is fetched into the cache. A meeting in three minutes then
# leads the empty launcher, Return opens its link in the browser, and My Schedule lists it.
$served = "$Out\served"; $null = New-Item -ItemType Directory -Force $served
$from = (Get-Date).ToUniversalTime().AddMinutes(3).ToString("yyyyMMdd'T'HHmm'00Z'"); $till = (Get-Date).ToUniversalTime().AddMinutes(33).ToString("yyyyMMdd'T'HHmm'00Z'")
"BEGIN:VCALENDAR`r`nVERSION:2.0`r`nBEGIN:VEVENT`r`nUID:drive-1`r`nSUMMARY:Design review`r`nDTSTART:$from`r`nDTEND:$till`r`nURL:https://example.com/design`r`nEND:VEVENT`r`nEND:VCALENDAR`r`n" | Set-Content -NoNewline -Encoding ascii "$served\calendar.ics"
$server = Start-Process python -ArgumentList "-m", "http.server", "8765", "--bind", "127.0.0.1", "--directory", "`"$served`"" -PassThru -WindowStyle Hidden
# The server takes a moment to start on a fresh machine.
Until-True { try { (Invoke-WebRequest -UseBasicParsing -TimeoutSec 2 "http://127.0.0.1:8765/calendar.ics").StatusCode -eq 200 } catch { $false } } "the stand-in calendar server did not start"
$s = Get-Content -Raw $file | ConvertFrom-Json; $s | Add-Member -NotePropertyName calendar -NotePropertyValue ([pscustomobject]@{ enabled = $true; icsAddress = "http://127.0.0.1:8765/calendar.ics" }) -Force; $s | ConvertTo-Json -Depth 8 | Set-Content -Encoding utf8 $file
Start-Sleep -Milliseconds 800
Reopen; Until-True { Test-Path "$env:LOCALAPPDATA\Orlok\calendar.ics" } "the calendar's address was not fetched"
Start-Sleep -Milliseconds 800; 1..2 | ForEach-Object { Press 0x1B }; Reopen; Start-Sleep -Milliseconds 800; $null = Shot "81-meeting-card"
Press 0x0D; Until-True { Get-Process msedge, firefox, chrome -ErrorAction SilentlyContinue } "Return on the meeting card did not open its link"
Get-Process msedge, firefox, chrome -ErrorAction SilentlyContinue | Stop-Process -ErrorAction SilentlyContinue
Reopen; [System.Windows.Forms.SendKeys]::SendWait("my schedule"); Start-Sleep -Milliseconds 300; Press 0x0D; Start-Sleep -Milliseconds 800; $null = Shot "82-schedule"
1..4 | ForEach-Object { Press 0x1B }
Stop-Process -Id $server.Id -ErrorAction SilentlyContinue
# Widgets: with the Agenda and World Clocks on, the row of cards leads the empty launcher. Up goes into it, the arrows
# go along it, and Return on World Clocks copies its first place's time. A note would open in the app for Markdown,
# which a fresh Windows does not have, so the note is opened by the Linux drive.
$s = Get-Content -Raw $file | ConvertFrom-Json
$layout = [pscustomobject]@{ cards = @([pscustomobject]@{ id = "agenda"; span = 6 }, [pscustomobject]@{ id = "worldClocks"; span = 6 }); hidden = $false; hideTitles = $false; zones = @("Europe/London", "Asia/Tokyo") }
$s | Add-Member -NotePropertyName widgets -NotePropertyValue ([pscustomobject]@{ layout = $layout }) -Force; $s | ConvertTo-Json -Depth 8 | Set-Content -Encoding utf8 $file
Start-Sleep -Milliseconds 800
Reopen; Press 0x26; Press 0x27; $null = Shot "83-widgets"
Press 0x25; Press 0x27; Press 0x0D
Until-True { (Get-Clipboard) -match '^\d{1,2}:\d{2}( [AP]M)?$' } "Return on World Clocks did not copy the time"
$s.widgets.layout.hidden = $true; $s | ConvertTo-Json -Depth 8 | Set-Content -Encoding utf8 $file; Start-Sleep -Milliseconds 500
# Links: `orlok open` with text asks first, with Cancel marked. Tab, Tab and Return press Run Once, which types it, and
# Return copies the card's answer. Copy Deeplink copies a row's link.
& $Bin open 'orlok://search?fallbackText=2%2B2'
Until-True { (On-Screen) } "the link did not open the launcher"; Start-Sleep -Milliseconds 500; $null = Shot "84-link-question"
Press 0x09; Press 0x09; Press 0x0D; Start-Sleep -Milliseconds 500; $null = Shot "85-link-search"; Press 0x0D
Until-True { (Get-Clipboard) -eq "4" } "the link's 2+2 did not answer 4"
Reopen; [System.Windows.Forms.SendKeys]::SendWait("clipboard history"); Start-Sleep -Milliseconds 300; Chord @(0x11, 0x10) 0x43
Until-True { (Get-Clipboard) -eq "orlok://command/clipboard-history" } "Copy Deeplink did not copy the row's link"
# Asked to, it names itself for orlok:// links in this person's part of the registry, and takes that back again.
$s.general | Add-Member -NotePropertyName opensLinks -NotePropertyValue $true -Force; $s | ConvertTo-Json -Depth 8 | Set-Content -Encoding utf8 $file
Until-True { (Get-ItemProperty "HKCU:\Software\Classes\orlok\shell\open\command" -ErrorAction SilentlyContinue).'(default)' -like "*open `"%1`"" } "it did not name itself for orlok:// links"
if ((Get-ItemProperty HKCU:\Software\Classes\orlok -ErrorAction SilentlyContinue).'URL Protocol' -ne "") { Fail "the registry does not mark orlok as a link scheme" }
$s.general.opensLinks = $false; $s | ConvertTo-Json -Depth 8 | Set-Content -Encoding utf8 $file
Until-True { -not (Test-Path HKCU:\Software\Classes\orlok) } "turned off, the registry still names it for orlok:// links"
# The system's own actions: a restart that is only asked about, and the look, there and back. Nothing here restarts a real computer.
Reopen; [System.Windows.Forms.SendKeys]::SendWait("restart"); Start-Sleep -Milliseconds 300; Press 0x0D; Start-Sleep -Milliseconds 300; $null = Shot "43-restart"
1..3 | ForEach-Object { Press 0x1B }
function Look { (Get-ItemProperty HKCU:\Software\Microsoft\Windows\CurrentVersion\Themes\Personalize -ErrorAction SilentlyContinue).AppsUseLightTheme }
foreach ($step in 1, 2) {
    $before = Look; Reopen; [System.Windows.Forms.SendKeys]::SendWait("system appearance"); Start-Sleep -Milliseconds 300; Press 0x0D
    Until-True { (Look) -ne $before } "the look of Windows did not change"
}
Reopen; [System.Windows.Forms.SendKeys]::SendWait("volume 25"); Start-Sleep -Milliseconds 300; Press 0x0D; Start-Sleep -Milliseconds 600; $null = Shot "44-volume"
& $Bin quit; Ended "quit"

# The settings file: written at the first start, and followed from then on while the program runs.
$set = & $Bin settings
if ($set -ne "$env:APPDATA\Orlok\settings.json") { Fail "it looks for its settings in $set" }
if (-not (Select-String -Quiet '"launcherShortcut": "option\+space"' $set)) { Get-Content $set; Fail "the first start did not write the settings down" }
function Said($text, $why) {
    for ($i = 0; $i -lt 50 -and -not (Select-String -Quiet $text "$Out\log.txt" -ErrorAction SilentlyContinue); $i++) { Start-Sleep -Milliseconds 100 }
    if (-not (Select-String -Quiet $text "$Out\log.txt")) { Get-Content $set; Fail $why }
}
Open-To-Type
Press 0x1B; Start-Sleep -Milliseconds 300
if (On-Screen) { Fail "Escape did not hide it before the settings" }
$notepad = ((Select-String "^Notepad`t" "$Out\apps.txt")[0].Line -split "`t")[1]
$s = Get-Content -Raw $set | ConvertFrom-Json
$s.general.launcherShortcut = "ctrl+f8"; $s.general.showInTray = $false; $s.appearance.theme = "light"
$s.applications.apps | Add-Member $notepad ([pscustomobject]@{ alias = "zz" })
# With a new file in the old one's place, as many editors save.
$s | ConvertTo-Json -Depth 8 | Set-Content -Encoding utf8BOM "$set.new"; Move-Item -Force "$set.new" $set
Said "ready, press ctrl\+f8" "it did not notice the new shortcut"
function At-Login { (Get-ItemProperty HKCU:\Software\Microsoft\Windows\CurrentVersion\Run -Name Orlok -ErrorAction SilentlyContinue).Orlok }
if (At-Login) { Fail "it starts at login although nobody asked for that" }
foreach ($on in $true, $false) {
    $s.general.launchAtLogin = $on; $s | ConvertTo-Json -Depth 8 | Set-Content -Encoding utf8BOM "$set.new"; Move-Item -Force "$set.new" $set
    for ($i = 0; $i -lt 50 -and [bool](At-Login) -ne $on; $i++) { Start-Sleep -Milliseconds 100 }
    if ([bool](At-Login) -ne $on) { Fail "asked for $on, it has '$(At-Login)' to start at login" }
    if ($on -and (At-Login) -ne "`"$Bin`" start") { Fail "Windows would start $(At-Login)" }
}
Summon; Start-Sleep -Milliseconds 300; if (On-Screen) { Fail "the old shortcut still opens it" }
Press 0x1B # what Alt+Space opens instead: the menu of the window in front. While that is open, Windows lets nobody take the keyboard
if ([Win]::FindWindowW("OrlokTray", [NullString]::Value) -ne [IntPtr]::Zero) { Fail "the tray icon stayed" }
function Summon-Again($why) {
    [Win]::keybd_event(0x11, 0, 0, [UIntPtr]::Zero); Press 0x77; [Win]::keybd_event(0x11, 0, 2, [UIntPtr]::Zero)
    for ($i = 0; $i -lt 30 -and -not ((On-Screen) -and [Win]::GetForegroundWindow() -eq $script:win); $i++) { Start-Sleep -Milliseconds 100 }
    if (-not (On-Screen) -or [Win]::GetForegroundWindow() -ne $script:win) { $null = Shot "failed"; Fail $why }
    Start-Sleep -Milliseconds 200
}
Summon-Again "the new shortcut did not open it"
Press 0x5A; Press 0x5A
$null = Shot "20-alias"
$count = @(Get-Process notepad -ErrorAction SilentlyContinue).Count
Press 0x0D
for ($i = 0; $i -lt 50 -and @(Get-Process notepad -ErrorAction SilentlyContinue).Count -le $count; $i++) { Start-Sleep -Milliseconds 100 }
if (@(Get-Process notepad -ErrorAction SilentlyContinue).Count -le $count) { Fail "the alias did not open its app" }
Get-Process notepad -ErrorAction SilentlyContinue | Where-Object { $_.StartTime -ge $since } | Stop-Process
# Each style, light and dark, over whatever is behind it.
$s = Get-Content -Raw $set | ConvertFrom-Json
foreach ($style in "glass", "fluent", "material", "orlok") {
    foreach ($theme in "dark", "light") {
        $s.appearance.style = $style; $s.appearance.theme = $theme
        $s | ConvertTo-Json -Depth 8 | Set-Content -Encoding utf8BOM "$set.new"; Move-Item -Force "$set.new" $set; Start-Sleep -Milliseconds 700
        Summon-Again "it did not open in the style $style"
        Start-Sleep -Milliseconds 300; $null = Shot "45-$style-$theme"
        Press 0x1B; Start-Sleep -Milliseconds 300
    }
}
# A mistake is said, and costs nothing. This time written in place.
(Get-Content -Raw $set).Replace('"light"', '"blue"').Replace('"showInTray": false', '"showInTray": true') | Set-Content $set
Said "appearance.theme. has a value" "it did not say what is wrong in the file"
Start-Sleep -Milliseconds 500; if ([Win]::FindWindowW("OrlokTray", [NullString]::Value) -eq [IntPtr]::Zero) { Fail "the tray icon did not come back" }
Summon-Again "it did not open after a mistake in the file"
$null = Shot "21-bad-settings"
# The settings window: the same things, with the mouse.
Chord 0x11 0xBC
$window = [IntPtr]::Zero
for ($i = 0; $i -lt 50; $i++) { $window = [Win]::FindWindowW("BloodUiWindowClass", "Orlok Settings"); if ($window -ne [IntPtr]::Zero -and [Win]::GetForegroundWindow() -eq $window) { break }; Start-Sleep -Milliseconds 100 }
if ($window -eq [IntPtr]::Zero -or [Win]::GetForegroundWindow() -ne $window) { $null = Shot "failed"; Fail "the settings window did not open in front" }
if (On-Screen) { Fail "the launcher stayed open over the settings" }
Start-Sleep -Milliseconds 500
$null = Shot "22-settings-general"
# Places are counted from under the title bar.
function Click-Setting($x, $y) {
    $r = New-Object Win+Rect; $null = [Win]::GetWindowRect($window, [ref]$r)
    $p = New-Object Win+Spot; $null = [Win]::ClientToScreen($window, [ref]$p)
    Click-In $window ($p.X - $r.Left + $x) ($p.Y - $r.Top + $y)
}
Click-Setting 800 97
$null = Shot "23-settings-recording"
Chord 0x11, 0x10 0x4B
Said "ready, press ctrl\+shift\+k" "the recorded shortcut does not work"
Click-Setting 857 444
Until-True { Select-String -Quiet '"theme": "dark"' $set } "the theme picked in the window is not in the file"
Click-Setting 60 160; Click-Setting 480 155
foreach ($key in 0x4E, 0x4F, 0x54, 0x45, 0x50, 0x41, 0x44) { Press $key }
$null = Shot "24-settings-search"
Click-Setting 740 195; Chord 0x11 0x41; Press 0x51; Press 0x51; Press 0x0D
Until-True { Select-String -Quiet '"alias": "qq"' $set } "the name given in the window is not in the file"
# A row's own keys are recorded beside its other name. The launcher's own are refused, with a way to move them.
Click-Setting 600 195; Chord 0x11, 0x10 0x4A
Until-True { Select-String -Quiet '"shortcut": "ctrl\+shift\+j"' $set } "the row's own shortcut is not in the file"
Click-Setting 600 195; Chord 0x11, 0x10 0x4B; Start-Sleep -Milliseconds 400; $null = Shot "50-row-shortcut-conflict"
if (Select-String -Quiet '"shortcut": "ctrl\+shift\+k"' $set) { Fail "a row took the launcher's own keys without asking" }
Press 0x1B
Press 0x1B; Press 0x1B
for ($i = 0; $i -lt 30 -and [Win]::FindWindowW("BloodUiWindowClass", "Orlok Settings") -ne [IntPtr]::Zero; $i++) { Start-Sleep -Milliseconds 100 }
if ([Win]::FindWindowW("BloodUiWindowClass", "Orlok Settings") -ne [IntPtr]::Zero) { $null = Shot "failed"; Fail "Escape did not close the settings window" }
# The row's own keys open the app from anywhere, and the launcher stays hidden.
Start-Sleep -Milliseconds 500; Chord 0x11, 0x10 0x4A
Until-True { @(Get-Process notepad -ErrorAction SilentlyContinue).Count -gt 0 } "the app's own shortcut did not open it"
if (On-Screen) { Fail "the app's own shortcut showed the launcher" }
Get-Process notepad -ErrorAction SilentlyContinue | Stop-Process
# A screen's shortcut opens it, and pressed again it closes it.
$s = Get-Content -Raw $set | ConvertFrom-Json
$s.commands.builtIn | Add-Member -NotePropertyName "orlok.calculator-history" -NotePropertyValue ([pscustomobject]@{ shortcut = "ctrl+shift+u" }) -Force
$s | ConvertTo-Json -Depth 8 | Set-Content -Encoding utf8 $set
Start-Sleep 1; Chord 0x11, 0x10 0x55
Until-True { On-Screen } "a screen's shortcut did not open it"
$null = Shot "51-row-shortcut-screen"
Chord 0x11, 0x10 0x55
Until-True { -not (On-Screen) } "pressed again, a screen's shortcut did not close it"
# Windows: three windows with titles of their own, one minimised. A search switches to one by its title, Return brings
# back the minimised one, and pressing the shortcut again with its keys held steps, and letting go switches.
Add-Type @"
using System; using System.Runtime.InteropServices;
public static class Shown { [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr w, int how); }
"@
$s = Get-Content -Raw $set | ConvertFrom-Json
$s.windows.enabled = $true
$s.commands.builtIn | Add-Member -NotePropertyName "orlok.switch-windows" -NotePropertyValue ([pscustomobject]@{ shortcut = "ctrl+shift+y" }) -Force
$s | ConvertTo-Json -Depth 8 | Set-Content -Encoding utf8 $set
$titled = @{}
foreach ($t in "alpha-notes", "beta-list", "gamma-log") {
    $titled[$t] = Start-Process powershell -PassThru -ArgumentList "-NoProfile", "-Command", "Add-Type -AssemblyName System.Windows.Forms; `$f = New-Object System.Windows.Forms.Form; `$f.Text = '$t'; [System.Windows.Forms.Application]::Run(`$f)"
}
function Handle($t) { $titled[$t].Refresh(); $titled[$t].MainWindowHandle }
Until-True { @($titled.Keys | Where-Object { (Handle $_) -ne [IntPtr]::Zero }).Count -eq 3 } "the three windows did not open"
$null = [Shown]::ShowWindow((Handle "beta-list"), 6); Start-Sleep 1
Chord 0x11, 0x10 0x59
Until-True { On-Screen } "the shortcut of the windows did not open them"
Start-Sleep -Milliseconds 800; $null = Shot "72-windows"
[System.Windows.Forms.SendKeys]::SendWait("alpha"); Start-Sleep -Milliseconds 300; Press 0x0D
Until-True { [Win]::GetForegroundWindow() -eq (Handle "alpha-notes") } "Return did not switch to the window that was found"
if (On-Screen) { Fail "the launcher stayed after switching" }
Chord 0x11, 0x10 0x59; Until-True { On-Screen } "the windows did not open again"; Start-Sleep -Milliseconds 800
[System.Windows.Forms.SendKeys]::SendWait("beta"); Start-Sleep -Milliseconds 300; Press 0x0D
Until-True { [Win]::GetForegroundWindow() -eq (Handle "beta-list") } "the minimised window did not come back"
foreach ($h in 0x11, 0x10) { [Win]::keybd_event($h, 0, 0, [UIntPtr]::Zero) }
Press 0x59; Until-True { On-Screen } "held keys did not open the windows"; Start-Sleep -Milliseconds 800; Press 0x59; Start-Sleep -Milliseconds 300
foreach ($h in 0x10, 0x11) { [Win]::keybd_event($h, 0, 2, [UIntPtr]::Zero) }
Until-True { [Win]::GetForegroundWindow() -eq (Handle "alpha-notes") } "letting go of the keys did not switch to the window behind"
# Moving windows: Left Half puts the window in front on the left of what the taskbar leaves free, Right Half on the
# right, and Restore back where it began. Each place is what the window shows, as DWM reads it, without the borders
# that Windows keeps unseen around it.
Add-Type @"
using System; using System.Runtime.InteropServices;
public static class Seen {
    [StructLayout(LayoutKind.Sequential)] public struct Box { public int Left, Top, Right, Bottom; }
    [DllImport("dwmapi.dll")] public static extern int DwmGetWindowAttribute(IntPtr w, int what, out Box b, int size);
}
"@
function Placed($h) { $b = New-Object Seen+Box; $null = [Seen]::DwmGetWindowAttribute($h, 9, [ref]$b, 16); "$($b.Left) $($b.Top) $($b.Right - $b.Left) $($b.Bottom - $b.Top)" }
$s = Get-Content -Raw $set | ConvertFrom-Json
$s | Add-Member -NotePropertyName windowManagement -NotePropertyValue ([pscustomobject]@{ enabled = $true }) -Force
$s | ConvertTo-Json -Depth 8 | Set-Content -Encoding utf8 $set
Start-Sleep 1
$mover = Handle "alpha-notes"; $began = Placed $mover
$free = [System.Windows.Forms.Screen]::FromHandle($mover).WorkingArea
$mid = $free.X + [int][Math]::Ceiling($free.Width / 2)
function Move-Front($words) {
    Chord 0x11, 0x10 0x4B; Until-True { On-Screen } "the launcher did not open to move a window"; Start-Sleep -Milliseconds 500
    [System.Windows.Forms.SendKeys]::SendWait($words); Start-Sleep -Milliseconds 300; Press 0x0D
    Until-True { -not (On-Screen) } "the launcher stayed after $words"; Start-Sleep -Milliseconds 800
}
Move-Front "left half"
$want = "$($free.X) $($free.Y) $($mid - $free.X) $($free.Height)"
if ((Placed $mover) -ne $want) { $null = Shot "failed"; Fail "Left Half put the window at $(Placed $mover), not $want" }
$null = Shot "73-left-half"
Move-Front "right half"
$want = "$mid $($free.Y) $($free.X + $free.Width - $mid) $($free.Height)"
if ((Placed $mover) -ne $want) { $null = Shot "failed"; Fail "Right Half put the window at $(Placed $mover), not $want" }
$null = Shot "74-right-half"
Move-Front "restore"
if ((Placed $mover) -ne $began) { $null = Shot "failed"; Fail "Restore put the window at $(Placed $mover), not back at $began" }
$null = Shot "75-restored"
# A size of one's own, from the settings file: 600 wide, half the free height, in the top left corner.
$s = Get-Content -Raw $set | ConvertFrom-Json
$s.windowManagement | Add-Member -NotePropertyName customSizes -NotePropertyValue @([pscustomobject]@{ name = "Writing Desk"; width = 600; height = "50%"; position = "top-left" }) -Force
$s | ConvertTo-Json -Depth 8 | Set-Content -Encoding utf8 $set
Start-Sleep 1
Move-Front "writing desk"
$want = "$($free.X) $($free.Y) 600 $([int][Math]::Ceiling($free.Height / 2))"
if ((Placed $mover) -ne $want) { $null = Shot "failed"; Fail "the size of one's own put the window at $(Placed $mover), not $want" }
$null = Shot "76-own-size"
Move-Front "restore"
if ((Placed $mover) -ne $began) { $null = Shot "failed"; Fail "Restore after a size of one's own put the window at $(Placed $mover), not back at $began" }
$titled.Values | Stop-Process -ErrorAction SilentlyContinue
Chord 0x11, 0x10 0x4B
for ($i = 0; $i -lt 30 -and -not ((On-Screen) -and [Win]::GetForegroundWindow() -eq $script:win); $i++) { Start-Sleep -Milliseconds 100 }
if (-not (On-Screen)) { $null = Shot "failed"; Fail "the recorded shortcut did not open it" }
# The settings file opens in the program for such files.
[System.Windows.Forms.SendKeys]::SendWait("settings file"); Start-Sleep -Milliseconds 300; Press 0x0D; Start-Sleep 3
if (On-Screen) { Fail "opening the settings file did not hide it" }
$null = Shot "25-settings-file"
# Windows may not take our program, and Orlok then uses Notepad.
function In-Notepad { [Win]::FindWindowW("Notepad", "settings.json - Notepad") -ne [IntPtr]::Zero }
for ($i = 0; $i -lt 50 -and -not ((Test-Path "$Out\opened.json") -or (In-Notepad)); $i++) { Start-Sleep -Milliseconds 100 }
if (Test-Path "$Out\opened.json") {
    if ((Get-FileHash "$Out\opened.json").Hash -ne (Get-FileHash $set).Hash) { Fail "another file than the settings was opened" }
    Write-Output "the settings opened in the program for such files"
} elseif (In-Notepad) {
    Write-Output "the settings opened in Notepad"
    Get-Process notepad | Where-Object MainWindowTitle -eq "settings.json - Notepad" | Stop-Process
} else { Fail "the settings did not open in anything" }
Remove-Item -Recurse $ours
& $Bin quit; Ended "quit"

# Started as from Explorer, it does not keep the console window that Windows opens for it.
$script:app = Start-Process $Bin -PassThru
$null = $app.Handle
$script:win = [IntPtr]::Zero
for ($i = 0; $i -lt 100 -and -not (On-Screen); $i++) { Start-Sleep -Milliseconds 100; $script:win = [Win]::FindWindowW("BloodUiWindowClass", "Orlok") }
if (-not (On-Screen)) { Fail "started from Explorer, it did not open" }
$null = Shot "10-from-explorer"
& $Bin quit
Ended "quit"
# The very first start says welcome, and the launcher comes when that is done.
Remove-Item $set
$script:app = Start-Process $Bin -PassThru -NoNewWindow; $null = $app.Handle
for ($i = 0; $i -lt 100 -and [Win]::GetForegroundWindow() -ne [Win]::FindWindowW("BloodUiWindowClass", "Orlok Settings"); $i++) { Start-Sleep -Milliseconds 100 }
$null = Shot "45-welcome"
if ([Win]::FindWindowW("BloodUiWindowClass", "Orlok Settings") -eq [IntPtr]::Zero) { Fail "the first start did not say welcome" }
$script:win = [Win]::FindWindowW("BloodUiWindowClass", "Orlok"); if (On-Screen) { Fail "the launcher is in front of the welcome" }
Press 0x1B
for ($i = 0; $i -lt 50 -and -not (On-Screen); $i++) { Start-Sleep -Milliseconds 100; $script:win = [Win]::FindWindowW("BloodUiWindowClass", "Orlok") }
if (-not (On-Screen)) { $null = Shot "failed"; Fail "the launcher did not come after the welcome" }
& $Bin quit; Ended "quit"
Write-Output "drove the real window: opens, takes focus, hovers, scrolls, searches, opens a menu, runs a row, comes and goes with the shortcut and other copies, gives the keyboard back, finds and opens apps"
