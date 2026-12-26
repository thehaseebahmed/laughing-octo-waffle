Add-Type -AssemblyName System.Windows.Forms
$f = New-Object System.Windows.Forms.Form; $f.Text = 'menu-paper'
$menu = New-Object System.Windows.Forms.MainMenu; $file = $menu.MenuItems.Add('&File')
$stamp = New-Object System.Windows.Forms.MenuItem '&Stamp'; $stamp.Shortcut = 'CtrlS'; $stamp.add_Click({ $f.Text = 'menu-stamped' })
$null = $file.MenuItems.Add($stamp); $null = $file.MenuItems.Add('&Close'); $null = $menu.MenuItems.Add('&Help').MenuItems.Add('&About')
$f.Menu = $menu; [System.Windows.Forms.Application]::Run($f)
