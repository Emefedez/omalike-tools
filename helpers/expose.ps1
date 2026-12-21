<#
.SYNOPSIS
    Exposé / All-Apps switcher for Windows + GlazeWM (ported from expose.switch).
.DESCRIPTION
    Displays a Tokyo Night overlay listing all open windows across workspaces.
    Triggered by moving the mouse to the top-center of the global bar (hotbar.ps1),
    clicking the center of Zebar, or pressing Alt+Ctrl+Tab.
    Type to filter, press Enter or click to focus (restores minimized windows),
    Delete to close a window, Esc to dismiss.
#>
[CmdletBinding()]
param()

$ErrorActionPreference = 'Stop'

Add-Type -AssemblyName System.Windows.Forms, System.Drawing
[System.Windows.Forms.Application]::EnableVisualStyles()

Add-Type -TypeDefinition @"
using System;
using System.Runtime.InteropServices;
public static class ExposeWin32 {
    [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr hWnd, int nCmdShow);
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr hWnd);
    [DllImport("user32.dll")] public static extern bool IsIconic(IntPtr hWnd);
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr hWnd, uint Msg, IntPtr wParam, IntPtr lParam);
    public const int SW_RESTORE = 9;
    public const uint WM_CLOSE = 0x0010;
}
"@ -ErrorAction SilentlyContinue | Out-Null

$BgColor     = [System.Drawing.Color]::FromArgb(26, 27, 38)
$CardColor   = [System.Drawing.Color]::FromArgb(36, 40, 59)
$SelColor    = [System.Drawing.Color]::FromArgb(65, 72, 104)
$FgColor     = [System.Drawing.Color]::FromArgb(192, 202, 245)
$MutedColor  = [System.Drawing.Color]::FromArgb(86, 95, 137)
$AccentColor = [System.Drawing.Color]::FromArgb(122, 162, 247)

$FontTitle = New-Object System.Drawing.Font('JetBrainsMono Nerd Font', 10, [System.Drawing.FontStyle]::Bold)
$FontMono  = New-Object System.Drawing.Font('Consolas', 10)

function Get-OpenWindows {
    Get-Process | Where-Object {
        $_.MainWindowHandle -ne [IntPtr]::Zero -and
        $_.MainWindowTitle -and
        $_.ProcessName -notin @('zebar', 'topbar', 'omarchy-shell', 'control', 'expose', 'focus-lock', 'glazewm', 'TextInputHost') -and
        $_.Id -ne $PID
    } | Sort-Object ProcessName, MainWindowTitle
}

$AllWins = @(Get-OpenWindows)
$Filtered = New-Object System.Collections.Generic.List[object]

$Form = New-Object System.Windows.Forms.Form
$Form.Text = 'All Apps · Exposé'
$Form.Size = New-Object System.Drawing.Size(760, 480)
$Form.StartPosition = 'CenterScreen'
$Form.TopMost = $true
$Form.FormBorderStyle = 'None'
$Form.BackColor = $BgColor
$Form.ForeColor = $FgColor
$Form.KeyPreview = $true

$Header = New-Object System.Windows.Forms.Label
$Header.Text = "All Open Apps ($($AllWins.Count))  ·  Enter: focus  ·  Del: close  ·  Esc: cancel"
$Header.Font = $FontTitle
$Header.ForeColor = $AccentColor
$Header.Location = New-Object System.Drawing.Point(16, 14)
$Header.AutoSize = $true
$Form.Controls.Add($Header)

$Search = New-Object System.Windows.Forms.TextBox
$Search.Location = New-Object System.Drawing.Point(16, 42)
$Search.Size = New-Object System.Drawing.Size(728, 26)
$Search.BackColor = $CardColor
$Search.ForeColor = $FgColor
$Search.BorderStyle = 'FixedSingle'
$Search.Font = $FontMono
$Form.Controls.Add($Search)

$List = New-Object System.Windows.Forms.ListBox
$List.Location = New-Object System.Drawing.Point(16, 78)
$List.Size = New-Object System.Drawing.Size(728, 384)
$List.BackColor = $CardColor
$List.ForeColor = $FgColor
$List.BorderStyle = 'None'
$List.Font = $FontMono
$List.ItemHeight = 24
$Form.Controls.Add($List)

function Update-List {
    param([string]$Query)
    $q = $Query.Trim().ToLowerInvariant()
    $List.BeginUpdate()
    $List.Items.Clear()
    $Filtered.Clear()
    foreach ($w in $AllWins) {
        $label = "{0,-18} {1}" -f $w.ProcessName, $w.MainWindowTitle
        if (-not $q -or $label.ToLowerInvariant().Contains($q)) {
            $Filtered.Add($w)
            [void]$List.Items.Add($label)
        }
    }
    if ($List.Items.Count -gt 0) { $List.SelectedIndex = 0 }
    $List.EndUpdate()
}

function Focus-Selected {
    if ($List.SelectedIndex -lt 0 -or $List.SelectedIndex -ge $Filtered.Count) { return }
    $w = $Filtered[$List.SelectedIndex]
    $hwnd = $w.MainWindowHandle
    $Form.Close()
    if ([ExposeWin32]::IsIconic($hwnd)) {
        [void][ExposeWin32]::ShowWindow($hwnd, [ExposeWin32]::SW_RESTORE)
    }
    [void][ExposeWin32]::SetForegroundWindow($hwnd)
}

function Close-Selected {
    if ($List.SelectedIndex -lt 0 -or $List.SelectedIndex -ge $Filtered.Count) { return }
    $w = $Filtered[$List.SelectedIndex]
    [void][ExposeWin32]::PostMessage($w.MainWindowHandle, [ExposeWin32]::WM_CLOSE, [IntPtr]::Zero, [IntPtr]::Zero)
    $script:AllWins = @($script:AllWins | Where-Object { $_.Id -ne $w.Id })
    Update-List $Search.Text
}

$Search.Add_TextChanged({ Update-List $Search.Text })
$List.Add_DoubleClick({ Focus-Selected })
$List.Add_MouseClick({ Focus-Selected })
$Form.Add_KeyDown({
    param($s, $e)
    if ($e.KeyCode -eq 'Escape') { $Form.Close() }
    elseif ($e.KeyCode -eq 'Enter') { $e.SuppressKeyPress = $true; Focus-Selected }
    elseif ($e.KeyCode -eq 'Delete' -and -not $Search.Focused) { Close-Selected }
    elseif ($e.KeyCode -eq 'Down' -and $Search.Focused -and $List.Items.Count -gt 0) {
        $e.SuppressKeyPress = $true
        $List.SelectedIndex = [math]::Min($List.Items.Count - 1, $List.SelectedIndex + 1)
    }
    elseif ($e.KeyCode -eq 'Up' -and $Search.Focused -and $List.Items.Count -gt 0) {
        $e.SuppressKeyPress = $true
        $List.SelectedIndex = [math]::Max(0, $List.SelectedIndex - 1)
    }
})

Update-List ''
$Form.Add_Shown({ $Search.Focus() })
[void]$Form.ShowDialog()
