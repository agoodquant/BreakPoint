# Build a portable Windows game with the locally prepared athlete assets.
[CmdletBinding()]
param(
    [ValidateSet('Development','Shipping')][string]$Configuration='Shipping',
    [string]$Destination,
    [string]$EngineRoot=$env:UE_ROOT,
    [switch]$SkipCompile,
    [switch]$ReuseCook,
    [switch]$StageOnly
)
$ErrorActionPreference='Stop'
$Root=Split-Path -Parent $PSScriptRoot
$Project=Join-Path $Root 'BreakPoint.uproject'
if ($StageOnly) {
    if ($Destination) { throw 'StageOnly uses Saved\StagedBuilds. Omit Destination or omit StageOnly.' }
    $Destination=Join-Path $Root 'Saved\StagedBuilds'
} elseif (!$Destination) {
    $Destination=Join-Path $Root "Saved\WindowsRelease\$Configuration"
}
if (!$EngineRoot) {
    foreach ($Base in @($env:USERPROFILE, $env:ProgramFiles, $env:LOCALAPPDATA, 'C:\', 'C:\Games')) {
        $Candidate=Join-Path $Base 'Epic Games\UE_5.9'
        if (Test-Path -LiteralPath "$Candidate\Engine\Build\BatchFiles\RunUAT.bat") {
            $EngineRoot=$Candidate
            break
        }
    }
}
if (!$EngineRoot) { throw 'Set UE_ROOT to the folder containing Engine.' }
$Engine=Join-Path $EngineRoot 'Engine'
$Batch=Join-Path $Engine 'Build\BatchFiles'
$Runtime=Join-Path $Root 'Content\HarbourPlayers\Athletes'
New-Item -ItemType Directory -Path $Runtime -Force | Out-Null
foreach ($Asset in @('Match\Roof.bin','Match\Club.bin','Match\Stand.bin','Match\Contacts.bin','Match\Pavilion.bin','Match\Harbour.bin','Match\Solana.bin','Match\Westmere.bin','Harbour\M_Masonry.uasset','Harbour\M_Topsoil.uasset','Match\Player.bin','Harbour\M_Weave.uasset','Harbour\M_Grandstand.uasset','Harbour\M_Hard.uasset','Harbour\Garden.uasset','Harbour\Terre.uasset','Harbour\M_Contact.uasset','Harbour\M_MatchKit.uasset','Harbour\M_Felt.uasset','Harbour\M_ProKit.uasset','Harbour\M_CourtKit.uasset','Harbour\M_CourtWear.uasset','Harbour\M_CourtGrip.uasset','Harbour\M_Carbon.uasset','Harbour\M_Horizon.uasset','Harbour\M_ClubGlass.uasset','Harbour\M_FloodPrint.uasset','Harbour\M_Pennant.uasset','Harbour\M_LiveFelt.uasset','Harbour\M_CourtBall.uasset','HarbourPlayers\M_TourFace.uasset','HarbourPlayers\M_Eyes.uasset','HarbourPlayers\M_Athlete.uasset','HarbourPlayers\M_Hair.uasset','HarbourPlayers\M_Dental.uasset')) {
    if (!(Test-Path -LiteralPath (Join-Path "$Root\Content" $Asset))) {
        throw "Missing $Asset. Prepare the venue and players before packaging."
    }
}
$Roster=@('Home','Visitor') + @(2..11 | ForEach-Object {'Tour{0:d2}' -f $_})
foreach ($Player in $Roster) {
    $Source=Join-Path $Root "Saved\Players\$Player.look"
    if (!(Test-Path -LiteralPath $Source) -or !(Test-Path -LiteralPath "$Root\Content\HarbourPlayers\$($Player)_Skin.uasset")) {
        throw "Missing local geometry or material for $Player. Run Tools\PreparePlayers.ps1."
    }
    Copy-Item -LiteralPath $Source -Destination "$Runtime\$Player.look"
    Copy-Item -LiteralPath "$Root\Saved\Players\$Player.style" -Destination "$Runtime\$Player.style"
    Copy-Item -LiteralPath "$Root\Saved\Players\$Player.skin" -Destination "$Runtime\$Player.skin"
}
foreach ($Material in @('M_Finals','M_FinalistBody','M_CourtHair','Home_Press','Home_Lift','Tour07_Press','Tour07_Lift')) {
    if (!(Test-Path -LiteralPath "$Root\Content\HarbourPlayers\$Material.uasset")) {
        throw "Missing $Material. Run Tools\PreparePlayers.ps1 to fit the finalist skin."
    }
}
foreach ($Player in @('Home','Tour07')) {
    $File=Join-Path $Root "Saved\Players\$Player.act"
    if (!(Test-Path -LiteralPath $File)) { throw "Missing $Player facial movements. Run Tools\PreparePlayers.ps1." }
    # A stale action set would silently fall back to the simpler head.
    $Reader=[IO.BinaryReader]::new([IO.File]::OpenRead($File))
    try {
        if ($Reader.ReadUInt32() -ne 0x32435441 -or $Reader.ReadUInt32() -ne 24) {
            throw "Outdated facial movements for $Player. Run Tools\PreparePlayers.ps1 to fit the eyelids."
        }
    } finally { $Reader.Dispose() }
    Copy-Item -LiteralPath $File -Destination "$Runtime\$Player.act"
}
$Crowd=@(0..7 | ForEach-Object {'Seat{0:d2}' -f $_}) + @('Home','Visitor','Tour02','Tour03','Tour04','Tour05','Tour06','Tour08')
foreach ($Profile in $Crowd) {
    $Geometry=Join-Path $Root "Saved\StandCast\$Profile.head"
    if (!(Test-Path -LiteralPath $Geometry) -or !(Test-Path -LiteralPath "$Root\Content\HarbourPlayers\$($Profile)_Skin.uasset")) {
        throw "Missing local grandstand profile $Profile. Run Tools\PreparePlayers.ps1."
    }
    Copy-Item -LiteralPath $Geometry -Destination "$Runtime\$Profile.head"
}
$env:UE_SKIP_UBT_SDK_SETUP='1'
$env:UBA_ROOT=Join-Path $Root 'Saved\UBA'
if (!$SkipCompile) {
    foreach ($Target in @('BreakPointEditor','BreakPoint')) {
        $BuildConfig=if ($Target -eq 'BreakPoint') { $Configuration } else { 'Development' }
        & "$Batch\Build.bat" $Target Win64 $BuildConfig "-Project=$Project" -WaitMutex -NoHotReloadFromIDE -MaxParallelActions=3
        if ($LASTEXITCODE) { throw "Unable to build $Target ($LASTEXITCODE)" }
    }
}
$Portraits=Join-Path $Root 'Saved\Players\Tour.portraits'
if (!(Test-Path -LiteralPath $Portraits)) {
    & "$PSScriptRoot\RenderRoster.ps1" -EngineRoot $EngineRoot
}
Copy-Item -LiteralPath $Portraits -Destination "$Runtime\Tour.portraits"
$CookFlag=if ($ReuseCook) {'-skipcook'} else {'-cook'}
$Arguments=@('BuildCookRun', "-project=$Project", '-nop4', '-platform=Win64', "-clientconfig=$Configuration",
    '-nocompileuat', '-nocompileeditor', '-skipbuildeditor', '-unattended', '-utf8output',
    $CookFlag, '-map=/Engine/Maps/Entry', '-stage', '-package',
    '-pak', '-iostore', '-compressed', '-prereqs', '-nodebuginfo', '-ddc=HarbourLocal',
    '-additionalcookeroptions=-corelimit=4 -NoAnalytics -NoSound -ShaderWorkingDir=Intermediate/Shaders/Working')
if (!$StageOnly) { $Arguments+=@('-archive', "-archivedirectory=$Destination") }
$CookLog=Join-Path $Root 'Saved\WindowsCook.log'
$ShaderFailure='Failed to compile Material|Default Material will be used|LogShaderCompilers: Error:'
if (!$ReuseCook) {
    & "$Root\Tests\PlayerShaders.ps1"
} elseif (Test-Path -LiteralPath $CookLog) {
    # Preserve the previous cook report across a re-stage of the executable.
    if (Select-String -LiteralPath $CookLog -Pattern $ShaderFailure -Quiet) {
        throw 'The last cook had a material failure. Rebuild the content without -ReuseCook.'
    }
}
$Log=if ($ReuseCook) {Join-Path $Root 'Saved\WindowsRestage.log'} else {$CookLog}
& "$Batch\RunUAT.bat" @Arguments | Tee-Object -FilePath $Log
if ($LASTEXITCODE) { throw "Packaging failed ($LASTEXITCODE)." }
$Fallback=Select-String -LiteralPath $Log -Pattern $ShaderFailure | Select-Object -First 1
if ($Fallback) { throw "A shader failed in the Windows build. $($Fallback.Line)" }
if (!(Test-Path -LiteralPath "$Destination\Windows\BreakPoint.exe")) { throw 'Missing Windows launcher.' }
foreach ($TextFile in @('PLAY.txt','CREDITS.txt','EULA.txt','TECHNIQUE.md','MOVEMENT.md')) {
    Copy-Item -LiteralPath (Join-Path $Root $TextFile) -Destination "$Destination\Windows\$TextFile"
}
Write-Output "Ready at $Destination\Windows\BreakPoint.exe"
