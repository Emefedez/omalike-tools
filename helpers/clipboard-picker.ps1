<#
.SYNOPSIS
    Fast Tokyo Night clipboard history picker (Win+V replacement).
.DESCRIPTION
    Zero-dependency dark WinForms popup that reads Windows Clipboard history
    via the built-in WinRT Clipboard API (falling back to the current clipboard
    text when history is disabled or empty). Supports live fuzzy search,
    Up/Down + Enter to copy & auto-paste into the previously focused window,
    1-9 quick-pick (when search is empty, or Alt+1..9 anytime), and Esc to close.
    Exits immediately after use (0 MB idle RAM).
.PARAMETER NoAutoPaste
    Copy the selected entry to the clipboard without sending Ctrl+V.
.PARAMETER MaxItems
    Maximum number of clipboard history entries to load (default: 50).
.EXAMPLE
    powershell -NoProfile -STA -ExecutionPolicy Bypass -File .\helpers\clipboard-picker.ps1
#>
[CmdletBinding()]
param(
    [switch]$NoAutoPaste,
    [int]$MaxItems = 50
)

$ErrorActionPreference = 'Stop'

# Ensure DPI awareness and Win32 focus helpers before creating any UI
Add-Type -AssemblyName System.Windows.Forms, System.Drawing
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class OmalikeClipNative {
    [DllImport("user32.dll")]
    public static extern bool SetProcessDPIAware();

    [DllImport("user32.dll")]
    public static extern IntPtr GetForegroundWindow();

    [DllImport("user32.dll")]
    public static extern bool SetForegroundWindow(IntPtr hWnd);

    [DllImport("user32.dll")]
    public static extern bool ReleaseCapture();

    [DllImport("user32.dll")]
    public static extern IntPtr SendMessage(IntPtr hWnd, int msg, int wParam, int lParam);
}
'@ -ErrorAction SilentlyContinue

try { [void][OmalikeClipNative]::SetProcessDPIAware() } catch { }
[System.Windows.Forms.Application]::EnableVisualStyles()

# Capture previously focused window so Enter/1-9 can paste right back into it
$PrevHwnd = [OmalikeClipNative]::GetForegroundWindow()

# Tokyo Night palette
$BgColor     = [System.Drawing.Color]::FromArgb(26, 27, 38)    # #1a1b26
$CardColor   = [System.Drawing.Color]::FromArgb(36, 40, 59)    # #24283b
$SelColor    = [System.Drawing.Color]::FromArgb(47, 53, 73)    # #2f3549
$BorderColor = [System.Drawing.Color]::FromArgb(59, 66, 97)    # #3b4261
$AccentColor = [System.Drawing.Color]::FromArgb(122, 162, 247) # #7aa2f7
$FgColor     = [System.Drawing.Color]::FromArgb(192, 202, 245) # #c0caf5
$MutedColor  = [System.Drawing.Color]::FromArgb(86, 95, 137)   # #565f89
$GreenColor  = [System.Drawing.Color]::FromArgb(158, 206, 106) # #9ece6a

#region WinRT Clipboard History Loader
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

function Get-ClipboardEntries {
    param([int]$Limit = 50)

    $entries = New-Object System.Collections.Generic.List[PSObject]
    $source  = 'history'

    try {
        Add-Type -AssemblyName System.Runtime.WindowsRuntime -ErrorAction Stop
        $null = [Windows.ApplicationModel.DataTransfer.Clipboard, Windows.ApplicationModel.DataTransfer, ContentType = WindowsRuntime]
        $null = [Windows.ApplicationModel.DataTransfer.ClipboardHistoryItemsResult, Windows.ApplicationModel.DataTransfer, ContentType = WindowsRuntime]
        $null = [Windows.ApplicationModel.DataTransfer.StandardDataFormats, Windows.ApplicationModel.DataTransfer, ContentType = WindowsRuntime]

        if ([Windows.ApplicationModel.DataTransfer.Clipboard]::IsHistoryEnabled()) {
            $op  = [Windows.ApplicationModel.DataTransfer.Clipboard]::GetHistoryItemsAsync()
            $res = Invoke-WinRtAsync -AsyncOp $op -ResultType ([Windows.ApplicationModel.DataTransfer.ClipboardHistoryItemsResult])

            if ($res -and $res.Status -eq 'Success' -and $res.Items) {
                $textFormat = [Windows.ApplicationModel.DataTransfer.StandardDataFormats]::Text
                foreach ($item in $res.Items) {
                    if ($entries.Count -ge $Limit) { break }
                    try {
                        $content = $item.Content
                        if ($content -and $content.Contains($textFormat)) {
                            $txtOp = $content.GetTextAsync()
                            $txt   = Invoke-WinRtAsync -AsyncOp $txtOp -ResultType ([string])
                            if (-not [string]::IsNullOrWhiteSpace($txt)) {
                                $preview = ($txt -replace '\r?\n', " $([char]0x23CE) ") -replace '\s+', ' '
                                $preview = $preview.Trim()
                                $lines   = ($txt -split '\r?\n').Count
                                $meta    = if ($lines -gt 1) { "$lines ln" } else { "$($txt.Length) ch" }
                                $entries.Add([PSCustomObject]@{
                                    Text    = $txt
                                    Preview = $preview
                                    Search  = $txt.ToLowerInvariant()
                                    Meta    = $meta
                                })
                            }
                        }
                    } catch {
                        # Skip unreadable/protected history item
                    }
                }
            }
        } else {
            $source = 'current (history disabled)'
        }
    } catch {
        $source = 'current (fallback)'
    }

    # Fallback to current clipboard text if history is empty or unavailable
    if ($entries.Count -eq 0) {
        try {
            if ([System.Windows.Forms.Clipboard]::ContainsText()) {
                $txt = [System.Windows.Forms.Clipboard]::GetText()
                if (-not [string]::IsNullOrWhiteSpace($txt)) {
                    $preview = ($txt -replace '\r?\n', " $([char]0x23CE) ") -replace '\s+', ' '
                    $lines   = ($txt -split '\r?\n').Count
                    $meta    = if ($lines -gt 1) { "$lines ln" } else { "$($txt.Length) ch" }
                    $entries.Add([PSCustomObject]@{
                        Text    = $txt
                        Preview = $preview.Trim()
                        Search  = $txt.ToLowerInvariant()
                        Meta    = $meta
                    })
                    if ($source -eq 'history') { $source = 'current' }
                }
            }
        } catch { }
    }

    return [PSCustomObject]@{
        Entries = $entries
        Source  = $source
    }
}
#endregion

#region Fuzzy Matching
function Get-FuzzyScore {
    param(
        [string]$Haystack,
        [string]$Needle
    )
    if ([string]::IsNullOrEmpty($Needle)) { return 1 }
    if ($Haystack.Length -eq 0) { return -1 }

    # Fast path: exact substring gets highest priority
    $idx = $Haystack.IndexOf($Needle, [System.StringComparison]::Ordinal)
    if ($idx -ge 0) {
        $bonus = if ($idx -eq 0) { 200 } else { 100 }
        return ($bonus - [Math]::Min($idx, 60))
    }

    # Subsequence fuzzy match
    $nLen  = $Needle.Length
    $hLen  = $Haystack.Length
    $ni    = 0
    $score = 0
    $streak = 0

    for ($hi = 0; $hi -lt $hLen -and $ni -lt $nLen; $hi++) {
        if ($Haystack[$hi] -eq $Needle[$ni]) {
            $streak++
            $score += (1 + $streak * 2)
            if ($hi -eq 0 -or $Haystack[$hi - 1] -match '[\s_\-./\\:]') {
                $score += 6
            }
            $ni++
        } else {
            $streak = 0
        }
    }

    if ($ni -lt $nLen) { return -1 }
    return $score
}
#endregion

#region Clipboard Commit + Auto-Paste
function Set-ClipboardSafe {
    param([string]$Text)
    for ($i = 0; $i -lt 5; $i++) {
        try {
            [System.Windows.Forms.Clipboard]::SetText($Text)
            return $true
        } catch {
            Start-Sleep -Milliseconds 30
        }
    }
    return $false
}

function Select-AndPaste {
    param([PSObject]$Entry)
    if (-not $Entry) { return }

    [void](Set-ClipboardSafe -Text $Entry.Text)
    $Form.Close()
    [System.Windows.Forms.Application]::DoEvents()

    if (-not $NoAutoPaste -and $PrevHwnd -ne [IntPtr]::Zero) {
        Start-Sleep -Milliseconds 60
        try { [void][OmalikeClipNative]::SetForegroundWindow($PrevHwnd) } catch { }
        Start-Sleep -Milliseconds 70
        try { [System.Windows.Forms.SendKeys]::SendWait('^v') } catch { }
    }
}
#endregion

# Load entries before showing UI
$ClipData   = Get-ClipboardEntries -Limit $MaxItems
$AllEntries = $ClipData.Entries
$Filtered   = New-Object System.Collections.Generic.List[PSObject]

# Build WinForms UI
$Form = New-Object System.Windows.Forms.Form
$Form.Text            = 'Clipboard History'
$Form.FormBorderStyle = 'None'
$Form.StartPosition   = 'CenterScreen'
$Form.TopMost         = $true
$Form.ShowInTaskbar   = $false
$Form.KeyPreview      = $true
$Form.BackColor       = $BgColor
$Form.ForeColor       = $FgColor
$Form.ClientSize      = New-Object System.Drawing.Size(640, 440)
$Form.Padding         = New-Object System.Windows.Forms.Padding(1)

# Subtle crisp border
$Form.Add_Paint({
    param($s, $e)
    $pen = New-Object System.Drawing.Pen($AccentColor, 1)
    try {
        $e.Graphics.DrawRectangle($pen, 0, 0, $s.ClientSize.Width - 1, $s.ClientSize.Height - 1)
    } finally {
        $pen.Dispose()
    }
})

# Header panel (draggable)
$Header = New-Object System.Windows.Forms.Panel
$Header.Location  = New-Object System.Drawing.Point(1, 1)
$Header.Size      = New-Object System.Drawing.Size(638, 34)
$Header.BackColor = $BgColor
$Header.Add_MouseDown({
    param($s, $e)
    if ($e.Button -eq 'Left') {
        [void][OmalikeClipNative]::ReleaseCapture()
        [void][OmalikeClipNative]::SendMessage($Form.Handle, 0xA1, 0x2, 0)
    }
})
$Form.Controls.Add($Header)

$TitleLbl = New-Object System.Windows.Forms.Label
$TitleLbl.Text      = 'CLIPBOARD'
$TitleLbl.Font      = New-Object System.Drawing.Font('Segoe UI', 9, [System.Drawing.FontStyle]::Bold)
$TitleLbl.ForeColor = $AccentColor
$TitleLbl.Location  = New-Object System.Drawing.Point(14, 9)
$TitleLbl.AutoSize  = $true
$TitleLbl.Add_MouseDown({
    param($s, $e)
    if ($e.Button -eq 'Left') {
        [void][OmalikeClipNative]::ReleaseCapture()
        [void][OmalikeClipNative]::SendMessage($Form.Handle, 0xA1, 0x2, 0)
    }
})
$Header.Controls.Add($TitleLbl)

$CountLbl = New-Object System.Windows.Forms.Label
$CountLbl.Text      = "$($AllEntries.Count) items ($($ClipData.Source))"
$CountLbl.Font      = New-Object System.Drawing.Font('Consolas', 8.5)
$CountLbl.ForeColor = $MutedColor
$CountLbl.Location  = New-Object System.Drawing.Point(108, 10)
$CountLbl.Size      = New-Object System.Drawing.Size(440, 18)
$Header.Controls.Add($CountLbl)

$CloseBtn = New-Object System.Windows.Forms.Label
$CloseBtn.Text      = 'Esc'
$CloseBtn.Font      = New-Object System.Drawing.Font('Consolas', 8)
$CloseBtn.ForeColor = $MutedColor
$CloseBtn.Cursor    = [System.Windows.Forms.Cursors]::Hand
$CloseBtn.Location  = New-Object System.Drawing.Point(592, 10)
$CloseBtn.AutoSize  = $true
$CloseBtn.Add_Click({ $Form.Close() })
$Header.Controls.Add($CloseBtn)

# Search box container
$SearchWrap = New-Object System.Windows.Forms.Panel
$SearchWrap.Location  = New-Object System.Drawing.Point(12, 38)
$SearchWrap.Size      = New-Object System.Drawing.Size(616, 36)
$SearchWrap.BackColor = $CardColor
$SearchWrap.Add_Paint({
    param($s, $e)
    $pen = New-Object System.Drawing.Pen($BorderColor, 1)
    try {
        $e.Graphics.DrawRectangle($pen, 0, 0, $s.Width - 1, $s.Height - 1)
    } finally {
        $pen.Dispose()
    }
})
$Form.Controls.Add($SearchWrap)

$PromptLbl = New-Object System.Windows.Forms.Label
$PromptLbl.Text      = '>'
$PromptLbl.Font      = New-Object System.Drawing.Font('Consolas', 11, [System.Drawing.FontStyle]::Bold)
$PromptLbl.ForeColor = $AccentColor
$PromptLbl.Location  = New-Object System.Drawing.Point(10, 8)
$PromptLbl.AutoSize  = $true
$SearchWrap.Controls.Add($PromptLbl)

$SearchBox = New-Object System.Windows.Forms.TextBox
$SearchBox.Location    = New-Object System.Drawing.Point(30, 8)
$SearchBox.Size        = New-Object System.Drawing.Size(574, 22)
$SearchBox.BorderStyle = 'None'
$SearchBox.BackColor   = $CardColor
$SearchBox.ForeColor   = $FgColor
$SearchBox.Font        = New-Object System.Drawing.Font('Consolas', 11)
$SearchWrap.Controls.Add($SearchBox)

# Owner-drawn ListBox
$List = New-Object System.Windows.Forms.ListBox
$List.Location     = New-Object System.Drawing.Point(12, 84)
$List.Size         = New-Object System.Drawing.Size(616, 318)
$List.BackColor    = $BgColor
$List.ForeColor    = $FgColor
$List.BorderStyle  = 'None'
$List.DrawMode     = 'OwnerDrawFixed'
$List.ItemHeight   = 34
$List.IntegralHeight = $false
$List.Font         = New-Object System.Drawing.Font('Consolas', 9.5)
$Form.Controls.Add($List)

$ItemFont     = New-Object System.Drawing.Font('Consolas', 9.5)
$BadgeFont    = New-Object System.Drawing.Font('Consolas', 8.5, [System.Drawing.FontStyle]::Bold)
$MetaFont     = New-Object System.Drawing.Font('Consolas', 8)
$BgBrush      = New-Object System.Drawing.SolidBrush($BgColor)
$SelBrush     = New-Object System.Drawing.SolidBrush($SelColor)
$CardBrush    = New-Object System.Drawing.SolidBrush($CardColor)
$AccentBrush  = New-Object System.Drawing.SolidBrush($AccentColor)
$FgBrush      = New-Object System.Drawing.SolidBrush($FgColor)
$MutedBrush   = New-Object System.Drawing.SolidBrush($MutedColor)
$GreenBrush   = New-Object System.Drawing.SolidBrush($GreenColor)

$List.Add_DrawItem({
    param($s, $e)
    if ($e.Index -lt 0 -or $e.Index -ge $Filtered.Count) { return }

    $entry    = $Filtered[$e.Index]
    $isSel    = ($e.State -band [System.Windows.Forms.DrawItemState]::Selected) -ne 0
    $g        = $e.Graphics
    $bounds   = $e.Bounds

    $g.FillRectangle($(if ($isSel) { $SelBrush } else { $BgBrush }), $bounds)

    if ($isSel) {
        $g.FillRectangle($AccentBrush, $bounds.X, $bounds.Y + 3, 3, $bounds.Height - 6)
    }

    # Quick-pick badge (1-9)
    $badgeRect = New-Object System.Drawing.Rectangle(($bounds.X + 10), ($bounds.Y + 7), 20, 20)
    if ($e.Index -lt 9) {
        $g.FillRectangle($CardBrush, $badgeRect)
        $sfBadge = New-Object System.Drawing.StringFormat
        $sfBadge.Alignment = 'Center'
        $sfBadge.LineAlignment = 'Center'
        $g.DrawString([string]($e.Index + 1), $BadgeFont, $(if ($isSel) { $AccentBrush } else { $MutedBrush }), [System.Drawing.RectangleF]$badgeRect, $sfBadge)
        $sfBadge.Dispose()
    }

    # Preview text (cleanly elided)
    $textRect = New-Object System.Drawing.RectangleF(($bounds.X + 38), ($bounds.Y + 7), ($bounds.Width - 104), 20)
    $sf = New-Object System.Drawing.StringFormat
    $sf.Trimming = 'EllipsisCharacter'
    $sf.FormatFlags = [System.Drawing.StringFormatFlags]::NoWrap
    $g.DrawString($entry.Preview, $ItemFont, $FgBrush, $textRect, $sf)
    $sf.Dispose()

    # Meta (length / line count)
    $metaRect = New-Object System.Drawing.RectangleF(($bounds.Right - 60), ($bounds.Y + 9), 52, 18)
    $sfMeta = New-Object System.Drawing.StringFormat
    $sfMeta.Alignment = 'Far'
    $g.DrawString($entry.Meta, $MetaFont, $(if ($isSel) { $GreenBrush } else { $MutedBrush }), $metaRect, $sfMeta)
    $sfMeta.Dispose()
})

# Footer hint bar
$Footer = New-Object System.Windows.Forms.Label
$Footer.Text      = 'Enter: Copy & Paste   |   1-9 / Alt+1-9: Quick-pick   |   Up/Down: Navigate   |   Esc: Close'
$Footer.Font      = New-Object System.Drawing.Font('Consolas', 8)
$Footer.ForeColor = $MutedColor
$Footer.Location  = New-Object System.Drawing.Point(14, 412)
$Footer.Size      = New-Object System.Drawing.Size(612, 18)
$Form.Controls.Add($Footer)

# Empty-state label
$EmptyLbl = New-Object System.Windows.Forms.Label
$EmptyLbl.Text      = 'No matching clipboard entries.'
$EmptyLbl.Font      = New-Object System.Drawing.Font('Consolas', 10)
$EmptyLbl.ForeColor = $MutedColor
$EmptyLbl.TextAlign = 'MiddleCenter'
$EmptyLbl.Location  = New-Object System.Drawing.Point(12, 180)
$EmptyLbl.Size      = New-Object System.Drawing.Size(616, 40)
$EmptyLbl.Visible   = $false
$Form.Controls.Add($EmptyLbl)

function Update-Filter {
    $q = $SearchBox.Text.Trim().ToLowerInvariant()
    $List.BeginUpdate()
    try {
        $Filtered.Clear()
        $List.Items.Clear()

        if ([string]::IsNullOrEmpty($q)) {
            foreach ($entry in $AllEntries) {
                $Filtered.Add($entry)
            }
        } else {
            $scored = New-Object System.Collections.Generic.List[PSObject]
            foreach ($entry in $AllEntries) {
                $score = Get-FuzzyScore -Haystack $entry.Search -Needle $q
                if ($score -ge 0) {
                    $scored.Add([PSCustomObject]@{ Score = $score; Entry = $entry })
                }
            }
            foreach ($s in ($scored | Sort-Object -Property Score -Descending)) {
                $Filtered.Add($s.Entry)
            }
        }

        for ($i = 0; $i -lt $Filtered.Count; $i++) {
            [void]$List.Items.Add($i)
        }

        $EmptyLbl.Visible = ($Filtered.Count -eq 0)
        if ($Filtered.Count -gt 0) {
            $List.SelectedIndex = 0
        }
        $CountLbl.Text = if ([string]::IsNullOrEmpty($q)) {
            "$($AllEntries.Count) items ($($ClipData.Source))"
        } else {
            "$($Filtered.Count) / $($AllEntries.Count) matches"
        }
    } finally {
        $List.EndUpdate()
    }
}

$SearchBox.Add_TextChanged({ Update-Filter })

$List.Add_DoubleClick({
    if ($List.SelectedIndex -ge 0 -and $List.SelectedIndex -lt $Filtered.Count) {
        Select-AndPaste -Entry $Filtered[$List.SelectedIndex]
    }
})

$Form.Add_KeyDown({
    param($s, $e)

    # Esc closes
    if ($e.KeyCode -eq 'Escape') {
        $e.SuppressKeyPress = $true
        $Form.Close()
        return
    }

    # Enter selects & pastes
    if ($e.KeyCode -eq 'Return') {
        $e.SuppressKeyPress = $true
        if ($List.SelectedIndex -ge 0 -and $List.SelectedIndex -lt $Filtered.Count) {
            Select-AndPaste -Entry $Filtered[$List.SelectedIndex]
        }
        return
    }

    # Navigation (Up/Down, Ctrl+P/Ctrl+N)
    if ($e.KeyCode -eq 'Down' -or ($e.Control -and $e.KeyCode -eq 'N')) {
        $e.SuppressKeyPress = $true
        if ($Filtered.Count -gt 0) {
            $List.SelectedIndex = [Math]::Min($Filtered.Count - 1, $List.SelectedIndex + 1)
        }
        return
    }
    if ($e.KeyCode -eq 'Up' -or ($e.Control -and $e.KeyCode -eq 'P')) {
        $e.SuppressKeyPress = $true
        if ($Filtered.Count -gt 0) {
            $List.SelectedIndex = [Math]::Max(0, $List.SelectedIndex - 1)
        }
        return
    }

    # Quick-pick 1-9 (bare digit when search is empty, or Alt+1..9 anytime)
    $keyVal = [int]$e.KeyCode
    $isDigit = ($keyVal -ge 49 -and $keyVal -le 57)   # D1..D9
    $isNumPad = ($keyVal -ge 97 -and $keyVal -le 105) # NumPad1..NumPad9
    if (($isDigit -or $isNumPad) -and ($e.Alt -or [string]::IsNullOrEmpty($SearchBox.Text))) {
        $idx = if ($isDigit) { $keyVal - 49 } else { $keyVal - 97 }
        if ($idx -lt $Filtered.Count) {
            $e.SuppressKeyPress = $true
            Select-AndPaste -Entry $Filtered[$idx]
        }
        return
    }
})

$Form.Add_Shown({
    Update-Filter
    $Form.Activate()
    $SearchBox.Focus() | Out-Null
})

# Cleanly dispose GDI resources on exit
$Form.Add_FormClosed({
    $ItemFont.Dispose()
    $BadgeFont.Dispose()
    $MetaFont.Dispose()
    $BgBrush.Dispose()
    $SelBrush.Dispose()
    $CardBrush.Dispose()
    $AccentBrush.Dispose()
    $FgBrush.Dispose()
    $MutedBrush.Dispose()
    $GreenBrush.Dispose()
})

try {
    [void]$Form.ShowDialog()
} finally {
    $Form.Dispose()
}
