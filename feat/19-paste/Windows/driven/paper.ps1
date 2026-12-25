Add-Type -AssemblyName System.Windows.Forms
$form = New-Object System.Windows.Forms.Form; $form.Text = 'Paper'; $form.TopMost = $true
$box = New-Object System.Windows.Forms.TextBox; $box.Multiline = $true; $box.Dock = 'Fill'; $form.Controls.Add($box)
$box.Add_TextChanged({ [System.IO.File]::WriteAllText('D:\a\laughing-octo-waffle\laughing-octo-waffle\out\driven\paper.txt', $box.Text) })
$form.Add_Shown({ $form.Activate() })
[System.Windows.Forms.Application]::Run($form)
