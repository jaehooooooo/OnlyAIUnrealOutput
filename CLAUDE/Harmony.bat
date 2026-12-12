@echo off
rem Harmony - projection show (four versions: keys 1 2 3 4, or add -HarmonyVersion=N). Opens borderless on the display used last time
rem (first run: the main display; press M to move it to the projector).
rem Uses the packaged player when it exists (Tools\PackagePlayer.bat builds it), otherwise
rem the Unreal Editor executable in game mode.
setlocal
set "SETTINGS=%~dp0Saved\HarmonyCalibration.txt"
set "PLAYER=%~dp0Player\Windows\Harmony.exe"
rem The marker is written by Tools\PackagePlayer.bat; an older player without it is ignored.
if exist "%~dp0Player\four_versions.ok" if exist "%PLAYER%" (
  start "" "%PLAYER%" -windowed -ResX=1280 -ResY=720 -nosplash -HarmonySettings="%SETTINGS%" %*
  exit /b 0
)
set "UE=C:\Users\funjh\Epic Games\UE_5.9"
if not exist "%UE%\Engine\Binaries\Win64\UnrealEditor.exe" (
  echo Unreal Engine 5.9 was not found at "%UE%".
  echo Open this file in a text editor and fix the UE= line.
  pause
  exit /b 1
)
start "" "%UE%\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0Harmony.uproject" -game -windowed -ResX=1280 -ResY=720 -nosplash -HarmonySettings="%SETTINGS%" %*
endlocal
