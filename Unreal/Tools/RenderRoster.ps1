# Capture player selection photographs from the installed local characters.
# Uses the same lighting, clothing, skin and head renderer as exhibition play.
[CmdletBinding()]
param([string]$EngineRoot=$env:UE_ROOT)
$ErrorActionPreference='Stop'
$Root=Split-Path -Parent $PSScriptRoot
if (!$EngineRoot) {
    foreach ($Base in @($env:USERPROFILE,$env:ProgramFiles,$env:LOCALAPPDATA,'C:\','C:\Games')) {
        $Candidate=Join-Path $Base 'Epic Games\UE_5.9'
        if (Test-Path -LiteralPath "$Candidate\Engine\Binaries\Win64\UnrealEditor-Cmd.exe") {
            $EngineRoot=$Candidate
            break
        }
    }
}
if (!$EngineRoot) { throw 'Set UE_ROOT to the folder containing Engine.' }
$Editor=Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$Log=Join-Path $Root 'Saved\RosterPortraits.log'
$Flags=@('-game','-BreakPointRoster','-PortraitsOnly','-d3d11','-windowed','-ResX=1280','-ResY=720',
    '-ForceRes','-RenderOffscreen','-unattended','-nop4','-NoSound','-NoLiveCoding','-NoScreenMessages',
    '-nosplash','-NoZenAutoLaunch','-NoAnalytics','-NoSteam','-corelimit=4',
    '-ddc=HarbourLocal',"-LocalDataCachePath=$Root\DerivedDataCache",
    '-ShaderWorkingDir=Intermediate/Shaders/Working',"-AbsLog=$Log")
for ($Attempt=1; $Attempt -le 2; ++$Attempt) {
    $Started=[datetime]::UtcNow.AddSeconds(-2)
    & $Editor "$Root\BreakPoint.uproject" @Flags
    if ($LASTEXITCODE -or !(Test-Path -LiteralPath $Log) -or
        !(Select-String -LiteralPath $Log -Pattern 'BREAKPOINT_ROSTER PASS 12 athletes' -Quiet)) {
        throw "The portrait capture did not finish. Check $Log"
    }
    foreach ($Id in 0..11) {
        $Path=Join-Path $Root ('Saved\HarbourPlayer{0:D2}.png' -f $Id)
        if ((Get-Item -LiteralPath $Path).LastWriteTimeUtc -lt $Started) {throw "Stale portrait $Path"}
    }
    try {
        & "$PSScriptRoot\BuildPortraits.ps1" -GameRoot $Root
        break
    } catch [IO.InvalidDataException] {
        if ($Attempt -eq 2) {throw}
        Write-Warning "$($_.Exception.Message) Retrying the portrait pass with the materials cached."
    }
}
