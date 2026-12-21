<#
.SYNOPSIS
    Lightweight ThinkPad T480s hardware panel (replaces bloated Commercial Vantage).
.DESCRIPTION
    Shows battery & power scheme, launches ThrottleStop / TPFanControl if installed
    (or offers to install ThrottleStop via wpkg), and lets you stop/disable
    Commercial Vantage background services once battery charge thresholds are saved
    in the ThinkPad EC.
#>
[CmdletBinding()]
param()

$ErrorActionPreference = 'Stop'
$ScriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
Add-Type -AssemblyName System.Windows.Forms, System.Drawing
[System.Windows.Forms.Application]::EnableVisualStyles()

$BgColor     = [System.Drawing.Color]::FromArgb(26, 27, 38)
$CardColor   = [System.Drawing.Color]::FromArgb(36, 40, 59)
$FgColor     = [System.Drawing.Color]::FromArgb(192, 202, 245)
$MutedColor  = [System.Drawing.Color]::FromArgb(86, 95, 137)
$AccentColor = [System.Drawing.Color]::FromArgb(122, 162, 247)

$Form = New-Object System.Windows.Forms.Form
$Form.Text = 'ThinkPad T480s Control'
$Form.Size = New-Object System.Drawing.Size(380, 380)
$Form.StartPosition = 'CenterScreen'
$Form.BackColor = $BgColor
$Form.ForeColor = $FgColor
$Form.FormBorderStyle = 'FixedToolWindow'
$Form.TopMost = $true

$batInfo = Get-CimInstance -ClassName Win32_Battery -ErrorAction SilentlyContinue | Select-Object -First 1
$batText = if ($batInfo) {
    $state = if ($batInfo.BatteryStatus -in 6, 7, 8, 9) { 'Charging' } elseif ($batInfo.BatteryStatus -eq 2) { 'AC' } else { 'Discharging' }
    "Battery: $($batInfo.EstimatedChargeRemaining)% ($state)"
} else { 'Battery: AC / Unknown' }

$vantageSvc = Get-Service -Name 'LenovoVantageService', 'ImControllerService' -ErrorAction SilentlyContinue
$vantageState = if ($vantageSvc) {
    ($vantageSvc | ForEach-Object { "$($_.Name): $($_.Status)" }) -join ' | '
} else { 'Commercial Vantage services: not installed' }

$Lbl = New-Object System.Windows.Forms.Label
$Lbl.Text = "$batText`r`n$vantageState"
$Lbl.Font = New-Object System.Drawing.Font('Consolas', 8.5)
$Lbl.ForeColor = $AccentColor
$Lbl.Location = New-Object System.Drawing.Point(16, 14)
$Lbl.Size = New-Object System.Drawing.Size(340, 44)
$Form.Controls.Add($Lbl)

$Note = New-Object System.Windows.Forms.Label
$Note.Text = 'Battery charge thresholds persist in the T480s EC even with Vantage disabled.'
$Note.Font = New-Object System.Drawing.Font('Segoe UI', 8)
$Note.ForeColor = $MutedColor
$Note.Location = New-Object System.Drawing.Point(16, 56)
$Note.Size = New-Object System.Drawing.Size(340, 28)
$Form.Controls.Add($Note)

function Add-Btn {
    param([string]$Text, [int]$Y, [scriptblock]$OnClick)
    $b = New-Object System.Windows.Forms.Button
    $b.Text = $Text
    $b.Location = New-Object System.Drawing.Point(16, $Y)
    $b.Size = New-Object System.Drawing.Size(332, 30)
    $b.BackColor = $CardColor
    $b.ForeColor = $FgColor
    $b.FlatStyle = 'Flat'
    $b.Add_Click($OnClick)
    $Form.Controls.Add($b)
}

Add-Btn 'Open TPFanControl (fan curve & EC temps)' 92 {
    $candidates = @(
        'D:\Apps\TPFanCtrl2\TPFanControl.exe',
        (Join-Path $env:USERPROFILE '.local\bin\TPFanControl.exe'),
        'C:\Program Files (x86)\TPFanControl\TPFanControl.exe',
        'C:\Program Files\TPFanCtrl2\TPFanControl.exe',
        'C:\Tools\TPFanCtrl2\TPFanControl.exe'
    )
    $exe = $candidates | Where-Object { Test-Path $_ } | Select-Object -First 1
    if ($exe) {
        Start-Process -FilePath $exe -Verb RunAs
    } else {
        [System.Windows.Forms.MessageBox]::Show(
            "TPFanControl not found.`r`nDownload the lightweight TPFanCtrl2 release from:`r`nhttps://github.com/Shuzhengz/TPFanCtrl2/releases",
            'TPFanControl'
        ) | Out-Null
    }
}

Add-Btn 'Open / Install ThrottleStop (equiv. to throttled)' 128 {
    $cmd = Get-Command ThrottleStop -ErrorAction SilentlyContinue
    if ($cmd) {
        Start-Process -FilePath $cmd.Source -Verb RunAs
    } else {
        $wpkg = Join-Path $env:USERPROFILE '.local\bin\wpkg.ps1'
        if (Test-Path $wpkg) {
            Start-Process powershell.exe -ArgumentList @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', "`"$wpkg`"", 'install', 'throttlestop')
        }
    }
}

Add-Btn 'Power profile: Power Saver' 168 { & powercfg /setactive SCHEME_MAX }
Add-Btn 'Power profile: Balanced'    202 { & powercfg /setactive SCHEME_BALANCED }
Add-Btn 'Power profile: Performance' 236 { & powercfg /setactive SCHEME_MIN }

Add-Btn 'Disable Vantage background services (Admin)' 274 {
    $cmd = "foreach (`$n in 'LenovoVantageService','ImControllerService') { if (Get-Service -Name `$n -ErrorAction SilentlyContinue) { Stop-Service -Name `$n -Force -ErrorAction SilentlyContinue; Set-Service -Name `$n -StartupType Manual -ErrorAction SilentlyContinue } }"
    Start-Process powershell.exe -Verb RunAs -ArgumentList @('-NoProfile', '-Command', $cmd)
}

Add-Btn 'Restore Vantage services to Automatic (Admin)' 308 {
    $cmd = "foreach (`$n in 'LenovoVantageService','ImControllerService') { if (Get-Service -Name `$n -ErrorAction SilentlyContinue) { Set-Service -Name `$n -StartupType Automatic -ErrorAction SilentlyContinue; Start-Service -Name `$n -ErrorAction SilentlyContinue } }"
    Start-Process powershell.exe -Verb RunAs -ArgumentList @('-NoProfile', '-Command', $cmd)
}

[void]$Form.ShowDialog()
