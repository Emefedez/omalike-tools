<#
.SYNOPSIS
    Toggle or configure Windows taskbar visibility and auto-hide on the fly.
.DESCRIPTION
    Lets GlazeWM tile across the full screen without permanently hiding the
    system tray. Bound to Win+B and Alt+Shift+Space.
.EXAMPLE
    .\taskbar-toggle.ps1 toggle
    .\taskbar-toggle.ps1 hide
    .\taskbar-toggle.ps1 show
    .\taskbar-toggle.ps1 autohide
    .\taskbar-toggle.ps1 normal
#>
[CmdletBinding()]
param(
    [Parameter(Position = 0)]
    [ValidateSet('toggle', 'hide', 'show', 'autohide', 'normal')]
    [string]$Action = 'toggle'
)

$ErrorActionPreference = 'Stop'

Add-Type -TypeDefinition @"
using System;
using System.Runtime.InteropServices;

public static class TaskbarWin32 {
    [DllImport("user32.dll", SetLastError = true)]
    public static extern IntPtr FindWindow(string lpClassName, string lpWindowName);

    [DllImport("user32.dll")]
    public static extern bool ShowWindow(IntPtr hWnd, int nCmdShow);

    [DllImport("user32.dll")]
    public static extern bool IsWindowVisible(IntPtr hWnd);

    [StructLayout(LayoutKind.Sequential)]
    public struct RECT { public int Left, Top, Right, Bottom; }

    [StructLayout(LayoutKind.Sequential)]
    public struct APPBARDATA {
        public int cbSize;
        public IntPtr hWnd;
        public uint uCallbackMessage;
        public uint uEdge;
        public RECT rc;
        public int lParam;
    }

    [DllImport("shell32.dll")]
    public static extern IntPtr SHAppBarMessage(uint dwMessage, ref APPBARDATA pData);

    public const int SW_HIDE = 0;
    public const int SW_SHOW = 5;
    public const uint ABM_GETSTATE = 0x00000004;
    public const uint ABM_SETSTATE = 0x0000000A;
    public const int ABS_AUTOHIDE = 0x01;
    public const int ABS_ALWAYSONTOP = 0x02;

    public static void SetAutoHide(bool enable) {
        APPBARDATA abd = new APPBARDATA();
        abd.cbSize = Marshal.SizeOf(typeof(APPBARDATA));
        abd.hWnd = FindWindow("Shell_TrayWnd", null);
        abd.lParam = enable ? (ABS_AUTOHIDE | ABS_ALWAYSONTOP) : ABS_ALWAYSONTOP;
        SHAppBarMessage(ABM_SETSTATE, ref abd);
    }
}
"@ -ErrorAction SilentlyContinue | Out-Null

$tray = [TaskbarWin32]::FindWindow('Shell_TrayWnd', $null)
$secTray = [TaskbarWin32]::FindWindow('Shell_SecondaryTrayWnd', $null)

switch ($Action) {
    'hide' {
        if ($tray -ne [IntPtr]::Zero) { [void][TaskbarWin32]::ShowWindow($tray, [TaskbarWin32]::SW_HIDE) }
        if ($secTray -ne [IntPtr]::Zero) { [void][TaskbarWin32]::ShowWindow($secTray, [TaskbarWin32]::SW_HIDE) }
    }
    'show' {
        if ($tray -ne [IntPtr]::Zero) { [void][TaskbarWin32]::ShowWindow($tray, [TaskbarWin32]::SW_SHOW) }
        if ($secTray -ne [IntPtr]::Zero) { [void][TaskbarWin32]::ShowWindow($secTray, [TaskbarWin32]::SW_SHOW) }
    }
    'autohide' {
        [TaskbarWin32]::SetAutoHide($true)
    }
    'normal' {
        [TaskbarWin32]::SetAutoHide($false)
        if ($tray -ne [IntPtr]::Zero) { [void][TaskbarWin32]::ShowWindow($tray, [TaskbarWin32]::SW_SHOW) }
        if ($secTray -ne [IntPtr]::Zero) { [void][TaskbarWin32]::ShowWindow($secTray, [TaskbarWin32]::SW_SHOW) }
    }
    'toggle' {
        $visible = ($tray -ne [IntPtr]::Zero) -and [TaskbarWin32]::IsWindowVisible($tray)
        $cmd = if ($visible) { [TaskbarWin32]::SW_HIDE } else { [TaskbarWin32]::SW_SHOW }
        if ($tray -ne [IntPtr]::Zero) { [void][TaskbarWin32]::ShowWindow($tray, $cmd) }
        if ($secTray -ne [IntPtr]::Zero) { [void][TaskbarWin32]::ShowWindow($secTray, $cmd) }
    }
}
