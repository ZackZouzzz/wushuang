@echo off
setlocal
set "UE_EDITOR=D:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe"
set "PROJECT=%~dp0Poying.uproject"
if not exist "%UE_EDITOR%" (
    echo [Error] UnrealEditor.exe not found at %UE_EDITOR%
    pause
    exit /b 1
)
echo Launching Poying UE 5.8 Chapter 1 (L_Ch1_Poying)...
start "" "%UE_EDITOR%" "%PROJECT%" /Game/Poying/Maps/L_Ch1_Poying -game -windowed -ResX=1600 -ResY=900 -NoLoadingScreen
