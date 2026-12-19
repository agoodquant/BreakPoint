#requires -Version 7.2
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$GameDirectory,
    [Parameter(Mandatory)][string]$Archive
)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\Package.ps1"
Test-GamePackage -Directory $GameDirectory
$target = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Archive)
if (Test-Path -LiteralPath $target) { throw "Archive already exists at $target" }
[void][IO.Directory]::CreateDirectory((Split-Path $target -Parent))
$zip = [IO.Compression.ZipFile]::Open($target, [IO.Compression.ZipArchiveMode]::Create)
try {
    foreach ($name in Get-GameFiles) {
        $path = (Get-Item -LiteralPath (Join-Path $GameDirectory $name)).FullName
        $level = if ($name.EndsWith('.ucas')) { 'NoCompression' } else { 'Optimal' }
        [void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $path, $name, $level)
    }
} finally { $zip.Dispose() }
Get-FileHash -LiteralPath $target -Algorithm SHA256
