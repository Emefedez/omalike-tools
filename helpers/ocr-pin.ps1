<#
.SYNOPSIS
    Offline clipboard OCR & floating Pin-to-Screen helper (Tokyo Night).
.DESCRIPTION
    Two zero-dependency modes operating on the current clipboard image:
      - ocr : Extracts text using Windows built-in offline Windows.Media.Ocr API,
              copies it back to the clipboard, and shows a small Tokyo Night toast.
      - pin : Floats the clipboard image in a borderless always-on-top draggable
              window with a Tokyo Night border. Scroll wheel scales; double-click,
              Esc, or q closes; r resets zoom; Ctrl+C re-copies the image.
.PARAMETER Mode
    Operation mode: 'ocr' or 'pin' (default: 'ocr').
.PARAMETER Language
    Optional BCP-47 language tag for OCR (e.g., 'en-US'). Defaults to user profile language.
.PARAMETER ToastMs
    Duration in milliseconds to show the OCR status toast (default: 2200).
.EXAMPLE
    powershell -NoProfile -STA -ExecutionPolicy Bypass -File .\helpers\ocr-pin.ps1 ocr
    powershell -NoProfile -STA -ExecutionPolicy Bypass -File .\helpers\ocr-pin.ps1 pin
#>
[CmdletBinding()]
param(
    [Parameter(Position = 0)]
    [ValidateSet('ocr', 'pin')]
    [string]$Mode = 'ocr',

    [string]$Language = '',

    [int]$ToastMs = 2200
)

$ErrorActionPreference = 'Stop'

Add-Type -AssemblyName System.Windows.Forms, System.Drawing
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class OmalikeOcrPinNative {
    [DllImport("user32.dll")]
    public static extern bool SetProcessDPIAware();

    [DllImport("user32.dll")]
    public static extern bool ReleaseCapture();

    [DllImport("user32.dll")]
    public static extern IntPtr SendMessage(IntPtr hWnd, int msg, int wParam, int lParam);
}
'@ -ErrorAction SilentlyContinue

try { [void][OmalikeOcrPinNative]::SetProcessDPIAware() } catch { }
[System.Windows.Forms.Application]::EnableVisualStyles()

# Tokyo Night palette
$BgColor     = [System.Drawing.Color]::FromArgb(26, 27, 38)    # #1a1b26
$CardColor   = [System.Drawing.Color]::FromArgb(36, 40, 59)    # #24283b
$AccentColor = [System.Drawing.Color]::FromArgb(122, 162, 247) # #7aa2f7
$FgColor     = [System.Drawing.Color]::FromArgb(192, 202, 245) # #c0caf5
$GreenColor  = [System.Drawing.Color]::FromArgb(158, 206, 106) # #9ece6a
$WarnColor   = [System.Drawing.Color]::FromArgb(224, 175, 104) # #e0af68
$CritColor   = [System.Drawing.Color]::FromArgb(247, 118, 142) # #f7768e

function Show-Toast {
    param(
        [string]$Title,
        [string]$Message,
        [System.Drawing.Color]$Tone = $AccentColor,
        [int]$DurationMs = 2200
    )

    $wa = [System.Windows.Forms.Screen]::PrimaryScreen.WorkingArea
    $w  = 320
    $h  = 72

    $toast = New-Object System.Windows.Forms.Form
    $toast.FormBorderStyle = 'None'
    $toast.StartPosition   = 'Manual'
    $toast.Location        = New-Object System.Drawing.Point(($wa.Right - $w - 18), ($wa.Bottom - $h - 18))
    $toast.Size            = New-Object System.Drawing.Size($w, $h)
    $toast.BackColor       = $BgColor
    $toast.TopMost         = $true
    $toast.ShowInTaskbar   = $false

    $toast.Add_Paint({
        param($s, $e)
        $pen = New-Object System.Drawing.Pen($Tone, 1)
        $bar = New-Object System.Drawing.SolidBrush($Tone)
        try {
            $e.Graphics.DrawRectangle($pen, 0, 0, $s.Width - 1, $s.Height - 1)
            $e.Graphics.FillRectangle($bar, 0, 0, 4, $s.Height)
        } finally {
            $pen.Dispose()
            $bar.Dispose()
        }
    })

    $lblTitle = New-Object System.Windows.Forms.Label
    $lblTitle.Text      = $Title
    $lblTitle.Font      = New-Object System.Drawing.Font('Segoe UI', 9.5, [System.Drawing.FontStyle]::Bold)
    $lblTitle.ForeColor = $Tone
    $lblTitle.Location  = New-Object System.Drawing.Point(16, 12)
    $lblTitle.Size      = New-Object System.Drawing.Size(($w - 28), 20)
    $toast.Controls.Add($lblTitle)

    $lblMsg = New-Object System.Windows.Forms.Label
    $lblMsg.Text      = $Message
    $lblMsg.Font      = New-Object System.Drawing.Font('Consolas', 8.5)
    $lblMsg.ForeColor = $FgColor
    $lblMsg.Location  = New-Object System.Drawing.Point(16, 35)
    $lblMsg.Size      = New-Object System.Drawing.Size(($w - 28), 26)
    $toast.Controls.Add($lblMsg)

    $closeHandler = { $toast.Close() }
    $toast.Add_Click($closeHandler)
    $lblTitle.Add_Click($closeHandler)
    $lblMsg.Add_Click($closeHandler)

    $timer = New-Object System.Windows.Forms.Timer
    $timer.Interval = [Math]::Max(600, $DurationMs)
    $timer.Add_Tick({
        $timer.Stop()
        $toast.Close()
    })
    $toast.Add_Shown({ $timer.Start() })

    try {
        [void]$toast.ShowDialog()
    } finally {
        $timer.Dispose()
        $toast.Dispose()
    }
}

function Invoke-WinRtAsync {
    param(
        [Parameter(Mandatory)]$AsyncOp,
        [Parameter(Mandatory)][Type]$ResultType
    )
    $asTaskMethod = ([System.WindowsRuntimeSystemExtensions].GetMethods() | Where-Object {
        $_.Name -eq 'AsTask' -and
        $_.IsGenericMethodDefinition -and
        $_.GetParameters().Count -eq 1 -and
        $_.GetParameters()[0].ParameterType.Name -eq 'IAsyncOperation`1'
    }) | Select-Object -First 1

    if (-not $asTaskMethod) {
        throw 'WindowsRuntimeSystemExtensions.AsTask<T> not found.'
    }

    $task = $asTaskMethod.MakeGenericMethod($ResultType).Invoke($null, @($AsyncOp))
    $task.Wait(-1) | Out-Null
    return $task.Result
}

function Get-ClipboardImageSafe {
    try {
        if ([System.Windows.Forms.Clipboard]::ContainsImage()) {
            return [System.Windows.Forms.Clipboard]::GetImage()
        }
    } catch { }
    return $null
}

#region Mode: OCR
function Invoke-OcrMode {
    param([string]$LangTag, [int]$DurationMs)

    $img = Get-ClipboardImageSafe
    if (-not $img) {
        Show-Toast -Title 'OCR' -Message 'No image in clipboard.' -Tone $WarnColor -DurationMs $DurationMs
        return
    }

    $ms = $null
    $bitmap = $null
    $ras = $null
    try {
        Add-Type -AssemblyName System.Runtime.WindowsRuntime -ErrorAction Stop
        $null = [Windows.Graphics.Imaging.BitmapDecoder, Windows.Graphics.Imaging, ContentType = WindowsRuntime]
        $null = [Windows.Graphics.Imaging.SoftwareBitmap, Windows.Graphics.Imaging, ContentType = WindowsRuntime]
        $null = [Windows.Media.Ocr.OcrEngine, Windows.Media.Ocr, ContentType = WindowsRuntime]
        $null = [Windows.Media.Ocr.OcrResult, Windows.Media.Ocr, ContentType = WindowsRuntime]
        $null = [Windows.Globalization.Language, Windows.Globalization, ContentType = WindowsRuntime]

        # Encode image to PNG stream -> WinRT IRandomAccessStream
        $ms = New-Object System.IO.MemoryStream
        $img.Save($ms, [System.Drawing.Imaging.ImageFormat]::Png)
        $ms.Position = 0
        $ras = [System.IO.WindowsRuntimeStreamExtensions]::AsRandomAccessStream($ms)

        # Decode into SoftwareBitmap
        $decOp   = [Windows.Graphics.Imaging.BitmapDecoder]::CreateAsync($ras)
        $decoder = Invoke-WinRtAsync -AsyncOp $decOp -ResultType ([Windows.Graphics.Imaging.BitmapDecoder])

        $bmpOp  = $decoder.GetSoftwareBitmapAsync()
        $bitmap = Invoke-WinRtAsync -AsyncOp $bmpOp -ResultType ([Windows.Graphics.Imaging.SoftwareBitmap])

        # Create offline OCR engine
        $engine = $null
        if (-not [string]::IsNullOrWhiteSpace($LangTag)) {
            $langObj = New-Object Windows.Globalization.Language($LangTag)
            $engine  = [Windows.Media.Ocr.OcrEngine]::TryCreateFromLanguage($langObj)
        }
        if (-not $engine) {
            $engine = [Windows.Media.Ocr.OcrEngine]::TryCreateFromUserProfileLanguages()
        }
        if (-not $engine) {
            Show-Toast -Title 'OCR Error' -Message 'No OCR language pack available.' -Tone $CritColor -DurationMs $DurationMs
            return
        }

        $ocrOp  = $engine.RecognizeAsync($bitmap)
        $result = Invoke-WinRtAsync -AsyncOp $ocrOp -ResultType ([Windows.Media.Ocr.OcrResult])

        $lines = @()
        if ($result -and $result.Lines) {
            foreach ($line in $result.Lines) {
                $lines += $line.Text
            }
        }
        $text = ($lines -join "`r`n").Trim()

        if ([string]::IsNullOrWhiteSpace($text)) {
            Show-Toast -Title 'OCR' -Message 'No text detected in image.' -Tone $WarnColor -DurationMs $DurationMs
            return
        }

        # Copy extracted text back to clipboard
        for ($i = 0; $i -lt 5; $i++) {
            try {
                [System.Windows.Forms.Clipboard]::SetText($text)
                break
            } catch {
                Start-Sleep -Milliseconds 30
            }
        }

        $snippet = ($text -replace '\r?\n', ' ')
        if ($snippet.Length -gt 44) { $snippet = $snippet.Substring(0, 41) + '...' }
        Show-Toast -Title "OCR Copied ($($lines.Count) ln)" -Message $snippet -Tone $GreenColor -DurationMs $DurationMs
    } catch {
        Show-Toast -Title 'OCR Error' -Message ($_.Exception.Message) -Tone $CritColor -DurationMs ($DurationMs + 1000)
    } finally {
        if ($bitmap) { $bitmap.Dispose() }
        if ($ras) { try { $ras.Dispose() } catch { } }
        if ($ms) { $ms.Dispose() }
        if ($img) { $img.Dispose() }
    }
}
#endregion

#region Mode: Pin-to-Screen
function Invoke-PinMode {
    param([int]$DurationMs)

    $img = Get-ClipboardImageSafe
    if (-not $img) {
        Show-Toast -Title 'Pin' -Message 'No image in clipboard.' -Tone $WarnColor -DurationMs $DurationMs
        return
    }

    $borderPx = 2
    $wa = [System.Windows.Forms.Screen]::FromPoint([System.Windows.Forms.Cursor]::Position).WorkingArea

    # Fit initial size within 80% of working area
    $maxW = [int]($wa.Width * 0.8)
    $maxH = [int]($wa.Height * 0.8)
    $scale = [Math]::Min(1.0, [Math]::Min($maxW / [double]$img.Width, $maxH / [double]$img.Height))
    if ($scale -le 0) { $scale = 1.0 }

    $script:Scale = $scale
    $script:OrigW = $img.Width
    $script:OrigH = $img.Height

    $form = New-Object System.Windows.Forms.Form
    $form.Text            = 'Pinned Image'
    $form.FormBorderStyle = 'None'
    $form.StartPosition   = 'CenterScreen'
    $form.TopMost         = $true
    $form.ShowInTaskbar   = $false
    $form.KeyPreview      = $true
    $form.BackColor       = $AccentColor
    $form.Padding         = New-Object System.Windows.Forms.Padding($borderPx)

    $initW = [Math]::Max(80, [int][Math]::Round($img.Width * $scale)) + ($borderPx * 2)
    $initH = [Math]::Max(60, [int][Math]::Round($img.Height * $scale)) + ($borderPx * 2)
    $form.ClientSize = New-Object System.Drawing.Size($initW, $initH)

    $pic = New-Object System.Windows.Forms.PictureBox
    $pic.Image     = $img
    $pic.SizeMode  = 'Zoom'
    $pic.Dock      = 'Fill'
    $pic.BackColor = $BgColor
    $pic.Cursor    = [System.Windows.Forms.Cursors]::SizeAll
    $form.Controls.Add($pic)

    # Small hint tooltip on hover via status label (auto-hides on mouse leave)
    $hint = New-Object System.Windows.Forms.Label
    $hint.Text      = 'Scroll: zoom  |  DblClick / Esc / q: close'
    $hint.Font      = New-Object System.Drawing.Font('Consolas', 7.5)
    $hint.ForeColor = $FgColor
    $hint.BackColor = $CardColor
    $hint.AutoSize  = $true
    $hint.Padding   = New-Object System.Windows.Forms.Padding(5, 2, 5, 2)
    $hint.Location  = New-Object System.Drawing.Point(6, 6)
    $hint.Visible   = $false
    $pic.Controls.Add($hint)

    $pic.Add_MouseEnter({ $hint.Visible = $true })
    $pic.Add_MouseLeave({ $hint.Visible = $false })

    # Dragging anywhere on the pinned image
    $pic.Add_MouseDown({
        param($s, $e)
        if ($e.Button -eq 'Left') {
            [void][OmalikeOcrPinNative]::ReleaseCapture()
            [void][OmalikeOcrPinNative]::SendMessage($form.Handle, 0xA1, 0x2, 0)
        }
    })

    # Double-click closes
    $pic.Add_DoubleClick({ $form.Close() })

    # Resize helper keeping center anchored
    function Set-PinScale {
        param([double]$NewScale)
        $clamped = [Math]::Max(0.15, [Math]::Min(5.0, $NewScale))
        if ([Math]::Abs($clamped - $script:Scale) -lt 0.001) { return }

        $cx = $form.Left + ($form.Width / 2.0)
        $cy = $form.Top + ($form.Height / 2.0)

        $newW = [Math]::Max(80, [int][Math]::Round($script:OrigW * $clamped)) + ($borderPx * 2)
        $newH = [Math]::Max(60, [int][Math]::Round($script:OrigH * $clamped)) + ($borderPx * 2)

        $script:Scale = $clamped
        $form.SuspendLayout()
        $form.SetBounds([int]($cx - $newW / 2.0), [int]($cy - $newH / 2.0), $newW, $newH)
        $form.ResumeLayout()
    }

    # Scroll wheel scales smoothly
    $wheelHandler = {
        param($s, $e)
        $factor = if ($e.Delta -gt 0) { 1.12 } else { 1.0 / 1.12 }
        Set-PinScale -NewScale ($script:Scale * $factor)
    }
    $form.Add_MouseWheel($wheelHandler)
    $pic.Add_MouseWheel($wheelHandler)

    # Keyboard shortcuts: Esc/q close, r reset 1:1, +/- zoom, Ctrl+C re-copy
    $form.Add_KeyDown({
        param($s, $e)
        if ($e.KeyCode -eq 'Escape' -or $e.KeyCode -eq 'Q') {
            $e.SuppressKeyPress = $true
            $form.Close()
        } elseif ($e.KeyCode -eq 'R') {
            $e.SuppressKeyPress = $true
            Set-PinScale -NewScale 1.0
        } elseif ($e.KeyCode -eq 'Oemplus' -or $e.KeyCode -eq 'Add') {
            $e.SuppressKeyPress = $true
            Set-PinScale -NewScale ($script:Scale * 1.15)
        } elseif ($e.KeyCode -eq 'OemMinus' -or $e.KeyCode -eq 'Subtract') {
            $e.SuppressKeyPress = $true
            Set-PinScale -NewScale ($script:Scale / 1.15)
        } elseif ($e.Control -and $e.KeyCode -eq 'C') {
            $e.SuppressKeyPress = $true
            try { [System.Windows.Forms.Clipboard]::SetImage($img) } catch { }
        }
    })

    try {
        [void]$form.ShowDialog()
    } finally {
        $pic.Image = $null
        $img.Dispose()
        $form.Dispose()
    }
}
#endregion

if ($Mode -eq 'ocr') {
    Invoke-OcrMode -LangTag $Language -DurationMs $ToastMs
} else {
    Invoke-PinMode -DurationMs $ToastMs
}
