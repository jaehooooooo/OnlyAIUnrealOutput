# Renders the whole show onto the room photo, frame by frame and without opening a window,
# then encodes it with the music (and a scripted audience playing six notes).
#   & Tools\video.ps1 [-FFmpeg path\to\ffmpeg.exe] [-ResX 1920 -ResY 1080] [-KeepFrames]
param(
    [string]$FFmpeg = "C:\Program Files\Derivative\TouchDesigner\bin\ffmpeg.exe",
    [string]$Out = "",
    [int]$ResX = 1920,
    [int]$ResY = 1080,
    [switch]$KeepFrames
)
$root = Split-Path -Parent $PSScriptRoot
$ue = "C:\Users\funjh\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe"
if (-not $Out) { $Out = Join-Path $root "Docs\Harmony_room_preview" }
$frames = Join-Path $root "Saved\Video\frames"
if (Test-Path $frames) { Remove-Item $frames -Recurse -Force -Confirm:$false }
$log = Join-Path $root "Saved\Logs\video.log"
$a = @("`"$root\Harmony.uproject`"", "-game", "-windowed", "-ResX=$ResX", "-ResY=$ResY", "-RenderOffscreen",
       "-nosplash", "-nosound", "-unattended", "-NoLoadingScreen", "-HarmonySim", "-HarmonyDemoPlucks",
       "-HarmonyShotRange=-4,82,30", "-HarmonyShotDir=`"$frames`"", "-abslog=`"$log`"")
$p = Start-Process -FilePath $ue -ArgumentList $a -PassThru
if (-not $p.WaitForExit(5400000)) { $p.Kill(); "TIMEOUT - killed"; exit 1 }
$count = (Get-ChildItem $frames -Filter "frame_*.png" -ErrorAction SilentlyContinue).Count
"render exit=$($p.ExitCode) frames=$count"
if ($count -lt 2580) { "incomplete render"; exit 1 }
python (Join-Path $PSScriptRoot "make_video.py") $frames $Out $FFmpeg
if (-not $KeepFrames) { Remove-Item $frames -Recurse -Force -Confirm:$false }
