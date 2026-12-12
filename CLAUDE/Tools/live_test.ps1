param([int]$ResX = 1920, [int]$ResY = 1080, [float]$Seek = 50, [float]$Quit = 14, [string]$Extra = "")
$root = Split-Path -Parent $PSScriptRoot
$log = "$root\Saved\Logs\live.log"
$a = @("`"$root\Harmony.uproject`"","-game","-windowed","-ResX=$ResX","-ResY=$ResY","-RenderOffscreen","-nosplash","-nosound","-unattended","-HarmonyWindowed","-HarmonyAutoStart","-HarmonySeek=$Seek","-HarmonyQuitAfter=$Quit","-abslog=`"$log`"")
if ($Extra) { $a += $Extra }
$p = Start-Process -FilePath "C:\Users\funjh\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe" -ArgumentList $a -PassThru
if (-not $p.WaitForExit(300000)) { $p.Kill(); "TIMEOUT" }
Select-String -Path $log -Pattern "Live check|Fatal|Ensure condition" | ForEach-Object { $_.Line }
