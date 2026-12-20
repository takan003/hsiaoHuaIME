$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$electron = Join-Path $root 'node_modules\electron\dist'
$dest = Join-Path $root 'native\out\ui'
$runtime = Join-Path $dest 'runtime'
$app = Join-Path $dest 'app'

if (-not (Test-Path (Join-Path $electron 'electron.exe'))) {
  throw "找不到 Electron：$electron"
}

New-Item -ItemType Directory -Force -Path $runtime, $app | Out-Null
Copy-Item (Join-Path $electron '*') $runtime -Recurse -Force
Copy-Item (Join-Path $root 'ui\*') $app -Recurse -Force
Write-Host "ui staged: $dest"
