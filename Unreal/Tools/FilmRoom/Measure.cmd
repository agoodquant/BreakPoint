@echo off
setlocal
if "%~1"=="" exit /b 2
set "OUT=%~f1"
cd /d "%~dp0..\.."
if not exist Saved\FilmTools mkdir Saved\FilmTools
for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%i"
if not defined VSROOT exit /b 1
call "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
cl /nologo /EHsc /std:c++20 /W4 /WX /O2 /fp:fast /Ot /Ob2 /Gw /GF /permissive- /Fo:Saved\FilmTools\Measure.obj /Fe:Saved\FilmTools\Measure.exe Tools\FilmRoom\Measure.cpp
if errorlevel 1 exit /b 1
Saved\FilmTools\Measure.exe "%OUT%"
exit /b %errorlevel%
