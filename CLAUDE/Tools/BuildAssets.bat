@echo off
rem Rebuilds the Unreal assets (textures, sounds, the stage material) from Tools\build.
rem Only needed after changing the painting photo, the masks or the music.
setlocal
set "ROOT=%~dp0.."
set "UE=C:\Users\funjh\Epic Games\UE_5.9"
if not exist "%UE%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" (
  echo Unreal Engine 5.9 not found at "%UE%". Edit UE in this file.
  exit /b 1
)
python "%~dp0make_ue_textures.py" || exit /b 1
"%UE%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "%ROOT%\Harmony.uproject" -run=pythonscript -script="%~dp0ue\build_assets.py" -AllowCommandletRendering -unattended -nosplash -nopause -abslog="%ROOT%\Saved\Logs\build_assets.log"
findstr /C:"[HarmonyBuild]" "%ROOT%\Saved\Logs\build_assets.log"
endlocal
