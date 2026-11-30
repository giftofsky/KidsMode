# Regenerates the installer's two PNGs from the app icon. Run after changing resources/app-icon.png.
Add-Type -AssemblyName System.Drawing
$root = Split-Path -Parent $PSScriptRoot
$icon = [Drawing.Image]::FromFile((Join-Path $root "resources\app-icon.png"))

function Tile($px, $out) {
    $bmp = New-Object Drawing.Bitmap $px, $px
    $g = [Drawing.Graphics]::FromImage($bmp)
    $g.InterpolationMode = 'HighQualityBicubic'
    $g.DrawImage($icon, 0, 0, $px, $px)
    $g.Dispose()
    $bmp.Save($out, [Drawing.Imaging.ImageFormat]::Png)
    $bmp.Dispose()
}
Tile 96 (Join-Path $root "installer\logo.png")          # page header, top right
Tile 64 (Join-Path $root "installer\windowicon.png")    # wizard title bar (IFW may lack the ICO plugin)
Copy-Item (Join-Path $root "resources\app.ico") (Join-Path $root "installer\app.ico") -Force  # setup .exe icon
Get-ChildItem (Join-Path $root "installer\*.png"), (Join-Path $root "installer\app.ico") |
    ForEach-Object { "$($_.Name)  $([math]::Round($_.Length/1KB,1)) KB" }
