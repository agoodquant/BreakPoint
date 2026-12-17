@echo off
setlocal
cd /d "%~dp0"
if not defined UE_ROOT for %%I in ("%USERPROFILE%\Epic Games\UE_5.9" "%ProgramFiles%\Epic Games\UE_5.9" "%LOCALAPPDATA%\Epic Games\UE_5.9" "C:\Epic Games\UE_5.9" "C:\Games\Epic Games\UE_5.9") do (
    if not defined UE_ROOT if exist "%%~I\Engine\Binaries\Win64\UnrealEditor.exe" set "UE_ROOT=%%~I"
)
if not defined UE_ROOT for /f "tokens=2,*" %%a in ('reg query "HKLM\SOFTWARE\EpicGames\Unreal Engine\5.9" /v InstalledDirectory 2^>nul') do set "UE_ROOT=%%b"
if not exist "%UE_ROOT%\Engine\Binaries\Win64\UnrealEditor.exe" (
    echo Unreal Engine 5.9 is required. Install it in the Epic Games Launcher.
    echo If you used a custom location, set UE_ROOT to that UE_5.9 folder.
    pause
    exit /b 1
)
set "UBA_ROOT=%~dp0Saved\UBA"
if /i "%~1"=="-quick" if exist "Binaries\Win64\UnrealEditor-BreakPoint.dll" if exist "Binaries\Win64\UnrealEditor.modules" goto materials
call "%UE_ROOT%\Engine\Build\BatchFiles\Build.bat" BreakPointEditor Win64 Development -Project="%~dp0BreakPoint.uproject" -WaitMutex -NoHotReloadFromIDE -MaxParallelActions=3
if errorlevel 1 (
    echo Unable to build Break Point. Review the build log above.
    pause
    exit /b 1
)
:materials
for %%A in (M_Club M_Court M_Felt M_Skin Skin Felt Grit Baseline Pique CordCoverage M_Seats M_Knit M_MatchKit M_Acrylic M_Cord M_Beacon) do if not exist "Content\Harbour\%%A.uasset" goto import
goto game
:import
"%UE_ROOT%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "%~dp0BreakPoint.uproject" -run=pythonscript -script="%~dp0Tools\materials.py" -unattended -nop4 -nosplash -nullrhi -ShaderWorkingDir=Intermediate/Shaders/Working -ddc=HarbourLocal -LocalDataCachePath="%~dp0DerivedDataCache"
if errorlevel 1 (
    echo Material import failed. Check Saved\Logs\BreakPoint.log for details.
    pause
    exit /b 1
)
:game
rem The prebuilt game needs no SDK discovery. Keep normal build and import checks.
if /i "%~1"=="-quick" set "UE_SKIP_UBT_SDK_SETUP=1"
set "GAME_ARGS=-game -d3d11 -windowed -ResX=1280 -ResY=720 -NoLiveCoding -nop4 -ShaderWorkingDir=Intermediate/Shaders/Working -ddc=HarbourLocal"
if /i "%~2"=="-test" goto test
start "Break Point" "%UE_ROOT%\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0BreakPoint.uproject" %GAME_ARGS% -LocalDataCachePath="%~dp0DerivedDataCache"
exit /b %errorlevel%
:test
"%UE_ROOT%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "%~dp0BreakPoint.uproject" %GAME_ARGS% -LocalDataCachePath="%~dp0DerivedDataCache" -BreakPointSmoke -RenderOffscreen -ForceRes -unattended -nosplash -NoZenAutoLaunch -NoAnalytics -NoSteam -NoScreenMessages -corelimit=4 -AbsLog="%~dp0Saved\CourtTest.log"
if errorlevel 1 exit /b 1
findstr /C:"BREAKPOINT_SMOKE PASS" "%~dp0Saved\CourtTest.log" >nul
exit /b %errorlevel%
