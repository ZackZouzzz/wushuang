@echo off
setlocal
pushd "%~dp0"
for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "POYING_VS=%%i"
if not defined POYING_VS (
    for %%E in (Community Professional Enterprise BuildTools) do (
        if exist "%ProgramFiles%\Microsoft Visual Studio\2022\%%E\Common7\Tools\VsDevCmd.bat" set "POYING_VS=%ProgramFiles%\Microsoft Visual Studio\2022\%%E"
    )
)
if not defined POYING_VS exit /b 1
call "%POYING_VS%\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64
if errorlevel 1 exit /b 1
rc /nologo /fo"%TEMP%\Poying.res" Poying.rc
if errorlevel 1 exit /b 1
cl /nologo /utf-8 /EHsc /O2 /MT /std:c++17 Windows.cpp "%TEMP%\Poying.res" /Fo"%TEMP%\PoyingWindows.obj" /Fe:"..\PoyingDemo.exe" /link /SUBSYSTEM:WINDOWS opengl32.lib glu32.lib winmm.lib gdi32.lib user32.lib shell32.lib
exit /b %errorlevel%

