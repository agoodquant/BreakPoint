# Author only the court. Player and grandstand data use PreparePlayers.ps1.
[CmdletBinding()]
param(
    [string]$Python,
    [string]$Blender,
    [switch]$RebuildVenue,
    [switch]$ReuseMaps,
    [string]$EngineRoot=$env:UE_ROOT
)
$ErrorActionPreference='Stop'
$Game=Split-Path -Parent $PSScriptRoot
$Project=Join-Path $Game 'BreakPoint.uproject'
$Saved=Join-Path $Game 'Saved'
if (!$EngineRoot) {
    foreach ($Parent in @($env:USERPROFILE,$env:ProgramFiles,$env:LOCALAPPDATA,'C:\','C:\Games')) {
        $Path=Join-Path $Parent 'Epic Games\UE_5.9'
        if (Test-Path -LiteralPath "$Path\Engine\Binaries\Win64\UnrealEditor-Cmd.exe") {
            $EngineRoot=$Path
            break
        }
    }
}
if (!$EngineRoot) { throw 'Set UE_ROOT to the Unreal Engine 5.9 installation folder.' }
$Editor=Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
if (!$Blender) {
    $Local=Join-Path $Game '..\..\..\work\blender\blender.exe'
    $Blender=if (Test-Path -LiteralPath $Local) { (Resolve-Path $Local).Path } else { 'blender' }
}
if (!$Python) {
    $Application=Get-Command $Blender -ErrorAction SilentlyContinue
    $Local=if ($Application) { Join-Path (Split-Path $Application.Source -Parent) '4.5\python\bin\python.exe' } else { $null }
    $Python=if ($Local -and (Test-Path -LiteralPath $Local)) { $Local } else { 'python' }
}
if ($RebuildVenue) {
    & $Blender -b --factory-startup --threads 3 --python-exit-code 1 --python "$PSScriptRoot\venue.py" -- --pavilion
    if ($LASTEXITCODE) { throw 'Venue build failed.' }
}
if (!$ReuseMaps) {
    & $Python "$PSScriptRoot\surface_maps.py"
    if ($LASTEXITCODE) { throw 'Surface maps require Python with NumPy.' }
}
$env:UE_SKIP_UBT_SDK_SETUP='1'
$env:UBA_ROOT=Join-Path $Saved 'UBA'
$Flags=@('-nop4','-NoLiveCoding','-nullrhi','-NoSound','-NoZenAutoLaunch',
    '-unattended','-nosplash','-NoAnalytics','-corelimit=4','-ddc=HarbourLocal',
    "-LocalDataCachePath=$Game\DerivedDataCache",'-ShaderWorkingDir=Intermediate/Shaders/Working')
foreach ($Name in @('materials','surface_materials','sportswear','skyline')) {
    $Log=Join-Path $Saved "Prepare_$Name.log"
    $Options=@()
    if ($Name -eq 'surface_materials' -and !$ReuseMaps) { $Options+='-RefreshTextures' }
    & $Editor $Project -run=pythonscript "-script=$PSScriptRoot\$Name.py" @Options @Flags "-AbsLog=$Log"
    if ($LASTEXITCODE) { throw "Court material build failed. Inspect $Log." }
}
foreach ($Name in @('M_MatchKit','M_Weave','M_Masonry','M_Grandstand','M_ProKit','M_CourtKit','M_CourtWear','M_CourtGrip','M_Carbon','M_Horizon','M_Pennant','M_ClubGlass','M_FloodPrint','M_CourtBall','M_Topsoil','M_Hard')) {
    if (!(Test-Path -LiteralPath "$Game\Content\Harbour\$Name.uasset")) { throw "Missing court material $Name." }
}
Write-Output 'Court materials ready.'
