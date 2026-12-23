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

function Draw-CenteredGlyph($graphics, [System.Drawing.RectangleF]$rect, [string]$glyph, [System.Drawing.Color]$color, [float]$fontSize) {
  $font = New-Object System.Drawing.Font 'Microsoft JhengHei UI', $fontSize, ([System.Drawing.FontStyle]::Bold), ([System.Drawing.GraphicsUnit]::Pixel)
  $format = New-Object System.Drawing.StringFormat
  $format.Alignment = [System.Drawing.StringAlignment]::Center
  $format.LineAlignment = [System.Drawing.StringAlignment]::Center
  $format.FormatFlags = [System.Drawing.StringFormatFlags]::NoClip
  $brush = New-Object System.Drawing.SolidBrush $color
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

function New-ModeIcon([string]$glyph, [bool]$fullWidth) {
  return New-IconImages {
    param($graphics, $size)
    $pad = [Math]::Max(1, [int][Math]::Round($size * 0.05))
    $badge = [Math]::Max(5, [int][Math]::Round($size * 0.36))
    $glyphArea = [Math]::Max(8, $size - ($pad * 2) - [int][Math]::Round($badge * 0.55))
    $glyphSize = [Math]::Max(10, [Math]::Min($glyphArea, [int][Math]::Round($glyphArea * 0.98)))
    $glyphRect = New-Object System.Drawing.RectangleF $pad, $pad, $glyphArea, $glyphArea
    $outline = [System.Drawing.Color]::FromArgb(170, 0, 0, 0)
    foreach ($dx in @(-1, 0, 1)) {
      foreach ($dy in @(-1, 0, 1)) {
        if ($dx -eq 0 -and $dy -eq 0) { continue }
        $graphics.TranslateTransform($dx, $dy)
        Draw-CenteredGlyph $graphics $glyphRect $glyph $outline $glyphSize
        $graphics.ResetTransform()
      }
    }
    Draw-CenteredGlyph $graphics $glyphRect $glyph ([System.Drawing.Color]::White) $glyphSize

    $bx = $size - $pad - $badge
    $by = $size - $pad - $badge
    $border = [Math]::Max(1, [int][Math]::Round($size / 32.0))
    $dark = New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(240, 24, 24, 24))
    $white = New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::White)
    $graphics.FillRectangle($dark, $bx, $by, $badge, $badge)
    $inner = $badge - ($border * 2)
    if ($inner -lt 1) { $inner = 1 }
    if ($fullWidth) {
      $graphics.FillRectangle($white, $bx + $border, $by + $border, $inner, $inner)
    } else {
      $half = [Math]::Max(1, [int][Math]::Floor($inner / 2.0))
      $graphics.FillRectangle($white, $bx + $border, $by + $border, $half, $inner)
    }
    $dark.Dispose()
    $white.Dispose()
  }
}

Write-Ico (Join-Path $outDir 'brand.ico') $brand
Write-Ico (Join-Path $outDir 'mode-zh-half.ico') (New-ModeIcon '中' $false)
Write-Ico (Join-Path $outDir 'mode-zh-full.ico') (New-ModeIcon '中' $true)
Write-Ico (Join-Path $outDir 'mode-en-half.ico') (New-ModeIcon '英' $false)
Write-Ico (Join-Path $outDir 'mode-en-full.ico') (New-ModeIcon '英' $true)
$logo.Dispose()

Write-Host "icons ready: $outDir"
