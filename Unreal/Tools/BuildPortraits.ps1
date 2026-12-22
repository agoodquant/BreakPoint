# Use our own off-screen match portraits for the selection grid.
# Atlas rows match the tour order. Keep these generated files local.
[CmdletBinding()]
param([string]$GameRoot=(Split-Path -Parent $PSScriptRoot))

$ErrorActionPreference='Stop'
$Saved=Join-Path $GameRoot 'Saved'
$Players=Join-Path $Saved 'Players'
[void](New-Item -ItemType Directory -Path $Players -Force)
$Paths=0..11 | ForEach-Object {Join-Path $Saved ('HarbourPlayer{0:D2}.png' -f $_)}
foreach ($Path in $Paths) {
    if (!(Test-Path -LiteralPath $Path)) {
        throw "Missing portrait $Path. Run Tools\RenderRoster.ps1 to capture the game portraits."
    }
}
Add-Type -AssemblyName System.Drawing
$Width=232
$Height=176
$Atlas=[Drawing.Bitmap]::new(4*$Width,3*$Height,[Drawing.Imaging.PixelFormat]::Format24bppRgb)
$Painter=[Drawing.Graphics]::FromImage($Atlas)
try {
    $Painter.InterpolationMode=[Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
    $Painter.PixelOffsetMode=[Drawing.Drawing2D.PixelOffsetMode]::HighQuality
    for ($Id=0;$Id -lt $Paths.Count;++$Id) {
        $Frame=[Drawing.Image]::FromFile($Paths[$Id])
        try {
            if ([math]::Abs($Frame.Width/$Frame.Height-16.0/9.0) -gt .002) {
                throw "Expected 16:9 portraits. Check the capture size of $($Paths[$Id])."
            }
            $Scale=$Frame.Width/1280
            $Dest=[Drawing.Rectangle]::new(($Id%4)*$Width,[int][math]::Floor($Id/4)*$Height,$Width,$Height)
            $Painter.DrawImage($Frame,$Dest,[single](722*$Scale),[single](108*$Scale),
                [single](470*$Scale),[single](357*$Scale),[Drawing.GraphicsUnit]::Pixel)
        } finally {$Frame.Dispose()}
    }
    # The first frame on a cold shader cache can show the stadium
    # before the portrait backdrop appears. Compare both clear corners
    # with the other eleven cards before replacing the previous atlas.
    $Painter.Flush()
    foreach ($X in @(12,($Width-13))) {
        $Colors=foreach ($Id in 0..11) {
            $Atlas.GetPixel(($Id%4)*$Width+$X,[int][math]::Floor($Id/4)*$Height+12)
        }
        $Middle=($Colors | Sort-Object G)[6]
        foreach ($Id in 0..11) {
            $C=$Colors[$Id]
            if (($C.B-$C.R) -lt 18 -or [math]::Abs($C.R-$Middle.R) -gt 12 -or
                [math]::Abs($C.G-$Middle.G) -gt 12 -or [math]::Abs($C.B-$Middle.B) -gt 12) {
                throw [IO.InvalidDataException]::new("Unexpected backdrop on roster portrait $Id.")
            }
        }
    }
    $File=Join-Path $Players 'Tour.portraits'
    $Atlas.Save($File,[Drawing.Imaging.ImageFormat]::Png)
    Write-Output "Twelve athlete cards saved in $File"
} finally {
    $Painter.Dispose()
    $Atlas.Dispose()
}
