@echo off
setlocal

set "RUNUAT=D:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\RunUAT.bat"
set "PROJECT=%~dp0Poying.uproject"
set "ARCHIVE_DIR=%~dp0Packaged\Win64"

echo ============================================================
echo   Poying (UE 5.8) - Standalone Win64 Development Packager
echo ============================================================
echo Project   : %PROJECT%
echo Output Dir: %ARCHIVE_DIR%
echo.

if not exist "%RUNUAT%" (
    echo [ERROR] RunUAT.bat not found at: %RUNUAT%
    pause
    exit /b 1
)

if not exist "%PROJECT%" (
    echo [ERROR] Project file not found at: %PROJECT%
    pause
    exit /b 1
)

set "HTTP_PROXY="
set "HTTPS_PROXY="
set "ALL_PROXY="
set "NO_PROXY=localhost,127.0.0.1,::1,[::1]"

echo [Step 1/1] Running BuildCookRun (Cook + Build + Stage + Pak + Prereqs + Archive)...
call "%RUNUAT%" BuildCookRun -project="%PROJECT%" -noP4 -platform=Win64 -clientconfig=Development -cook -allmaps -build -stage -pak -prereqs -archive -archivedirectory="%ARCHIVE_DIR%"
set "EXIT_CODE=%ERRORLEVEL%"

echo.
if not "%EXIT_CODE%"=="0" (
    echo [FAILED] Packaging failed with exit code %EXIT_CODE%.
    pause
    exit /b %EXIT_CODE%
)

echo [SUCCESS] Standalone Win64 build archived to:
echo   %ARCHIVE_DIR%
echo.
pause
exit /b 0
