# Run this local authoring step after building the editor module.
[CmdletBinding()]
param(
    [Alias('Home')][string]$HomePlayer='Mateo',
    [string]$Visitor='Dominic',
    [string]$Python,
    [string]$Blender,
    [switch]$PairOnly,
    [string]$EngineRoot = $env:UE_ROOT
)
$ErrorActionPreference = 'Stop'
$Root = Split-Path -Parent $PSScriptRoot
$Project = Join-Path $Root 'BreakPoint.uproject'
$Saved = Join-Path $Root 'Saved'
if (!$EngineRoot) {
    foreach ($Base in @($env:USERPROFILE,$env:ProgramFiles,$env:LOCALAPPDATA,'C:\','C:\Games')) {
        $Candidate = Join-Path $Base 'Epic Games\UE_5.9'
        if (Test-Path -LiteralPath "$Candidate\Engine\Binaries\Win64\UnrealEditor-Cmd.exe") {
            $EngineRoot = $Candidate
            break
        }
    }
}
if (!$EngineRoot) { throw 'Set UE_ROOT to the Unreal Engine 5.9 installation folder.' }
$Editor = Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$Core = Join-Path $EngineRoot 'Engine\Plugins\MetaHuman\MetaHumanCharacter\Content\Optional'
# Epic stores compressed.ar in a versioned texture model subdirectory.
# Avoid pinning this check to a specific preset collection or resolution.
$TextureData=Get-ChildItem -LiteralPath "$Core\TextureSynthesis" -Recurse -Filter '*.ar' -File -ErrorAction SilentlyContinue |
    Where-Object { $_.Length -gt 0 } | Select-Object -First 1
if (!$TextureData -or !(Test-Path "$Core\Presets\*.uasset")) {
    throw 'Install MetaHuman Creator Core Data in the Epic Games Launcher first.'
}
function Resolve-HarbourCharacter([string]$Name) {
    if ($Name -match '^/Game/[A-Za-z0-9_/]+\.[A-Za-z0-9_]+$') { return $Name }
    if ($Name -notmatch '^[A-Za-z0-9_]+$' -or !(Test-Path -LiteralPath "$Core\Presets\$Name.uasset")) {
        throw "Unknown character $Name. Provide a preset name or the /Game/ path of a MetaHuman Character asset."
    }
    return "/MetaHumanCharacter/Optional/Presets/$Name.$Name"
}
$Near = Resolve-HarbourCharacter $HomePlayer
$Far = Resolve-HarbourCharacter $Visitor
$Common = @('-unattended','-nop4','-nosplash','-NoLiveCoding','-NoAnalytics','-NoZenAutoLaunch',
            '-corelimit=4','-nullrhi','-ddc=HarbourLocal',"-LocalDataCachePath=$Root\DerivedDataCache",
            '-ShaderWorkingDir=Intermediate/Shaders/Working')
function Invoke-HarbourEditor([string]$Log, [string[]]$Options) {
    $Out = Join-Path $Saved "$Log.log"
    & $Editor $Project @Options @Common "-AbsLog=$Out"
    if ($LASTEXITCODE -ne 0) { throw "Unreal failed. See $Out" }
}
if (!$Python) {
    $BlenderPython = Join-Path $Root '..\..\..\work\blender\4.5\python\bin\python.exe'
    if (Test-Path -LiteralPath $BlenderPython) { $Python=(Resolve-Path -LiteralPath $BlenderPython).Path }
    else { $Python='python' }
}
& $Python -c 'import numpy'
if ($LASTEXITCODE -ne 0) { throw 'Choose a Python installation with NumPy using -Python.' }
$Bakes = @('-run=HarbourFaces',"-Home=$Near","-Visitor=$Far")
$Slots = @('Home','Visitor')
if (!$PairOnly) {
    $Cast = @('Bruce','Lorenzo','Orlando','Jorge','Kelvin','Mikel','Isaiah','Trey','Victor','Omari')
    for ($Index=0;$Index -lt $Cast.Length;++$Index) {
        $Slot='Tour{0:d2}' -f ($Index+2)
        $Slots+=$Slot
        $Person=Resolve-HarbourCharacter $Cast[$Index]
        $Bakes+="-$Slot=$Person"
    }
}
Invoke-HarbourEditor -Log 'HeadBake' -Options $Bakes
& $Python "$PSScriptRoot\fit_limbs.py" @Slots
if ($LASTEXITCODE -ne 0) { throw 'Player fitting failed.' }
if (!$PairOnly) {
    if (!$Blender) {
        $Local=Join-Path $Root '..\..\..\work\blender\blender.exe'
        if (Test-Path -LiteralPath $Local) { $Blender=(Resolve-Path -LiteralPath $Local).Path }
        else { $Blender='blender' }
    }
    Invoke-HarbourEditor -Log 'HairWorkshop' -Options @('-run=HarbourFaces','-TennisGrooms')
    & $Blender -b --factory-startup --threads 4 --python-exit-code 1 --python "$PSScriptRoot\fit_grooms.py"
    if ($LASTEXITCODE -ne 0) { throw 'Hairstyle binding failed.' }
    Invoke-HarbourEditor -Log 'FinalistActions' -Options @('-run=HarbourFaces','-FinalistActions')
    & $Blender -b --factory-startup --threads 4 --python-exit-code 1 --python "$PSScriptRoot\fit_actions.py"
    if ($LASTEXITCODE -ne 0) { throw 'Expression fitting failed.' }
    & $Python "$PSScriptRoot\fit_skin.py"
    if ($LASTEXITCODE -ne 0) { throw 'Skin relief fitting failed.' }
    Invoke-HarbourEditor -Log 'StadiumPeople' -Options @('-run=HarbourFaces','-Grandstand')
    & $Blender -b --factory-startup --threads 4 --python-exit-code 1 --python "$PSScriptRoot\fit_spectators.py"
    if ($LASTEXITCODE -ne 0) { throw 'Spectator fitting failed.' }
    Invoke-HarbourEditor -Log 'StadiumComplexion' -Options @('-run=pythonscript',"-script=$PSScriptRoot\stand_cast.py")
}
Invoke-HarbourEditor -Log 'FaceMaterials' -Options @('-run=pythonscript',"-script=$PSScriptRoot\player_materials.py")
Invoke-HarbourEditor -Log 'EquipmentMaterials' -Options @('-run=pythonscript',"-script=$PSScriptRoot\sportswear.py")
Write-Output 'Local players ready. Launch Play Unreal.cmd or package the Windows game.'
