<#
.SYNOPSIS
    Display & brightness manager (ported from m1-max.monitor).
.DESCRIPTION
    Tokyo Night panel with laptop WMI brightness slider, Night Light toggle
    shortcut, and Windows Display Settings launcher.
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

$Form = New-Object System.Windows.Forms.Form
$Form.Text = 'Display & Brightness'
$Form.Size = New-Object System.Drawing.Size(340, 220)
$Form.StartPosition = 'CenterScreen'
$Form.BackColor = $BgColor
$Form.ForeColor = $FgColor
$Form.FormBorderStyle = 'FixedToolWindow'
$Form.TopMost = $true

$Lbl = New-Object System.Windows.Forms.Label
$Lbl.Text = 'Brightness'
$Lbl.Font = New-Object System.Drawing.Font('Consolas', 10)
$Lbl.ForeColor = $AccentColor
$Lbl.Location = New-Object System.Drawing.Point(16, 14)
$Lbl.AutoSize = $true
$Form.Controls.Add($Lbl)

$Slider = New-Object System.Windows.Forms.TrackBar
$Slider.Minimum = 5
$Slider.Maximum = 100
$Slider.TickFrequency = 10
$Slider.Location = New-Object System.Drawing.Point(12, 38)
$Slider.Size = New-Object System.Drawing.Size(300, 40)
$Slider.BackColor = $BgColor
try {
    $cur = (Get-CimInstance -Namespace root/WMI -ClassName WmiMonitorBrightness -ErrorAction Stop).CurrentBrightness
    $Slider.Value = [math]::Min(100, [math]::Max(5, [int]$cur))
    $Lbl.Text = "Brightness: $($Slider.Value)%"
    $Slider.Add_Scroll({
        $v = $Slider.Value
        $Lbl.Text = "Brightness: $v%"
        try {
            $m = Get-CimInstance -Namespace root/WMI -ClassName WmiMonitorBrightnessMethods -ErrorAction Stop
            Invoke-CimMethod -InputObject $m -MethodName WmiSetBrightness -Arguments @{ Timeout = 1; Brightness = [byte]$v } | Out-Null
        } catch {}
    })
} catch {
    $Slider.Enabled = $false
    $Lbl.Text = 'Brightness: external display (use Display Settings)'
}
$Form.Controls.Add($Slider)

$NightBtn = New-Object System.Windows.Forms.Button
$NightBtn.Text = 'Night Light settings'
$NightBtn.Location = New-Object System.Drawing.Point(16, 94)
$NightBtn.Size = New-Object System.Drawing.Size(292, 30)
$NightBtn.BackColor = $CardColor
$NightBtn.ForeColor = $FgColor
$NightBtn.FlatStyle = 'Flat'
$NightBtn.Add_Click({ Start-Process 'ms-settings:nightlight'; $Form.Close() })
$Form.Controls.Add($NightBtn)

$DispBtn = New-Object System.Windows.Forms.Button
$DispBtn.Text = 'Display layout & scale settings'
$DispBtn.Location = New-Object System.Drawing.Point(16, 132)
$DispBtn.Size = New-Object System.Drawing.Size(292, 30)
$DispBtn.BackColor = $CardColor
$DispBtn.ForeColor = $FgColor
$DispBtn.FlatStyle = 'Flat'
$DispBtn.Add_Click({ Start-Process 'ms-settings:display'; $Form.Close() })
$Form.Controls.Add($DispBtn)

[void]$Form.ShowDialog()
