# Renders still frames of the show without opening a window (used to check the look).
#   powershell -File Tools\shots.ps1 -Times "-1,3,20,50" -Name test [-Version 1..4] [-Projector] [-Calib] [-Help]
param(
    [string]$Times = "-1,3,8,13,17,24,33,40,45,48,54,60,63.5,68,74",
    [string]$Name = "run",
    [switch]$Projector,
    [switch]$Calib,
    [switch]$Help,
    [string]$Extra = "",
    [int]$Version = 1,
    [int]$ResX = 1920,
    [int]$ResY = 1080
)
$root = Split-Path -Parent $PSScriptRoot
$ue = "C:\Users\funjh\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe"
$dir = Join-Path $root "Saved\Shots\$Name"
if (Test-Path $dir) { Remove-Item $dir -Recurse -Force -Confirm:$false }
$log = Join-Path $root "Saved\Logs\shots_$Name.log"
$a = @("`"$root\Harmony.uproject`"", "-game", "-windowed", "-ResX=$ResX", "-ResY=$ResY", "-RenderOffscreen",
       "-nosplash", "-nosound", "-unattended", "-NoLoadingScreen", "-HarmonyShots=$Times", "-HarmonyShotDir=`"$dir`"", "-abslog=`"$log`"")
if (-not $Projector) { $a += "-HarmonySim" }
if ($Calib) { $a += "-HarmonyCalib" }
if ($Help) { $a += "-HarmonyHelp" }
$a += "-HarmonyVersion=$Version"
if ($Extra) { $a += $Extra }
$p = Start-Process -FilePath $ue -ArgumentList $a -PassThru
if (-not $p.WaitForExit(900000)) { $p.Kill(); "TIMEOUT - killed" }
"exit=$($p.ExitCode)"
Select-String -Path $log -Pattern "LogHarmony|error:|error X|Failed to compile|Fatal|Ensure" | Select-Object -First 40 | ForEach-Object { $_.Line }
Get-ChildItem $dir -ErrorAction SilentlyContinue | Select-Object Name, Length
