Add-Type -AssemblyName System.Drawing
$source = Join-Path $PSScriptRoot '..\assets\logos\bufs-block-color.png'
$logo = [System.Drawing.Image]::FromFile($source)
try {
  foreach ($inactive in @($false, $true)) {
    $inputName = if ($inactive) { 'toolbar_Large_Inactive.bmp' } else { 'toolbar_Large.bmp' }
    $outputName = if ($inactive) { 'logo-icon-inactive.bmp' } else { 'logo-icon.bmp' }
    $bitmap = [System.Drawing.Bitmap]::new((Join-Path $PSScriptRoot $inputName))
    $graphics = [System.Drawing.Graphics]::FromImage($bitmap)
    try {
      $graphics.FillRectangle([System.Drawing.Brushes]::Black, 104, 26, 26, 26)
      $graphics.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
      $graphics.DrawImage($logo, 105, 27, 24, 24)
      if ($inactive) {
        for ($y = 27; $y -lt 51; $y++) {
          for ($x = 105; $x -lt 129; $x++) {
            $color = $bitmap.GetPixel($x, $y)
            $gray = [int](0.299 * $color.R + 0.587 * $color.G + 0.114 * $color.B)
            $bitmap.SetPixel($x, $y, [System.Drawing.Color]::FromArgb($gray, $gray, $gray))
          }
        }
      }
      $bitmap.Save((Join-Path $PSScriptRoot $outputName), [System.Drawing.Imaging.ImageFormat]::Bmp)
    } finally { $graphics.Dispose(); $bitmap.Dispose() }
    $path = Join-Path $PSScriptRoot $outputName
    $bytes = [IO.File]::ReadAllBytes($path)
    for ($y = 26; $y -lt 52; $y++) {
      for ($x = 104; $x -lt 130; $x++) {
        $p = 54 + ((571 - $y) * 1560 + $x) * 4
        $bytes[$p + 3] = if (($bytes[$p] -bor $bytes[$p + 1] -bor $bytes[$p + 2]) -eq 0) { 0 } else { 255 }
      }
    }
    [IO.File]::WriteAllBytes($path, $bytes)
  }
} finally { $logo.Dispose() }
