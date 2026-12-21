# Render match footage in an isolated save directory. The public launcher
# does not enter this path without the separate verification switch.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$GameDirectory,
    [Parameter(Mandatory)][string]$ResultFolder,
    [ValidateRange(0,56)][int]$First=0,
    [ValidateRange(0,56)][int]$Last=15,
    [ValidateSet(5,10,15,20,30,60)][int]$Rate=60,
    [ValidateRange(640,4096)][int]$Width=1280,
    [ValidateRange(360,2160)][int]$Height=720,
    [ValidateSet('png','bmp')][string]$FrameFormat='png',
    [switch]$Tracking,
    [switch]$CourtOnly,
    [switch]$SolanaFinal,
    [switch]$Routine,
    [switch]$NextPoint,
    [switch]$ImpactReplay,
    [switch]$ReplayOnly,
    [ValidateRange(0,128)][int]$StrokeCloseUp=0,
    [switch]$Hands,
    [ValidateRange(-6,9)][int]$ZoomSteps=0,
    [ValidateSet('Temporal','FXAA')][string]$Smoothing='Temporal',
    [ValidateSet('Performance','Balanced','Native')][string]$Quality='Native',
    [ValidateRange(0,120)][int]$FrameCap=0
)
$ErrorActionPreference='Stop'
$GameDirectory=(Resolve-Path -LiteralPath $GameDirectory).Path
if (($Hands -or $ZoomSteps) -and !$StrokeCloseUp) {throw 'Hands and ZoomSteps require StrokeCloseUp.'}
if ($StrokeCloseUp) { $ReplayOnly=$true }
if ($ReplayOnly) {
    if ($NextPoint) {throw 'Choose either the replay or the next point.'}
    $SolanaFinal=$ImpactReplay=$true
}
if ($First -gt $Last) {throw 'Clip order is reversed.'}
if ($SolanaFinal -and ($First -ne 1 -or $Last -ne 1 -or $Tracking -or $Routine)) {
    throw 'Use -SolanaFinal with -First 1 -Last 1. The live final chooses the main camera and first serve routine.'
}
if ($Last -eq 44 -and $Routine) {throw 'Match TV handles the first serve routine automatically.'}
if (($NextPoint -or $ImpactReplay) -and ($First -ne $Last -or $First -notin 0,1,2,10,12,14,32,36,39,44)) {
    throw 'Choose one full point with the same First and Last to include a replay or the following point.'
}
$Bin=Join-Path $GameDirectory 'BreakPoint\Binaries\Win64'
$Program=Get-ChildItem -LiteralPath $Bin -Filter 'BreakPoint*.exe' |
    Sort-Object Name | Select-Object -First 1 -ExpandProperty FullName
if (!$Program) {throw 'Packaged game executable missing.'}
[void](New-Item -ItemType Directory -Force -Path $ResultFolder)
$ResultFolder=(Resolve-Path -LiteralPath $ResultFolder).Path
$Stride=60/$Rate
$Tier=@{Performance=0;Balanced=1;Native=2}[$Quality]
$Flags=@('-BreakPointVerify','-BreakPointFilm','-RenderOffscreen','-ForceRes','-windowed',
    "-ResX=$Width","-ResY=$Height","-BPQuality=$Tier",'-UseFixedTimeStep','-FPS=60',
    "-BPStride=$Stride","-BPClip=$First","-BPThrough=$Last",'-d3d11','-unattended',
    '-nosplash','-NoSound','-NoAnalytics','-NoSteam','-NoScreenMessages',
    ('-UserDir="'+$ResultFolder+'"'),('-AbsLog="'+$ResultFolder+'\Film.log"'))
# BMP avoids compressing every frame on the game thread. It needs more
# disk space. Keep the two formats in separate recording directories.
$FrameFormat=$FrameFormat.ToLowerInvariant()
if ($FrameFormat -eq 'bmp') { $Flags+='-BPFilmBmp' }
if ($Tracking) { $Flags+='-BPTrack' }
if ($SolanaFinal) { $Flags+='-BPSolanaFinal' }
if ($CourtOnly) { $Flags+='-BPCourtOnly' }
if ($Routine) { $Flags+='-BPRoutine' }
if ($NextPoint) { $Flags+='-BPNextPoint' }
if ($ImpactReplay) { $Flags+='-BPImpactReplay' }
if ($ReplayOnly) { $Flags+='-BPReplayOnly' }
if ($StrokeCloseUp) { $Flags+="-BPStrokeCloseUp=$StrokeCloseUp" }
if ($Hands) { $Flags+='-BPHands' }
if ($ZoomSteps) { $Flags+="-BPZoomSteps=$ZoomSteps" }
if ($Smoothing -eq 'FXAA') { $Flags+='-BPSmooth=0' }
if ($FrameCap) { $Flags+="-BPFrameCap=$FrameCap" }
$Other=if ($FrameFormat -eq 'png') { 'bmp' } else { 'png' }
foreach ($Id in $First..$Last) {
    $Leaf='{0:d2}-{1:d2}' -f $Id,$Rate
    if (Test-Path -LiteralPath "$ResultFolder\Saved\Film\$Leaf\BP000000.$Other") {
        throw "Clip $Id already contains $Other frames. Choose a different result folder."
    }
}
$Started=[DateTime]::UtcNow
$Process=Start-Process -FilePath $Program -WindowStyle Hidden -WorkingDirectory $GameDirectory -ArgumentList $Flags -PassThru
$Process.WaitForExit()
if ($Process.ExitCode) {throw "Recording failed with exit code $($Process.ExitCode)"}
$Root=Join-Path $ResultFolder Saved
$Check=Get-Item -LiteralPath "$Root\BreakPointChecks.txt"
if ($Check.LastWriteTimeUtc -lt $Started.AddSeconds(-1) -or
    (Get-Content -LiteralPath $Check.FullName -Raw) -notmatch '^FILM PASS ') {
    throw 'The game did not finish the recording.'
}
. (Join-Path $PSScriptRoot 'ViewerImage.ps1')
foreach ($Id in $First..$Last) {
    $Directory=Join-Path "$Root\Film" ('{0:d2}-{1:d2}' -f $Id,$Rate)
    $Report=(Get-Content -LiteralPath "$Directory\Frames.txt" -Raw).Trim() -split '\s+'
    $Count=[int]$Report[0]
    if ($Count -lt 1 -or [int]$Report[1] -ne $Rate) {throw "No footage in $Directory"}
    $Files=Get-ChildItem -LiteralPath $Directory -Filter "BP*.$FrameFormat" |
        Where-Object {$_.Length -gt 40KB -and $_.LastWriteTimeUtc -ge $Started.AddSeconds(-1)}
    if (@($Files).Count -ne $Count) {throw "Incomplete capture for clip $Id"}
    if ($StrokeCloseUp -or ($Id -ge 16 -and $Id -lt 32) -or $Id -ge 45) {
        foreach ($Frame in 0,[int]($Count*.5),($Count-1)) {
            Assert-ViewerImage -Path (Join-Path $Directory ("BP{0:d6}.$FrameFormat" -f $Frame))
        }
    } else {
        foreach ($File in $Files) { Assert-CourtImage -Path $File.FullName }
    }
    $Audio=Get-Item -LiteralPath "$Directory\Match.wav"
    if ($Audio.Length -ne 44+4*44100*$Count/$Rate) {throw "Audio length mismatch for clip $Id"}
    if (!$ReplayOnly -and (($Id -lt 16 -and $Id -ne 9) -or ($Id -ge 32 -and $Id -le 44))) {
        $Impacts=@(Import-Csv -LiteralPath "$Directory\Contacts.csv")
        if (!$Impacts.Count) {throw "No racket contacts in clip $Id"}
        $LastTick=-1
        foreach ($Impact in $Impacts) {
            $Tick=[int]$Impact.tick
            if ($Tick -le $LastTick -or $Tick -ge $Count*$Stride*2 -or [int]$Impact.kmh -le 0) {
                throw "Invalid racket contact at $Tick in clip $Id"
            }
            $LastTick=$Tick
        }
    }
    Write-Output ("Clip {0}  {1} frames  {2} cues  {3:N2} s" -f $Id,$Count,$Report[3],($Count/$Rate))
}
Write-Output "Frames and stereo audio in $Root\Film"
