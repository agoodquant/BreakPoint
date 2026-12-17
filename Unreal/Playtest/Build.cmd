@echo off
setlocal
cd /d "%~dp0..\.."
if not exist dist mkdir dist
for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%i"
if not defined VSROOT exit /b 1
call "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
set "OUT=dist\Harbour"
if not exist "%OUT%" mkdir "%OUT%"
for %%i in (Club.bin Player.bin) do copy /y Unreal\Content\Match\%%i "%OUT%\%%i" >nul
for %%i in (Skin.png Felt.png Grit.png) do copy /y Unreal\Tools\%%i "%OUT%\%%i" >nul
copy /y Unreal\Playtest\PLAY.txt "%OUT%\PLAY.txt" >nul
copy /y Unreal\Playtest\Harbour.hlsl "%OUT%\Harbour.hlsl" >nul
cl /nologo /W4 /utf-8 /std:c++20 /EHsc /permissive- /O2 /MT /DUNICODE /D_UNICODE /Fo:dist\Desktop.obj /Fe:%OUT%\BreakPoint.exe Unreal\Playtest\Desktop.cpp /link /SUBSYSTEM:WINDOWS d3d11.lib dxgi.lib d3dcompiler.lib d2d1.lib dwrite.lib user32.lib gdi32.lib winmm.lib windowscodecs.lib ole32.lib
exit /b %errorlevel%
