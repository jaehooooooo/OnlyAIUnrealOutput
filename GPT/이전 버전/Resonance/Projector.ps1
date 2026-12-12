$ErrorActionPreference = 'Stop'
try {
    Add-Type -AssemblyName System.Windows.Forms
    Add-Type -Namespace Stage -Name Dpi -MemberDefinition '[System.Runtime.InteropServices.DllImport("user32.dll")] public static extern bool SetProcessDPIAware();'
    [void][Stage.Dpi]::SetProcessDPIAware()
    $screen = [Windows.Forms.Screen]::AllScreens | Where-Object DeviceName -eq '\\.\DISPLAY2'
    if (!$screen) { throw 'DISPLAY2 is unavailable.' }
    $rect = $screen.Bounds
    $player = Join-Path (Split-Path -Parent $PSScriptRoot) 'Resonance-Player\Resonance\Binaries\Win64\Resonance-Win64-Shipping.exe'
    if (!(Test-Path -LiteralPath $player)) { throw 'Resonance-Player is missing.' }
    $options = @('-windowed','-borderless','-nosplash','-unattended','-NoLoadingScreen','-ForceRes',"-WinX=$($rect.X)","-WinY=$($rect.Y)","-ResX=$($rect.Width)","-ResY=$($rect.Height)")
    Start-Process -FilePath $player -ArgumentList $options -WorkingDirectory (Split-Path $player)
} catch {
    $_ | Out-File "$PSScriptRoot\Projector-error.log"
    exit 1
}
