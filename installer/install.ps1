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

$here = $PSScriptRoot
$root = Split-Path -Parent $here
if (Test-Path (Join-Path $here 'wanYungTSF.dll')) {
  $source64 = $here
  $source86 = Join-Path $here 'x86'
} else {
  $source64 = Join-Path $root 'native\out\x64'
  $source86 = Join-Path $root 'native\out\x86'
}
$dest = Join-Path ${env:ProgramFiles} 'wanYung'

if (-not (Test-Path (Join-Path $source64 'wanYungTSF.dll'))) {
  throw "找不到 wanYungTSF.dll：$source64"
}

New-Item -ItemType Directory -Force -Path $dest, (Join-Path $dest 'x86') | Out-Null
Copy-Item (Join-Path $source64 'wanYungTSF.dll') (Join-Path $dest 'wanYungTSF.dll') -Force
Copy-Item (Join-Path $source64 'dict.bin') (Join-Path $dest 'dict.bin') -Force
Copy-Item (Join-Path $source86 'wanYungTSF.dll') (Join-Path $dest 'x86\wanYungTSF.dll') -Force
Copy-Item (Join-Path $source86 'dict.bin') (Join-Path $dest 'x86\dict.bin') -Force
$uiSource = Join-Path $root 'native\out\ui'
if (-not (Test-Path (Join-Path $uiSource 'runtime\electron.exe'))) {
  $uiSource = Join-Path $here 'ui'
}
if (Test-Path (Join-Path $uiSource 'runtime\electron.exe')) {
  $uiDest = Join-Path $dest 'ui'
  if (Test-Path $uiDest) { Remove-Item $uiDest -Recurse -Force }
  Copy-Item $uiSource $uiDest -Recurse -Force
}
Copy-Item (Join-Path $PSScriptRoot 'uninstall.ps1') (Join-Path $dest 'uninstall.ps1') -Force

function Register-Ime([string]$regsvr32, [string]$dll) {
  for ($attempt = 1; $attempt -le 3; $attempt += 1) {
    $process = Start-Process -FilePath $regsvr32 -ArgumentList @('/s', "`"$dll`"") -Wait -PassThru
    if ($process.ExitCode -eq 0) { return }
    Start-Sleep -Milliseconds 400
  }
  throw "註冊失敗：$dll"
}

$reg64 = Join-Path $env:SystemRoot 'System32\regsvr32.exe'
$reg86 = Join-Path $env:SystemRoot 'SysWOW64\regsvr32.exe'
Register-Ime $reg64 (Join-Path $dest 'wanYungTSF.dll')
Register-Ime $reg86 (Join-Path $dest 'x86\wanYungTSF.dll')
Register-Ime $reg64 (Join-Path $dest 'wanYungTSF.dll')

Write-Host "小花輸入法已安裝到 $dest"
Write-Host "請用 Win+Space 切換到「小花輸入法」。"
