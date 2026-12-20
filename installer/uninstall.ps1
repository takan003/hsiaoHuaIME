$ErrorActionPreference = 'Stop'

function Test-Admin {
  $identity = [Security.Principal.WindowsIdentity]::GetCurrent()
  $principal = [Security.Principal.WindowsPrincipal]::new($identity)
  return $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
}

function Test-Sta {
  return [Threading.Thread]::CurrentThread.GetApartmentState() -eq 'STA'
}

if (-not (Test-Sta) -or -not (Test-Admin)) {
  $script = $MyInvocation.MyCommand.Path
  $process = Start-Process -FilePath powershell.exe -Verb RunAs -Wait -PassThru -ArgumentList @(
    '-NoProfile', '-STA', '-ExecutionPolicy', 'Bypass', '-File', "`"$script`""
  )
  exit $process.ExitCode
}

function Show-UninstallPrompt {
  Add-Type -AssemblyName System.Windows.Forms
  Add-Type -AssemblyName System.Drawing
  [System.Windows.Forms.Application]::EnableVisualStyles()

  $form = New-Object System.Windows.Forms.Form
  $form.Text = '移除小花輸入法'
  $form.FormBorderStyle = 'FixedDialog'
  $form.StartPosition = 'CenterScreen'
  $form.MaximizeBox = $false
  $form.MinimizeBox = $false
  $form.ClientSize = New-Object System.Drawing.Size(420, 230)
  $form.Font = New-Object System.Drawing.Font('Microsoft JhengHei UI', 10)

  $label = New-Object System.Windows.Forms.Label
  $label.Text = "要移除小花輸入法。請選擇是否一併移除下面的資料。`r`n沒有勾選的會留在這台電腦。"
  $label.Location = New-Object System.Drawing.Point(20, 18)
  $label.Size = New-Object System.Drawing.Size(380, 48)

  $hotkeys = New-Object System.Windows.Forms.CheckBox
  $hotkeys.Text = '熱鍵組合'
  $hotkeys.Location = New-Object System.Drawing.Point(24, 78)
  $hotkeys.Size = New-Object System.Drawing.Size(360, 28)

  $freq = New-Object System.Windows.Forms.CheckBox
  $freq.Text = '我的詞頻表'
  $freq.Location = New-Object System.Drawing.Point(24, 108)
  $freq.Size = New-Object System.Drawing.Size(360, 28)

  $phrases = New-Object System.Windows.Forms.CheckBox
  $phrases.Text = '自訂常用詞語庫'
  $phrases.Location = New-Object System.Drawing.Point(24, 138)
  $phrases.Size = New-Object System.Drawing.Size(360, 28)

  $remove = New-Object System.Windows.Forms.Button
  $remove.Text = '移除'
  $remove.Location = New-Object System.Drawing.Point(214, 184)
  $remove.Size = New-Object System.Drawing.Size(88, 30)
  $remove.DialogResult = [System.Windows.Forms.DialogResult]::OK

  $cancel = New-Object System.Windows.Forms.Button
  $cancel.Text = '取消'
  $cancel.Location = New-Object System.Drawing.Point(312, 184)
  $cancel.Size = New-Object System.Drawing.Size(88, 30)
  $cancel.DialogResult = [System.Windows.Forms.DialogResult]::Cancel

  $form.Controls.AddRange(@($label, $hotkeys, $freq, $phrases, $remove, $cancel))
  $form.AcceptButton = $remove
  $form.CancelButton = $cancel
  $result = $form.ShowDialog()
  $choice = [pscustomobject]@{
    Confirmed = $result -eq [System.Windows.Forms.DialogResult]::OK
    Hotkeys = $hotkeys.Checked
    Frequency = $freq.Checked
    Phrases = $phrases.Checked
  }
  $form.Dispose()
  return $choice
}

function Remove-HotkeySettings([string]$path) {
  if (-not (Test-Path -LiteralPath $path)) { return }
  try {
    $settings = Get-Content -LiteralPath $path -Raw -Encoding UTF8 | ConvertFrom-Json
  } catch {
    return
  }
  if ($null -eq $settings) { return }
  foreach ($name in @('hotkeys', 'symbolHotkeys')) {
    if ($settings.PSObject.Properties[$name]) {
      $settings.PSObject.Properties.Remove($name)
    }
  }
  $json = $settings | ConvertTo-Json -Depth 8
  $utf8 = New-Object System.Text.UTF8Encoding $false
  [System.IO.File]::WriteAllText($path, $json, $utf8)
}

$choice = Show-UninstallPrompt
if (-not $choice.Confirmed) {
  Write-Host '已取消移除。'
  exit 0
}

Get-Process | Where-Object {
  $_.Path -and ($_.Path -like '*\wanYung\ui\*' -or $_.Path -like '*\HsiaoHuaIME\ui\*')
} | Stop-Process -Force -ErrorAction SilentlyContinue

$reg64 = Join-Path $env:SystemRoot 'System32\regsvr32.exe'
$reg86 = Join-Path $env:SystemRoot 'SysWOW64\regsvr32.exe'
$roots = @(
  (Join-Path ${env:ProgramFiles} 'HsiaoHuaIME'),
  (Join-Path ${env:ProgramFiles} 'wanYung')
)

foreach ($dest in $roots) {
  $dll64 = Join-Path $dest 'HsiaoHuaTSF.dll'
  $dll86 = Join-Path $dest 'x86\HsiaoHuaTSF.dll'
  $legacy64 = Join-Path $dest 'wanYungTSF.dll'
  $legacy86 = Join-Path $dest 'x86\wanYungTSF.dll'
  foreach ($dll in @($dll64, $legacy64)) {
    if (Test-Path $dll) { & $reg64 /s /u $dll }
  }
  foreach ($dll in @($dll86, $legacy86)) {
    if (Test-Path $dll) { & $reg86 /s /u $dll }
  }
}

Start-Sleep -Seconds 1
foreach ($dest in $roots) {
  $ui = Join-Path $dest 'ui'
  if (Test-Path -LiteralPath $ui) {
    $item = Get-Item -LiteralPath $ui -Force
    if ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) {
      cmd.exe /c "rmdir `"$ui`"" | Out-Null
    }
  }
  if (Test-Path $dest) {
    Remove-Item $dest -Recurse -Force -ErrorAction SilentlyContinue
  }
}

$startMenu = Join-Path $env:ProgramData 'Microsoft\Windows\Start Menu\Programs\小花輸入法'
if (Test-Path -LiteralPath $startMenu) {
  Remove-Item -LiteralPath $startMenu -Recurse -Force -ErrorAction SilentlyContinue
}

Remove-Item -Path 'HKLM:\Software\Microsoft\Windows\CurrentVersion\Uninstall\HsiaoHuaIME' -Recurse -Force -ErrorAction SilentlyContinue

$dataRoots = @(
  (Join-Path $env:LOCALAPPDATA 'HsiaoHuaIME'),
  (Join-Path $env:LOCALAPPDATA 'wanYung')
)
foreach ($dir in $dataRoots) {
  if (-not (Test-Path -LiteralPath $dir)) { continue }
  if ($choice.Hotkeys) { Remove-HotkeySettings (Join-Path $dir 'settings.json') }
  if ($choice.Frequency) { Remove-Item -LiteralPath (Join-Path $dir 'user-freq.json') -Force -ErrorAction SilentlyContinue }
  if ($choice.Phrases) { Remove-Item -LiteralPath (Join-Path $dir 'custom-phrases.json') -Force -ErrorAction SilentlyContinue }
}

Write-Host '小花輸入法已移除。若檔案仍被占用，請登出後再刪除安裝目錄。'
