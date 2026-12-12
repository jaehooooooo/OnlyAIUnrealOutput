using System;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Threading;
using System.Windows.Forms;

internal static class Projector
{
    [DllImport("user32.dll")]
    private static extern bool SetProcessDpiAwarenessContext(IntPtr value);

    [DllImport("user32.dll")]
    private static extern bool SetWindowPos(IntPtr handle, IntPtr insertAfter, int x, int y, int width, int height, uint flags);

    [DllImport("user32.dll")]
    private static extern bool GetWindowRect(IntPtr handle, out WindowRect rect);

    [StructLayout(LayoutKind.Sequential)]
    private struct WindowRect { public int Left, Top, Right, Bottom; }

    [STAThread]
    private static int Main()
    {
        string folder = AppDomain.CurrentDomain.BaseDirectory;
        try
        {
            SetProcessDpiAwarenessContext(new IntPtr(-4));
            bool owner;
            using (var lockFile = new Mutex(true, @"Local\Afterpress.Relief.Projector", out owner))
            {
                if (!owner) return 0;
                var screen = Screen.AllScreens.FirstOrDefault(s => s.DeviceName == @"\\.\DISPLAY2");
                if (screen == null) throw new InvalidOperationException("DISPLAY2 is unavailable. Use Windows extended display mode.");
                Rectangle bounds = screen.Bounds;
                string game = Path.GetFullPath(Path.Combine(folder, @"..\Afterpress-Player\Afterpress\Binaries\Win64\Afterpress-Win64-Shipping.exe"));
                string options = string.Format("-d3d11 -windowed -borderless -nosplash -unattended -NoLoadingScreen -ForceRes -WinX={0} -WinY={1} -ResX={2} -ResY={3}", bounds.X, bounds.Y, bounds.Width, bounds.Height);
                var info = new ProcessStartInfo(game, options) { UseShellExecute = false, WorkingDirectory = Path.GetDirectoryName(game) };
                using (var player = Process.Start(info))
                {
                    // Pin the first native window without activating another desktop surface.
                    for (int i = 0; i < 300 && !player.WaitForExit(100); i++)
                    {
                        player.Refresh();
                        IntPtr handle = player.MainWindowHandle;
                        WindowRect rect;
                        if (handle == IntPtr.Zero || !GetWindowRect(handle, out rect)) continue;
                        if (rect.Left != bounds.Left || rect.Top != bounds.Top || rect.Right != bounds.Right || rect.Bottom != bounds.Bottom)
                            SetWindowPos(handle, IntPtr.Zero, bounds.X, bounds.Y, bounds.Width, bounds.Height, 0x14);
                        break;
                    }
                    player.WaitForExit();
                    return player.ExitCode;
                }
            }
        }
        catch (Exception error)
        {
            File.WriteAllText(Path.Combine(folder, "Projector-error.log"), error.Message);
            return 1;
        }
    }
}

