#requires -Version 7.2
# Runs real installations on a disposable GitHub-hosted Windows VM.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Build,
    [Parameter(Mandatory)][string]$GameVersion,
    [ValidateSet('All', 'Install', 'Match', 'Repair', 'Uninstall')][string]$Phase = 'All'
)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\Package.ps1"
if (!$IsWindows -or $env:GITHUB_ACTIONS -ne 'true' -or $env:RUNNER_ENVIRONMENT -ne 'github-hosted') {
    throw 'Installer tests must use a disposable GitHub-hosted Windows runner.'
}
$game = Join-Path $Build 'Game'
$setup = Join-Path $Build 'BreakPoint-Setup.exe'
$app = Join-Path $env:RUNNER_TEMP 'Test install\Break Point'
$registry = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\BreakPointHarbourClub_is1'
$startMenu = Join-Path ([Environment]::GetFolderPath('Programs')) 'Break Point.lnk'
$desktop = Join-Path ([Environment]::GetFolderPath('DesktopDirectory')) 'Break Point.lnk'
$shell = New-Object -ComObject WScript.Shell

function Invoke-Installer([string]$Exe, [string]$Label, [string[]]$Options) {
    $log = Join-Path $Build "$Label.log"
    $flags = @('/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART', "/LOG=""$log""") + $Options
    # Start-Process -Wait also waits for descendants, including Windows
    # shell helpers. Inno reports the installation result on its own process.
    Write-Host "Starting $Label."
    $clock = [Diagnostics.Stopwatch]::StartNew()
    $run = Start-Process -FilePath $Exe -WindowStyle Hidden -ArgumentList $flags -PassThru
    try {
        while (!$run.WaitForExit(30000)) {
            Write-Host "$Label still running after $([int]$clock.Elapsed.TotalSeconds) seconds."
            if (Test-Path -LiteralPath $log) { Get-Content -LiteralPath $log -Tail 3 -ErrorAction Continue }
            if ($clock.Elapsed.TotalMinutes -ge 5) { throw "$Label timed out." }
        }
        if ($run.ExitCode) { throw "$Label failed with exit code $($run.ExitCode)." }
        Write-Host "$Label completed in $([int]$clock.Elapsed.TotalSeconds) seconds."
    } catch {
        if (Test-Path -LiteralPath $log) { Get-Content -LiteralPath $log -Tail 30 -ErrorAction Continue }
        throw
    } finally {
        $run.Dispose()
    }
}

function Test-Shortcut([string]$Path) {
    if (!(Test-Path -LiteralPath $Path)) { throw "Missing shortcut $Path" }
    $link = $shell.CreateShortcut($Path)
    if ($link.TargetPath -ne (Join-Path $app 'BreakPoint.exe') -or
        $link.WorkingDirectory.TrimEnd('\') -ne $app -or $link.Arguments) {
        throw "Shortcut does not open the Windows launcher in its install directory ($Path)."
    }
}

# Use the installed bootstrap executable on the runner's software-only VM.
# NullRHI skips drawing and replay image capture. The local GPU tests cover both.
function Test-InstalledMatch {
    $profile = (New-Item -ItemType Directory -Path (Join-Path $Build 'Match profile')).FullName
    Test-Shortcut $startMenu
    $link = $shell.CreateShortcut($startMenu)
    $flags = @('-BreakPointVerify', '-nullrhi', '-nosound', '-unattended', '-nosplash',
        '-NoAnalytics', '-NoSteam', '-NoScreenMessages', '-BPFrameCap=60', '-BPQuality=0',
        '-windowed', '-ResX=800', '-ResY=450', "-UserDir=""$profile""")
    $gameProcess = Start-Process -FilePath $link.TargetPath -WindowStyle Hidden -ArgumentList $flags `
        -WorkingDirectory $link.WorkingDirectory -PassThru
    if (!$gameProcess.WaitForExit(180000)) { throw 'The installed game timed out.' }
    $result = @(Get-ChildItem -LiteralPath $profile -Recurse -File -Filter 'BreakPointChecks.txt')
    if ($gameProcess.ExitCode -or $result.Count -ne 1) { throw 'The installed game did not finish a match check.' }
    $summary = Get-Content -LiteralPath $result[0].FullName -Raw
    Write-Host $summary
    if ($summary -notmatch '^MATCH PASS .*hits 4 .*people 2 .*heads 2 .*roster 12 ') {
        throw 'The installed match did not load both players or complete the rally.'
    }
}

function Test-InstalledGame {
    $entry = Get-ItemProperty -LiteralPath $registry
    if ($entry.DisplayName -ne 'Break Point' -or $entry.DisplayVersion -ne $GameVersion -or
        $entry.InstallLocation.TrimEnd('\') -ne $app) { throw 'Invalid uninstall registration.' }
    Test-Shortcut $startMenu
    Test-GamePackage -Directory $app
    $files = Get-GameFiles
    foreach ($file in $files) {
        $expected = (Get-FileHash -LiteralPath (Join-Path $game $file)).Hash
        $installed = (Get-FileHash -LiteralPath (Join-Path $app $file)).Hash
        if ($installed -ne $expected) { throw "Installed bytes differ for $file" }
    }
    $icon = (Get-FileHash -LiteralPath "$PSScriptRoot\Artwork\BreakPoint.ico").Hash
    if ((Get-FileHash -LiteralPath (Join-Path $app 'BreakPoint.ico')).Hash -ne $icon) {
        throw 'Shortcut icon was not installed correctly.'
    }
    Write-Host "Verified all $($files.Count) installed game files, icon, Start menu and registered version."
}

$install = @('/SP-', "/DIR=""$app""")
$sentinel = Join-Path $app 'Player notes.txt'
$expectedNotes = Join-Path $Build 'Expected notes.txt'

if ($Phase -in 'All', 'Install') {
    foreach ($path in $app, $registry, $startMenu, $desktop) {
        if (Test-Path -LiteralPath $path) { throw "Test destination already exists at $path" }
    }
    Invoke-Installer $setup 'First-install' $install
    Test-InstalledGame
    if (Test-Path -LiteralPath $desktop) { throw 'Unexpected default desktop shortcut.' }
}

if ($Phase -in 'All', 'Match') {
    Test-InstalledMatch
}

if ($Phase -in 'All', 'Repair') {
    # The next step runs in a separate shell on the same disposable VM.
    # Keep an independent copy outside the installation to check removal.
    Test-Shortcut $startMenu
    $marker = [guid]::NewGuid().ToString()
    [IO.File]::WriteAllText($expectedNotes, $marker)
    [IO.File]::WriteAllText($sentinel, $marker)

    # Change the shortcut choice and repair a damaged copy of PLAY.txt.
    [IO.File]::WriteAllText((Join-Path $app 'PLAY.txt'), 'Damaged file')
    # A silent reinstall may ask Windows to close applications using
    # existing files. Keep the runner and its shell out of that path.
    # The test game must release its files on its own.
    $players = Get-Process -Name 'BreakPoint', 'BreakPoint-Win64-Shipping' -ErrorAction SilentlyContinue
    foreach ($player in $players) {
        if ($player.Path -and $player.Path.StartsWith("$app\", [StringComparison]::OrdinalIgnoreCase) -and
            !$player.WaitForExit(30000)) {
            throw 'The installed test game is still running before repair.'
        }
    }
    $repair = $install + @('/TASKS=desktopicon', '/NOCLOSEAPPLICATIONS', '/NORESTARTAPPLICATIONS')
    Invoke-Installer $setup 'Repair' $repair
    Test-InstalledGame
    Test-Shortcut $desktop
    if ([IO.File]::ReadAllText($sentinel) -ne $marker) { throw 'Repair changed an unrelated file.' }
    Write-Host 'Reinstall repaired the controls guide and created the requested desktop shortcut.'
}

if ($Phase -in 'All', 'Uninstall') {
    $marker = [IO.File]::ReadAllText($expectedNotes)
    if ([IO.File]::ReadAllText($sentinel) -ne $marker) { throw 'Missing notes before uninstall.' }
    $uninstaller = @(Get-ChildItem -LiteralPath $app -File -Filter 'unins*.exe')
    if ($uninstaller.Count -ne 1) { throw 'Expected one uninstaller.' }
    Invoke-Installer $uninstaller[0].FullName 'Uninstall' @()
    # The temporary uninstaller can finish removing its own files just after
    # the launcher exits. Never skip the final file and registration checks.
    $cleanup = [Diagnostics.Stopwatch]::StartNew()
    while ((Test-Path -LiteralPath $uninstaller[0].FullName) -and $cleanup.Elapsed.TotalSeconds -lt 15) {
        Start-Sleep -Milliseconds 200
    }
    foreach ($path in $registry, $startMenu, $desktop) {
        if (Test-Path -LiteralPath $path) { throw "Uninstaller left $path" }
    }
    $left = @(Get-ChildItem -LiteralPath $app -File -Recurse -Force)
    if ($left.Count -ne 1 -or $left[0].FullName -ne $sentinel -or
        [IO.File]::ReadAllText($sentinel) -ne $marker) { throw 'Uninstall did not preserve only the unrelated file.' }
    Write-Host 'Removed the installed game, both shortcuts and registration. Player notes survived.'
}
