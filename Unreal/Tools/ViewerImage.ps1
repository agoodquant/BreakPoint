# Sample the central play area in a packaged or editor frame.
Add-Type -AssemblyName System.Drawing
function Get-ViewerContrast {
    param([string]$Path)
    # Ignore the HUD. The timing labels and path lines can look correct
    # even if the camera has moved to the other side of the stadium wall.
    $Image=[Drawing.Bitmap]::new($Path)
    try {
        $Sum=0.0
        $Squares=0.0
        foreach ($Y in 0..19) {
            $V=[int]($Image.Height*(.35+.021*$Y))
            foreach ($X in 0..39) {
                $U=[int]($Image.Width*(.11+.02*$X))
                $Pixel=$Image.GetPixel($U,$V)
                $Luma=(54*$Pixel.R+183*$Pixel.G+19*$Pixel.B)/256.0
                $Sum+=$Luma
                $Squares+=$Luma*$Luma
            }
        }
        $Mean=$Sum/800
        return [Math]::Sqrt([Math]::Max(0.0,$Squares/800-$Mean*$Mean))
    } finally {
        $Image.Dispose()
    }
}

function Assert-ViewerImage {
    param([string]$Path)
    if ((Get-ViewerContrast $Path) -lt 19.0) {
        throw "Very little detail behind the overlay. Check for an obstructed camera in $Path."
    }
}
