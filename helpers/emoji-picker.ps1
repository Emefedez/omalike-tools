<#
.SYNOPSIS
    Tokyo Night Emoji / Nerd-Font / Kaomoji picker.
.DESCRIPTION
    Zero-dependency dark WinForms popup containing a curated built-in set of
    common Emoji, Nerd Font glyphs, and Kaomoji. Supports category tabs (Tab
    to cycle), live fuzzy search, Up/Down + Enter to copy & auto-paste into
    the previously focused window, and Esc to close. Exits cleanly (0 MB RAM).
    All non-ASCII glyphs are constructed from codepoints so the script stays
    pure ASCII and encoding-safe in PowerShell 5.1.
.PARAMETER NoAutoPaste
    Copy the selected glyph/string to the clipboard without sending Ctrl+V.
.PARAMETER Category
    Initial category filter: 'all', 'emoji', 'nerd', or 'kaomoji' (default: 'all').
.EXAMPLE
    powershell -NoProfile -STA -ExecutionPolicy Bypass -File .\helpers\emoji-picker.ps1
#>
[CmdletBinding()]
param(
    [switch]$NoAutoPaste,
    [ValidateSet('all', 'emoji', 'nerd', 'kaomoji')]
    [string]$Category = 'all'
)

$ErrorActionPreference = 'Stop'

Add-Type -AssemblyName System.Windows.Forms, System.Drawing
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class OmalikeEmojiNative {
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

    [DllImport("user32.dll")]
    public static extern void keybd_event(byte bVk, byte bScan, uint dwFlags, UIntPtr dwExtraInfo);

    public static void SendWinPeriod() {
        const byte VK_LWIN = 0x5B;
        const byte VK_OEM_PERIOD = 0xBE;
        const uint KEYEVENTF_KEYUP = 0x0002;
        keybd_event(VK_LWIN, 0, 0, UIntPtr.Zero);
        keybd_event(VK_OEM_PERIOD, 0, 0, UIntPtr.Zero);
        keybd_event(VK_OEM_PERIOD, 0, KEYEVENTF_KEYUP, UIntPtr.Zero);
        keybd_event(VK_LWIN, 0, KEYEVENTF_KEYUP, UIntPtr.Zero);
    }
}
'@ -ErrorAction SilentlyContinue

try { [void][OmalikeEmojiNative]::SetProcessDPIAware() } catch { }
[System.Windows.Forms.Application]::EnableVisualStyles()

$PrevHwnd = [OmalikeEmojiNative]::GetForegroundWindow()

# Tokyo Night palette
$BgColor     = [System.Drawing.Color]::FromArgb(26, 27, 38)    # #1a1b26
$CardColor   = [System.Drawing.Color]::FromArgb(36, 40, 59)    # #24283b
$SelColor    = [System.Drawing.Color]::FromArgb(47, 53, 73)    # #2f3549
$BorderColor = [System.Drawing.Color]::FromArgb(59, 66, 97)    # #3b4261
$AccentColor = [System.Drawing.Color]::FromArgb(122, 162, 247) # #7aa2f7
$FgColor     = [System.Drawing.Color]::FromArgb(192, 202, 245) # #c0caf5
$MutedColor  = [System.Drawing.Color]::FromArgb(86, 95, 137)   # #565f89
$PurpleColor = [System.Drawing.Color]::FromArgb(187, 154, 247) # #bb9af7
$GreenColor  = [System.Drawing.Color]::FromArgb(158, 206, 106) # #9ece6a
$CyanColor   = [System.Drawing.Color]::FromArgb(125, 207, 255) # #7dcfff

# Codepoint helper (handles both BMP and surrogate-pair emoji)
function U {
    param([int[]]$Codepoints)
    $sb = New-Object System.Text.StringBuilder
    foreach ($cp in $Codepoints) {
        [void]$sb.Append([char]::ConvertFromUtf32($cp))
    }
    return $sb.ToString()
}

# PS 5.1-safe \uXXXX decoder (avoids PS 6+ scriptblock -replace)
function K {
    param([string]$Encoded)
    return [regex]::Replace($Encoded, '\\u([0-9a-fA-F]{4})', {
        param($m)
        return [char][Convert]::ToInt32($m.Groups[1].Value, 16)
    })
}

function Add-Item {
    param(
        [System.Collections.Generic.List[PSObject]]$List,
        [string]$Glyph,
        [string]$Name,
        [string]$Cat,
        [string]$Keywords = ''
    )
    $List.Add([PSCustomObject]@{
        Glyph    = $Glyph
        Name     = $Name
        Category = $Cat
        Search   = ("$Name $Cat $Keywords").ToLowerInvariant()
    })
}

#region Curated Built-in Dataset (Emoji + Nerd Font + Kaomoji)
$AllItems = New-Object System.Collections.Generic.List[PSObject]

# --- Emoji: Smileys & Reactions ---
Add-Item $AllItems (U 0x1F600) 'grinning face'          'emoji' 'smile happy grin'
Add-Item $AllItems (U 0x1F602) 'joy tears'              'emoji' 'laugh lol cry funny'
Add-Item $AllItems (U 0x1F604) 'smile eyes'             'emoji' 'happy grin'
Add-Item $AllItems (U 0x1F609) 'wink'                   'emoji' 'flirt blink'
Add-Item $AllItems (U 0x1F60E) 'sunglasses'             'emoji' 'cool shades'
Add-Item $AllItems (U 0x1F60D) 'heart eyes'             'emoji' 'love adore'
Add-Item $AllItems (U 0x1F914) 'thinking'               'emoji' 'hmm wonder think'
Add-Item $AllItems (U 0x1F92F) 'mind blown'             'emoji' 'explode shock wow'
Add-Item $AllItems (U 0x1F605) 'sweat smile'            'emoji' 'nervous relief phew'
Add-Item $AllItems (U 0x1F62D) 'loudly crying'          'emoji' 'sad sob tears'
Add-Item $AllItems (U 0x1F644) 'eye roll'               'emoji' 'meh sarcastic'
Add-Item $AllItems (U 0x1F923) 'rofl'                   'emoji' 'laugh floor lol'
Add-Item $AllItems (U 0x1F973) 'partying face'          'emoji' 'party celebrate birthday'
Add-Item $AllItems (U 0x1F634) 'sleeping'               'emoji' 'sleep zzz tired'
Add-Item $AllItems (U 0x1F621) 'angry'                  'emoji' 'mad rage'
Add-Item $AllItems (U 0x1F92B) 'shushing'               'emoji' 'quiet secret shh'
Add-Item $AllItems (U 0x1F913) 'nerd face'              'emoji' 'glasses geek smart'
Add-Item $AllItems (U 0x1F928) 'raised eyebrow'         'emoji' 'skeptical sus'

# --- Emoji: Hands & Hearts ---
Add-Item $AllItems (U 0x1F44D) 'thumbs up'              'emoji' 'ok yes like good approve'
Add-Item $AllItems (U 0x1F44E) 'thumbs down'            'emoji' 'no bad dislike'
Add-Item $AllItems (U 0x1F44F) 'clap'                   'emoji' 'applause bravo'
Add-Item $AllItems (U 0x1F64F) 'pray folded hands'      'emoji' 'thanks please'
Add-Item $AllItems (U 0x1F44B) 'wave'                   'emoji' 'hi hello bye'
Add-Item $AllItems (U 0x1F44C) 'ok hand'                'emoji' 'perfect nice'
Add-Item $AllItems (U 0x1F91D) 'handshake'              'emoji' 'deal agree partner'
Add-Item $AllItems (U 0x1F4AA) 'muscle flex'            'emoji' 'strong power'
Add-Item $AllItems (U 0x1F91E) 'crossed fingers'        'emoji' 'luck hope'
Add-Item $AllItems (U 0x2764, 0xFE0F) 'red heart'       'emoji' 'love'
Add-Item $AllItems (U 0x1F499) 'blue heart'             'emoji' 'love tokyo'
Add-Item $AllItems (U 0x1F49C) 'purple heart'           'emoji' 'love'
Add-Item $AllItems (U 0x1F49A) 'green heart'            'emoji' 'love'
Add-Item $AllItems (U 0x1F525) 'fire'                   'emoji' 'lit hot flame'
Add-Item $AllItems (U 0x2728)  'sparkles'               'emoji' 'magic shine star clean'
Add-Item $AllItems (U 0x1F389) 'tada party popper'      'emoji' 'congrats celebrate ship'
Add-Item $AllItems (U 0x1F4AF) 'hundred 100'            'emoji' 'perfect score'
Add-Item $AllItems (U 0x2B50)  'star'                   'emoji' 'fav favorite rate'

# --- Emoji: Dev, Status & Symbols ---
Add-Item $AllItems (U 0x2705)  'check mark button'      'emoji' 'done pass yes ok'
Add-Item $AllItems (U 0x274C)  'cross mark'             'emoji' 'fail no error wrong'
Add-Item $AllItems (U 0x26A0, 0xFE0F) 'warning'         'emoji' 'caution alert'
Add-Item $AllItems (U 0x2139, 0xFE0F) 'info'            'emoji' 'information note'
Add-Item $AllItems (U 0x1F680) 'rocket'                 'emoji' 'launch ship fast deploy'
Add-Item $AllItems (U 0x1F41B) 'bug'                    'emoji' 'issue error debug'
Add-Item $AllItems (U 0x1F527) 'wrench'                 'emoji' 'fix tool config'
Add-Item $AllItems (U 0x1F528) 'hammer'                 'emoji' 'build make'
Add-Item $AllItems (U 0x1F4DD) 'memo'                   'emoji' 'note docs write'
Add-Item $AllItems (U 0x1F4CC) 'pushpin'                'emoji' 'pin save'
Add-Item $AllItems (U 0x1F517) 'link'                   'emoji' 'url chain'
Add-Item $AllItems (U 0x1F512) 'lock'                   'emoji' 'secure private auth'
Add-Item $AllItems (U 0x1F511) 'key'                    'emoji' 'password secret token'
Add-Item $AllItems (U 0x26A1)  'zap lightning'          'emoji' 'fast bolt power electric'
Add-Item $AllItems (U 0x1F4A1) 'light bulb'             'emoji' 'idea tip hint'
Add-Item $AllItems (U 0x1F4E6) 'package'                'emoji' 'box release dep'
Add-Item $AllItems (U 0x1F9EA) 'test tube'              'emoji' 'test experiment qa'
Add-Item $AllItems (U 0x1F50D) 'magnifying glass'       'emoji' 'search find zoom'
Add-Item $AllItems (U 0x23F3)  'hourglass'              'emoji' 'wait pending loading'
Add-Item $AllItems (U 0x1F4BB) 'laptop'                 'emoji' 'code computer dev'
Add-Item $AllItems (U 0x2615)  'coffee'                 'emoji' 'break drink java'
Add-Item $AllItems (U 0x1F3AF) 'target bullseye'        'emoji' 'goal focus hit'
Add-Item $AllItems (U 0x1F4CA) 'bar chart'              'emoji' 'stats metrics graph'
Add-Item $AllItems (U 0x1F5D1, 0xFE0F) 'wastebasket'    'emoji' 'delete trash remove'

# --- Emoji: Arrows & Punctuation ---
Add-Item $AllItems (U 0x2192)  'right arrow'            'emoji' 'arrow next to'
Add-Item $AllItems (U 0x2190)  'left arrow'             'emoji' 'arrow back prev'
Add-Item $AllItems (U 0x2191)  'up arrow'               'emoji' 'arrow'
Add-Item $AllItems (U 0x2193)  'down arrow'             'emoji' 'arrow'
Add-Item $AllItems (U 0x2022)  'bullet dot'             'emoji' 'list point'
Add-Item $AllItems (U 0x2014)  'em dash'                'emoji' 'dash punctuation'
Add-Item $AllItems (U 0x2026)  'ellipsis'               'emoji' 'dots'
Add-Item $AllItems (U 0x2318)  'command key'            'emoji' 'cmd mac'

# --- Nerd Font Glyphs (standard PUA codepoints) ---
Add-Item $AllItems (U 0xF120)  'nf terminal'            'nerd' 'shell cli console'
Add-Item $AllItems (U 0xF489)  'nf oct terminal'        'nerd' 'shell prompt'
Add-Item $AllItems (U 0xE725)  'nf git branch'          'nerd' 'dev git branch'
Add-Item $AllItems (U 0xE729)  'nf git commit'          'nerd' 'dev git commit'
Add-Item $AllItems (U 0xE727)  'nf git merge'           'nerd' 'dev git merge'
Add-Item $AllItems (U 0xF126)  'nf code fork'           'nerd' 'git fork branch'
Add-Item $AllItems (U 0xF09B)  'nf github'              'nerd' 'git repo'
Add-Item $AllItems (U 0xF07B)  'nf folder'              'nerd' 'dir directory'
Add-Item $AllItems (U 0xF07C)  'nf folder open'         'nerd' 'dir directory'
Add-Item $AllItems (U 0xF15B)  'nf file'                'nerd' 'doc document'
Add-Item $AllItems (U 0xF121)  'nf code'                'nerd' 'dev brackets'
Add-Item $AllItems (U 0xF013)  'nf cog gear'            'nerd' 'settings config'
Add-Item $AllItems (U 0xF002)  'nf search'              'nerd' 'find lens'
Add-Item $AllItems (U 0xF00C)  'nf check'               'nerd' 'ok done pass'
Add-Item $AllItems (U 0xF00D)  'nf close times'         'nerd' 'x cancel remove'
Add-Item $AllItems (U 0xF071)  'nf warning'             'nerd' 'alert triangle'
Add-Item $AllItems (U 0xF05A)  'nf info circle'         'nerd' 'information'
Add-Item $AllItems (U 0xF023)  'nf lock'                'nerd' 'security private'
Add-Item $AllItems (U 0xF084)  'nf key'                 'nerd' 'token auth'
Add-Item $AllItems (U 0xF0EA)  'nf clipboard'           'nerd' 'paste copy'
Add-Item $AllItems (U 0xF0C5)  'nf copy'                'nerd' 'duplicate'
Add-Item $AllItems (U 0xF017)  'nf clock'               'nerd' 'time'
Add-Item $AllItems (U 0xF17A)  'nf windows'             'nerd' 'os win'
Add-Item $AllItems (U 0xF17C)  'nf linux'               'nerd' 'os tux'
Add-Item $AllItems (U 0xF179)  'nf apple'               'nerd' 'os mac'
Add-Item $AllItems (U 0xF11B)  'nf gamepad'             'nerd' 'game controller'
Add-Item $AllItems (U 0xF028)  'nf volume high'         'nerd' 'audio sound'
Add-Item $AllItems (U 0xF026)  'nf volume off'          'nerd' 'mute audio'
Add-Item $AllItems (U 0xF1EB)  'nf wifi'                'nerd' 'network wireless'
Add-Item $AllItems (U 0xF240)  'nf battery full'        'nerd' 'power charge'
Add-Item $AllItems (U 0xF0E7)  'nf bolt lightning'      'nerd' 'power fast'
Add-Item $AllItems (U 0xE0B0)  'nf powerline right'     'nerd' 'pl arrow separator'
Add-Item $AllItems (U 0xE0B2)  'nf powerline left'      'nerd' 'pl arrow separator'
Add-Item $AllItems (U 0xE0B4)  'nf powerline round r'   'nerd' 'pl pill separator'
Add-Item $AllItems (U 0xE0B6)  'nf powerline round l'   'nerd' 'pl pill separator'
Add-Item $AllItems (U 0xE718)  'nf nodejs'              'nerd' 'js javascript'
Add-Item $AllItems (U 0xE73C)  'nf python'              'nerd' 'py dev'
Add-Item $AllItems (U 0xE7A8)  'nf rust'                'nerd' 'rs dev'
Add-Item $AllItems (U 0xE627)  'nf go'                  'nerd' 'golang dev'
Add-Item $AllItems (U 0xE62B)  'nf neovim'              'nerd' 'nvim vim editor'
Add-Item $AllItems (U 0xF308)  'nf docker'              'nerd' 'container devops'

# --- Kaomoji ---
Add-Item $AllItems (K '\u00af\\_(\u30c4)_/\u00af') 'shrug' 'kaomoji' 'idk whatever'
Add-Item $AllItems (K '(\u256f\u00b0\u25a1\u00b0)\u256f\ufe35 \u253b\u2501\u253b') 'table flip' 'kaomoji' 'rage angry flip'
Add-Item $AllItems (K '\u252c\u2500\u252c\u30ce( \u00ba _ \u00ba\u30ce)') 'unflip table' 'kaomoji' 'calm fix'
Add-Item $AllItems (K '(\u0361\u00b0 \u035c\u0296 \u0361\u00b0)') 'lenny face' 'kaomoji' 'smirk funny'
Add-Item $AllItems (K '\u0ca0_\u0ca0') 'look of disapproval' 'kaomoji' 'stare serious'
Add-Item $AllItems (K '\u0295\u2022\u1d25\u2022\u0294') 'bear cute' 'kaomoji' 'animal'
Add-Item $AllItems (K '(^\u03c9^)') 'happy cat' 'kaomoji' 'smile cute'
Add-Item $AllItems (K '\u30fd(^\u25bd^)\u30ce') 'wave happy' 'kaomoji' 'hi hello'
Add-Item $AllItems (K '(\uff9f\u2200\uff9f)\u2606') 'sparkle excited' 'kaomoji' 'wow yay'
Add-Item $AllItems '(T_T)' 'crying' 'kaomoji' 'sad tears'
Add-Item $AllItems '(^_^)' 'smile' 'kaomoji' 'happy'
Add-Item $AllItems '(o_O)' 'confused' 'kaomoji' 'what huh'
Add-Item $AllItems '(*_*)' 'amazed' 'kaomoji' 'star eyes'
Add-Item $AllItems (K '(>\u03c9<)') 'shy excited' 'kaomoji' 'cute'
Add-Item $AllItems (K '(\u2727\u03c9\u2727)') 'sparkles joy' 'kaomoji' 'happy magic'
Add-Item $AllItems (K '( \u00b4\u25bd` )\uff89') 'cheerful wave' 'kaomoji' 'hey greeting'
Add-Item $AllItems (K '(\u25cf\u203f\u25cf)') 'soft smile' 'kaomoji' 'cute'
Add-Item $AllItems (K '(-\ufe4f-)zzZ') 'sleepy' 'kaomoji' 'tired nap'
Add-Item $AllItems 'o7' 'salute' 'kaomoji' 'respect aye'
Add-Item $AllItems (K '(\u00ac_\u00ac)') 'side eye' 'kaomoji' 'sus doubt'
#endregion

#region Fuzzy Match & Clipboard Helpers
function Get-FuzzyScore {
    param([string]$Haystack, [string]$Needle)
    if ([string]::IsNullOrEmpty($Needle)) { return 1 }

    $idx = $Haystack.IndexOf($Needle, [System.StringComparison]::Ordinal)
    if ($idx -ge 0) {
        return ($(if ($idx -eq 0) { 200 } else { 100 }) - [Math]::Min($idx, 60))
    }

    $ni = 0; $score = 0; $streak = 0
    for ($hi = 0; $hi -lt $Haystack.Length -and $ni -lt $Needle.Length; $hi++) {
        if ($Haystack[$hi] -eq $Needle[$ni]) {
            $streak++
            $score += (1 + $streak * 2)
            $ni++
        } else {
            $streak = 0
        }
    }
    if ($ni -lt $Needle.Length) { return -1 }
    return $score
}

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
    param([PSObject]$Item)
    if (-not $Item) { return }

    [void](Set-ClipboardSafe -Text $Item.Glyph)
    $Form.Close()
    [System.Windows.Forms.Application]::DoEvents()

    if (-not $NoAutoPaste -and $PrevHwnd -ne [IntPtr]::Zero) {
        Start-Sleep -Milliseconds 60
        try { [void][OmalikeEmojiNative]::SetForegroundWindow($PrevHwnd) } catch { }
        Start-Sleep -Milliseconds 70
        try { [System.Windows.Forms.SendKeys]::SendWait('^v') } catch { }
    }
}
#endregion

$ActiveCat = $Category
$CatOrder  = @('all', 'emoji', 'nerd', 'kaomoji')
$Filtered  = New-Object System.Collections.Generic.List[PSObject]

# Build WinForms UI
$Form = New-Object System.Windows.Forms.Form
$Form.Text            = 'Emoji Picker'
$Form.FormBorderStyle = 'None'
$Form.StartPosition   = 'CenterScreen'
$Form.TopMost         = $true
$Form.ShowInTaskbar   = $false
$Form.KeyPreview      = $true
$Form.BackColor       = $BgColor
$Form.ForeColor       = $FgColor
$Form.ClientSize      = New-Object System.Drawing.Size(560, 446)

$Form.Add_Paint({
    param($s, $e)
    $pen = New-Object System.Drawing.Pen($AccentColor, 1)
    try {
        $e.Graphics.DrawRectangle($pen, 0, 0, $s.ClientSize.Width - 1, $s.ClientSize.Height - 1)
    } finally {
        $pen.Dispose()
    }
})

# Header (draggable)
$Header = New-Object System.Windows.Forms.Panel
$Header.Location  = New-Object System.Drawing.Point(1, 1)
$Header.Size      = New-Object System.Drawing.Size(558, 34)
$Header.BackColor = $BgColor
$Header.Add_MouseDown({
    param($s, $e)
    if ($e.Button -eq 'Left') {
        [void][OmalikeEmojiNative]::ReleaseCapture()
        [void][OmalikeEmojiNative]::SendMessage($Form.Handle, 0xA1, 0x2, 0)
    }
})
$Form.Controls.Add($Header)

$TitleLbl = New-Object System.Windows.Forms.Label
$TitleLbl.Text      = 'GLYPHS'
$TitleLbl.Font      = New-Object System.Drawing.Font('Segoe UI', 9, [System.Drawing.FontStyle]::Bold)
$TitleLbl.ForeColor = $AccentColor
$TitleLbl.Location  = New-Object System.Drawing.Point(14, 9)
$TitleLbl.AutoSize  = $true
$Header.Controls.Add($TitleLbl)

# Category pill buttons
$TabButtons = @{}
$tabX = 96
foreach ($cat in $CatOrder) {
    $btn = New-Object System.Windows.Forms.Label
    $btn.Text      = $cat.ToUpperInvariant()
    $btn.Font      = New-Object System.Drawing.Font('Consolas', 8, [System.Drawing.FontStyle]::Bold)
    $btn.TextAlign = 'MiddleCenter'
    $btn.Location  = New-Object System.Drawing.Point($tabX, 7)
    $btn.Size      = New-Object System.Drawing.Size(68, 20)
    $btn.Cursor    = [System.Windows.Forms.Cursors]::Hand
    $btn.Tag       = $cat
    $btn.Add_Click({
        param($s, $e)
        $script:ActiveCat = [string]$s.Tag
        Update-Tabs
        Update-Filter
        $SearchBox.Focus() | Out-Null
    })
    $Header.Controls.Add($btn)
    $TabButtons[$cat] = $btn
    $tabX += 72
}

$WinEmojiBtn = New-Object System.Windows.Forms.Label
$WinEmojiBtn.Text      = 'Win+. Emoji'
$WinEmojiBtn.Font      = New-Object System.Drawing.Font('Consolas', 7.5, [System.Drawing.FontStyle]::Bold)
$WinEmojiBtn.ForeColor = $CyanColor
$WinEmojiBtn.BackColor = $CardColor
$WinEmojiBtn.TextAlign = 'MiddleCenter'
$WinEmojiBtn.Cursor    = [System.Windows.Forms.Cursors]::Hand
$WinEmojiBtn.Location  = New-Object System.Drawing.Point(398, 7)
$WinEmojiBtn.Size      = New-Object System.Drawing.Size(96, 20)
$WinEmojiBtn.Add_Click({
    $Form.Close()
    [System.Windows.Forms.Application]::DoEvents()
    if ($PrevHwnd -ne [IntPtr]::Zero) {
        try { [void][OmalikeEmojiNative]::SetForegroundWindow($PrevHwnd) } catch { }
    }
    Start-Sleep -Milliseconds 35
    try { [OmalikeEmojiNative]::SendWinPeriod() } catch { }
})
$Header.Controls.Add($WinEmojiBtn)

$CloseBtn = New-Object System.Windows.Forms.Label
$CloseBtn.Text      = 'Esc'
$CloseBtn.Font      = New-Object System.Drawing.Font('Consolas', 8)
$CloseBtn.ForeColor = $MutedColor
$CloseBtn.Cursor    = [System.Windows.Forms.Cursors]::Hand
$CloseBtn.Location  = New-Object System.Drawing.Point(512, 10)
$CloseBtn.AutoSize  = $true
$CloseBtn.Add_Click({ $Form.Close() })
$Header.Controls.Add($CloseBtn)

function Update-Tabs {
    foreach ($cat in $CatOrder) {
        $b = $TabButtons[$cat]
        if ($cat -eq $script:ActiveCat) {
            $b.BackColor = $CardColor
            $b.ForeColor = $AccentColor
        } else {
            $b.BackColor = $BgColor
            $b.ForeColor = $MutedColor
        }
    }
}

# Search bar
$SearchWrap = New-Object System.Windows.Forms.Panel
$SearchWrap.Location  = New-Object System.Drawing.Point(12, 38)
$SearchWrap.Size      = New-Object System.Drawing.Size(536, 36)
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
$SearchBox.Size        = New-Object System.Drawing.Size(494, 22)
$SearchBox.BorderStyle = 'None'
$SearchBox.BackColor   = $CardColor
$SearchBox.ForeColor   = $FgColor
$SearchBox.Font        = New-Object System.Drawing.Font('Consolas', 11)
$SearchWrap.Controls.Add($SearchBox)

# Owner-drawn ListBox
$List = New-Object System.Windows.Forms.ListBox
$List.Location       = New-Object System.Drawing.Point(12, 84)
$List.Size           = New-Object System.Drawing.Size(536, 326)
$List.BackColor      = $BgColor
$List.ForeColor      = $FgColor
$List.BorderStyle    = 'None'
$List.DrawMode       = 'OwnerDrawFixed'
$List.ItemHeight     = 34
$List.IntegralHeight = $false
$Form.Controls.Add($List)

$EmojiFont   = New-Object System.Drawing.Font('Segoe UI Emoji', 12)
$TextFont    = New-Object System.Drawing.Font('Consolas', 9.5)
$CatFont     = New-Object System.Drawing.Font('Consolas', 8)
$BgBrush     = New-Object System.Drawing.SolidBrush($BgColor)
$SelBrush    = New-Object System.Drawing.SolidBrush($SelColor)
$AccentBrush = New-Object System.Drawing.SolidBrush($AccentColor)
$FgBrush     = New-Object System.Drawing.SolidBrush($FgColor)
$MutedBrush  = New-Object System.Drawing.SolidBrush($MutedColor)
$GreenBrush  = New-Object System.Drawing.SolidBrush($GreenColor)
$PurpleBrush = New-Object System.Drawing.SolidBrush($PurpleColor)
$CyanBrush   = New-Object System.Drawing.SolidBrush($CyanColor)

$List.Add_DrawItem({
    param($s, $e)
    if ($e.Index -lt 0 -or $e.Index -ge $Filtered.Count) { return }

    $item   = $Filtered[$e.Index]
    $isSel  = ($e.State -band [System.Windows.Forms.DrawItemState]::Selected) -ne 0
    $g      = $e.Graphics
    $bounds = $e.Bounds

    $g.FillRectangle($(if ($isSel) { $SelBrush } else { $BgBrush }), $bounds)
    if ($isSel) {
        $g.FillRectangle($AccentBrush, $bounds.X, $bounds.Y + 3, 3, $bounds.Height - 6)
    }

    # Glyph column (kaomoji gets wider space and monospace font)
    if ($item.Category -eq 'kaomoji') {
        $gRect = New-Object System.Drawing.RectangleF(($bounds.X + 12), ($bounds.Y + 8), 140, 22)
        $g.DrawString($item.Glyph, $TextFont, $FgBrush, $gRect)
        $nameX = $bounds.X + 160
    } else {
        $gRect = New-Object System.Drawing.RectangleF(($bounds.X + 12), ($bounds.Y + 5), 40, 24)
        $g.DrawString($item.Glyph, $EmojiFont, $FgBrush, $gRect)
        $nameX = $bounds.X + 56
    }

    # Name
    $nameRect = New-Object System.Drawing.RectangleF($nameX, ($bounds.Y + 8), ($bounds.Right - $nameX - 78), 20)
    $sf = New-Object System.Drawing.StringFormat
    $sf.Trimming = 'EllipsisCharacter'
    $sf.FormatFlags = [System.Drawing.StringFormatFlags]::NoWrap
    $g.DrawString($item.Name, $TextFont, $FgBrush, $nameRect, $sf)
    $sf.Dispose()

    # Category tag
    $catBrush = switch ($item.Category) {
        'emoji'   { $GreenBrush }
        'nerd'    { $CyanBrush }
        'kaomoji' { $PurpleBrush }
        default   { $MutedBrush }
    }
    $catRect = New-Object System.Drawing.RectangleF(($bounds.Right - 72), ($bounds.Y + 9), 64, 18)
    $sfCat = New-Object System.Drawing.StringFormat
    $sfCat.Alignment = 'Far'
    $g.DrawString($item.Category, $CatFont, $(if ($isSel) { $catBrush } else { $MutedBrush }), $catRect, $sfCat)
    $sfCat.Dispose()
})

# Footer hint
$Footer = New-Object System.Windows.Forms.Label
$Footer.Text      = 'Enter: Copy & Paste   |   Tab: Category   |   Up/Down: Navigate   |   Esc: Close'
$Footer.Font      = New-Object System.Drawing.Font('Consolas', 8)
$Footer.ForeColor = $MutedColor
$Footer.Location  = New-Object System.Drawing.Point(14, 418)
$Footer.Size      = New-Object System.Drawing.Size(532, 18)
$Form.Controls.Add($Footer)

function Update-Filter {
    $q = $SearchBox.Text.Trim().ToLowerInvariant()
    $List.BeginUpdate()
    try {
        $Filtered.Clear()
        $List.Items.Clear()

        $scored = New-Object System.Collections.Generic.List[PSObject]
        foreach ($item in $AllItems) {
            if ($script:ActiveCat -ne 'all' -and $item.Category -ne $script:ActiveCat) {
                continue
            }
            $score = Get-FuzzyScore -Haystack $item.Search -Needle $q
            if ($score -ge 0) {
                $scored.Add([PSCustomObject]@{ Score = $score; Item = $item })
            }
        }

        if ([string]::IsNullOrEmpty($q)) {
            foreach ($s in $scored) { $Filtered.Add($s.Item) }
        } else {
            foreach ($s in ($scored | Sort-Object -Property Score -Descending)) { $Filtered.Add($s.Item) }
        }

        for ($i = 0; $i -lt $Filtered.Count; $i++) {
            [void]$List.Items.Add($i)
        }
        if ($Filtered.Count -gt 0) {
            $List.SelectedIndex = 0
        }
    } finally {
        $List.EndUpdate()
    }
}

$SearchBox.Add_TextChanged({ Update-Filter })

$List.Add_DoubleClick({
    if ($List.SelectedIndex -ge 0 -and $List.SelectedIndex -lt $Filtered.Count) {
        Select-AndPaste -Item $Filtered[$List.SelectedIndex]
    }
})

$Form.Add_KeyDown({
    param($s, $e)

    if ($e.KeyCode -eq 'Escape') {
        $e.SuppressKeyPress = $true
        $Form.Close()
        return
    }
    if ($e.KeyCode -eq 'Return') {
        $e.SuppressKeyPress = $true
        if ($List.SelectedIndex -ge 0 -and $List.SelectedIndex -lt $Filtered.Count) {
            Select-AndPaste -Item $Filtered[$List.SelectedIndex]
        }
        return
    }
    if ($e.KeyCode -eq 'Tab') {
        $e.SuppressKeyPress = $true
        $idx = [Array]::IndexOf($CatOrder, $script:ActiveCat)
        $next = ($idx + 1) % $CatOrder.Count
        $script:ActiveCat = $CatOrder[$next]
        Update-Tabs
        Update-Filter
        return
    }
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
})

$Form.Add_Shown({
    Update-Tabs
    Update-Filter
    $Form.Activate()
    $SearchBox.Focus() | Out-Null
})

$Form.Add_FormClosed({
    $EmojiFont.Dispose()
    $TextFont.Dispose()
    $CatFont.Dispose()
    $BgBrush.Dispose()
    $SelBrush.Dispose()
    $AccentBrush.Dispose()
    $FgBrush.Dispose()
    $MutedBrush.Dispose()
    $GreenBrush.Dispose()
    $PurpleBrush.Dispose()
    $CyanBrush.Dispose()
})

try {
    [void]$Form.ShowDialog()
} finally {
    $Form.Dispose()
}
