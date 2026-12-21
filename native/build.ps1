$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $PSScriptRoot
$vs = 'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools'
$vcvars64 = Join-Path $vs 'VC\Auxiliary\Build\vcvars64.bat'
$vcvars32 = Join-Path $vs 'VC\Auxiliary\Build\vcvars32.bat'

if (-not (Test-Path $vcvars64)) {
  throw "找不到 vcvars64.bat：$vcvars64"
}

Push-Location $root
try {
  npm run build:dict
  if ($LASTEXITCODE -ne 0) { throw 'build:dict failed' }
  node scripts/build-native-dict.mjs
  if ($LASTEXITCODE -ne 0) { throw 'build-native-dict failed' }
} finally {
  Pop-Location
}

$engine = @(
  'native\src\engine\utf8.cpp',
  'native\src\engine\bopomofo.cpp',
  'native\src\engine\layout.cpp',
  'native\src\engine\profile.cpp',
  'native\src\engine\macros.cpp',
  'native\src\engine\dictionary.cpp',
  'native\src\engine\composer.cpp'
)

$tsf = @(
  'native\src\tsf\dllmain.cpp',
  'native\src\tsf\register.cpp',
  'native\src\tsf\text_service.cpp',
  'native\src\tsf\candidate_window.cpp',
  'native\src\tsf\symbol_window.cpp',
  'native\src\tsf\langbar.cpp',
  'native\src\tsf\ime_ui.cpp',
  'native\src\tsf\guids.cpp'
)

function Invoke-Build([string]$vcvars, [string]$arch) {
  $out = Join-Path $root "native\out\$arch"
  New-Item -ItemType Directory -Force -Path $out | Out-Null
  $engineList = ($engine | ForEach-Object { '"' + (Join-Path $root $_) + '"' }) -join ' '
  $tsfList = ($tsf | ForEach-Object { '"' + (Join-Path $root $_) + '"' }) -join ' '
  $probe = Join-Path $root 'native\src\probe.cpp'
  $include = Join-Path $root 'native\src'
  $def = Join-Path $root 'native\hsiaohua.def'
  $dll = Join-Path $out 'HsiaoHuaTSF.dll'
  $exe = Join-Path $out 'hsiaohua_probe.exe'
  $obj = Join-Path $out 'obj'
  New-Item -ItemType Directory -Force -Path $obj | Out-Null

  $common = "/nologo /std:c++17 /EHsc /utf-8 /O2 /MT /W3 /DUNICODE /D_UNICODE /DNOMINMAX /I`"$include`" /Fo:`"$obj\\`""
  $probeCmd = "call `"$vcvars`" && cl $common /Fe:`"$exe`" `"$probe`" $engineList"
  $res = Join-Path $out 'hsiaohua.res'
  $rc = Join-Path $root 'native\resources\hsiaohua.rc'
  $dllCmd = "call `"$vcvars`" && rc /nologo /fo `"$res`" `"$rc`" && cl $common /LD /Fe:`"$dll`" $engineList $tsfList `"$res`" /link /DEF:`"$def`" ole32.lib oleaut32.lib uuid.lib user32.lib gdi32.lib advapi32.lib shell32.lib d2d1.lib dwrite.lib"

  cmd.exe /c $probeCmd
  if ($LASTEXITCODE -ne 0) { throw "probe build failed for $arch" }
  cmd.exe /c $dllCmd
  if ($LASTEXITCODE -ne 0) { throw "dll build failed for $arch" }
  Copy-Item (Join-Path $root 'data\compiled\dict.bin') (Join-Path $out 'dict.bin') -Force
}

powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $root 'native\resources\make-icons.ps1')
if ($LASTEXITCODE -ne 0) { throw 'icon generation failed' }
powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $root 'scripts\stage-ui.ps1')
if ($LASTEXITCODE -ne 0) { throw 'ui staging failed' }

Invoke-Build $vcvars64 'x64'
Invoke-Build $vcvars32 'x86'

$cert = Get-ChildItem Cert:\CurrentUser\My -ErrorAction SilentlyContinue |
  Where-Object { $_.Subject -eq 'CN=hsiaoHua Local IME' -or $_.Subject -eq 'CN=wanYung Local IME' } |
  Select-Object -First 1
$signtool = 'C:\Program Files (x86)\Windows Kits\10\bin\10.0.26100.0\x64\signtool.exe'
if ($cert -and (Test-Path $signtool)) {
  & $signtool sign /fd SHA256 /sha1 $cert.Thumbprint (Join-Path $root 'native\out\x64\HsiaoHuaTSF.dll')
  if ($LASTEXITCODE -ne 0) { throw 'x64 sign failed' }
  & $signtool sign /fd SHA256 /sha1 $cert.Thumbprint (Join-Path $root 'native\out\x86\HsiaoHuaTSF.dll')
  if ($LASTEXITCODE -ne 0) { throw 'x86 sign failed' }
  Export-Certificate -Cert $cert -FilePath (Join-Path $root 'native\out\hsiaohua-local.cer') | Out-Null
  Write-Host 'signed IME dlls'
}

Write-Host "native build ready: $root\native\out"
