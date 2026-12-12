@echo off
rem Packages the show as a standalone player into the Player folder (starts in a few seconds
rem instead of the ~15 s the editor executable needs). Harmony.bat uses it when it exists.
rem Run again after changing shaders, C++ or assets, or delete the Player folder.
setlocal
set "ROOT=%~dp0.."
set "UE=C:\Users\funjh\Epic Games\UE_5.9"
if exist "%ROOT%\Player\four_versions.ok" del "%ROOT%\Player\four_versions.ok"
if not exist "%UE%\Engine\Build\BatchFiles\RunUAT.bat" (
  echo Unreal Engine 5.9 not found at "%UE%". Edit UE in this file.
  exit /b 1
)
call "%UE%\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun -project="%ROOT%\Harmony.uproject" -noP4 -platform=Win64 -clientconfig=Development -build -cook -stage -pak -archive -archivedirectory="%ROOT%\Player" -nocompileeditor -nodebuginfo -unattended -utf8output
if errorlevel 1 exit /b 1
echo packaged with all four versions> "%ROOT%\Player\four_versions.ok"
endlocal
