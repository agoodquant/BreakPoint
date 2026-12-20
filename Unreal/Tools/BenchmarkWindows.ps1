# Time a fixed point on the real renderer. Keep the frame sequence identical
# across runs. No screenshots, file streaming to disk or video encoding.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$GameDirectory,
    [string]$ResultFolder=(Join-Path $PSScriptRoot '..\Saved\Benchmarks'),
    [ValidateSet(1,32,36,39,44)][int]$Clip=32,
    [ValidateRange(640,4096)][int]$Width=1920,
    [ValidateRange(360,2160)][int]$Height=1080,
    [ValidateSet('Performance','Balanced','Native')][string]$Quality='Balanced',
    [ValidateSet('Temporal','FXAA')][string]$Smoothing='Temporal',
    [ValidateSet(0,30,45,60,90,120)][int]$Limit=60,
    [switch]$Tracking,
    [switch]$SolanaFinal,
    [switch]$NextPoint,
    [switch]$TransitionOnly,
    [switch]$ImpactReplay,
    [switch]$SerialPlayers
)
$ErrorActionPreference='Stop'
if ($SolanaFinal) {
    if (($PSBoundParameters.ContainsKey('Clip') -and $Clip -ne 1) -or $Tracking -or $TransitionOnly) {
        throw 'Solana Final uses the main camera on clay. Omit Clip, Tracking and TransitionOnly.'
    }
    $Clip=1
}
$Leaf='{0:d2}-60' -f $Clip
if ($Clip -eq 44) {
    if ($TransitionOnly) {throw 'Match TV measures both points including the handoff.'}
    $NextPoint=[switch]::Present
}
if ($NextPoint -and $TransitionOnly) {throw 'Choose two full points or just the walk between them.'}
$GameDirectory=(Resolve-Path -LiteralPath $GameDirectory).Path
$Bin=Join-Path $GameDirectory 'BreakPoint\Binaries\Win64'
$Program=Get-ChildItem -LiteralPath $Bin -Filter 'BreakPoint*.exe' |
    Sort-Object Name | Select-Object -First 1 -ExpandProperty FullName
if (!$Program) {throw 'Packaged game executable missing.'}
$Preset=@{Performance=0; Balanced=1; Native=2}[$Quality]
$AA=[int]($Smoothing -eq 'Temporal')
$Name='{0:yyyyMMdd-HHmmss-fff}-{1}-{2}x{3}-{4}-{5}-{6}' -f [DateTime]::Now,$Clip,$Width,$Height,$Quality,$Smoothing,$Limit
$Destination=(New-Item -Path (Join-Path $ResultFolder $Name) -ItemType Directory -Force).FullName
$Root=Join-Path $Destination 'Saved'
$Started=[DateTime]::UtcNow
$Flags=@('-BreakPointVerify','-BreakPointFilm','-BPFrameTimes','-RenderOffscreen',
    '-ForceRes','-windowed','-NoVSync',"-ResX=$Width","-ResY=$Height",
    "-BPQuality=$Preset","-BPSmooth=$AA","-BPFrameCap=$Limit","-BPClip=$Clip","-BPThrough=$Clip",
    '-d3d11','-unattended','-nosplash','-NoSound','-NoAnalytics','-NoSteam','-NoScreenMessages',
    ('-UserDir="'+$Destination+'"'),('-AbsLog="'+$Destination+'\Benchmark.log"'))
if ($Tracking) { $Flags+='-BPTrack' }
if ($SolanaFinal) { $Flags+='-BPSolanaFinal' }
if ($NextPoint) { $Flags+='-BPNextPoint' }
if ($ImpactReplay) { $Flags+='-BPImpactReplay' }
if ($SerialPlayers) { $Flags+='-BPSerialPlayers' }
if ($TransitionOnly) { $Flags+='-BPTransition' }
$Process=Start-Process -FilePath $Program -WindowStyle Hidden -WorkingDirectory $GameDirectory -ArgumentList $Flags -PassThru
$Process.WaitForExit()
if ($Process.ExitCode) {throw "Benchmark exited with code $($Process.ExitCode)"}
$Check=Get-Item -LiteralPath "$Root\BreakPointChecks.txt"
$CSV=Get-Item -LiteralPath "$Root\Film\$Leaf\FrameTimes.csv"
if ($Check.LastWriteTimeUtc -lt $Started.AddSeconds(-1) -or $CSV.LastWriteTimeUtc -lt $Started.AddSeconds(-1) -or
    (Get-Content -LiteralPath $Check.FullName -Raw) -notmatch '^FILM PASS .* \| ([1-9]\d*\.\d+) fps') {
    throw 'The game did not finish the benchmark.'
}
$Reported=[double]$Matches[1]
$Display=(Get-Content -LiteralPath "$Root\Film\$Leaf\Display.txt" -Raw).Trim() -split '\s+'
if ($Display.Count -ne 6 -or ($Display[0..4] -join ' ') -ne "$Width $Height $Preset $AA $Limit") {
    throw "Renderer did not apply the requested settings. Received $Display"
}
$Saved=[int]$Display[5]
$WideRows=($Preset -eq 0 -or ($Preset -eq 1 -and ($Tracking -or $Clip -eq 1)))
if (($WideRows -and $Saved -le 0) -or (!$WideRows -and $Saved -ne 0)) {
    throw "Unexpected crowd geometry for $Quality"
}
$Frame=0
$Samples=@(Import-Csv -LiteralPath $CSV.FullName)
$Us=@($Samples | ForEach-Object {
    ++$Frame
    if ([int]$_.frame -ne $Frame -or [int]$_.microseconds -le 0) {throw "Invalid sample $Frame"}
    if ($_.view -notin 'Court','End','Reaction','Call','Replay' -or [int]$_.update_us -le 0) {
        throw "Missing camera timings on frame $Frame"
    }
    [int]$_.microseconds
} | Sort-Object)
$Count=$Us.Count
if ($Count -lt 120 -or (!$TransitionOnly -and $Count -lt 360)) {throw 'Point ended too early to benchmark.'}
if ($TransitionOnly -and ($Samples[0].view -ne 'End' -or $Samples[-1].view -ne 'Court' -or
    [int]$Samples[-1].hit -ne 0)) {throw 'The transition did not return to the service line.'}
if ($NextPoint) {
    $Ended=$false
    $Reset=$false
    foreach ($Sample in $Samples) {
        if ($Sample.view -eq 'End') { $Ended=$true }
        if ($Ended -and $Sample.view -eq 'Court' -and [int]$Sample.hit -eq 0) { $Reset=$true }
    }
    if (!$Reset -or $Samples[-1].view -eq 'Court') {throw 'Missing service change or second finish.'}
}
$Rate=1e6/($Us | Measure-Object -Average).Average
if ([math]::Abs($Reported-$Rate) -gt .1) {throw 'Frame timing disagrees with game report.'}
$Tail=($Us | Select-Object -Last ([int][math]::Ceiling($Count*.01)) | Measure-Object -Average).Average
[pscustomobject]@{
    Clip=$Clip; Display="$Width x $Height"; Quality=$Quality; Smoothing=$Smoothing; Frames=$Count
    ImpactReplay=$ImpactReplay.IsPresent; SerialPlayers=$SerialPlayers.IsPresent
    Limit=$Limit; FewerCrowdTriangles=$Saved; Points=1+[int]$NextPoint.IsPresent-[int]$TransitionOnly.IsPresent
    AverageFPS=[math]::Round($Rate,1); OnePercentLowFPS=[math]::Round(1e6/$Tail,1)
    MedianMS=[math]::Round($Us[[int][math]::Ceiling($Count*.50)-1]/1000,2)
    P95MS=[math]::Round($Us[[int][math]::Ceiling($Count*.95)-1]/1000,2)
    P99MS=[math]::Round($Us[[int][math]::Ceiling($Count*.99)-1]/1000,2)
    FrameTimes=$CSV.FullName
    ByView=@($Samples | Group-Object view | ForEach-Object {
        $Times=@($_.Group | ForEach-Object {[int]$_.microseconds} | Sort-Object)
        $Work=@($_.Group | ForEach-Object {[int]$_.update_us} | Sort-Object)
        $Players=@($_.Group | ForEach-Object {
            [int]$_.body_us + [int]$_.clothing_us + [int]$_.face_us
        } | Sort-Object)
        $P95=[int][math]::Ceiling($Times.Count*.95)-1
        [pscustomobject]@{
            View=$_.Name; Frames=$Times.Count
            FPS=[math]::Round(1e6/($Times | Measure-Object -Average).Average,1)
            P95MS=[math]::Round($Times[$P95]/1000,2)
            UpdateP95MS=[math]::Round($Work[$P95]/1000,2)
            PlayersMeanMS=[math]::Round(($Players | Measure-Object -Average).Average/1000,2)
            PlayersP95MS=[math]::Round($Players[$P95]/1000,2)
        }
    })
}
