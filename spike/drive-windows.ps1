# Runs the spike's real window on Windows and drives it with real key events.
param([string]$Bin, [string]$Out)
New-Item -ItemType Directory -Force $Out | Out-Null
Add-Type -AssemblyName System.Windows.Forms, System.Drawing
Add-Type @'
using System; using System.Runtime.InteropServices;
public static class Keys2 { [DllImport("user32.dll")] public static extern void keybd_event(byte vk, byte scan, uint flags, UIntPtr extra); }
'@
function Key([byte[]]$vks) {
    foreach ($k in $vks) { [Keys2]::keybd_event($k, 0, 0, [UIntPtr]::Zero) }
    [array]::Reverse($vks)
    foreach ($k in $vks) { [Keys2]::keybd_event($k, 0, 2, [UIntPtr]::Zero) }
    Start-Sleep -Milliseconds 500
}
function Shot($name) {
    $b = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
    $bmp = New-Object System.Drawing.Bitmap $b.Width, $b.Height
    try { [System.Drawing.Graphics]::FromImage($bmp).CopyFromScreen($b.Location, [System.Drawing.Point]::Empty, $b.Size); $bmp.Save("$Out\$name.png") }
    catch { Write-Output "no screen capture: $_" }
}
$app = Start-Process -FilePath $Bin -ArgumentList "window", "20" -RedirectStandardError "$Out\log.txt" -PassThru -NoNewWindow
for ($i = 0; $i -lt 100 -and -not (Select-String -Quiet ready "$Out\log.txt"); $i++) { Start-Sleep -Milliseconds 100 }
Start-Sleep 1
Shot "1-open"
Key 0x28; Key 0x28; Key 0x0D; Shot "2-selected"
Key 0x1B; Shot "3-hidden"
Key @(0x12, 0x10, 0x20); Start-Sleep -Milliseconds 500; Shot "4-summoned"
Key 0x26
$app.WaitForExit(30000) | Out-Null
Get-Content "$Out\log.txt"
