# Verify a packaged Windows game with isolated preferences and no changes
# to the player's existing profile. The executable closes itself on completion.
[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$GameDirectory,
    [string]$ResultFolder,
    [ValidateSet('Match','Roster','Studio','Venues','Tour','Practice','Broadcast','Viewer','Solana','Finalists')][string]$Check='Match',
    [ValidateRange(640,4096)][int]$Width=1280,
    [ValidateRange(360,2160)][int]$Height=720,
    [ValidateRange(15,120)][int]$FrameCap=30,
    [switch]$Performance,
    [switch]$Bootstrap,
    [switch]$HandStudy,
    [switch]$FitStudy,
    [switch]$EyeStudy
)
$ErrorActionPreference='Stop'
$GameDirectory=(Resolve-Path -LiteralPath $GameDirectory).Path
if (!$ResultFolder) {
    $ResultFolder=Join-Path (Split-Path $PSScriptRoot -Parent) "Saved\PackageTests\$Check"
}
[void](New-Item -Path $ResultFolder -Force -ItemType Directory)
$ResultFolder=(Resolve-Path -LiteralPath $ResultFolder).Path
$Launcher=Join-Path $GameDirectory 'BreakPoint.exe'
$Bin=Join-Path $GameDirectory 'BreakPoint\Binaries\Win64'
$Program=Get-ChildItem -LiteralPath $Bin -Filter 'BreakPoint*.exe' |
    Sort-Object Name | Select-Object -First 1 -ExpandProperty FullName
if (!(Test-Path -LiteralPath $Launcher) -or !$Program) { throw 'This folder is missing the packaged game.' }
if ($Bootstrap) { $Program=$Launcher }
$Flags=@('-BreakPointVerify','-RenderOffscreen','-ForceRes','-windowed',"-ResX=$Width","-ResY=$Height",
    '-d3d11','-unattended','-nosplash','-NoAnalytics','-NoSteam','-NoScreenMessages',
    ('-UserDir="'+$ResultFolder+'"'),('-AbsLog="'+$ResultFolder+'\Run.log"'))
$Flags+="-BPFrameCap=$FrameCap"
if ($Performance) { $Flags+='-BPQuality=0' }
if ($Check -ne 'Match') { $Flags+="-BreakPoint$Check" }
if ($HandStudy) {
    if ($Check -ne 'Finalists' -or $FitStudy -or $EyeStudy) { throw 'Use -HandStudy with -Check Finalists on its own.' }
    $Flags+='-BPHandStudy'
}
if ($EyeStudy) {
    if ($Check -ne 'Finalists' -or $FitStudy) { throw 'Use -EyeStudy with -Check Finalists on its own.' }
    $Flags+='-BPEyeStudy'
}
if ($FitStudy) {
    if ($Check -ne 'Finalists') { throw '-FitStudy requires -Check Finalists.' }
    $Flags+='-BPFitStudy'
}
$Started=[DateTime]::UtcNow
$Process=Start-Process -FilePath $Program -WindowStyle Hidden -WorkingDirectory $GameDirectory -ArgumentList $Flags -PassThru
$Seconds=if ($Check -eq 'Viewer') { 540 } else { 290 }
if (!$Process.WaitForExit(1000*$Seconds)) {
    throw "The game has not reported completion after $Seconds seconds. Check process $($Process.Id)."
}
$Code=$Process.ExitCode
if ($Code) {throw "The Windows executable exited with code $Code. Inspect the package and $ResultFolder."}
$Result=Get-ChildItem -LiteralPath $ResultFolder -Filter BreakPointChecks.txt -Recurse |
    Where-Object {$_.LastWriteTimeUtc -ge $Started.AddSeconds(-1)} |
    Sort-Object LastWriteTimeUtc -Descending | Select-Object -First 1
if (!$Result) { throw "The verification result is missing under $ResultFolder." }
$Summary=Get-Content -Raw -LiteralPath $Result.FullName
Write-Output $Summary
Write-Output ("Screens in "+$Result.DirectoryName)
if (!$Summary.StartsWith($Check.ToUpperInvariant()+' PASS')) {throw 'Verification failed.'}
if ($Check -eq 'Match' -and $Summary -notmatch 'hits 4 .* heads 2 .* contacts 4') { throw 'Rally, replay or player verification failed.' }
$Gallery=Get-ChildItem -LiteralPath $Result.DirectoryName -File -Filter '*.png' |
    Where-Object {$_.LastWriteTimeUtc -ge $Started.AddSeconds(-1)}
if ($Check -eq 'Match') {
    foreach ($Hit in 1..4) {
        if (!($Gallery | Where-Object { $_.Name -eq "HarbourPaths$Hit.png" })) {
            throw "Missing the replay path for contact $Hit."
        }
    }
}
$Minimum=@{Match=19;Roster=14;Studio=99;Venues=18;Tour=19;Practice=64;Broadcast=104;Viewer=312;Solana=16;Finalists=22}[$Check]
if (@($Gallery).Count -lt $Minimum) { throw "Missing captures. Expected at least $Minimum." }
if ($Check -eq 'Solana') {
    . (Join-Path $PSScriptRoot 'ViewerImage.ps1')
    Assert-SolanaLight -Early (Join-Path $Result.DirectoryName 'Solana06.png') -Late (Join-Path $Result.DirectoryName 'Solana07.png')
    foreach ($Index in 4..8) {
        $Image=Join-Path $Result.DirectoryName ('Solana{0:d2}.png' -f $Index)
        Assert-CourtImage -Path $Image
    }
}
if ($Check -eq 'Viewer') {
    . (Join-Path $PSScriptRoot 'ViewerImage.ps1')
    foreach ($Frame in $Gallery) { Assert-ViewerImage -Path $Frame.FullName }
}
