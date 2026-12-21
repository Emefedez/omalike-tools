<#
.SYNOPSIS
    Per-window transparency toggle (ported from m1-max.transparency & toggle-transparency.sh).
.DESCRIPTION
    Mirrors SUPER+BACKSPACE in Hyprland. Uses Win32 WS_EX_LAYERED /
    SetLayeredWindowAttributes to toggle translucency on the focused window.
.EXAMPLE
    .\transparency.ps1 toggle
    .\transparency.ps1 set 88
    .\transparency.ps1 status
#>
[CmdletBinding()]
param(
    [Parameter(Position = 0)]
    [ValidateSet('toggle', 'set', 'status')]
    [string]$Action = 'toggle',

    [Parameter(Position = 1)]
    [int]$Percent = 0
)

$ErrorActionPreference = 'Stop'
$StateDir = Join-Path $env:USERPROFILE '.local\state\omarchy-setup'
$CfgFile = Join-Path $StateDir 'transparency.json'
if (-not (Test-Path $StateDir)) {
    New-Item -ItemType Directory -Force -Path $StateDir | Out-Null
}

Add-Type -TypeDefinition @"
using System;
using System.Runtime.InteropServices;
public static class TranspWin32 {
    [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")] public static extern int GetWindowLong(IntPtr hWnd, int nIndex);
    [DllImport("user32.dll")] public static extern int SetWindowLong(IntPtr hWnd, int nIndex, int dwNewLong);
    [DllImport("user32.dll")] public static extern bool SetLayeredWindowAttributes(IntPtr hWnd, uint crKey, byte bAlpha, uint dwFlags);
    [DllImport("user32.dll")] public static extern bool GetLayeredWindowAttributes(IntPtr hWnd, out uint pcrKey, out byte pbAlpha, out uint pdwFlags);
    public const int GWL_EXSTYLE = -20;
    public const int WS_EX_LAYERED = 0x80000;
    public const uint LWA_ALPHA = 0x2;
}
"@ -ErrorAction SilentlyContinue | Out-Null

function Get-ConfigPercent {
    if (Test-Path $CfgFile) {
        try {
            $c = Get-Content -Raw $CfgFile | ConvertFrom-Json
            if ($c.percent -ge 40 -and $c.percent -le 100) { return [int]$c.percent }
        } catch {}
    }
    return 92
}

switch ($Action) {
    'set' {
        if ($Percent -lt 40 -or $Percent -gt 100) {
            throw 'Percent must be between 40 and 100.'
        }
        @{ percent = $Percent } | ConvertTo-Json | Set-Content -Path $CfgFile -Encoding UTF8
        Write-Host "Default toggle transparency set to $Percent%." -ForegroundColor Green
    }
    'status' {
        $p = Get-ConfigPercent
        Write-Output "Transparency preset: $p%"
    }
    'toggle' {
        $hwnd = [TranspWin32]::GetForegroundWindow()
        if ($hwnd -eq [IntPtr]::Zero) { exit 1 }
        $style = [TranspWin32]::GetWindowLong($hwnd, [TranspWin32]::GWL_EXSTYLE)
        $isLayered = ($style -band [TranspWin32]::WS_EX_LAYERED) -ne 0
        $targetPct = if ($Percent -ge 40 -and $Percent -le 100) { $Percent } else { Get-ConfigPercent }
        $targetAlpha = [byte][math]::Round(255 * ($targetPct / 100.0))

        if ($isLayered) {
            [uint32]$key = 0; [byte]$alpha = 255; [uint32]$flags = 0
            $ok = [TranspWin32]::GetLayeredWindowAttributes($hwnd, [ref]$key, [ref]$alpha, [ref]$flags)
            if ($ok -and $alpha -lt 250) {
                [void][TranspWin32]::SetLayeredWindowAttributes($hwnd, 0, 255, [TranspWin32]::LWA_ALPHA)
                exit 0
            }
        } else {
            [void][TranspWin32]::SetWindowLong($hwnd, [TranspWin32]::GWL_EXSTYLE, ($style -bor [TranspWin32]::WS_EX_LAYERED))
        }
        [void][TranspWin32]::SetLayeredWindowAttributes($hwnd, 0, $targetAlpha, [TranspWin32]::LWA_ALPHA)
    }
}
