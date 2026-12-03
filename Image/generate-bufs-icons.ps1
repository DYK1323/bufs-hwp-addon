Add-Type -AssemblyName System.Drawing
$dir=$PSScriptRoot
foreach($inactive in @($false,$true)) {
  $source=if($inactive){'toolbar_Large_Inactive.bmp'}else{'toolbar_Large.bmp'}
  $name=if($inactive){'bufs-icons-inactive.bmp'}else{'bufs-icons.bmp'}
  $bmp=[System.Drawing.Bitmap]::new((Join-Path $dir $source))
  $g=[System.Drawing.Graphics]::FromImage($bmp)
  $g.SmoothingMode=[System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
  $fg=if($inactive){[System.Drawing.Color]::FromArgb(160,160,160)}else{[System.Drawing.Color]::FromArgb(40,125,210)}
  $accent=if($inactive){[System.Drawing.Color]::FromArgb(180,180,180)}else{[System.Drawing.Color]::FromArgb(92,189,115)}
  $pen=[System.Drawing.Pen]::new($fg,1.8); $green=[System.Drawing.Pen]::new($accent,2.2)
  $brush=[System.Drawing.SolidBrush]::new($fg); $black=[System.Drawing.SolidBrush]::new([System.Drawing.Color]::Black)
  $font=[System.Drawing.Font]::new('Arial',9,[System.Drawing.FontStyle]::Bold,[System.Drawing.GraphicsUnit]::Pixel)
  for($i=0;$i -lt 9;$i++){$x=104+26*$i;$y=26;$g.FillRectangle($black,$x,$y,26,26)
    switch($i){
      0 { $g.DrawRectangle($pen,$x+3,$y+4,19,16);$g.DrawLine($pen,$x+3,$y+10,$x+22,$y+10);$g.DrawLine($pen,$x+10,$y+4,$x+10,$y+20);$g.DrawString('#',$font,$brush,$x+12,$y+10) }
      1 { $g.DrawRectangle($pen,$x+3,$y+4,19,16);$g.DrawEllipse($pen,$x+6,$y+7,4,4);$g.DrawLines($pen,[System.Drawing.Point[]]@([System.Drawing.Point]::new($x+5,$y+18),[System.Drawing.Point]::new($x+11,$y+12),[System.Drawing.Point]::new($x+15,$y+16),[System.Drawing.Point]::new($x+18,$y+13),[System.Drawing.Point]::new($x+21,$y+18))) }
      2 { $g.DrawRectangle($green,$x+3,$y+4,19,16);$g.DrawLine($green,$x+3,$y+10,$x+22,$y+10);$g.DrawLine($green,$x+10,$y+4,$x+10,$y+20);$g.DrawLine($pen,$x+13,$y+13,$x+20,$y+18);$g.DrawLine($pen,$x+20,$y+13,$x+13,$y+18) }
      3 { $g.DrawRectangle($pen,$x+7,$y+3,14,17);$g.DrawRectangle($pen,$x+3,$y+7,14,14);$g.DrawLine($pen,$x+6,$y+11,$x+14,$y+11);$g.DrawLine($pen,$x+6,$y+14,$x+14,$y+14) }
      4 { $g.DrawRectangle($pen,$x+5,$y+3,16,19);$g.DrawString('T',$font,$brush,$x+10,$y+5);$g.DrawLine($pen,$x+8,$y+16,$x+18,$y+16);$g.DrawLine($pen,$x+8,$y+19,$x+18,$y+19) }
      5 { $g.DrawLine($pen,$x+4,$y+7,$x+20,$y+7);$g.DrawLine($pen,$x+4,$y+12,$x+15,$y+12);$g.DrawLine($pen,$x+15,$y+12,$x+20,$y+16);$g.DrawLine($pen,$x+20,$y+16,$x+15,$y+20);$g.DrawLine($pen,$x+15,$y+16,$x+5,$y+16) }
      6 { $g.DrawRectangle($pen,$x+3,$y+5,18,15);$g.DrawLine($pen,$x+3,$y+10,$x+21,$y+10);$g.DrawLine($green,$x+16,$y+14,$x+23,$y+14);$g.DrawLine($green,$x+19,$y+11,$x+19,$y+18) }
      7 { $g.DrawRectangle($pen,$x+3,$y+5,18,15);$g.DrawLine($pen,$x+3,$y+10,$x+21,$y+10);$g.DrawLine($green,$x+16,$y+15,$x+23,$y+15) }
    }
  }
  $bmp.Save((Join-Path $dir $name),[System.Drawing.Imaging.ImageFormat]::Bmp)
  $font.Dispose();$black.Dispose();$brush.Dispose();$green.Dispose();$pen.Dispose();$g.Dispose();$bmp.Dispose()
  # GDI+ saves the 32-bit BMP as RGB and leaves alpha undefined in the edited
  # cells. Hancom's image strip uses zero alpha for transparent backgrounds.
  $path=Join-Path $dir $name
  $bytes=[IO.File]::ReadAllBytes($path)
  for($y=26;$y -lt 52;$y++){for($x=104;$x -lt 338;$x++){
    $p=54+((571-$y)*1560+$x)*4
    $bytes[$p+3]=if(($bytes[$p] -bor $bytes[$p+1] -bor $bytes[$p+2]) -eq 0){0}else{255}
  }}
  [IO.File]::WriteAllBytes($path,$bytes)
}

