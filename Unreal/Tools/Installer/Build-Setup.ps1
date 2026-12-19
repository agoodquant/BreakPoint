#requires -Version 7.2
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Archive,
    [Parameter(Mandatory)][ValidatePattern('^[A-Fa-f0-9]{64}$')][string]$SHA256,
    [Parameter(Mandatory)][ValidatePattern('^\d{1,4}\.\d{1,4}\.\d{1,4}$')][string]$GameVersion,
    [Parameter(Mandatory)][string]$Compiler,
    [Parameter(Mandatory)][string]$Destination
)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\Package.ps1"
$compilerPath = (Get-Item -LiteralPath $Compiler).FullName
if (Test-Path -LiteralPath $Destination) { throw 'Choose a new build folder.' }
$root = (New-Item -ItemType Directory -Path $Destination).FullName
$game = Join-Path $root 'Game'
Expand-GamePackage -Zip $Archive -SHA256 $SHA256 -Directory $game
$source = (Get-Item -LiteralPath "$PSScriptRoot\..\..").FullName
foreach ($name in 'EULA.txt', 'CREDITS.txt', 'PLAY.txt', 'MOVEMENT.md', 'TECHNIQUE.md') {
    $original = [IO.File]::ReadAllText((Join-Path $source $name)).ReplaceLineEndings()
    $copy = [IO.File]::ReadAllText((Join-Path $game $name)).ReplaceLineEndings()
    if ($original -cne $copy) { throw "Package and release commit disagree on $name" }
}

& $compilerPath "/DGameVersion=$GameVersion" "/DGameRoot=$game" "/DArtwork=$PSScriptRoot\Artwork" "/O$root" "$PSScriptRoot\BreakPoint.iss"
if ($LASTEXITCODE) { throw "Inno Setup compiler failed ($LASTEXITCODE)." }
$setup = Get-Item -LiteralPath (Join-Path $root 'BreakPoint-Setup.exe')
if ($setup.Length -lt 100MB -or $setup.Length -ge 2GB) { throw 'Unexpected installer size.' }
$hash = (Get-FileHash -LiteralPath $setup.FullName -Algorithm SHA256).Hash
@(
    "$($hash.ToLowerInvariant())  BreakPoint-Setup.exe"
    "$($SHA256.ToLowerInvariant())  BreakPoint-Windows.zip"
) | Set-Content -LiteralPath (Join-Path $root 'SHA256SUMS.txt') -Encoding ascii
Write-Host "Created $($setup.Name), $($setup.Length) bytes, SHA-256 $hash"
