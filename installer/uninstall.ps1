$ErrorActionPreference = 'Stop'

function Test-Admin {
  $identity = [Security.Principal.WindowsIdentity]::GetCurrent()
  $principal = [Security.Principal.WindowsPrincipal]::new($identity)
  return $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
}

if (-not (Test-Admin)) {
  $script = $MyInvocation.MyCommand.Path
  Start-Process -FilePath powershell.exe -Verb RunAs -ArgumentList @(
    '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', "`"$script`""
  ) | Out-Null
  exit 0
}

$dest = Join-Path ${env:ProgramFiles} 'wanYung'
$dll64 = Join-Path $dest 'wanYungTSF.dll'
$dll86 = Join-Path $dest 'x86\wanYungTSF.dll'
$reg64 = Join-Path $env:SystemRoot 'System32\regsvr32.exe'
$reg86 = Join-Path $env:SystemRoot 'SysWOW64\regsvr32.exe'

if (Test-Path $dll64) { & $reg64 /s /u $dll64 }
if (Test-Path $dll86) { & $reg86 /s /u $dll86 }

Start-Sleep -Seconds 1
if (Test-Path $dest) {
  Remove-Item $dest -Recurse -Force -ErrorAction SilentlyContinue
}

Write-Host '小花輸入法已移除。若檔案仍被占用，請登出後再刪除安裝目錄。'
