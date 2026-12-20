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

function Get-SolanaLight {
    param([string]$Path)
    # The rail reveals extra seats above 16:9 and extra court at the
    # sides. Locate the same three clay strips on every display.
    $Image=[Drawing.Bitmap]::new($Path)
    try {
        $Width=[Math]::Min([double]$Image.Width,$Image.Height*16.0/9)
        $Height=$Width*9/16
        foreach ($Strip in .37,.609,.709) {
            $Samples=foreach ($Y in .49,.525,.56,.658,.682,.72) {
                foreach ($I in -4..4) {
                    $U=[int](.5*$Image.Width+($Strip-.5+.003*$I)*$Width)
                    $V=[int]($Image.Height-(1-$Y)*$Height)
                    $P=$Image.GetPixel($U,$V)
                    (54*$P.R+183*$P.G+19*$P.B)/256.0
                }
            }
            # A median excludes the tape, a moving ball and court lines.
            ($Samples | Sort-Object)[[int]($Samples.Count/2)]
        }
    } finally {
        $Image.Dispose()
    }
}

function Assert-SolanaLight {
    param([string]$Early,[string]$Late)
    $A=Get-SolanaLight $Early
    $B=Get-SolanaLight $Late
    # The middle strip should pass into shade while the left and right
    # strips stay on their respective sides of the shadow.
    if ($A[1]-$A[0] -lt 20 -or $B[2]-$B[1] -lt 12 -or
        $A[1]-$B[1] -lt 20 -or $A[1]-$B[1] -lt $A[0]-$B[0]+10) {
        throw "The roof shadow did not cross the service box. Check $Early and $Late."
    }
}

function Assert-CourtImage {
    param([string]$Path)
    # A moving baseline camera can pass through a light fitting for just
    # a few frames. The score and the lower court are still visible when
    # a bank of black panels or bright lenses fills the upper picture.
    $Image=[Drawing.Bitmap]::new($Path)
    try {
        $Blocked=0
        foreach ($Row in 0..9) {
            $Y=[int]($Image.Height*(.20+.057*$Row))
            $Extreme=0
            $Bright=0
            foreach ($Column in 0..18) {
                $X=[int]($Image.Width*(.14+.04*$Column))
                $Pixel=$Image.GetPixel($X,$Y)
                if ($Pixel.R -lt 15 -and $Pixel.G -lt 15 -and $Pixel.B -lt 15) {++$Extreme}
                if ($Pixel.R -gt 242 -and $Pixel.G -gt 242 -and $Pixel.B -gt 242) {++$Bright}
            }
            if (($Extreme+$Bright) -ge 18) {++$Blocked} else {$Blocked=0}
            if ($Bright -ge 13 -or $Blocked -ge 2) {throw "Court view obscured in $Path"}
        }
    } finally {
        $Image.Dispose()
    }
}
