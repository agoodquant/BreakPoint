@echo off
setlocal
cd /d "%~dp0..\.."
if not exist dist mkdir dist
for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%i"
if not defined VSROOT exit /b 1
call "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
cl /nologo /EHsc /std:c++20 /W4 /WX /O2 /permissive- /Fo:dist\ContactCheck.obj /Fe:dist\ContactCheck.exe Unreal\Tests\ContactTest.cpp
if errorlevel 1 exit /b 1
if not exist dist\ContactCheck.exe exit /b 1
set "TRACE=dist\ContactCheck.txt"
dist\ContactCheck.exe %* > "%TRACE%"
set "RC=%ERRORLEVEL%"
if not exist "%TRACE%" exit /b 1
type "%TRACE%"
findstr /B /C:"CONTACT SUITE PASS" "%TRACE%" >nul
if errorlevel 1 set "RC=1"
exit /b %RC%
