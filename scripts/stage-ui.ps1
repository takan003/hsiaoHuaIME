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
Copy-Item (Join-Path $root 'data\vendor\mcbopomofo\phrase.occ') (Join-Path $app 'phrase.occ') -Force
Copy-Item (Join-Path $root 'data\vendor\mcbopomofo\BPMFBase.txt') (Join-Path $app 'BPMFBase.txt') -Force
Copy-Item (Join-Path $root 'data\vendor\mcbopomofo\BPMFMappings.txt') (Join-Path $app 'BPMFMappings.txt') -Force
Copy-Item (Join-Path $root 'data\vendor\mcbopomofo\heterophony1.list') (Join-Path $app 'heterophony1.list') -Force
Copy-Item (Join-Path $root 'native\resources\brand.ico') (Join-Path $app 'logo-flower.ico') -Force
node (Join-Path $root 'scripts\brand-ui-exe.mjs') $runtime (Join-Path $app 'logo-flower.ico')
if ($LASTEXITCODE -ne 0) { throw 'brand ui exe failed' }
Write-Host "ui staged: $dest"
