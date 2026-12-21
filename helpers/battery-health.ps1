<#
.SYNOPSIS
    Battery health, live wattage, ThinkPad T480s fan status & DND flyout.
.DESCRIPTION
    Displays a dark Tokyo Night DPI-aware WinForms flyout with:
      - Battery charge %, state, remaining time, live charge/discharge wattage
      - Full/Design capacity & Battery Health % (with graceful fallback)
      - ThinkPad T480s TPFanCtrl2 config mode/level, process & TVicPort64 driver status
      - Quick buttons: Open TPFanCtrl2, Power Plan (Saver / Balanced / High Perf)
      - Do Not Disturb (Toasts) one-click toggle
    Closes on Esc or outside click (blur) so idle RAM usage is 0 MB.
    Pass -Json to emit a single compact JSON line for status-bar pills.
#>
[CmdletBinding()]
param(
    [switch]$Json
)

$ErrorActionPreference = 'SilentlyContinue'

$TpFanIniPath = 'D:\Apps\TPFanCtrl2\TPFanControl.ini'
$TpFanExeCandidates = @(
    'D:\Apps\TPFanCtrl2\TPFanControl.exe',
    (Join-Path $env:USERPROFILE '.local\bin\TPFanControl.exe'),
    'C:\Program Files (x86)\TPFanControl\TPFanControl.exe',
    'C:\Program Files\TPFanCtrl2\TPFanControl.exe',
    'C:\Tools\TPFanCtrl2\TPFanControl.exe'
)
$NotifRegPath = 'HKCU:\SOFTWARE\Microsoft\Windows\CurrentVersion\Notifications\Settings'
$NotifRegName = 'NOC_GLOBAL_SETTING_TOASTS_ENABLED'

function Get-DndState {
    try {
        $prop = Get-ItemProperty -Path $NotifRegPath -Name $NotifRegName -ErrorAction Stop
        $val = [int]$prop.$NotifRegName
        return ($val -eq 0)
    } catch {
        return $false
    }
}

function Set-DndState {
    param([bool]$Enabled)
    try {
        if (-not (Test-Path $NotifRegPath)) {
            New-Item -Path $NotifRegPath -Force | Out-Null
        }
        $regVal = if ($Enabled) { 0 } else { 1 }
        New-ItemProperty -Path $NotifRegPath -Name $NotifRegName -PropertyType DWord -Value $regVal -Force | Out-Null
        return $true
    } catch {
        return $false
    }
}

function Get-ActivePowerPlan {
    $raw = (& powercfg /getactivescheme 2>$null | Out-String).Trim()
    $guid = $null
    $name = 'Unknown'
    if ($raw -match '([0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12})') {
        $guid = $matches[1].ToLowerInvariant()
    }
    if ($raw -match '\(([^)]+)\)\s*$') {
        $name = $matches[1]
    }
    return [ordered]@{
        guid = $guid
        name = $name
    }
}

function Get-TVicPortStatus {
    $out = (& sc.exe query TVicPort64 2>$null | Out-String)
    if ($out -match 'STATE\s*:\s*\d+\s+(\w+)') {
        $st = $matches[1].ToUpperInvariant()
        return [ordered]@{
            installed = $true
            active    = ($st -eq 'RUNNING')
            state     = $st
        }
    }
    return [ordered]@{
        installed = $false
        active    = $false
        state     = 'NOT_FOUND'
    }
}

function Get-TpFanInfo {
    $modeMap = @{
        0 = 'Read-Only'
        1 = 'Active'
        2 = 'Smart'
        3 = 'Manual'
    }

    $iniExists = Test-Path $TpFanIniPath
    $activeCode = $null
    $modeName = 'Unknown'
    $manFanSpeed = $null
    $manModeExit = $null

    if ($iniExists) {
        try {
            $lines = Get-Content -Path $TpFanIniPath -ErrorAction Stop
            foreach ($line in $lines) {
                $clean = ($line -replace '\s*//.*$', '').Trim()
                if (-not $clean -or $clean.StartsWith(';')) { continue }
                if ($clean -match '^Active\s*=\s*(\d+)') {
                    $activeCode = [int]$matches[1]
                    if ($modeMap.ContainsKey($activeCode)) {
                        $modeName = $modeMap[$activeCode]
                    }
                } elseif ($clean -match '^ManFanSpeed\s*=\s*(\d+)') {
                    $manFanSpeed = [int]$matches[1]
                } elseif ($clean -match '^ManModeExit\s*=\s*(\d+)') {
                    $manModeExit = [int]$matches[1]
                }
            }
        } catch {
            # keep defaults
        }
    }

    $proc = Get-Process -Name 'TPFanControl' -ErrorAction SilentlyContinue | Select-Object -First 1
    $tvic = Get-TVicPortStatus

    return [ordered]@{
        ini_found     = [bool]$iniExists
        mode_code     = $activeCode
        mode          = $modeName
        manual_level  = $manFanSpeed
        man_mode_exit = $manModeExit
        running       = [bool]($null -ne $proc)
        tvicport64    = $tvic.state
        tvic_active   = [bool]$tvic.active
    }
}

function Get-BatterySnapshot {
    $win32 = Get-CimInstance -ClassName Win32_Battery -ErrorAction SilentlyContinue | Select-Object -First 1
    $status = Get-CimInstance -Namespace root\wmi -ClassName BatteryStatus -ErrorAction SilentlyContinue | Select-Object -First 1
    $fullCapObj = Get-CimInstance -Namespace root\wmi -ClassName BatteryFullChargedCapacity -ErrorAction SilentlyContinue | Select-Object -First 1
    $staticObj = Get-CimInstance -Namespace root\wmi -ClassName BatteryStaticData -ErrorAction SilentlyContinue | Select-Object -First 1

    $present = [bool]($null -ne $win32 -or $null -ne $status)

    $pct = $null
    if ($win32 -and $null -ne $win32.EstimatedChargeRemaining) {
        $pct = [int]$win32.EstimatedChargeRemaining
    } elseif ($status -and $fullCapObj -and $fullCapObj.FullChargedCapacity -gt 0) {
        $pct = [int][math]::Round(($status.RemainingCapacity / $fullCapObj.FullChargedCapacity) * 100)
    }

    $acOnline = $false
    $charging = $false
    $discharging = $false
    $chargeRateMw = 0
    $dischargeRateMw = 0
    $remainingMw = $null
    $voltageMv = $null

    if ($status) {
        $acOnline = [bool]$status.PowerOnline
        $charging = [bool]$status.Charging
        $discharging = [bool]$status.Discharging
        $chargeRateMw = [int]$status.ChargeRate
        $dischargeRateMw = [int]$status.DischargeRate
        $remainingMw = [int]$status.RemainingCapacity
        $voltageMv = [int]$status.Voltage
    } elseif ($win32) {
        $charging = ($win32.BatteryStatus -in 6, 7, 8, 9)
        $acOnline = ($win32.BatteryStatus -in 2, 6, 7, 8, 9)
        $discharging = (-not $acOnline)
    }

    $state = 'AC'
    if (-not $present) {
        $state = 'No Battery'
    } elseif ($charging) {
        $state = 'Charging'
    } elseif ($discharging) {
        $state = 'Discharging'
    } elseif ($acOnline -and $pct -ge 99) {
        $state = 'Full'
    } elseif ($acOnline) {
        $state = 'AC'
    }

    $watts = 0.0
    $wattsText = '0.0 W'
    if ($chargeRateMw -gt 0) {
        $watts = [math]::Round($chargeRateMw / 1000.0, 1)
        $wattsText = ('+{0:0.0} W' -f $watts)
    } elseif ($dischargeRateMw -gt 0) {
        $watts = [math]::Round(-$dischargeRateMw / 1000.0, 1)
        $wattsText = ('{0:0.0} W' -f $watts)
    }

    $fullMwh = $null
    if ($fullCapObj -and $fullCapObj.FullChargedCapacity -gt 0) {
        $fullMwh = [int]$fullCapObj.FullChargedCapacity
    } elseif ($win32 -and $win32.FullChargeCapacity -gt 0) {
        $fullMwh = [int]$win32.FullChargeCapacity
    }

    $designMwh = $null
    if ($staticObj -and $staticObj.DesignedCapacity -gt 0) {
        $designMwh = [int]$staticObj.DesignedCapacity
    } elseif ($win32 -and $win32.DesignCapacity -gt 0) {
        $designMwh = [int]$win32.DesignCapacity
    }

    $healthPct = $null
    if ($fullMwh -and $designMwh -and $designMwh -gt 0) {
        $healthPct = [math]::Round(($fullMwh / $designMwh) * 100.0, 1)
    }

    $etaMinutes = $null
    if ($discharging -and $dischargeRateMw -gt 0 -and $remainingMw -gt 0) {
        $etaMinutes = [int][math]::Round(($remainingMw / $dischargeRateMw) * 60.0)
    } elseif ($charging -and $chargeRateMw -gt 0 -and $fullMwh -and $remainingMw -ge 0 -and $fullMwh -gt $remainingMw) {
        $etaMinutes = [int][math]::Round((($fullMwh - $remainingMw) / $chargeRateMw) * 60.0)
    } elseif ($win32 -and $win32.EstimatedRunTime -and $win32.EstimatedRunTime -lt 10000) {
        $etaMinutes = [int]$win32.EstimatedRunTime
    }

    $etaText = '--'
    if ($null -ne $etaMinutes -and $etaMinutes -ge 0) {
        $hrs = [math]::Floor($etaMinutes / 60)
        $mins = $etaMinutes % 60
        if ($hrs -gt 0) {
            $etaText = ('{0}h {1:00}m' -f $hrs, $mins)
        } else {
            $etaText = ('{0}m' -f $mins)
        }
        if ($charging) { $etaText = "$etaText to full" }
    } elseif ($acOnline -and -not $charging) {
        $etaText = 'On AC'
    }

    $voltageV = $null
    if ($voltageMv -and $voltageMv -gt 0) {
        $voltageV = [math]::Round($voltageMv / 1000.0, 2)
    }

    return [ordered]@{
        present              = $present
        percent              = $pct
        state                = $state
        ac_online            = $acOnline
        charging             = $charging
        discharging          = $discharging
        watts                = $watts
        watts_text           = $wattsText
        voltage_v            = $voltageV
        remaining_mwh        = $remainingMw
        full_capacity_mwh    = $fullMwh
        design_capacity_mwh  = $designMwh
        health_pct           = $healthPct
        eta_minutes          = $etaMinutes
        eta_text             = $etaText
    }
}

function Get-Telemetry {
    return [ordered]@{
        battery    = Get-BatterySnapshot
        tpfan      = Get-TpFanInfo
        power_plan = Get-ActivePowerPlan
        dnd        = (Get-DndState)
    }
}

if ($Json) {
    $data = Get-Telemetry
    $data | ConvertTo-Json -Compress -Depth 4
    exit 0
}

# --- GUI Mode (Dark Tokyo Night DPI-aware WinForms Flyout) ---
$ErrorActionPreference = 'Stop'

try {
    Add-Type -Namespace 'Omalike' -Name 'DpiHelper' -MemberDefinition @'
[System.Runtime.InteropServices.DllImport("user32.dll")]
public static extern bool SetProcessDPIAware();
[System.Runtime.InteropServices.DllImport("user32.dll")]
public static extern int GetDpiForWindow(System.IntPtr hwnd);
'@ -ErrorAction SilentlyContinue | Out-Null
    [Omalike.DpiHelper]::SetProcessDPIAware() | Out-Null
} catch {
    # Ignore on older hosts
}

Add-Type -AssemblyName System.Windows.Forms, System.Drawing
[System.Windows.Forms.Application]::EnableVisualStyles()

# Palette (Tokyo Night)
$BgColor     = [System.Drawing.Color]::FromArgb(26, 27, 38)    # #1a1b26
$CardColor   = [System.Drawing.Color]::FromArgb(36, 40, 59)    # #24283b
$BorderColor = [System.Drawing.Color]::FromArgb(59, 66, 97)    # #3b4261
$FgColor     = [System.Drawing.Color]::FromArgb(192, 202, 245) # #c0caf5
$MutedColor  = [System.Drawing.Color]::FromArgb(120, 124, 153) # #787c99
$AccentColor = [System.Drawing.Color]::FromArgb(122, 162, 247) # #7aa2f7
$GreenColor  = [System.Drawing.Color]::FromArgb(158, 206, 106) # #9ece6a
$AmberColor  = [System.Drawing.Color]::FromArgb(224, 175, 104) # #e0af68
$RedColor    = [System.Drawing.Color]::FromArgb(247, 118, 142) # #f7768e

# DPI scale factor
$scale = 1.0
try {
    $g = [System.Drawing.Graphics]::FromHwnd([IntPtr]::Zero)
    $scale = $g.DpiX / 96.0
    $g.Dispose()
} catch {
    $scale = 1.0
}
function S([double]$px) { [int][math]::Round($px * $scale) }

function New-Font {
    param([string]$Family, [float]$Size, [string]$Style = 'Regular')
    $fs = [System.Drawing.FontStyle]::$Style
    return New-Object System.Drawing.Font($Family, $Size, $fs)
}

function New-Card {
    param([int]$X, [int]$Y, [int]$W, [int]$H)
    $p = New-Object System.Windows.Forms.Panel
    $p.Location = New-Object System.Drawing.Point((S $X), (S $Y))
    $p.Size = New-Object System.Drawing.Size((S $W), (S $H))
    $p.BackColor = $CardColor
    $p.Add_Paint({
        param($sender, $e)
        $pen = New-Object System.Drawing.Pen($BorderColor, 1)
        $rect = New-Object System.Drawing.Rectangle(0, 0, ($sender.Width - 1), ($sender.Height - 1))
        $e.Graphics.DrawRectangle($pen, $rect)
        $pen.Dispose()
    })
    return $p
}

function New-Label {
    param(
        [string]$Text,
        [int]$X, [int]$Y, [int]$W, [int]$H,
        [System.Drawing.Font]$Font,
        [System.Drawing.Color]$Color,
        [string]$Align = 'MiddleLeft'
    )
    $l = New-Object System.Windows.Forms.Label
    $l.Text = $Text
    $l.Location = New-Object System.Drawing.Point((S $X), (S $Y))
    $l.Size = New-Object System.Drawing.Size((S $W), (S $H))
    $l.Font = $Font
    $l.ForeColor = $Color
    $l.BackColor = [System.Drawing.Color]::Transparent
    $l.TextAlign = [System.Drawing.ContentAlignment]::$Align
    return $l
}

function New-FlatButton {
    param(
        [string]$Text,
        [int]$X, [int]$Y, [int]$W, [int]$H,
        [scriptblock]$OnClick,
        [System.Drawing.Color]$Bg = $CardColor,
        [System.Drawing.Color]$Fg = $FgColor
    )
    $b = New-Object System.Windows.Forms.Button
    $b.Text = $Text
    $b.Location = New-Object System.Drawing.Point((S $X), (S $Y))
    $b.Size = New-Object System.Drawing.Size((S $W), (S $H))
    $b.BackColor = $Bg
    $b.ForeColor = $Fg
    $b.FlatStyle = 'Flat'
    $b.FlatAppearance.BorderColor = $BorderColor
    $b.FlatAppearance.BorderSize = 1
    $b.FlatAppearance.MouseOverBackColor = [System.Drawing.Color]::FromArgb(48, 54, 79)
    $b.Font = New-Font 'Segoe UI' 8.5 'Bold'
    $b.Cursor = [System.Windows.Forms.Cursors]::Hand
    $b.TabStop = $false
    $b.Add_Click($OnClick)
    return $b
}

$FormW = 360
$FormH = 408

$Form = New-Object System.Windows.Forms.Form
$Form.Text = 'Battery & ThinkPad Health'
$Form.Size = New-Object System.Drawing.Size((S $FormW), (S $FormH))
$Form.FormBorderStyle = 'None'
$Form.BackColor = $BgColor
$Form.ForeColor = $FgColor
$Form.StartPosition = 'Manual'
$Form.TopMost = $true
$Form.ShowInTaskbar = $false
$Form.KeyPreview = $true

# Position near top-right of primary screen working area (like a bar flyout)
$wa = [System.Windows.Forms.Screen]::PrimaryScreen.WorkingArea
$posX = $wa.Right - $Form.Width - (S 12)
$posY = $wa.Top + (S 12)
$Form.Location = New-Object System.Drawing.Point($posX, $posY)

# Subtle outer border
$Form.Add_Paint({
    param($sender, $e)
    $pen = New-Object System.Drawing.Pen($BorderColor, 1)
    $rect = New-Object System.Drawing.Rectangle(0, 0, ($sender.Width - 1), ($sender.Height - 1))
    $e.Graphics.DrawRectangle($pen, $rect)
    $pen.Dispose()
})

# Header
$HeaderTitle = New-Label 'BATTERY & THINKPAD HEALTH' 16 12 280 22 (New-Font 'Segoe UI' 9 'Bold') $AccentColor
$Form.Controls.Add($HeaderTitle)

$CloseBtn = New-Label 'X' 326 10 22 22 (New-Font 'Consolas' 9.5 'Bold') $MutedColor 'MiddleCenter'
$CloseBtn.Cursor = [System.Windows.Forms.Cursors]::Hand
$CloseBtn.Add_Click({ $Form.Close() })
$CloseBtn.Add_MouseEnter({ $CloseBtn.ForeColor = $RedColor })
$CloseBtn.Add_MouseLeave({ $CloseBtn.ForeColor = $MutedColor })
$Form.Controls.Add($CloseBtn)

# --- Card 1: Battery & Live Wattage ---
$BatCard = New-Card 14 42 332 132
$Form.Controls.Add($BatCard)

$BatPctLbl   = New-Label '--%' 14 10 108 38 (New-Font 'Segoe UI' 22 'Bold') $FgColor 'MiddleLeft'
$BatStateLbl = New-Label 'Reading...' 122 12 110 20 (New-Font 'Segoe UI' 9.5 'Bold') $AccentColor 'MiddleLeft'
$BatEtaLbl   = New-Label '--' 122 30 130 18 (New-Font 'Segoe UI' 8.5 'Regular') $MutedColor 'MiddleLeft'
$BatWattLbl  = New-Label '0.0 W' 222 10 96 36 (New-Font 'Consolas' 12 'Bold') $AccentColor 'MiddleRight'

$BatCard.Controls.AddRange(@($BatPctLbl, $BatStateLbl, $BatEtaLbl, $BatWattLbl))

# Custom battery progress bar
$script:BarPercent = 0
$script:BarColor = $AccentColor
$BatBar = New-Object System.Windows.Forms.Panel
$BatBar.Location = New-Object System.Drawing.Point((S 14), (S 56))
$BatBar.Size = New-Object System.Drawing.Size((S 304), (S 10))
$BatBar.BackColor = $BgColor
$BatBar.Add_Paint({
    param($sender, $e)
    $w = [int][math]::Round($sender.Width * ([math]::Max(0, [math]::Min(100, $script:BarPercent)) / 100.0))
    if ($w -gt 0) {
        $brush = New-Object System.Drawing.SolidBrush($script:BarColor)
        $e.Graphics.FillRectangle($brush, 0, 0, $w, $sender.Height)
        $brush.Dispose()
    }
})
$BatCard.Controls.Add($BatBar)

$BatHealthLbl = New-Label 'Health: --' 14 74 304 20 (New-Font 'Segoe UI' 9 'Regular') $FgColor
$BatCapLbl    = New-Label 'Capacity: --' 14 96 304 20 (New-Font 'Consolas' 8.5 'Regular') $MutedColor
$BatCard.Controls.AddRange(@($BatHealthLbl, $BatCapLbl))

# --- Card 2: ThinkPad T480s Fan / Temp ---
$TpCard = New-Card 14 184 332 96
$Form.Controls.Add($TpCard)

$TpHeader = New-Label 'THINKPAD T480s FAN / EC' 14 8 200 18 (New-Font 'Segoe UI' 8 'Bold') $AccentColor
$TpStatusBadge = New-Label '--' 220 8 98 18 (New-Font 'Consolas' 8 'Bold') $MutedColor 'MiddleRight'
$TpModeLbl = New-Label 'TPFanCtrl2: --' 14 30 304 20 (New-Font 'Consolas' 8.5 'Regular') $FgColor
$TpDriverLbl = New-Label 'TVicPort64: --' 14 50 180 20 (New-Font 'Consolas' 8.5 'Regular') $MutedColor

$BtnOpenTp = New-FlatButton 'Open TPFanCtrl2' 14 68 150 22 {
    $exe = $TpFanExeCandidates | Where-Object { Test-Path $_ } | Select-Object -First 1
    if ($exe) {
        try {
            Start-Process -FilePath $exe -Verb RunAs
            $Form.Close()
        } catch {
            # User cancelled UAC
        }
    } else {
        [System.Windows.Forms.MessageBox]::Show(
            "TPFanControl.exe not found at D:\Apps\TPFanCtrl2\TPFanControl.exe",
            'TPFanCtrl2'
        ) | Out-Null
    }
} $BgColor $AccentColor

$TpCard.Controls.AddRange(@($TpHeader, $TpStatusBadge, $TpModeLbl, $TpDriverLbl, $BtnOpenTp))

# --- Card 3: Power Plan ---
$PlanCard = New-Card 14 290 332 62
$Form.Controls.Add($PlanCard)

$PlanHeader = New-Label 'POWER PLAN' 14 6 120 18 (New-Font 'Segoe UI' 8 'Bold') $AccentColor
$PlanActiveLbl = New-Label 'Active: --' 130 6 188 18 (New-Font 'Consolas' 8 'Regular') $MutedColor 'MiddleRight'
$PlanCard.Controls.AddRange(@($PlanHeader, $PlanActiveLbl))

$BtnSaver = New-FlatButton 'Saver' 14 28 96 26 {
    & powercfg /setactive SCHEME_MAX 2>$null | Out-Null
    Update-UI
} $BgColor $FgColor
$BtnBalanced = New-FlatButton 'Balanced' 118 28 96 26 {
    & powercfg /setactive SCHEME_BALANCED 2>$null | Out-Null
    Update-UI
} $BgColor $FgColor
$BtnPerf = New-FlatButton 'High Perf' 222 28 96 26 {
    & powercfg /setactive SCHEME_MIN 2>$null | Out-Null
    Update-UI
} $BgColor $FgColor

$PlanCard.Controls.AddRange(@($BtnSaver, $BtnBalanced, $BtnPerf))

# --- Card 4: Do Not Disturb Toggle ---
$DndCard = New-Card 14 360 332 36
$Form.Controls.Add($DndCard)

$DndLbl = New-Label 'Do Not Disturb (Toasts)' 14 7 200 22 (New-Font 'Segoe UI' 9 'Bold') $FgColor
$BtnDnd = New-FlatButton 'OFF' 230 6 88 24 {
    $cur = Get-DndState
    Set-DndState -Enabled (-not $cur) | Out-Null
    Update-UI
} $BgColor $FgColor
$DndCard.Controls.AddRange(@($DndLbl, $BtnDnd))

function Update-UI {
    $t = Get-Telemetry
    $b = $t.battery
    $f = $t.tpfan
    $p = $t.power_plan
    $dnd = [bool]$t.dnd

    if ($b.present -and $null -ne $b.percent) {
        $BatPctLbl.Text = "$($b.percent)%"
        $script:BarPercent = [int]$b.percent
        if ($b.charging) {
            $script:BarColor = $GreenColor
            $BatStateLbl.ForeColor = $GreenColor
            $BatWattLbl.ForeColor = $GreenColor
        } elseif ($b.percent -le 20) {
            $script:BarColor = $RedColor
            $BatStateLbl.ForeColor = $RedColor
            $BatWattLbl.ForeColor = $RedColor
        } elseif ($b.percent -le 45 -and $b.discharging) {
            $script:BarColor = $AmberColor
            $BatStateLbl.ForeColor = $AmberColor
            $BatWattLbl.ForeColor = $AmberColor
        } else {
            $script:BarColor = $AccentColor
            $BatStateLbl.ForeColor = $AccentColor
            $BatWattLbl.ForeColor = $AccentColor
        }
    } else {
        $BatPctLbl.Text = 'AC'
        $script:BarPercent = 100
        $script:BarColor = $AccentColor
    }

    $BatStateLbl.Text = $b.state
    $BatEtaLbl.Text = $b.eta_text
    $BatWattLbl.Text = $b.watts_text
    $BatBar.Invalidate()

    if ($null -ne $b.health_pct) {
        $BatHealthLbl.Text = ('Health: {0:0.0}%' -f $b.health_pct)
        $BatHealthLbl.ForeColor = if ($b.health_pct -ge 80) { $GreenColor } elseif ($b.health_pct -ge 65) { $AmberColor } else { $RedColor }
    } elseif ($b.full_capacity_mwh) {
        $BatHealthLbl.Text = 'Health: N/A (design data requires admin)'
        $BatHealthLbl.ForeColor = $MutedColor
    } else {
        $BatHealthLbl.Text = 'Health: Unavailable'
        $BatHealthLbl.ForeColor = $MutedColor
    }

    $capParts = @()
    if ($b.full_capacity_mwh) {
        $capParts += ('Full {0:0.0} Wh' -f ($b.full_capacity_mwh / 1000.0))
    }
    if ($b.design_capacity_mwh) {
        $capParts += ('Design {0:0.0} Wh' -f ($b.design_capacity_mwh / 1000.0))
    }
    if ($b.voltage_v) {
        $capParts += ('{0:0.00} V' -f $b.voltage_v)
    }
    $BatCapLbl.Text = if ($capParts.Count -gt 0) { $capParts -join '  |  ' } else { 'Capacity: --' }

    # ThinkPad / TPFanCtrl2
    if ($f.running) {
        $TpStatusBadge.Text = 'RUNNING'
        $TpStatusBadge.ForeColor = $GreenColor
    } else {
        $TpStatusBadge.Text = 'STOPPED'
        $TpStatusBadge.ForeColor = $AmberColor
    }

    if ($f.ini_found) {
        $lvlPart = if ($null -ne $f.manual_level) { " | ManLv: $($f.manual_level)" } else { '' }
        $exitPart = if ($null -ne $f.man_mode_exit) { " | Exit: $($f.man_mode_exit)C" } else { '' }
        $TpModeLbl.Text = "Mode: $($f.mode)$lvlPart$exitPart"
    } else {
        $TpModeLbl.Text = 'TPFanControl.ini not found'
    }

    $TpDriverLbl.Text = "TVicPort64: $($f.tvicport64)"
    $TpDriverLbl.ForeColor = if ($f.tvic_active) { $GreenColor } else { $MutedColor }

    # Power plan highlight
    $PlanActiveLbl.Text = "Active: $($p.name)"
    $activeBg = [System.Drawing.Color]::FromArgb(52, 66, 102)
    $BtnSaver.BackColor    = if ($p.name -match 'Saver')    { $activeBg } else { $BgColor }
    $BtnBalanced.BackColor = if ($p.name -match 'Balanced') { $activeBg } else { $BgColor }
    $BtnPerf.BackColor     = if ($p.name -match 'High|Perf|Ultimate') { $activeBg } else { $BgColor }

    # DND toggle button
    if ($dnd) {
        $BtnDnd.Text = 'ON'
        $BtnDnd.ForeColor = $BgColor
        $BtnDnd.BackColor = $AccentColor
    } else {
        $BtnDnd.Text = 'OFF'
        $BtnDnd.ForeColor = $FgColor
        $BtnDnd.BackColor = $BgColor
    }
}

# Initial populate
Update-UI

# Refresh live wattage every 3s while open
$Timer = New-Object System.Windows.Forms.Timer
$Timer.Interval = 3000
$Timer.Add_Tick({ Update-UI })
$Timer.Start()

# Close on Esc
$Form.Add_KeyDown({
    param($sender, $e)
    if ($e.KeyCode -eq [System.Windows.Forms.Keys]::Escape) {
        $Form.Close()
    }
})

# Close on blur / outside click (0 MB idle RAM)
$Form.Add_Deactivate({
    $Form.Close()
})

$Form.Add_FormClosing({
    $Timer.Stop()
    $Timer.Dispose()
})

[void]$Form.ShowDialog()
$Form.Dispose()
