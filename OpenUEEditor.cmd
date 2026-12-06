@echo off
setlocal
set "UE_EDITOR=D:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe"
set "PROJECT=%~dp0Poying.uproject"
if not exist "%UE_EDITOR%" (
    echo [Error] UnrealEditor.exe not found at %UE_EDITOR%
    pause
    exit /b 1
)
start "" "%UE_EDITOR%" "%PROJECT%" /Game/Poying/Maps/L_DrillArena
