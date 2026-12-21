<#
.SYNOPSIS
    Focus Lock for Windows + GlazeWM (ported from fedora/focus-lock & focus-lock.lua).
.DESCRIPTION
    Keeps you focused on a single chosen window for a timer (default 25 min):
      - minimizes unrelated top-level windows and remembers them to restore later;
      - enables GlazeWM's restricted `focus-lock` binding mode (when GlazeWM is running);
      - re-focuses the locked window if focus drifts away;
      - writes state to ~/.local/state/omarchy-focus-lock/state.json.
.EXAMPLE
    .\focus-lock.ps1 prompt
    .\focus-lock.ps1 start -Seconds 1500 -TargetPid 1234
    .\focus-lock.ps1 status
    .\focus-lock.ps1 stop
#>
[CmdletBinding()]
param(
    [Parameter(Position = 0)]
    [ValidateSet('prompt', 'start', 'stop', 'status')]
    [string]$Action = 'prompt',

    [int]$Seconds = 1500,
    [int]$TargetPid = 0
)

$ErrorActionPreference = 'Stop'

$StateDir = Join-Path $env:USERPROFILE '.local\state\omarchy-focus-lock'
$StateFile = Join-Path $StateDir 'state.json'
$StopFlag = Join-Path $StateDir 'stop.flag'
if (-not (Test-Path $StateDir)) {
    New-Item -ItemType Directory -Force -Path $StateDir | Out-Null
}

Add-Type -TypeDefinition @"
using System;
using System.Runtime.InteropServices;
public static class FocusLockWin32 {
    [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr hWnd, int nCmdShow);
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr hWnd);
    [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")] public static extern bool IsIconic(IntPtr hWnd);
    public const int SW_MINIMIZE = 6;
    public const int SW_RESTORE  = 9;
}
"@ -ErrorAction SilentlyContinue | Out-Null

function Get-VisibleWindows {
    Get-Process | Where-Object {
        $_.MainWindowHandle -ne [IntPtr]::Zero -and
        $_.MainWindowTitle -and
        $_.ProcessName -notin @('zebar', 'topbar', 'omarchy-shell', 'control', 'expose', 'focus-lock', 'glazewm', 'ApplicationFrameHost', 'TextInputHost')
    } | Sort-Object MainWindowTitle
}

function Set-GlazeMode {
    param([string]$Mode, [bool]$Enable)
    if (-not (Get-Command glazewm -ErrorAction SilentlyContinue)) { return }
    try {
        if ($Enable) {
            & glazewm command wm-enable-binding-mode --name $Mode 2>$null | Out-Null
        } else {
            & glazewm command wm-disable-binding-mode --name $Mode 2>$null | Out-Null
        }
    } catch {}
}

function Get-LockState {
    if (-not (Test-Path $StateFile)) { return $null }
    try {
        $s = Get-Content -Raw -Path $StateFile | ConvertFrom-Json
        $now = [DateTimeOffset]::UtcNow.ToUnixTimeSeconds()
        if ($s.active -and $s.end_epoch -gt $now) { return $s }
        return $null
    } catch {
        return $null
    }
}

function Clear-LockState {
    if (Test-Path $StateFile) { Remove-Item -Force -Path $StateFile -ErrorAction SilentlyContinue }
    if (Test-Path $StopFlag) { Remove-Item -Force -Path $StopFlag -ErrorAction SilentlyContinue }
    Set-GlazeMode -Mode 'focus-lock' -Enable $false
}

function Restore-ParkedWindows {
    param([int64[]]$Handles)
    foreach ($h in $Handles) {
        try {
            $ptr = [IntPtr]::new($h)
            if ($ptr -ne [IntPtr]::Zero) {
                [void][FocusLockWin32]::ShowWindow($ptr, [FocusLockWin32]::SW_RESTORE)
            }
        } catch {}
    }
}

switch ($Action) {
    'status' {
        $s = Get-LockState
        if ($s) {
            $left = [math]::Max(0, [int]($s.end_epoch - [DateTimeOffset]::UtcNow.ToUnixTimeSeconds()))
            $mins = [math]::Floor($left / 60)
            Write-Output "Focused ${mins}m"
            exit 0
        }
        Write-Output 'Focus'
        exit 0
    }
    'stop' {
        Set-Content -Path $StopFlag -Value '1' -Encoding ASCII
        $s = Get-LockState
        if ($s -and $s.parked_handles) {
            Restore-ParkedWindows -Handles $s.parked_handles
        }
        Clear-LockState
        Write-Host 'Focus Lock ended and windows restored.' -ForegroundColor Green
        exit 0
    }
    'prompt' {
        $wins = @(Get-VisibleWindows)
        if ($wins.Count -eq 0) {
            Write-Warning 'No visible windows found to lock.'
            exit 1
        }
        $selected = $null
        if (Get-Command Out-GridView -ErrorAction SilentlyContinue) {
            $rows = $wins | ForEach-Object {
                [pscustomobject]@{
                    PID     = $_.Id
                    Process = $_.ProcessName
                    Title   = $_.MainWindowTitle
                }
            }
            $pick = $rows | Out-GridView -Title "Focus Lock (${Seconds}s) - pick one window" -OutputMode Single
            if ($pick) { $selected = $wins | Where-Object { $_.Id -eq $pick.PID } | Select-Object -First 1 }
        } else {
            for ($i = 0; $i -lt $wins.Count; $i++) {
                Write-Host ("[{0}] {1} - {2}" -f $i, $wins[$i].ProcessName, $wins[$i].MainWindowTitle)
            }
            $idx = Read-Host "Pick window index for Focus Lock ($([int]($Seconds / 60)) min)"
            if ($idx -match '^\d+$' -and [int]$idx -lt $wins.Count) {
                $selected = $wins[[int]$idx]
            }
        }
        if (-not $selected) { exit 0 }
        & $PSCommandPath start -TargetPid $selected.Id -Seconds $Seconds
        exit $LASTEXITCODE
    }
    'start' {
        if ($TargetPid -le 0) { throw 'start requires -TargetPid <pid> (or use prompt)' }
        $target = Get-Process -Id $TargetPid -ErrorAction Stop
        $targetHwnd = $target.MainWindowHandle
        if ($targetHwnd -eq [IntPtr]::Zero) { throw "Process $TargetPid has no visible main window." }

        if (Test-Path $StopFlag) { Remove-Item -Force -Path $StopFlag -ErrorAction SilentlyContinue }

        $parked = New-Object System.Collections.Generic.List[int64]
        foreach ($w in Get-VisibleWindows) {
            if ($w.Id -ne $TargetPid -and -not [FocusLockWin32]::IsIconic($w.MainWindowHandle)) {
                $parked.Add([int64]$w.MainWindowHandle)
                [void][FocusLockWin32]::ShowWindow($w.MainWindowHandle, [FocusLockWin32]::SW_MINIMIZE)
            }
        }

        $now = [DateTimeOffset]::UtcNow.ToUnixTimeSeconds()
        $endEpoch = $now + $Seconds
        $state = [pscustomobject]@{
            active         = $true
            pid            = $TargetPid
            process        = $target.ProcessName
            title          = $target.MainWindowTitle
            start_epoch    = $now
            end_epoch      = $endEpoch
            parked_handles = $parked.ToArray()
        }
        $state | ConvertTo-Json -Depth 4 | Set-Content -Path $StateFile -Encoding UTF8

        Set-GlazeMode -Mode 'focus-lock' -Enable $true
        [void][FocusLockWin32]::ShowWindow($targetHwnd, [FocusLockWin32]::SW_RESTORE)
        [void][FocusLockWin32]::SetForegroundWindow($targetHwnd)
        Write-Host ("Focus Lock active on '{0}' for {1} min. Press Alt+Ctrl+Esc (or run focus-lock.ps1 stop) to exit early." -f $target.MainWindowTitle, [int]($Seconds / 60)) -ForegroundColor Cyan

        try {
            while ([DateTimeOffset]::UtcNow.ToUnixTimeSeconds() -lt $endEpoch) {
                if (Test-Path $StopFlag) { break }
                $proc = Get-Process -Id $TargetPid -ErrorAction SilentlyContinue
                if (-not $proc) {
                    Write-Host 'Locked process exited; ending Focus Lock.' -ForegroundColor Yellow
                    break
                }
                $fg = [FocusLockWin32]::GetForegroundWindow()
                if ($fg -ne $proc.MainWindowHandle -and $proc.MainWindowHandle -ne [IntPtr]::Zero) {
                    [void][FocusLockWin32]::SetForegroundWindow($proc.MainWindowHandle)
                }
                Start-Sleep -Milliseconds 1000
            }
        } finally {
            Restore-ParkedWindows -Handles $parked.ToArray()
            Clear-LockState
            Write-Host 'Focus Lock complete. Windows restored.' -ForegroundColor Green
        }
    }
}
