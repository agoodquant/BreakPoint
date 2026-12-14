@echo off
setlocal
cd /d "%~dp0.."
if not exist dist\Court mkdir dist\Court
if not exist dist\obj mkdir dist\obj
if not defined VCToolsInstallDir call "%ProgramFiles%\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
if errorlevel 1 exit /b 1
cl /nologo /O2 /MT /EHsc /std:c++17 /LD /DUNICODE /D_UNICODE /Fo:dist\obj\renderer.obj native\renderer.cpp /link d3d11.lib dxgi.lib d3dcompiler.lib user32.lib /IMPLIB:dist\obj\Renderer.lib /OUT:dist\Court\Renderer.dll
if errorlevel 1 exit /b 1
"%WINDIR%\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo /platform:x64 /target:winexe /optimize+ /out:dist\Court\BreakPoint.exe /r:System.Drawing.dll /r:System.Windows.Forms.dll /r:System.Numerics.dll native\*.cs Unity\Assets\Scripts\Rally.cs Unity\Assets\Scripts\Players\*.cs
if errorlevel 1 exit /b 1
if not exist dist\Court\Venue2.bytes (
    node tools\run.js --motion
    if errorlevel 1 exit /b 1
)
for %%G in (Stands Net) do copy /Y Unity\Assets\Resources\%%G.bytes dist\Court\ >nul
copy /Y Unity\Assets\Resources\Ratings.txt dist\Court\ >nul
copy /Y native\Court.hlsl dist\Court\ >nul

