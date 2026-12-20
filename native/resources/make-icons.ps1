$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing

$outDir = $PSScriptRoot
$sizes = @(16, 20, 24, 32, 40, 48)

function Save-IconDib([System.Drawing.Bitmap]$bitmap) {
  $width = $bitmap.Width
  $height = $bitmap.Height
  $xorStride = $width * 4
  $andStride = [int]([Math]::Ceiling($width / 32.0) * 4)
  $headerSize = 40
  $bytes = New-Object byte[] ($headerSize + ($xorStride * $height) + ($andStride * $height))
  [BitConverter]::GetBytes([int]40).CopyTo($bytes, 0)
  [BitConverter]::GetBytes([int]$width).CopyTo($bytes, 4)
  [BitConverter]::GetBytes([int]($height * 2)).CopyTo($bytes, 8)
  [BitConverter]::GetBytes([int16]1).CopyTo($bytes, 12)
  [BitConverter]::GetBytes([int16]32).CopyTo($bytes, 14)
  [BitConverter]::GetBytes([int](($xorStride * $height) + ($andStride * $height))).CopyTo($bytes, 20)
  $offset = $headerSize
  for ($y = $height - 1; $y -ge 0; $y--) {
    for ($x = 0; $x -lt $width; $x++) {
      $color = $bitmap.GetPixel($x, $y)
      $bytes[$offset++] = $color.B
      $bytes[$offset++] = $color.G
      $bytes[$offset++] = $color.R
      $bytes[$offset++] = $color.A
    }
  }
  return $bytes
}

function Write-Ico([string]$path, [object[]]$images) {
  $stream = [System.IO.File]::Create($path)
  $writer = New-Object System.IO.BinaryWriter $stream
  $writer.Write([uint16]0)
  $writer.Write([uint16]1)
  $writer.Write([uint16]$images.Count)
  $offset = 6 + (16 * $images.Count)
  foreach ($image in $images) {
    $size = [int]$image.Size
    $bytes = [byte[]]$image.Bytes
    $writer.Write([byte]($(if ($size -ge 256) { 0 } else { $size })))
    $writer.Write([byte]($(if ($size -ge 256) { 0 } else { $size })))
    $writer.Write([byte]0)
    $writer.Write([byte]0)
    $writer.Write([uint16]1)
    $writer.Write([uint16]32)
    $writer.Write([uint32]$bytes.Length)
    $writer.Write([uint32]$offset)
    $offset += $bytes.Length
  }
  foreach ($image in $images) { $writer.Write([byte[]]$image.Bytes) }
  $writer.Dispose()
  $stream.Dispose()
}

function New-IconImages([scriptblock]$draw) {
  $images = @()
  foreach ($size in $sizes) {
    $bitmap = New-Object System.Drawing.Bitmap $size, $size, ([System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $graphics = [System.Drawing.Graphics]::FromImage($bitmap)
    $graphics.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
    $graphics.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
    $graphics.TextRenderingHint = [System.Drawing.Text.TextRenderingHint]::AntiAliasGridFit
    if ($size -le 20) { $graphics.TextRenderingHint = [System.Drawing.Text.TextRenderingHint]::SingleBitPerPixelGridFit }
    $graphics.Clear([System.Drawing.Color]::Transparent)
    & $draw $graphics $size
    $graphics.Dispose()
    $images += [pscustomobject]@{ Size = $size; Bytes = (Save-IconDib $bitmap) }
    $bitmap.Dispose()
  }
  return $images
}

function Draw-CenteredGlyph($graphics, [int]$size, [string]$glyph, [System.Drawing.Color]$color, [float]$scale) {
  $fontSize = [Math]::Max(9, [int]($size * $scale))
  if ($size -le 20) { $fontSize = [Math]::Max(11, $size - 3) }
  $font = New-Object System.Drawing.Font 'Microsoft JhengHei UI', $fontSize, ([System.Drawing.FontStyle]::Bold), ([System.Drawing.GraphicsUnit]::Pixel)
  $format = New-Object System.Drawing.StringFormat
  $format.Alignment = [System.Drawing.StringAlignment]::Center
  $format.LineAlignment = [System.Drawing.StringAlignment]::Center
  $brush = New-Object System.Drawing.SolidBrush $color
  $rect = New-Object System.Drawing.RectangleF 0, 0, $size, $size
  $graphics.DrawString($glyph, $font, $brush, $rect, $format)
  $brush.Dispose()
  $font.Dispose()
  $format.Dispose()
}

$logoPath = Join-Path $outDir 'logo-flower.png'
if (-not (Test-Path $logoPath)) { throw "找不到 logo：$logoPath" }
$logo = New-Object System.Drawing.Bitmap $logoPath
$minX = $logo.Width
$minY = $logo.Height
$maxX = -1
$maxY = -1
for ($y = 0; $y -lt $logo.Height; $y++) {
  for ($x = 0; $x -lt $logo.Width; $x++) {
    if ($logo.GetPixel($x, $y).A -lt 16) { continue }
    if ($x -lt $minX) { $minX = $x }
    if ($y -lt $minY) { $minY = $y }
    if ($x -gt $maxX) { $maxX = $x }
    if ($y -gt $maxY) { $maxY = $y }
  }
}
if ($maxX -lt $minX) { throw 'logo 沒有可見內容' }
$logoSrc = New-Object System.Drawing.Rectangle $minX, $minY, ($maxX - $minX + 1), ($maxY - $minY + 1)
$brand = New-IconImages {
  param($graphics, $size)
  $graphics.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
  $graphics.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
  $graphics.DrawImage($logo, (New-Object System.Drawing.Rectangle 0, 0, $size, $size), $logoSrc, [System.Drawing.GraphicsUnit]::Pixel)
}

function New-ModeIcon([string]$glyph) {
  return New-IconImages {
    param($graphics, $size)
    $outline = [System.Drawing.Color]::FromArgb(160, 0, 0, 0)
    foreach ($dx in @(-1, 0, 1)) {
      foreach ($dy in @(-1, 0, 1)) {
        if ($dx -eq 0 -and $dy -eq 0) { continue }
        $graphics.TranslateTransform($dx, $dy)
        Draw-CenteredGlyph $graphics $size $glyph $outline 0.78
        $graphics.ResetTransform()
      }
    }
    Draw-CenteredGlyph $graphics $size $glyph ([System.Drawing.Color]::White) 0.78
  }
}

Write-Ico (Join-Path $outDir 'brand.ico') $brand
Write-Ico (Join-Path $outDir 'mode-zh.ico') (New-ModeIcon '中')
Write-Ico (Join-Path $outDir 'mode-en.ico') (New-ModeIcon '英')
$logo.Dispose()

Write-Host "icons ready: $outDir"
