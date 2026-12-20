$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $PSScriptRoot
$version = (Get-Content (Join-Path $root 'package.json') -Raw | ConvertFrom-Json).version
$out = Join-Path $root 'native\out'
$package = Join-Path $out 'package'
$stage = Join-Path $out 'setup-stage'
$dll64 = Join-Path $out 'x64\HsiaoHuaTSF.dll'
$dll86 = Join-Path $out 'x86\HsiaoHuaTSF.dll'
$dict64 = Join-Path $out 'x64\dict.bin'
$dict86 = Join-Path $out 'x86\dict.bin'
$ui = Join-Path $out 'ui'
$uiExe = Join-Path $ui 'runtime\小花輸入法.exe'
if (-not (Test-Path -LiteralPath $uiExe)) { $uiExe = Join-Path $ui 'runtime\HsiaoHuaIME.exe' }

foreach ($path in @($dll64, $dll86, $dict64, $dict86, $uiExe)) {
  if (-not (Test-Path -LiteralPath $path)) {
    throw "缺少建置產物：$path。請先執行 npm run build:native。"
  }
}

function Reset-Dir([string]$path) {
  if (Test-Path -LiteralPath $path) { Remove-Item -LiteralPath $path -Recurse -Force }
  New-Item -ItemType Directory -Force -Path $path | Out-Null
}

Reset-Dir $package
New-Item -ItemType Directory -Force -Path (Join-Path $package 'x86') | Out-Null
Copy-Item -LiteralPath $dll64 -Destination (Join-Path $package 'HsiaoHuaTSF.dll') -Force
Copy-Item -LiteralPath $dict64 -Destination (Join-Path $package 'dict.bin') -Force
Copy-Item -LiteralPath $dll86 -Destination (Join-Path $package 'x86\HsiaoHuaTSF.dll') -Force
Copy-Item -LiteralPath $dict86 -Destination (Join-Path $package 'x86\dict.bin') -Force
Copy-Item -LiteralPath $ui -Destination (Join-Path $package 'ui') -Recurse -Force
$packagedUi = Join-Path $package 'ui\runtime\小花輸入法.exe'
$asciiUi = Join-Path $package 'ui\runtime\HsiaoHuaIME.exe'
if (Test-Path -LiteralPath $packagedUi) {
  Move-Item -LiteralPath $packagedUi -Destination $asciiUi -Force
}
Copy-Item -LiteralPath (Join-Path $root 'installer\install.ps1') -Destination (Join-Path $package 'install.ps1') -Force
Copy-Item -LiteralPath (Join-Path $root 'installer\uninstall.ps1') -Destination (Join-Path $package 'uninstall.ps1') -Force
Copy-Item -LiteralPath (Join-Path $root 'installer\install.bat') -Destination (Join-Path $package 'install.bat') -Force
Copy-Item -LiteralPath (Join-Path $root 'installer\uninstall.bat') -Destination (Join-Path $package 'uninstall.bat') -Force
Copy-Item -LiteralPath (Join-Path $root 'NOTICE.md') -Destination (Join-Path $package 'NOTICE.md') -Force

$readme = @"
HsiaoHua IME $version

1. Double-click HsiaoHuaIME-$version-setup.exe.
2. If Windows SmartScreen appears, choose More info, then Run anyway.
3. Allow administrator permission.
4. After installation, use Win+Space and switch to 小花輸入法.
5. Restart apps that were already open so they load the new IME.

You can also unzip HsiaoHuaIME-$version.zip and run install.bat.

To uninstall, open Start and choose 移除小花輸入法, remove 小花輸入法 from Windows Settings, or run uninstall.ps1 in the install folder. Uninstall asks whether to remove hotkey combinations, your phrase frequency table, and your custom phrase library.

Dictionary data comes from McBopomofo. See NOTICE.md.
"@
$utf8 = New-Object System.Text.UTF8Encoding $true
[System.IO.File]::WriteAllText((Join-Path $package 'INSTALL.txt'), $readme, $utf8)

$zip = Join-Path $out "HsiaoHuaIME-$version.zip"
if (Test-Path -LiteralPath $zip) { Remove-Item -LiteralPath $zip -Force }
Compress-Archive -Path (Join-Path $package '*') -DestinationPath $zip -CompressionLevel Optimal

Reset-Dir $stage
Copy-Item -LiteralPath $zip -Destination (Join-Path $stage 'payload.zip') -Force
$setupCmd = @"
@echo off
setlocal
set "DEST=%TEMP%\HsiaoHuaIME-setup"
if exist "%DEST%" rmdir /s /q "%DEST%"
mkdir "%DEST%"
powershell -NoProfile -ExecutionPolicy Bypass -Command "Expand-Archive -LiteralPath '%~dp0payload.zip' -DestinationPath '%DEST%' -Force"
if errorlevel 1 (
  echo 無法解開安裝檔。
  pause
  exit /b 1
)
powershell -NoProfile -ExecutionPolicy Bypass -File "%DEST%\install.ps1"
if errorlevel 1 (
  echo 安裝失敗。
  pause
  exit /b 1
)
"@
[System.IO.File]::WriteAllText((Join-Path $stage 'setup.cmd'), $setupCmd, [System.Text.Encoding]::ASCII)

$setupExe = Join-Path $out "HsiaoHuaIME-$version-setup.exe"
if (Test-Path -LiteralPath $setupExe) { Remove-Item -LiteralPath $setupExe -Force }
$sed = Join-Path $stage 'setup.sed'
$sedText = @"
[Version]
Class=IEXPRESS
SEDVersion=3
[Options]
PackagePurpose=InstallApp
ShowInstallProgramWindow=1
HideExtractAnimation=0
UseLongFileName=1
InsideCompressed=0
CAB_FixedSize=0
CAB_ResvCodeSigning=0
RebootMode=N
InstallPrompt=
DisplayLicense=
FinishMessage=請依安裝視窗完成小花輸入法安裝。完成後用 Win+Space 切換到「小花輸入法」。
TargetName=$setupExe
FriendlyName=小花輸入法 $version
AppLaunched=setup.cmd
PostInstallCmd=<None>
AdminQuietInstCmd=
UserQuietInstCmd=
SourceFiles=SourceFiles
[Strings]
FILE0="payload.zip"
FILE1="setup.cmd"
[SourceFiles]
SourceFiles0=$stage
[SourceFiles0]
%FILE0%=
%FILE1%=
"@
[System.IO.File]::WriteAllText($sed, $sedText, [System.Text.Encoding]::Default)
$iexpress = Join-Path $env:SystemRoot 'System32\iexpress.exe'
$process = Start-Process -FilePath $iexpress -ArgumentList @('/N', '/Q', $sed) -Wait -PassThru
if ($process.ExitCode -ne 0 -or -not (Test-Path -LiteralPath $setupExe)) {
  throw "無法產生安裝程式：$setupExe"
}

Get-ChildItem -LiteralPath $package -Recurse -File | Where-Object { $_.Name -match '[^\x00-\x7F]' } | ForEach-Object {
  throw "Package still has a non-ASCII filename: $($_.FullName)"
}
foreach ($artifact in @($zip, $setupExe)) {
  if ([System.IO.Path]::GetFileName($artifact) -match '[^\x00-\x7F]') {
    throw "Release filename is not ASCII: $artifact"
  }
}
Get-ChildItem -LiteralPath $out -File | Where-Object { $_.Name -match '[^\x00-\x7F]' -and $_.Extension -in '.exe', '.zip' } | Remove-Item -Force

Write-Host "package: $package"
Write-Host "zip: $zip"
Write-Host "setup: $setupExe"
