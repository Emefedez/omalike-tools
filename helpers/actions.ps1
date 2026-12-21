<#
.SYNOPSIS
    Desktop action helpers for Windows LTSC + GlazeWM (ported from fedora/actions).
.EXAMPLE
    .\actions.ps1 power
    .\actions.ps1 capture
    .\actions.ps1 window
    .\actions.ps1 agents
    .\actions.ps1 reminder
    .\actions.ps1 controls
#>
[CmdletBinding()]
param(
    [Parameter(Position = 0)]
    [string]$Action = 'controls',

    [Parameter(ValueFromRemainingArguments = $true)]
    [string[]]$ExtraArgs
)

$ErrorActionPreference = 'Stop'
$ScriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$StateDir = Join-Path $env:USERPROFILE '.local\state\omarchy-setup'
$RemindersFile = Join-Path $StateDir 'reminders.json'
if (-not (Test-Path $StateDir)) {
    New-Item -ItemType Directory -Force -Path $StateDir | Out-Null
}

function Select-Choice {
    param(
        [string]$Prompt,
        [string[]]$Options
    )
    if (Get-Command Out-GridView -ErrorAction SilentlyContinue) {
        return ($Options | Out-GridView -Title $Prompt -OutputMode Single)
    }
    for ($i = 0; $i -lt $Options.Count; $i++) {
        Write-Host ("[{0}] {1}" -f $i, $Options[$i])
    }
    $idx = Read-Host $Prompt
    if ($idx -match '^\d+$' -and [int]$idx -lt $Options.Count) {
        return $Options[[int]$idx]
    }
    return $null
}

function Save-ScreenshotClipboard {
    param([switch]$ActiveWindow)
    Add-Type -AssemblyName System.Windows.Forms, System.Drawing
    if ($ActiveWindow) {
        [System.Windows.Forms.SendKeys]::SendWait('%{PRTSC}')
        return
    }
    $bounds = [System.Windows.Forms.SystemInformation]::VirtualScreen
    $bmp = New-Object System.Drawing.Bitmap($bounds.Width, $bounds.Height)
    $gfx = [System.Drawing.Graphics]::FromImage($bmp)
    $gfx.CopyFromScreen($bounds.Location, [System.Drawing.Point]::Empty, $bounds.Size)
    [System.Windows.Forms.Clipboard]::SetImage($bmp)
    $gfx.Dispose()
    $bmp.Dispose()
}

switch ($Action.ToLowerInvariant()) {
    'controls' {
        $choice = Select-Choice -Prompt 'Desktop controls' -Options @('capture', 'focus-lock', 'reminder', 'night-light', 'brightness +5', 'brightness -5', 'power')
        if ($choice -eq 'brightness +5') { & $PSCommandPath brightness +5 }
        elseif ($choice -eq 'brightness -5') { & $PSCommandPath brightness -5 }
        elseif ($choice) { & $PSCommandPath $choice }
    }
    'focus-lock' {
        & (Join-Path $ScriptDir 'focus-lock.ps1') prompt
    }
    'capture' {
        $choice = Select-Choice -Prompt 'Capture' -Options @('Region (Snipping Tool)', 'Active Window', 'All Displays')
        switch ($choice) {
            'Region (Snipping Tool)' { Start-Process 'ms-screenclip:' }
            'Active Window'          { Save-ScreenshotClipboard -ActiveWindow }
            'All Displays'           { Save-ScreenshotClipboard }
        }
    }
    'window' {
        Save-ScreenshotClipboard -ActiveWindow
    }
    'display' {
        Save-ScreenshotClipboard
    }
    'ocr' {
        Write-Host 'For region OCR on Windows, use PowerToys Text Extractor (Win+Shift+T). Install with: wpkg install Microsoft.PowerToys' -ForegroundColor Cyan
    }
    'clipboard' {
        Start-Process 'ms-settings:clipboard'
    }
    'night-light' {
        Start-Process 'ms-settings:nightlight'
    }
    'power' {
        $choice = Select-Choice -Prompt 'Power' -Options @('Lock', 'Suspend', 'Restart', 'Power off')
        switch ($choice) {
            'Lock'      { & rundll32.exe user32.dll,LockWorkStation }
            'Suspend'   { Add-Type -AssemblyName System.Windows.Forms; [System.Windows.Forms.Application]::SetSuspendState('Suspend', $false, $false) | Out-Null }
            'Restart'   { Restart-Computer -Force }
            'Power off' { Stop-Computer -Force }
        }
    }
    'agents' {
        $count = @(Get-Process -ErrorAction SilentlyContinue | Where-Object {
            $_.ProcessName -match '^(claude|codex|opencode|copilot)$'
        }).Count
        Write-Output "Agents $count"
    }
    'brightness' {
        $delta = 5
        if ($ExtraArgs -and $ExtraArgs[0] -match '^([+-]?\d+)') { $delta = [int]$matches[1] }
        try {
            $cur = (Get-CimInstance -Namespace root/WMI -ClassName WmiMonitorBrightness -ErrorAction Stop).CurrentBrightness
            $next = [math]::Min(100, [math]::Max(0, $cur + $delta))
            $methods = Get-CimInstance -Namespace root/WMI -ClassName WmiMonitorBrightnessMethods -ErrorAction Stop
            Invoke-CimMethod -InputObject $methods -MethodName WmiSetBrightness -Arguments @{ Timeout = 1; Brightness = [byte]$next } | Out-Null
        } catch {
            Write-Warning 'Display brightness WMI interface unavailable (external monitor or VM). Open Settings -> Display.'
        }
    }
    'reminder' {
        $mins = Read-Host 'Minutes'
        if ($mins -notmatch '^[1-9]\d{0,4}$') { Write-Warning 'Enter a positive number of minutes.'; exit 1 }
        $msg = Read-Host 'Reminder'
        if (-not $msg) { $msg = 'Reminder' }
        $due = [DateTime]::Now.AddMinutes([int]$mins)
        $list = @()
        if (Test-Path $RemindersFile) {
            $parsed = Get-Content -Raw $RemindersFile | ConvertFrom-Json
            if ($parsed) { $list = @($parsed) }
        }
        $list += [pscustomobject]@{ due = $due.ToString('o'); message = $msg }
        $list | ConvertTo-Json -Depth 3 | Set-Content -Path $RemindersFile -Encoding UTF8
        $escapedMsg = $msg -replace "'", "''"
        $secs = [int]$mins * 60
        $cmd = "Start-Sleep -Seconds $secs; Add-Type -AssemblyName PresentationFramework; [System.Windows.MessageBox]::Show('$escapedMsg', 'Reminder') | Out-Null"
        Start-Process powershell.exe -WindowStyle Hidden -ArgumentList @('-NoProfile', '-Command', $cmd) | Out-Null
        Write-Host "Reminder scheduled for $($due.ToShortTimeString())." -ForegroundColor Green
    }
    'reminders' {
        if (-not (Test-Path $RemindersFile)) { Write-Host 'No scheduled reminders.'; exit 0 }
        Get-Content -Raw $RemindersFile | ConvertFrom-Json | Format-Table -AutoSize
    }
    'clear-reminders' {
        if (Test-Path $RemindersFile) { Remove-Item -Force -Path $RemindersFile }
        Write-Host 'Cleared saved reminders list.' -ForegroundColor Green
    }
    'force-close' {
        Add-Type -TypeDefinition @"
using System;
using System.Runtime.InteropServices;
public static class WinFg {
    [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr hWnd, out uint pid);
}
"@
        $hwnd = [WinFg]::GetForegroundWindow()
        if ($hwnd -eq [IntPtr]::Zero) { exit 0 }
        [uint32]$procId = 0
        [void][WinFg]::GetWindowThreadProcessId($hwnd, [ref]$procId)
        if ($procId -le 4) { exit 0 }
        $proc = Get-Process -Id $procId -ErrorAction SilentlyContinue
        if (-not $proc) { exit 0 }
        $protected = @('explorer','dwm','csrss','winlogon','wininit','services','lsass','smss','glazewm','glazewm-watcher','omarchy-shell','AltSnap','TPFanControl','control','expose','focus-lock')
        if ($protected -contains $proc.ProcessName) { exit 0 }
        Stop-Process -Id $procId -Force -ErrorAction SilentlyContinue
    }
    default {
        Write-Warning "Unknown action: $Action"
        exit 2
    }
}
