<#
.SYNOPSIS
    Power, battery & profile panel (ported from m1-max.power).
.DESCRIPTION
    Displays battery percentage, charging status, active Windows power scheme,
    and buttons to switch power plans or Lock / Suspend / Restart / Shutdown.
#>
[CmdletBinding()]
param()

$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Windows.Forms, System.Drawing
[System.Windows.Forms.Application]::EnableVisualStyles()

$BgColor     = [System.Drawing.Color]::FromArgb(26, 27, 38)
$CardColor   = [System.Drawing.Color]::FromArgb(36, 40, 59)
$FgColor     = [System.Drawing.Color]::FromArgb(192, 202, 245)
$AccentColor = [System.Drawing.Color]::FromArgb(122, 162, 247)
$CritColor   = [System.Drawing.Color]::FromArgb(247, 118, 142)

$Form = New-Object System.Windows.Forms.Form
$Form.Text = 'Power & Profile'
$Form.Size = New-Object System.Drawing.Size(340, 310)
$Form.StartPosition = 'CenterScreen'
$Form.BackColor = $BgColor
$Form.ForeColor = $FgColor
$Form.FormBorderStyle = 'FixedToolWindow'
$Form.TopMost = $true

$batInfo = Get-CimInstance -ClassName Win32_Battery -ErrorAction SilentlyContinue | Select-Object -First 1
$batText = if ($batInfo) {
    $state = if ($batInfo.BatteryStatus -in 6, 7, 8, 9) { 'Charging' } elseif ($batInfo.BatteryStatus -eq 2) { 'AC' } else { 'Discharging' }
    "Battery: $($batInfo.EstimatedChargeRemaining)% ($state)"
} else {
    'Battery: AC / Desktop'
}

$activeScheme = (& powercfg /getactivescheme 2>$null | Out-String).Trim()
$schemeName = if ($activeScheme -match '\(([^)]+)\)\s*$') { $matches[1] } else { 'Unknown' }

$Lbl = New-Object System.Windows.Forms.Label
$Lbl.Text = "$batText`r`nProfile: $schemeName"
$Lbl.Font = New-Object System.Drawing.Font('Consolas', 10)
$Lbl.ForeColor = $AccentColor
$Lbl.Location = New-Object System.Drawing.Point(16, 14)
$Lbl.Size = New-Object System.Drawing.Size(300, 42)
$Form.Controls.Add($Lbl)

function Add-Btn {
    param([string]$Text, [int]$Y, [scriptblock]$OnClick, [System.Drawing.Color]$Color = $FgColor)
    $b = New-Object System.Windows.Forms.Button
    $b.Text = $Text
    $b.Location = New-Object System.Drawing.Point(16, $Y)
    $b.Size = New-Object System.Drawing.Size(292, 28)
    $b.BackColor = $CardColor
    $b.ForeColor = $Color
    $b.FlatStyle = 'Flat'
    $b.Add_Click($OnClick)
    $Form.Controls.Add($b)
}

Add-Btn 'Power Saver'      66  { & powercfg /setactive SCHEME_MAX; $Form.Close() }
Add-Btn 'Balanced'         98  { & powercfg /setactive SCHEME_BALANCED; $Form.Close() }
Add-Btn 'High Performance' 130 { & powercfg /setactive SCHEME_MIN; $Form.Close() }
Add-Btn 'Lock'             170 { $Form.Close(); & rundll32.exe user32.dll,LockWorkStation }
Add-Btn 'Suspend'          202 { $Form.Close(); [System.Windows.Forms.Application]::SetSuspendState('Suspend', $false, $false) | Out-Null }
Add-Btn 'Restart'          234 { $Form.Close(); Restart-Computer -Force } $CritColor

[void]$Form.ShowDialog()
