@echo off
rem Harmony - preview in a window on a monitor: the show thrown onto a photo of the wall.
setlocal
set "SETTINGS=%~dp0Saved\HarmonyCalibration.txt"
set "PLAYER=%~dp0Player\Windows\Harmony.exe"
rem The marker is written by Tools\PackagePlayer.bat; an older player without it is ignored.
if exist "%~dp0Player\four_versions.ok" if exist "%PLAYER%" (
  start "" "%PLAYER%" -windowed -ResX=1600 -ResY=900 -nosplash -HarmonyWindowed -HarmonySim -HarmonySettings="%SETTINGS%" %*
  exit /b 0
)
set "UE=C:\Users\funjh\Epic Games\UE_5.9"
if not exist "%UE%\Engine\Binaries\Win64\UnrealEditor.exe" (
  echo Unreal Engine 5.9 was not found at "%UE%".
  echo Open this file in a text editor and fix the UE= line.
  pause
  exit /b 1
)
start "" "%UE%\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0Harmony.uproject" -game -windowed -ResX=1600 -ResY=900 -nosplash -HarmonyWindowed -HarmonySim -HarmonySettings="%SETTINGS%" %*
endlocal
