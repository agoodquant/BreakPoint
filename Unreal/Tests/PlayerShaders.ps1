# Catch a broken material expression before the editor queues every lighting
# permutation. The packaging step also checks the real Unreal shader output.
[CmdletBinding()]
param([string]$Compiler)
$ErrorActionPreference='Stop'
if (!$Compiler) {
    $Compiler=(Get-Command fxc.exe -ErrorAction SilentlyContinue | Select-Object -First 1).Source
}
if (!$Compiler) {
    $Kit=Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'Windows Kits\10\bin'
    $Compiler=Get-ChildItem "$Kit\*\x64\fxc.exe" -File -ErrorAction SilentlyContinue |
              Sort-Object { [version]$_.Directory.Parent.Name } -Descending |
              Select-Object -First 1 -ExpandProperty FullName
}
if (!$Compiler) {
    Write-Warning 'No Windows SDK shader compiler found. Relying on the Unreal cook log.'
    return
}

$Root=Split-Path -Parent $PSScriptRoot
$Shaders=Join-Path $Root 'Tools\AthleteShaders'
$Cache=Join-Path $Root 'Intermediate\AthleteShaders'
$null=New-Item -ItemType Directory -Path $Cache -Force
# Custom expressions receive UV pairs, RGB vectors, scalar masks and
# occasionally a four-channel result from another expression.
$Groups=@{
    1='Held Aperture Edge Activity Dry Glance Gap Effort Roots Raised Blow PressHeat LiftHeat LeftTrail RightTrail Moisture'
    2='Anatomy Coord EyeUV Visibility Exposure Strain Site Spoke'
    3='Wool World Centre Pad0 Pad1 Pad2 Pad3 Pad4 Pad5 Pad6 Pad7 Pad8 Pad9 Pad10 Pad11 AnatomyMask State Base Micro HeadRay Visor Detail Field Position Pigment NormalWS Observer Sclera IrisMap Rim Axis Ray Complexion Dye Weights Beads Press Lift Act Pull LeftDrop RightDrop'
    4='Motion'
}
$Types=@{}
foreach ($Size in $Groups.Keys) {
    foreach ($Name in $Groups[$Size].Split(' ')) { $Types[$Name]=$Size }
}
$Signatures=[ordered]@{
    ArmField='3 Anatomy State Edge'
    ArmNormal='3 Detail Micro Coord Field Position'
    BodySurface='4 Base Coord Micro Activity Dry Glance Field Site'
    Complexion='4 Complexion Dye Weights Coord Roots Effort Visibility Micro Glance Beads Motion'
    Cornea='4 EyeUV Pigment Aperture NormalWS Observer Sclera IrisMap Rim Position HeadRay Visor'
    Enamel='4 Pigment Gap Exposure AnatomyMask'
    FaceNormal='3 Detail Micro Coord Act Raised Beads Motion'
    GripField='3 Coord Spoke Pigment Moisture'
    HairSheen='4 Coord Pigment NormalWS Observer Axis'
    IrisDepth='2 Coord Axis Ray'
    KnitField='3 Coord Strain Moisture'
    KnitNormal='3 Coord NormalWS Position Field'
    PalmShade='3 Wool World Centre Held Pad0 Pad1 Pad2 Pad3 Pad4 Pad5 Pad6 Pad7 Pad8 Pad9 Pad10 Pad11'
    SkinMotion='4 Coord Press PressHeat Lift LiftHeat Act Raised Pull Blow'
    Sweat='3 Coord Effort LeftDrop LeftTrail RightDrop RightTrail'
    TearFilm='2 EyeUV Rim'
    Terry='3 Coord Spoke Moisture'
    TourFolds='4 Coord Act Raised'
}
$All=Get-ChildItem -LiteralPath $Shaders -Filter '*.hlsl' -File
foreach ($File in $All) {
    if (!$Signatures.Contains($File.BaseName)) { throw "Add a shader test for $($File.Name)" }
}
foreach ($Name in $Signatures.Keys) {
    $Result,$Pins=$Signatures[$Name].Split(' ')
    $Body=Get-Content -LiteralPath "$Shaders\$Name.hlsl" -Raw
    $Arguments=foreach ($Pin in $Pins) {
        $Size=$Types[$Pin]
        if (!$Size) { throw "Unknown input $Pin on $Name" }
        $Swizzle='xyzw'.Substring(0,$Size)
        "float$Size $Pin=SamplePoint.$Swizzle;"
    }
    $Program="float$Result MainPS(float4 SamplePoint : SV_Position) : SV_Target0 {"+[Environment]::NewLine+
             ($Arguments -join [Environment]::NewLine)+[Environment]::NewLine+$Body+[Environment]::NewLine+'}'
    [IO.File]::WriteAllText("$Cache\$Name.hlsl",$Program,[Text.Encoding]::ASCII)
    & $Compiler /nologo /O3 /Gec /Zpr /E MainPS /T ps_5_0 /Fo "$Cache\$Name.cso" "$Cache\$Name.hlsl" *> "$Cache\$Name.log"
    if ($LASTEXITCODE) {
        Get-Content -LiteralPath "$Cache\$Name.log"
        throw "Windows shader $Name failed to compile."
    }
}
Write-Output "Compiled $($Signatures.Count) player shaders for Direct3D 11."
