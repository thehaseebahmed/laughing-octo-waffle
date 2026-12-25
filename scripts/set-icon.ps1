# Puts an .ico file into a program as its icon. Windows itself does the writing.
param([string]$Program, [string]$Icon)
$ErrorActionPreference = "Stop"
Add-Type @'
using System; using System.Runtime.InteropServices;
public static class Res {
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] public static extern IntPtr BeginUpdateResourceW(string file, bool clear);
    [DllImport("kernel32.dll", SetLastError = true)] public static extern bool UpdateResourceW(IntPtr h, IntPtr type, IntPtr name, ushort lang, byte[] data, uint size);
    [DllImport("kernel32.dll", SetLastError = true)] public static extern bool EndUpdateResourceW(IntPtr h, bool discard);
}
'@
function Must($ok) { if (-not $ok) { throw "Windows error $([Runtime.InteropServices.Marshal]::GetLastWin32Error())" } }
$ico = [IO.File]::ReadAllBytes((Resolve-Path $Icon))
$count = [BitConverter]::ToUInt16($ico, 4)
$h = [Res]::BeginUpdateResourceW((Resolve-Path $Program).Path, $false)
Must ($h -ne [IntPtr]::Zero)
# The list of sizes ends each line with where the picture is in the file. In a program it is the picture's number.
$group = New-Object IO.MemoryStream
$group.Write($ico, 0, 6)
for ($i = 0; $i -lt $count; $i++) {
    $at = 6 + 16 * $i
    $size = [BitConverter]::ToUInt32($ico, $at + 8); $from = [BitConverter]::ToUInt32($ico, $at + 12)
    $picture = New-Object byte[] $size
    [Array]::Copy($ico, $from, $picture, 0, $size)
    Must ([Res]::UpdateResourceW($h, [IntPtr]3, [IntPtr]($i + 1), 0, $picture, $size))
    $group.Write($ico, $at, 12)
    $group.Write([BitConverter]::GetBytes([uint16]($i + 1)), 0, 2)
}
$list = $group.ToArray()
Must ([Res]::UpdateResourceW($h, [IntPtr]14, [IntPtr]1, 0, $list, $list.Length))
Must ([Res]::EndUpdateResourceW($h, $false))
Write-Output "$count icon sizes in $Program"
