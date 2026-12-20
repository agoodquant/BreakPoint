@echo off
setlocal
cd /d "%~dp0..\.."
if not exist dist mkdir dist
for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%i"
if not defined VSROOT exit /b 1
call "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
set "MATCH_MATH="
if /I "%~1"=="-final" set "MATCH_MATH=/fp:fast /Ot /Ob2 /Gw /GF"
cl /nologo /EHsc /std:c++20 /W4 /WX /O2 %MATCH_MATH% /permissive- /Fo:dist\MovementCheck.obj /Fe:dist\MovementCheck.exe Unreal\Tests\MovementAudit.cpp
if errorlevel 1 exit /b 1
dist\MovementCheck.exe %*
exit /b %errorlevel%
