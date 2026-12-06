@echo off
:: Builds and runs the pure C++17 combat-rule regression suite (Source/Poying/Core + Training.h).
:: Exit code 0 = all assertions passed. Run this after every change to combat rules.
setlocal
pushd "%~dp0"
for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath 2^>nul`) do set "POYING_VS=%%i"
if not defined POYING_VS (
    for %%E in (Community Professional Enterprise BuildTools) do (
        if exist "%ProgramFiles%\Microsoft Visual Studio\2022\%%E\Common7\Tools\VsDevCmd.bat" set "POYING_VS=%ProgramFiles%\Microsoft Visual Studio\2022\%%E"
    )
)
if not defined POYING_VS (
    echo [ERROR] Visual Studio 2022 C++ toolchain not found.
    popd & exit /b 1
)
call "%POYING_VS%\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul
set "OUT=%TEMP%\poying_checks"
if not exist "%OUT%" mkdir "%OUT%"
cl /nologo /utf-8 /EHsc /O2 /std:c++17 /W4 CombatChecks.cpp /Fo"%OUT%\\" /Fe:"%OUT%\CombatChecks.exe"
if errorlevel 1 (
    echo [ERROR] CombatChecks failed to compile.
    popd & exit /b 1
)
"%OUT%\CombatChecks.exe"
if errorlevel 1 (
    echo [FAIL] Combat regression assertions failed.
    popd & exit /b 1
)
echo [PASS] Combat regression suite passed.
popd
exit /b 0
