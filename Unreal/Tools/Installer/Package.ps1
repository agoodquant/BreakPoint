# The portable ZIP and the installer use the same file set. Keep archive
# names relative and independent of the machine that built the game.
function Get-GameFiles {
    $files = @(Get-Content -LiteralPath (Join-Path $PSScriptRoot 'WindowsFiles.txt'))
    foreach ($name in $files) {
        if ($name -cnotmatch '^[A-Za-z0-9_-][A-Za-z0-9_./-]*$' -or
            $name -match '\.\.|//|/\.' -or $name.EndsWith('/')) { throw "Unsafe package path $name" }
    }
    if (!$files.Count -or ($files | Sort-Object -Unique).Count -ne $files.Count) {
        throw 'Missing or repeated Windows file names.'
    }
    return $files
}

# An Engine installed in a user profile can embed that path in UE_VFS_PATHS
# even in Shipping builds. Check both ANSI and UTF-16 resource strings.
function Assert-PublicBuildPaths {
    param([Parameter(Mandatory)][string]$File)
    $stream = [IO.File]::OpenRead($File)
    try {
        $buffer = [byte[]]::new(1MB)
        $tail = ''
        while (($count = $stream.Read($buffer, 0, $buffer.Length)) -gt 0) {
            $text = $tail + [Text.Encoding]::Latin1.GetString($buffer, 0, $count)
            if ($text.Contains('\Users\', [StringComparison]::OrdinalIgnoreCase) -or
                $text.Contains("/Users/", [StringComparison]::OrdinalIgnoreCase) -or
                $text.Contains("\`0U`0s`0e`0r`0s`0\", [StringComparison]::OrdinalIgnoreCase)) {
                throw 'A Windows profile path is embedded in the executable. Build using a neutral Unreal Engine path.'
            }
            $tail = $text.Substring([Math]::Max(0, $text.Length - 32))
        }
    } finally { $stream.Dispose() }
}

function Test-GamePackage {
    param([Parameter(Mandatory)][string]$Directory)
    $root = (Get-Item -LiteralPath $Directory).FullName
    $files = Get-GameFiles
    foreach ($name in $files) {
        $item = Get-Item -LiteralPath (Join-Path $root $name) -Force
        if ($item.PSIsContainer -or !$item.Length) { throw "Empty game file $name" }
        if ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "Linked path $item" }
        for ($dir = $item.Directory; $dir -and $dir.FullName.Length -ge $root.Length; $dir = $dir.Parent) {
            if ($dir.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "Linked path $dir" }
        }
    }
    $exe = Join-Path $root 'BreakPoint/Binaries/Win64/BreakPoint-Win64-Shipping.exe'
    if ((Get-Item -LiteralPath $exe).Length -lt 10MB) { throw 'Missing a full Unreal Shipping build.' }
    Assert-PublicBuildPaths -File $exe
    if ((Get-Item -LiteralPath (Join-Path $root 'BreakPoint/Content/Paks/BreakPoint-Windows.ucas')).Length -lt 100MB) {
        throw 'Missing cooked game content.'
    }
}

function Expand-GamePackage {
    param(
        [Parameter(Mandatory)][string]$Zip,
        [Parameter(Mandatory)][string]$Directory,
        [Parameter(Mandatory)][ValidatePattern('^[A-Fa-f0-9]{64}$')][string]$SHA256
    )
    if ((Get-FileHash -LiteralPath $Zip -Algorithm SHA256).Hash -ne $SHA256) {
        throw 'The received ZIP differs from the original build.'
    }
    if (Test-Path -LiteralPath $Directory) { throw 'Use a new directory for extraction.' }
    $allowed = Get-GameFiles
    $archive = [IO.Compression.ZipFile]::OpenRead((Get-Item -LiteralPath $Zip).FullName)
    try {
        $total = 0L
        $map = @{}
        foreach ($entry in $archive.Entries) {
            $name = $entry.FullName
            if ($name -cnotin $allowed -or $map.ContainsKey($name)) { throw "Unexpected game file $name" }
            $total += $entry.Length
            if ($total -gt 3GB -or $entry.Length -eq 0) { throw 'Unexpected size for the Windows payload.' }
            $map[$name] = $entry
        }
        if ($map.Count -ne $allowed.Count) { throw 'The game ZIP is incomplete.' }
        [void](New-Item -ItemType Directory -Path $Directory)
        foreach ($name in $allowed) {
            $target = Join-Path $Directory $name
            [void][IO.Directory]::CreateDirectory((Split-Path $target -Parent))
            [IO.Compression.ZipFileExtensions]::ExtractToFile($map[$name], $target, $false)
        }
    } finally { $archive.Dispose() }
    Test-GamePackage -Directory $Directory
}
