# Runs the same rules, control, physics and art checks as Tests\Run.cmd.
# All tests are editor-only. The Windows build has no dependency on this module.
[CmdletBinding()]
param(
    [string]$EngineRoot=$env:UE_ROOT,
    [switch]$SkipCompile,
    [switch]$ContactAudit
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
$Engine=Join-Path $EngineRoot 'Engine'
$Out=Join-Path $Saved 'MatchTests'
[void](New-Item -Path $Out -ItemType Directory -Force)
$Log=Join-Path $Out 'Checks.log'
$Editor=Join-Path $Engine 'Binaries\Win64\UnrealEditor-Cmd.exe'
$env:UBA_ROOT=Join-Path $Saved 'UBA'
if (!$SkipCompile) {
    & "$Engine\Build\BatchFiles\Build.bat" BreakPointEditor Win64 Development "-Project=$Project" -WaitMutex -NoHotReloadFromIDE -MaxParallelActions=3
    if ($LASTEXITCODE) { throw 'The editor build failed.' }
}
$env:UE_SKIP_UBT_SDK_SETUP='1'
$Selection=if ($ContactAudit) {'BreakPoint.Motion.ContactAudit'} else {'BreakPoint.Match'}
$Flags=@("-ExecCmds=Automation RunTests $Selection;Quit",'-TestExit=Automation Test Queue Empty',
    "-ReportExportPath=$Out\Report",'-nop4','-NoLiveCoding','-nullrhi','-NoSound','-NoZenAutoLaunch',
    '-unattended','-nosplash','-NoAnalytics','-corelimit=4','-ddc=HarbourLocal',
    "-LocalDataCachePath=$Game\DerivedDataCache",'-ShaderWorkingDir=Intermediate/Shaders/Working',"-AbsLog=$Log")
$Started=[DateTime]::UtcNow.AddSeconds(-1)
& $Editor $Project @Flags
if ($LASTEXITCODE -or !(Test-Path -LiteralPath $Log) -or (Get-Item $Log).LastWriteTimeUtc -lt $Started) {
    throw "Editor checks could not complete. Inspect $Log."
}
$Text=Get-Content -LiteralPath $Log -Raw
$Groups=if ($ContactAudit) { @('ContactAudit') } else { @('RulesAndMenus','MotionAndPhysics','ReturnsAndFootwork','PlayingStyles') }
foreach ($Group in $Groups) {
    if (!$Text.Contains("BREAKPOINT_SUITE $Group PASS") -or
        !$Text.Contains("Test Completed. Result={Success} Name={$Group}")) {
        throw "Test missing or failed for $Group. Inspect $Log."
    }
    Write-Output "$Group passed"
}
if ($ContactAudit) {
    $Trace=Get-Item -LiteralPath "$Out\Contact.txt"
    if ($Trace.LastWriteTimeUtc -lt $Started -or $Trace.Length -lt 512) {throw 'Missing or stale contact audit.'}
    $Body=Get-Content -Raw -LiteralPath $Trace.FullName
    if ($Body -notmatch '144 matches, [0-9]+ points' -or $Body -notmatch 'GRIPTEST [0-9]+ shots' -or
        $Body -notmatch 'POSE accelerate' -or $Body -notmatch 'Audio PASS') {throw 'Incomplete contact audit.'}
    Write-Output "Motion trace in $($Trace.FullName)"
}
Write-Output "Test report in $Out\Report"
