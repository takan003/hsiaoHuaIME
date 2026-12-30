$ErrorActionPreference = 'Stop'

function Test-Admin {
  $identity = [Security.Principal.WindowsIdentity]::GetCurrent()
  $principal = [Security.Principal.WindowsPrincipal]::new($identity)
  return $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
}

if (-not (Test-Admin)) {
  $script = $MyInvocation.MyCommand.Path
  $process = Start-Process -FilePath powershell.exe -Verb RunAs -Wait -PassThru -ArgumentList @(
    '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', "`"$script`""
  )
  exit $process.ExitCode
}

function Copy-Replace([string]$src, [string]$dst) {
  $dir = Split-Path -Parent $dst
  New-Item -ItemType Directory -Force -Path $dir | Out-Null
  if (Test-Path $dst) {
    try {
      Remove-Item $dst -Force
    } catch {
      $bak = $dst + '.' + [guid]::NewGuid().ToString('N') + '.old'
      Move-Item $dst $bak -Force
    }
  }
  Copy-Item $src $dst -Force
}

function Remove-LinkOrTree([string]$path) {
  if (-not (Test-Path -LiteralPath $path)) { return }
  $item = Get-Item -LiteralPath $path -Force
  if ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) {
    if ($item.PSIsContainer) {
      cmd.exe /c "rmdir `"$path`""
      if ($LASTEXITCODE -ne 0 -or (Test-Path -LiteralPath $path)) {
        throw "無法移除連結：$path"
      }
    } else {
      Remove-Item -LiteralPath $path -Force
    }
    return
  }
  Remove-Item -LiteralPath $path -Recurse -Force
}

function Publish-LegacyUi([string]$uiDest, [string]$legacy) {
  $legacyUi = Join-Path $legacy 'ui'
  New-Item -ItemType Directory -Force -Path $legacy | Out-Null
  Remove-LinkOrTree $legacyUi
  cmd.exe /c "mklink /J `"$legacyUi`" `"$uiDest`"" | Out-Null
  if ($LASTEXITCODE -ne 0 -or -not (Test-Path -LiteralPath (Join-Path $legacyUi 'app\main.cjs'))) {
    New-Item -ItemType Directory -Force -Path $legacyUi | Out-Null
    Copy-Item -Path (Join-Path $uiDest '*') -Destination $legacyUi -Recurse -Force
  }
  $runtime = Join-Path $legacyUi 'runtime'
  $electron = Join-Path $runtime 'electron.exe'
  $branded = Join-Path $runtime 'HsiaoHuaIME.exe'
  if (-not (Test-Path -LiteralPath $branded)) { $branded = Join-Path $runtime '小花輸入法.exe' }
  if (-not (Test-Path -LiteralPath $electron) -and (Test-Path -LiteralPath $branded)) {
    Copy-Item -LiteralPath $branded -Destination $electron -Force
  }
  if (-not (Test-Path -LiteralPath $electron) -or -not (Test-Path -LiteralPath (Join-Path $legacyUi 'app\main.cjs'))) {
    throw "無法保留舊版輸入法要找的介面：$legacyUi"
  }
}

function Register-Ime([string]$regsvr32, [string]$dll) {
  for ($attempt = 1; $attempt -le 3; $attempt += 1) {
    $process = Start-Process -FilePath $regsvr32 -ArgumentList @('/s', "`"$dll`"") -Wait -PassThru
    if ($process.ExitCode -eq 0) { return }
    Start-Sleep -Milliseconds 400
  }
  throw "註冊失敗：$dll"
}

function Unregister-Ime([string]$regsvr32, [string]$dll) {
  if (Test-Path $dll) {
    Start-Process -FilePath $regsvr32 -ArgumentList @('/s', '/u', "`"$dll`"") -Wait | Out-Null
  }
}

$here = $PSScriptRoot
$root = Split-Path -Parent $here
$dllName = 'HsiaoHuaTSF.dll'
if (Test-Path (Join-Path $here $dllName)) {
  $source64 = $here
  $source86 = Join-Path $here 'x86'
} else {
  $source64 = Join-Path $root 'native\out\x64'
  $source86 = Join-Path $root 'native\out\x86'
}
$dest = Join-Path ${env:ProgramFiles} 'HsiaoHuaIME'
$legacy = Join-Path ${env:ProgramFiles} 'wanYung'

if (-not (Test-Path (Join-Path $source64 $dllName))) {
  throw "找不到 $dllName：$source64"
}

$reg64 = Join-Path $env:SystemRoot 'System32\regsvr32.exe'
$reg86 = Join-Path $env:SystemRoot 'SysWOW64\regsvr32.exe'

Get-Process | Where-Object {
  $_.Path -and ($_.Path -like '*\wanYung\ui\*' -or $_.Path -like '*\HsiaoHuaIME\ui\*')
} | Stop-Process -Force -ErrorAction SilentlyContinue

Unregister-Ime $reg64 (Join-Path $legacy 'wanYungTSF.dll')
Unregister-Ime $reg86 (Join-Path $legacy 'x86\wanYungTSF.dll')
Unregister-Ime $reg64 (Join-Path $dest 'HsiaoHuaTSF.dll')
Unregister-Ime $reg86 (Join-Path $dest 'x86\HsiaoHuaTSF.dll')

New-Item -ItemType Directory -Force -Path $dest, (Join-Path $dest 'x86') | Out-Null
Copy-Replace (Join-Path $source64 $dllName) (Join-Path $dest $dllName)
Copy-Replace (Join-Path $source64 'dict.bin') (Join-Path $dest 'dict.bin')
Copy-Replace (Join-Path $source86 $dllName) (Join-Path $dest "x86\$dllName")
Copy-Replace (Join-Path $source86 'dict.bin') (Join-Path $dest 'x86\dict.bin')

$uiSource = Join-Path $root 'native\out\ui'
if (-not (Test-Path -LiteralPath (Join-Path $uiSource 'runtime\HsiaoHuaIME.exe')) -and
    -not (Test-Path -LiteralPath (Join-Path $uiSource 'runtime\小花輸入法.exe'))) {
  $uiSource = Join-Path $here 'ui'
}
if ((Test-Path -LiteralPath (Join-Path $uiSource 'runtime\HsiaoHuaIME.exe')) -or
    (Test-Path -LiteralPath (Join-Path $uiSource 'runtime\小花輸入法.exe'))) {
  $uiDest = Join-Path $dest 'ui'
  Remove-LinkOrTree (Join-Path $legacy 'ui')
  if (Test-Path $uiDest) { Remove-Item $uiDest -Recurse -Force }
  Copy-Item $uiSource $uiDest -Recurse -Force
  Publish-LegacyUi $uiDest $legacy
}
Copy-Item (Join-Path $PSScriptRoot 'uninstall.ps1') (Join-Path $dest 'uninstall.ps1') -Force
$uninstallKey = 'HKLM:\Software\Microsoft\Windows\CurrentVersion\Uninstall\HsiaoHuaIME'
New-Item -Path $uninstallKey -Force | Out-Null
$icon = Join-Path $dest 'ui\runtime\HsiaoHuaIME.exe'
if (-not (Test-Path -LiteralPath $icon)) { $icon = Join-Path $dest 'ui\runtime\小花輸入法.exe' }
if (-not (Test-Path -LiteralPath $icon)) { $icon = Join-Path $dest 'HsiaoHuaTSF.dll' }
$uninstallCmd = "powershell.exe -NoProfile -STA -ExecutionPolicy Bypass -File `"$(Join-Path $dest 'uninstall.ps1')`""
Set-ItemProperty -Path $uninstallKey -Name DisplayName -Value '小花輸入法'
Set-ItemProperty -Path $uninstallKey -Name DisplayVersion -Value '1.0.10'
Set-ItemProperty -Path $uninstallKey -Name Publisher -Value '小花輸入法'
Set-ItemProperty -Path $uninstallKey -Name InstallLocation -Value $dest
Set-ItemProperty -Path $uninstallKey -Name DisplayIcon -Value $icon
Set-ItemProperty -Path $uninstallKey -Name UninstallString -Value $uninstallCmd
Set-ItemProperty -Path $uninstallKey -Name NoModify -Value 1 -Type DWord
Set-ItemProperty -Path $uninstallKey -Name NoRepair -Value 1 -Type DWord

$startMenu = Join-Path $env:ProgramData 'Microsoft\Windows\Start Menu\Programs\小花輸入法'
New-Item -ItemType Directory -Force -Path $startMenu | Out-Null
$shortcut = (New-Object -ComObject WScript.Shell).CreateShortcut((Join-Path $startMenu '移除小花輸入法.lnk'))
$shortcut.TargetPath = Join-Path $env:SystemRoot 'System32\WindowsPowerShell\v1.0\powershell.exe'
$shortcut.Arguments = "-NoProfile -STA -ExecutionPolicy Bypass -File `"$(Join-Path $dest 'uninstall.ps1')`""
$shortcut.WorkingDirectory = $dest
$shortcut.WindowStyle = 1
$shortcut.IconLocation = $icon
$shortcut.Description = '移除小花輸入法'
$shortcut.Save()

Register-Ime $reg64 (Join-Path $dest $dllName)
Register-Ime $reg86 (Join-Path $dest "x86\$dllName")
Register-Ime $reg64 (Join-Path $dest $dllName)

Get-ChildItem $dest -Recurse -Force -ErrorAction SilentlyContinue |
  Where-Object { $_.Name -like '*.old' } |
  Remove-Item -Force -ErrorAction SilentlyContinue

if (Test-Path $legacy) {
  Get-ChildItem $legacy -Force -ErrorAction SilentlyContinue |
    Where-Object { $_.Name -ne 'ui' } |
    ForEach-Object {
      try {
        Remove-LinkOrTree $_.FullName
      } catch {
        # 舊 DLL 仍被已開啟的程式載入時，留到那些程式結束後再清。
      }
    }
}

Write-Host "小花輸入法已安裝到 $dest"
Write-Host "請用 Win+Space 切換到「小花輸入法」。已開啟的程式請重新啟動。"
