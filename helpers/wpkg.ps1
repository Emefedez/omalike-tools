<#
.SYNOPSIS
    wpkg - unified package manager that tries winget first and falls back to WSL.
.DESCRIPTION
    Resolves package aliases via packages.tsv (if present next to this script).
    When a package is not available in winget (or --wsl-only is passed), it
    installs/searches/updates/removes it inside the default WSL distro using
    whichever Linux package manager is installed (pacman, dnf, apt-get, zypper, apk).
.EXAMPLE
    wpkg install neovim nmap tcpdump
    wpkg install --dry-run sshpass
    wpkg search ripgrep
    wpkg which wireshark
    wpkg update
#>
[CmdletBinding()]
param(
    [Parameter(ValueFromRemainingArguments = $true)]
    [string[]]$ArgsList
)

$ErrorActionPreference = 'Stop'

$ScriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$ManifestPath = Join-Path $ScriptDir 'packages.tsv'
if (-not (Test-Path $ManifestPath)) {
    $AltManifest = Join-Path $env:USERPROFILE '.config\omarchy-setup\packages.tsv'
    if (Test-Path $AltManifest) { $ManifestPath = $AltManifest }
}

function Show-Usage {
    @"
wpkg - 5-tier package manager (winget -> choco -> scoop -> github -> WSL)

Usage:
  wpkg ui                         Interactive package searcher & installer
  wpkg install [flags] <pkg...>   Install via winget/choco/scoop/github; fall back to WSL
  wpkg search  [flags] <query>    Search winget, choco, scoop, github, and WSL
  wpkg update  [flags] [pkg]      Upgrade winget packages and WSL packages
  wpkg remove  [flags] <pkg...>   Uninstall from winget (or WSL if missing)
  wpkg list                       List installed packages (winget + WSL summary)
  wpkg which   [flags] <pkg>      Show whether <pkg> resolves to winget or WSL

Flags:
  --dry-run        Print commands without executing them
  --wsl-only       Skip winget and use WSL directly
  --winget-only    Do not fall back to WSL
  --exact          Use exact matching when searching winget
  --force          Reinstall even if already installed
  --distro <name>  Target a specific WSL distro
  -h, --help       Show this help
"@
}

# Parse flags and positional arguments
$DryRun = $false
$WslOnly = $false
$WingetOnly = $false
$Exact = $false
$Force = $false
$Distro = $null
$Positionals = New-Object System.Collections.Generic.List[string]

for ($i = 0; $i -lt $ArgsList.Count; $i++) {
    $a = $ArgsList[$i]
    switch ($a) {
        '--dry-run'     { $DryRun = $true }
        '--wsl-only'    { $WslOnly = $true }
        '--winget-only' { $WingetOnly = $true }
        '--exact'       { $Exact = $true }
        '--force'       { $Force = $true }
        '--distro'      {
            if ($i + 1 -ge $ArgsList.Count) { throw '--distro requires a distro name' }
            $i++
            $Distro = $ArgsList[$i]
        }
        '-h'            { Show-Usage; exit 0 }
        '--help'        { Show-Usage; exit 0 }
        default         { $Positionals.Add($a) }
    }
}

if ($WslOnly -and $WingetOnly) {
    Write-Error 'Cannot combine --wsl-only and --winget-only.'
    exit 2
}

if ($Positionals.Count -eq 0) {
    Show-Usage
    exit 2
}

$Command = $Positionals[0].ToLowerInvariant()
$Targets = @()
if ($Positionals.Count -gt 1) {
    $Targets = $Positionals.GetRange(1, $Positionals.Count - 1).ToArray()
}

function Load-Manifest {
    $map = @{}
    if (-not (Test-Path $ManifestPath)) { return $map }
    foreach ($line in Get-Content $ManifestPath) {
        $trim = $line.Trim()
        if (-not $trim -or $trim.StartsWith('#')) { continue }
        $parts = $trim -split "`t"
        if ($parts.Count -lt 3) { continue }
        $alias = $parts[0].Trim().ToLowerInvariant()
        $wingetId = $parts[1].Trim()
        $wslPkg = $parts[2].Trim()
        $map[$alias] = [pscustomobject]@{
            Alias    = $alias
            WingetId = if ($wingetId -eq '-') { $null } else { $wingetId }
            WslPkg   = if ($wslPkg -eq '-') { $null } else { $wslPkg }
        }
    }
    return $map
}

$Manifest = Load-Manifest

function Test-WingetAvailable {
    return [bool](Get-Command winget -ErrorAction SilentlyContinue)
}

function Test-WslAvailable {
    return [bool](Get-Command wsl -ErrorAction SilentlyContinue)
}

function Invoke-WslShell {
    param([string]$ShellCmd)
    $wslArgs = @()
    if ($Distro) { $wslArgs += @('-d', $Distro) }
    $wslArgs += @('--', 'sh', '-lc', $ShellCmd)
    if ($DryRun) {
        Write-Host "[dry-run] wsl $($wslArgs -join ' ')"
        return 0
    }
    & wsl @wslArgs
    return $LASTEXITCODE
}

function Get-WslPkgManager {
    if (-not (Test-WslAvailable)) { return $null }
    $probe = 'if command -v pacman >/dev/null 2>&1; then echo pacman; elif command -v dnf >/dev/null 2>&1; then echo dnf; elif command -v apt-get >/dev/null 2>&1; then echo apt; elif command -v zypper >/dev/null 2>&1; then echo zypper; elif command -v apk >/dev/null 2>&1; then echo apk; else echo none; fi'
    $wslArgs = @()
    if ($Distro) { $wslArgs += @('-d', $Distro) }
    $wslArgs += @('--', 'sh', '-lc', $probe)
    $out = & wsl @wslArgs 2>$null
    if ($LASTEXITCODE -ne 0 -or -not $out) { return $null }
    $pm = ($out | Select-Object -First 1).Trim()
    if ($pm -eq 'none') { return $null }
    return $pm
}

function Resolve-Package {
    param([string]$Name)
    $key = $Name.ToLowerInvariant()
    if ($Manifest.ContainsKey($key)) {
        return $Manifest[$key]
    }
    return [pscustomobject]@{
        Alias    = $Name
        WingetId = $Name
        WslPkg   = $Name
    }
}

function Test-WingetHasPackage {
    param([string]$Id)
    if (-not $Id -or -not (Test-WingetAvailable)) { return $false }
    $argsCheck = @('search', '--id', $Id, '--exact', '--accept-source-agreements')
    $out = & winget @argsCheck 2>$null
    if ($LASTEXITCODE -eq 0 -and ($out -join "`n") -match [regex]::Escape($Id)) {
        return $true
    }
    if (-not $Exact) {
        $argsName = @('search', '--name', $Id, '--exact', '--accept-source-agreements')
        $out2 = & winget @argsName 2>$null
        if ($LASTEXITCODE -eq 0 -and ($out2 -join "`n") -match [regex]::Escape($Id)) {
            return $true
        }
    }
    return $false
}

function Test-WingetInstalled {
    param([string]$Id)
    if (-not $Id -or -not (Test-WingetAvailable)) { return $false }
    $out = & winget list --id $Id --exact --accept-source-agreements 2>$null
    return ($LASTEXITCODE -eq 0 -and ($out -join "`n") -match [regex]::Escape($Id))
}

function Test-WslInstalled {
    param([string]$Pkg)
    $pm = Get-WslPkgManager
    if (-not $pm) { return $false }
    $quoted = "'" + ($Pkg -replace "'", "'`"'`"'") + "'"
    switch ($pm) {
        'pacman' { $probe = "pacman -Q $quoted >/dev/null 2>&1" }
        'dnf'    { $probe = "rpm -q $quoted >/dev/null 2>&1" }
        'apt'    { $probe = "dpkg-query -W -f='`${Status}' $quoted 2>/dev/null | grep -q 'install ok installed'" }
        'zypper' { $probe = "rpm -q $quoted >/dev/null 2>&1" }
        'apk'    { $probe = "apk info -e $quoted >/dev/null 2>&1" }
        default  { return $false }
    }
    $wslArgs = @()
    if ($Distro) { $wslArgs += @('-d', $Distro) }
    $wslArgs += @('--', 'sh', '-lc', $probe)
    & wsl @wslArgs 2>$null
    return ($LASTEXITCODE -eq 0)
}

function Invoke-WingetInstall {
    param([string]$Id)
    $wArgs = @('install', '--id', $Id, '--exact', '--accept-package-agreements', '--accept-source-agreements')
    if ($DryRun) {
        Write-Host "[dry-run] winget $($wArgs -join ' ')"
        return 0
    }
    & winget @wArgs
    return $LASTEXITCODE
}

function Invoke-WslInstall {
    param([string]$Pkg)
    $pm = Get-WslPkgManager
    if (-not $pm) {
        if ($DryRun) {
            Write-Host "[dry-run] wsl <auto-pm> install $Pkg"
            return 0
        }
        Write-Error "No usable WSL distro / Linux package manager found for '$Pkg'."
        return 1
    }
    $quoted = "'" + ($Pkg -replace "'", "'`"'`"'") + "'"
    $rootRun = 'if [ "$(id -u)" -eq 0 ]; then R=""; elif command -v sudo >/dev/null 2>&1; then R="sudo"; else echo "[wpkg] Need root or sudo inside WSL" >&2; exit 1; fi'
    switch ($pm) {
        'pacman' { $cmd = "$rootRun; [ -f /var/lib/pacman/sync/core.db ] || `$R pacman -Sy; `$R pacman -S --needed --noconfirm $quoted" }
        'dnf'    { $cmd = "$rootRun; `$R dnf install -y $quoted" }
        'apt'    { $cmd = "$rootRun; `$R apt-get update && `$R apt-get install -y $quoted" }
        'zypper' { $cmd = "$rootRun; `$R zypper install -y $quoted" }
        'apk'    { $cmd = "$rootRun; `$R apk add $quoted" }
        default  { Write-Error "Unsupported WSL package manager: $pm"; return 1 }
    }
    Write-Host "[wpkg] WSL ($pm) -> $Pkg" -ForegroundColor Cyan
    return (Invoke-WslShell $cmd)
}

function Invoke-WslRemove {
    param([string]$Pkg)
    $pm = Get-WslPkgManager
    if (-not $pm) {
        if ($DryRun) {
            Write-Host "[dry-run] wsl <auto-pm> remove $Pkg"
            return 0
        }
        Write-Error "No usable WSL distro / Linux package manager found for '$Pkg'."
        return 1
    }
    $quoted = "'" + ($Pkg -replace "'", "'`"'`"'") + "'"
    $rootRun = 'if [ "$(id -u)" -eq 0 ]; then R=""; elif command -v sudo >/dev/null 2>&1; then R="sudo"; else echo "[wpkg] Need root or sudo inside WSL" >&2; exit 1; fi'
    switch ($pm) {
        'pacman' { $cmd = "$rootRun; `$R pacman -Rns $quoted" }
        'dnf'    { $cmd = "$rootRun; `$R dnf remove -y $quoted" }
        'apt'    { $cmd = "$rootRun; `$R apt-get remove -y $quoted" }
        'zypper' { $cmd = "$rootRun; `$R zypper remove -y $quoted" }
        'apk'    { $cmd = "$rootRun; `$R apk del $quoted" }
        default  { Write-Error "Unsupported WSL package manager: $pm"; return 1 }
    }
    return (Invoke-WslShell $cmd)
}

$ExitCode = 0

function Test-ChocoAvailable { return [bool](Get-Command choco -ErrorAction SilentlyContinue) }
function Test-ScoopAvailable { return [bool](Get-Command scoop -ErrorAction SilentlyContinue) }

function Invoke-ChocoInstall {
    param([string]$Pkg)
    if ($DryRun) { Write-Host "[dry-run] choco install -y $Pkg"; return 0 }
    & choco install -y $Pkg
    return $LASTEXITCODE
}

function Invoke-ScoopInstall {
    param([string]$Pkg)
    if ($DryRun) { Write-Host "[dry-run] scoop install $Pkg"; return 0 }
    & scoop install $Pkg
    return $LASTEXITCODE
}

function Find-GitHubRelease {
    param([string]$Query)
    $headers = @{ 'User-Agent' = 'wpkg-omarchy' }
    try {
        if ($Query -match '^[^/\s]+/[^/\s]+$') {
            $repo = $Query
        } else {
            $sr = Invoke-RestMethod -Uri ("https://api.github.com/search/repositories?q=" + [uri]::EscapeDataString($Query) + "&per_page=3") -Headers $headers -TimeoutSec 6
            if (-not $sr.items -or $sr.items.Count -eq 0) { return $null }
            $repo = $sr.items[0].full_name
        }
        $rel = Invoke-RestMethod -Uri "https://api.github.com/repos/$repo/releases/latest" -Headers $headers -TimeoutSec 6
        $winAssets = @($rel.assets | Where-Object { $_.name -match '\.(exe|msi|zip)$' -and $_.name -notmatch '(arm64|aarch64|linux|darwin|macos|osx)' })
        $asset = $winAssets | Where-Object { $_.name -match '(win|windows).*(x86_64|x64|amd64)|(x86_64|x64|amd64).*(win|windows)' } | Select-Object -First 1
        if (-not $asset) { $asset = $winAssets | Where-Object { $_.name -match '(x86_64|x64|amd64)' } | Select-Object -First 1 }
        if (-not $asset) { $asset = $winAssets | Where-Object { $_.name -match '(win|windows)' } | Select-Object -First 1 }
        return [pscustomobject]@{ Repo = $repo; Tag = $rel.tag_name; Asset = $asset; Url = $rel.html_url }
    } catch { return $null }
}

function Search-AllSources {
    param([string]$Query)
    $results = New-Object System.Collections.Generic.List[object]
    $hasWinget = Test-WingetAvailable
    $hasChoco  = Test-ChocoAvailable
    $hasScoop  = Test-ScoopAvailable
    $hasWsl    = Test-WslAvailable
    $pool = [runspacefactory]::CreateRunspacePool(1, 4)
    $pool.Open()
    $tasks = @()

    if (-not $WslOnly -and $hasWinget) {
        $ps = [powershell]::Create()
        $ps.RunspacePool = $pool
        [void]$ps.AddScript({
            param($q, $exact)
            $argsList = @('search', $q, '--accept-source-agreements', '--count', '15')
            if ($exact) { $argsList += '--exact' }
            $lines = @(& winget @argsList 2>$null)
            $items = @()
            $sepIdx = -1
            for ($i = 0; $i -lt $lines.Count; $i++) {
                if ($lines[$i] -match '^-{5,}$') { $sepIdx = $i; break }
            }
            if ($sepIdx -gt 0) {
                $hdr = $lines[$sepIdx - 1]
                $idPos = $hdr.IndexOf('Id')
                $verPos = $hdr.IndexOf('Version')
                if ($idPos -gt 0) {
                    for ($i = $sepIdx + 1; $i -lt $lines.Count; $i++) {
                        $ln = $lines[$i]
                        if (-not $ln -or $ln.Length -le $idPos) { continue }
                        $name = $ln.Substring(0, [Math]::Min($idPos, $ln.Length)).Trim()
                        if ($verPos -gt $idPos) {
                            $id = $ln.Substring($idPos, [Math]::Min($verPos - $idPos, $ln.Length - $idPos)).Trim()
                            $ver = if ($ln.Length -gt $verPos) { ($ln.Substring($verPos).Trim() -split '\s+')[0] } else { '' }
                        } else {
                            $id = ($ln.Substring($idPos).Trim() -split '\s+')[0]
                            $ver = ''
                        }
                        if ($id -and $id -notmatch '[\u2026]') {
                            $items += [pscustomobject]@{ Source = 'winget'; Name = $name; Id = $id; Version = $ver }
                        }
                    }
                }
            }
            return $items
        }).AddArgument($Query).AddArgument($Exact)
        $tasks += @{ PS = $ps; Handle = $ps.BeginInvoke() }
    }

    if (-not $WslOnly -and -not $WingetOnly) {
        $ps = [powershell]::Create()
        $ps.RunspacePool = $pool
        [void]$ps.AddScript({
            param($q)
            $headers = @{ 'User-Agent' = 'wpkg-omarchy' }
            $items = @()
            try {
                $sr = Invoke-RestMethod -Uri ("https://api.github.com/search/repositories?q=" + [uri]::EscapeDataString($q) + "&per_page=3") -Headers $headers -TimeoutSec 5
                foreach ($repoItem in $sr.items) {
                    $repo = $repoItem.full_name
                    $rel = $null
                    try { $rel = Invoke-RestMethod -Uri "https://api.github.com/repos/$repo/releases/latest" -Headers $headers -TimeoutSec 4 } catch { continue }
                    $winAssets = @($rel.assets | Where-Object { $_.name -match '\.(exe|msi|zip)$' -and $_.name -notmatch '(arm64|aarch64|linux|darwin|macos|osx)' })
                    $asset = $winAssets | Where-Object { $_.name -match '(win|windows).*(x86_64|x64|amd64)|(x86_64|x64|amd64).*(win|windows)' } | Select-Object -First 1
                    if (-not $asset) { $asset = $winAssets | Where-Object { $_.name -match '(x86_64|x64|amd64)' } | Select-Object -First 1 }
                    if ($asset) {
                        $items += [pscustomobject]@{ Source = 'github'; Name = $repo; Id = $repo; Version = "$($rel.tag_name) ($($asset.name))"; AssetUrl = $asset.browser_download_url; AssetName = $asset.name }
                    }
                }
            } catch {}
            return $items
        }).AddArgument($Query)
        $tasks += @{ PS = $ps; Handle = $ps.BeginInvoke() }
    }

    if (-not $WingetOnly -and $hasWsl) {
        $ps = [powershell]::Create()
        $ps.RunspacePool = $pool
        [void]$ps.AddScript({
            param($q, $distro)
            $items = @()
            $wslArgs = @()
            if ($distro) { $wslArgs += @('-d', $distro) }
            $qq = "'" + ($q -replace "'", "'`"'`"'") + "'"
            $probe = "if command -v pacman >/dev/null 2>&1; then [ -f /var/lib/pacman/sync/core.db ] && pacman -Ss $qq 2>/dev/null | head -n 20; elif command -v apt-cache >/dev/null 2>&1; then apt-cache search $qq 2>/dev/null | head -n 10; fi"
            $out = @(& wsl @wslArgs -- sh -lc $probe 2>$null)
            for ($i = 0; $i -lt $out.Count; $i++) {
                $ln = $out[$i]
                if ($ln -match '^[a-z0-9_-]+/(\S+)\s+(\S+)') {
                    $pkg = $Matches[1]; $ver = $Matches[2]
                    $desc = if ($i + 1 -lt $out.Count -and $out[$i + 1] -match '^\s+') { $out[$i + 1].Trim() } else { '' }
                    $items += [pscustomobject]@{ Source = 'wsl'; Name = $desc; Id = $pkg; Version = $ver }
                } elseif ($ln -match '^(\S+)\s+-\s+(.+)$') {
                    $items += [pscustomobject]@{ Source = 'wsl'; Name = $Matches[2].Trim(); Id = $Matches[1]; Version = '' }
                }
            }
            return $items
        }).AddArgument($Query).AddArgument($Distro)
        $tasks += @{ PS = $ps; Handle = $ps.BeginInvoke() }
    }

    foreach ($t in $tasks) {
        try {
            $out = $t.PS.EndInvoke($t.Handle)
            foreach ($x in $out) { if ($x) { $results.Add($x) } }
        } catch {}
        $t.PS.Dispose()
    }
    $pool.Close()
    $pool.Dispose()
    return $results
}

switch ($Command) {
    'ui' {
        Write-Host 'wpkg interactive searcher (parallel: winget + github + WSL)' -ForegroundColor Cyan
        Write-Host 'Type a query to search, a number to install, "i <pkg>" to install directly, or "q" to quit.' -ForegroundColor DarkGray
        while ($true) {
            Write-Host ''
            $line = Read-Host 'wpkg>'
            if (-not $line) { continue }
            $trim = $line.Trim()
            if ($trim -in @('q', 'quit', 'exit')) { break }
            if ($trim -match '^(?:i|install)\s+(.+)$') {
                $pkgName = $Matches[1].Trim()
                & $MyInvocation.MyCommand.Path install $pkgName
                continue
            }
            Write-Host "Searching '$trim'..." -ForegroundColor DarkGray
            $sw = [System.Diagnostics.Stopwatch]::StartNew()
            $hits = Search-AllSources $trim
            $sw.Stop()
            if ($hits.Count -eq 0) {
                Write-Host "No matches found ($('{0:0.0}' -f $sw.Elapsed.TotalSeconds)s)." -ForegroundColor Yellow
                continue
            }
            Write-Host ("Found {0} results in {1:0.0}s:" -f $hits.Count, $sw.Elapsed.TotalSeconds) -ForegroundColor Green
            for ($i = 0; $i -lt $hits.Count; $i++) {
                $h = $hits[$i]
                $srcColor = switch ($h.Source) { 'winget' { 'Green' } 'github' { 'Magenta' } 'wsl' { 'Yellow' } default { 'Cyan' } }
                Write-Host ("  [{0,2}] " -f ($i + 1)) -NoNewline -ForegroundColor White
                Write-Host ("{0,-6} " -f $h.Source) -NoNewline -ForegroundColor $srcColor
                $label = if ($h.Name) { "$($h.Id) - $($h.Name)" } else { $h.Id }
                if ($label.Length -gt 62) { $label = $label.Substring(0, 59) + '...' }
                Write-Host ("{0,-62} {1}" -f $label, $h.Version)
            }
            Write-Host ''
            $pick = Read-Host 'Pick # to install (Enter to search again, q to quit)'
            if (-not $pick) { continue }
            if ($pick.Trim() -in @('q', 'quit', 'exit')) { break }
            $idx = 0
            if ([int]::TryParse($pick.Trim(), [ref]$idx) -and $idx -ge 1 -and $idx -le $hits.Count) {
                $sel = $hits[$idx - 1]
                switch ($sel.Source) {
                    'winget' {
                        Write-Host "[wpkg] winget -> $($sel.Id)" -ForegroundColor Green
                        [void](Invoke-WingetInstall $sel.Id)
                    }
                    'github' {
                        Write-Host "[wpkg] github -> $($sel.Id) $($sel.Version)" -ForegroundColor Magenta
                        $dl = Join-Path $env:USERPROFILE "Downloads\$($sel.AssetName)"
                        Invoke-WebRequest -Uri $sel.AssetUrl -OutFile $dl -UseBasicParsing
                        Write-Host "[wpkg] Downloaded to $dl" -ForegroundColor Green
                        if ($dl -match '\.(exe|msi)$') { Start-Process -FilePath $dl }
                    }
                    'wsl' {
                        [void](Invoke-WslInstall $sel.Id)
                    }
                }
            } else {
                & $MyInvocation.MyCommand.Path install $pick.Trim()
            }
        }
    }
    'which' {
        if ($Targets.Count -ne 1) { Write-Error 'Usage: wpkg which <pkg>'; exit 2 }
        $spec = Resolve-Package $Targets[0]
        if (-not $WslOnly -and $spec.WingetId -and (Test-WingetHasPackage $spec.WingetId)) {
            Write-Host "winget:$($spec.WingetId)"
        } elseif (-not $WingetOnly -and $spec.WslPkg -and (Test-WslAvailable)) {
            Write-Host "wsl:$($spec.WslPkg)"
        } else {
            Write-Error "Not found: $($Targets[0])"
            exit 1
        }
    }
    'install' {
        if ($Targets.Count -eq 0) { Write-Error 'Usage: wpkg install <pkg...>'; exit 2 }
        foreach ($name in $Targets) {
            $spec = Resolve-Package $name
            if (-not $Force) {
                if (-not $WslOnly -and $spec.WingetId -and (Test-WingetInstalled $spec.WingetId)) {
                    Write-Host "[skip] Already installed via winget: $($spec.WingetId)" -ForegroundColor DarkGray
                    continue
                }
                if (-not $WingetOnly -and $spec.WslPkg -and (Test-WslInstalled $spec.WslPkg)) {
                    Write-Host "[skip] Already installed in WSL: $($spec.WslPkg)" -ForegroundColor DarkGray
                    continue
                }
            }
            $usedWinget = $false
            if (-not $WslOnly -and $spec.WingetId) {
                if (Test-WingetHasPackage $spec.WingetId) {
                    Write-Host "[wpkg] winget -> $($spec.WingetId)" -ForegroundColor Green
                    $rc = Invoke-WingetInstall $spec.WingetId
                    if ($rc -ne 0) { $ExitCode = $rc }
                    $usedWinget = $true
                }
            }
            if (-not $usedWinget) {
                if ($WingetOnly) {
                    Write-Error "[wpkg] Not found in winget (and --winget-only set): $name"
                    $ExitCode = 1
                    continue
                }
                $installed = $false
                if (-not $WslOnly -and (Test-ChocoAvailable)) {
                    $cOut = & choco search $name --exact --limit-output 2>$null
                    if ($LASTEXITCODE -eq 0 -and ($cOut -join "`n") -match ("^" + [regex]::Escape($name) + "\|")) {
                        Write-Host "[wpkg] choco -> $name" -ForegroundColor Cyan
                        $rc = Invoke-ChocoInstall $name
                        if ($rc -ne 0) { $ExitCode = $rc }
                        $installed = $true
                    }
                }
                if (-not $installed -and -not $WslOnly -and (Test-ScoopAvailable)) {
                    $sOut = & scoop search $name 2>$null
                    if ($LASTEXITCODE -eq 0 -and ($sOut -join "`n") -match ("\b" + [regex]::Escape($name) + "\b")) {
                        Write-Host "[wpkg] scoop -> $name" -ForegroundColor Cyan
                        $rc = Invoke-ScoopInstall $name
                        if ($rc -ne 0) { $ExitCode = $rc }
                        $installed = $true
                    }
                }
                if (-not $installed -and -not $WslOnly) {
                    $gh = Find-GitHubRelease $name
                    if ($gh -and $gh.Asset) {
                        Write-Host "[wpkg] github -> $($gh.Repo) $($gh.Tag): $($gh.Asset.name)" -ForegroundColor Magenta
                        Write-Host "       $($gh.Asset.browser_download_url)" -ForegroundColor DarkGray
                        if (-not $DryRun) {
                            $dl = Join-Path $env:USERPROFILE "Downloads\$($gh.Asset.name)"
                            Invoke-WebRequest -Uri $gh.Asset.browser_download_url -OutFile $dl -UseBasicParsing
                            Write-Host "[wpkg] Downloaded to $dl" -ForegroundColor Green
                            if ($dl -match '\.(exe|msi)$') { Start-Process -FilePath $dl }
                        }
                        $installed = $true
                    }
                }
                if (-not $installed) {
                    if (-not $spec.WslPkg) {
                        Write-Error "[wpkg] No match in winget/choco/scoop/github and no WSL fallback defined for: $name"
                        $ExitCode = 1
                        continue
                    }
                    Write-Host "[wpkg] Falling back to WSL: $($spec.WslPkg)" -ForegroundColor Yellow
                    $rc = Invoke-WslInstall $spec.WslPkg
                    if ($rc -ne 0) { $ExitCode = $rc }
                }
            }
        }
    }
    'remove' {
        if ($Targets.Count -eq 0) { Write-Error 'Usage: wpkg remove <pkg...>'; exit 2 }
        foreach ($name in $Targets) {
            $spec = Resolve-Package $name
            $removed = $false
            if (-not $WslOnly -and $spec.WingetId -and (Test-WingetAvailable)) {
                if ($DryRun) {
                    Write-Host "[dry-run] winget uninstall --id $($spec.WingetId) --exact"
                    $removed = $true
                } else {
                    & winget uninstall --id $spec.WingetId --exact --accept-source-agreements
                    if ($LASTEXITCODE -eq 0) { $removed = $true }
                }
            }
            if (-not $removed -and -not $WingetOnly -and $spec.WslPkg) {
                $rc = Invoke-WslRemove $spec.WslPkg
                if ($rc -ne 0) { $ExitCode = $rc }
            }
        }
    }
    'search' {
        if ($Targets.Count -eq 0) { Write-Error 'Usage: wpkg search <query>'; exit 2 }
        $query = $Targets -join ' '
        if (-not $WslOnly -and (Test-WingetAvailable)) {
            Write-Host '=== 1. winget ===' -ForegroundColor Green
            $sArgs = @('search', $query, '--accept-source-agreements')
            if ($Exact) { $sArgs += '--exact' }
            if ($DryRun) { Write-Host "[dry-run] winget $($sArgs -join ' ')" }
            else { & winget @sArgs }
        }
        if (-not $WslOnly -and -not $WingetOnly -and (Test-ChocoAvailable)) {
            Write-Host '=== 2. choco ===' -ForegroundColor Cyan
            & choco search $query --limit-output
        }
        if (-not $WslOnly -and -not $WingetOnly -and (Test-ScoopAvailable)) {
            Write-Host '=== 3. scoop ===' -ForegroundColor Cyan
            & scoop search $query
        }
        if (-not $WslOnly -and -not $WingetOnly) {
            Write-Host '=== 4. github ===' -ForegroundColor Magenta
            $gh = Find-GitHubRelease $query
            if ($gh) {
                $assetInfo = if ($gh.Asset) { $gh.Asset.name } else { '(no win asset)' }
                Write-Host "  $($gh.Repo) $($gh.Tag)  $assetInfo  $($gh.Url)"
            } else {
                Write-Host '  (no release match)' -ForegroundColor DarkGray
            }
        }
        if (-not $WingetOnly -and (Test-WslAvailable)) {
            $pm = Get-WslPkgManager
            if ($pm) {
                Write-Host "=== 5. WSL ($pm) ===" -ForegroundColor Yellow
                $q = "'" + ($query -replace "'", "'`"'`"'") + "'"
                switch ($pm) {
                    'pacman' { $cmd = "[ -f /var/lib/pacman/sync/core.db ] || echo '[wpkg] pacman db missing (run: pacman -Sy in WSL)'; pacman -Ss $q" }
                    'dnf'    { $cmd = "dnf search $q" }
                    'apt'    { $cmd = "apt-cache search $q" }
                    'zypper' { $cmd = "zypper search $q" }
                    'apk'    { $cmd = "apk search $q" }
                }
                [void](Invoke-WslShell $cmd)
            }
        }
    }
    'update' {
        if (-not $WslOnly -and (Test-WingetAvailable)) {
            Write-Host '=== winget upgrade ===' -ForegroundColor Green
            if ($Targets.Count -gt 0) {
                foreach ($name in $Targets) {
                    $spec = Resolve-Package $name
                    if ($spec.WingetId) {
                        $uArgs = @('upgrade', '--id', $spec.WingetId, '--exact', '--accept-package-agreements', '--accept-source-agreements')
                        if ($DryRun) { Write-Host "[dry-run] winget $($uArgs -join ' ')" }
                        else { & winget @uArgs }
                    }
                }
            } else {
                $uArgs = @('upgrade', '--all', '--accept-package-agreements', '--accept-source-agreements')
                if ($DryRun) { Write-Host "[dry-run] winget $($uArgs -join ' ')" }
                else { & winget @uArgs }
            }
        }
        if (-not $WingetOnly -and (Test-WslAvailable)) {
            $pm = Get-WslPkgManager
            if ($pm) {
                Write-Host "=== WSL ($pm) upgrade ===" -ForegroundColor Cyan
                switch ($pm) {
                    'pacman' { $cmd = 'if [ "$(id -u)" -eq 0 ]; then pacman -Syu; elif command -v sudo >/dev/null 2>&1; then sudo pacman -Syu; else echo "[wpkg] Need root or sudo inside WSL" >&2; exit 1; fi' }
                    'dnf'    { $cmd = 'if [ "$(id -u)" -eq 0 ]; then dnf upgrade -y; elif command -v sudo >/dev/null 2>&1; then sudo dnf upgrade -y; else echo "[wpkg] Need root or sudo inside WSL" >&2; exit 1; fi' }
                    'apt'    { $cmd = 'if [ "$(id -u)" -eq 0 ]; then apt-get update && apt-get upgrade -y; elif command -v sudo >/dev/null 2>&1; then sudo apt-get update && sudo apt-get upgrade -y; else echo "[wpkg] Need root or sudo inside WSL" >&2; exit 1; fi' }
                    'zypper' { $cmd = 'if [ "$(id -u)" -eq 0 ]; then zypper update -y; elif command -v sudo >/dev/null 2>&1; then sudo zypper update -y; else echo "[wpkg] Need root or sudo inside WSL" >&2; exit 1; fi' }
                    'apk'    { $cmd = 'if [ "$(id -u)" -eq 0 ]; then apk update && apk upgrade; elif command -v sudo >/dev/null 2>&1; then sudo apk update && sudo apk upgrade; else echo "[wpkg] Need root or sudo inside WSL" >&2; exit 1; fi' }
                }
                [void](Invoke-WslShell $cmd)
            }
        }
    }
    'list' {
        if (Test-WingetAvailable) {
            Write-Host '=== winget list ===' -ForegroundColor Green
            if ($DryRun) { Write-Host '[dry-run] winget list' }
            else { & winget list }
        }
        if (Test-WslAvailable) {
            Write-Host '=== WSL distros ===' -ForegroundColor Cyan
            if ($DryRun) { Write-Host '[dry-run] wsl --list --verbose' }
            else { & wsl --list --verbose }
        }
    }
    default {
        Write-Error "Unknown command: $Command"
        Show-Usage
        exit 2
    }
}

exit $ExitCode
