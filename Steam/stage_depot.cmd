@echo off
setlocal
pushd "%~dp0"

echo [1/3] Building Release Windows executable...
call "..\Preview\build.cmd"
if errorlevel 1 (
    echo [ERROR] Build failed.
    popd
    exit /b 1
)

echo [2/3] Running automated smoke and 1080p 30-enemy performance checks...
powershell -NoProfile -Command "$a = Start-Process -FilePath '..\PoyingDemo.exe' -ArgumentList '--smoke-test' -WorkingDirectory '..' -Wait -PassThru; if ($a.ExitCode -ne 0) { exit $a.ExitCode }; $b = Start-Process -FilePath '..\PoyingDemo.exe' -ArgumentList '--benchmark-30' -WorkingDirectory '..' -Wait -PassThru; exit $b.ExitCode"
if errorlevel 1 (
    echo [ERROR] Automated verification failed.
    popd
    exit /b 1
)

echo [3/3] Staging SteamPipe upload folder in Steam\depot\...
if not exist "depot" mkdir "depot"
copy /y "..\PoyingDemo.exe" "depot\Poying.exe" >nul

(
echo POYING ^(破营^) - Steam Demo Build
echo ==================================
echo Launch executable : Poying.exe
echo Save file folder  : %%LOCALAPPDATA%%\Poying\save_v1.cfg
echo.
echo Optional Steamworks SDK drop-in:
echo Copy Valve's redistributable "steam_api64.dll" next to Poying.exe before running steamcmd
echo to enable automatic Steam Achievement syncing and Steam Overlay integration.
) > "depot\README_STEAM.txt"

echo [SUCCESS] Staged Steam depot at: %~dp0depot\Poying.exe
echo Upload with SteamCMD:
echo   steamcmd +login YOUR_STEAM_ACCOUNT +run_app_build "%~dp0steamworks_configs\app_build_demo.vdf" +quit
popd
exit /b 0
