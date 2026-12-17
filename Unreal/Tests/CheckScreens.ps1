# Run after "Play Unreal.cmd" -test. A valid rally alone cannot catch a missing font.
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
$Saved = Join-Path $PSScriptRoot '../Saved'
function Measure-HarbourLabel([string]$Frame, [int]$Left, [int]$Top, [int]$Right, [int]$Bottom, [int]$Minimum) {
    $Path = Join-Path $Saved "Harbour$Frame.png"
    $Image = [System.Drawing.Bitmap]::new($Path)
    try {
        if ($Image.Width -ne 1280 -or $Image.Height -ne 720) { throw "Unexpected resolution in $Path" }
        $Bright = 0
        for ($Y=$Top; $Y -lt $Bottom; $Y++) {
            for ($X=$Left; $X -lt $Right; $X++) {
                $Color=$Image.GetPixel($X,$Y)
                if ($Color.G -gt 162 -and $Color.R -gt 136) { $Bright++ }
            }
        }
        if ($Bright -lt $Minimum) { throw "Missing or unreadable text in $Frame at $Left, $Top" }
        Write-Output "$Frame   $Bright bright label pixels"
    } finally { $Image.Dispose() }
}
# Keep these rectangles inside the dark HUD panels, clear of bars, arrows and score cells.
Measure-HarbourLabel Menu 54 74 469 132 2600
Measure-HarbourLabel Menu 703 533 1091 578 690
Measure-HarbourLabel Menu 225 220 433 259 275
Measure-HarbourLabel Pause 516 142 758 181 580
Measure-HarbourLabel Help 263 113 468 156 420
Measure-HarbourLabel Help 919 122 1007 155 70
Measure-HarbourLabel Court 870 664 1247 684 140
Measure-HarbourLabel Court 44 35 149 94 240
Measure-HarbourLabel Toss 40 610 351 661 230
Measure-HarbourLabel Block 1085 34 1235 78 90

foreach ($Shot in @("Windup", "Serve", "Impact", "Return", "Replay", "Drive")) {
    Measure-HarbourLabel $Shot 48 37 321 65 130
    Measure-HarbourLabel $Shot 357 37 521 65 85
    Measure-HarbourLabel $Shot 1096 37 1241 65 90
}

# The last shot is held steady while the lights change. Check the back wall,
# surrounds and field, leaving the HUD out of the comparison.
$Day = [System.Drawing.Bitmap]::new((Join-Path $Saved 'HarbourDay.png'))
$Night = [System.Drawing.Bitmap]::new((Join-Path $Saved 'HarbourNight.png'))
try {
    $Total = 0
    $Changed = 0
    for ($Y=50; $Y -lt 600; $Y+=9) {
        for ($X=265; $X -lt 1010; $X+=9) {
            $Total++
            $D=$Day.GetPixel($X,$Y)
            $N=$Night.GetPixel($X,$Y)
            if ([Math]::Abs($D.G-$N.G) -ge 12) { $Changed++ }
        }
    }
    if ($Changed -lt $Total*.25) { throw 'Day and night frames appear too similar' }
    Write-Output "Lighting change verified on $Changed of $Total sample points"
} finally {
    $Day.Dispose()
    $Night.Dispose()
}

# A placeholder shader can leave the court gray even when the match itself
# is running. Sample both service boxes and verify the dominant surface color.
foreach ($Frame in @('Clay','Grass','Day')) {
    $Image=[System.Drawing.Bitmap]::new((Join-Path $Saved "Harbour$Frame.png"))
    try {
        $Seen=0; $Total=0
        foreach ($X in 505,555,596,720,765) {
            for ($Y=322;$Y -lt 388;$Y+=6) {
                $Pixel=$Image.GetPixel($X,$Y)
                $R=[int]$Pixel.R; $G=[int]$Pixel.G; $B=[int]$Pixel.B
                $Total++
                if (($Frame -eq 'Clay' -and $R -gt $G+25 -and $G -gt $B+13) -or
                    ($Frame -eq 'Grass' -and $G -gt $R+13 -and $G -gt $B+15) -or
                    ($Frame -eq 'Day' -and $B -gt $G+12 -and $G -gt $R+19)) { $Seen++ }
            }
        }
        if ($Seen -lt $Total*.78) { throw "Incorrect surface in $Frame at $Seen of $Total samples." }
        Write-Output "$Frame material verified on $Seen of $Total samples"
    } finally { $Image.Dispose() }
}
