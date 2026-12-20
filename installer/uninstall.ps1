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

Remove-Item -Path 'HKLM:\Software\Microsoft\Windows\CurrentVersion\Uninstall\HsiaoHuaIME' -Recurse -Force -ErrorAction SilentlyContinue

Write-Host '小花輸入法已移除。若檔案仍被占用，請登出後再刪除安裝目錄。'
