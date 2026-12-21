<#
.SYNOPSIS
    wpkg - Fast, unified 5-tier package manager (winget -> choco -> scoop -> github -> WSL).
.DESCRIPTION
    Resolves aliases via packages.tsv. Uses parallel search with --source winget
    (4x faster than querying msstore), skips cold-booting stopped WSL distros
    unless --wsl / --wsl-only is passed, and ships a real arrow-key / numbered
    interactive TUI (`wpkg ui`).
.EXAMPLE
    wpkg ui
    wpkg search ripgrep
    wpkg install neovim btop
    wpkg info ripgrep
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
    foreach ($alt in @(
        (Join-Path $env:USERPROFILE '.config\omarchy-setup\packages.tsv'),
        (Join-Path $env:USERPROFILE '.local\bin\packages.tsv')
    )) {
        if (Test-Path $alt) { $ManifestPath = $alt; break }
    }
}

function Show-Usage {
    @"
wpkg - fast 5-tier package manager (winget -> choco -> scoop -> github -> WSL)

Usage:
  wpkg ui                         Interactive parallel searcher & arrow-key installer
  wpkg search  [flags] <query>    Search winget, choco, scoop, github, and running WSL
  wpkg install [flags] <pkg...>   Install via winget/choco/scoop/github; fall back to WSL
  wpkg info    [flags] <pkg>      Show package metadata, source & install status
  wpkg update  [flags] [pkg]      Upgrade winget packages (and WSL if running / --wsl)
  wpkg remove  [flags] <pkg...>   Uninstall from winget (or WSL if missing)
  wpkg list                       List installed packages (winget + WSL summary)
  wpkg which   [flags] <pkg>      Show whether <pkg> resolves to winget or WSL

Flags:
  --dry-run        Print commands without executing them
  --wsl            Include stopped WSL distros during search/update (boots WSL)
  --wsl-only       Skip Windows managers and use WSL directly
  --winget-only    Use winget only (no fallback)
  --all-sources    Include msstore in winget search (slower)
  --exact          Use exact matching when searching winget
  --force          Reinstall even if already installed
  --distro <name>  Target a specific WSL distro
  -h, --help       Show this help
"@
}

# Parse flags & positional arguments
$DryRun = $false
$IncludeWsl = $false
$WslOnly = $false
$WingetOnly = $false
$AllSources = $false
$Exact = $false
$Force = $false
$Distro = $null
$Positionals = New-Object System.Collections.Generic.List[string]

for ($i = 0; $i -lt $ArgsList.Count; $i++) {
    $a = $ArgsList[$i]
    switch ($a) {
        '--dry-run'     { $DryRun = $true }
        '--wsl'         { $IncludeWsl = $true }
        '--wsl-only'    { $WslOnly = $true; $IncludeWsl = $true }
        '--winget-only' { $WingetOnly = $true }
        '--all-sources' { $AllSources = $true }
        '--exact'       { $Exact = $true }
        '--force'       { $Force = $true }
        '--distro' {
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

$Command = if ($Positionals.Count -eq 0) { 'ui' } else { $Positionals[0].ToLowerInvariant() }
$Targets = @()
if ($Positionals.Count -gt 1) {
    $Targets = $Positionals.GetRange(1, $Positionals.Count - 1).ToArray()
}

# ---- Manifest & Tool Detection ----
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
$HasWinget = [bool](Get-Command winget -ErrorAction SilentlyContinue)
$HasChoco  = [bool](Get-Command choco -ErrorAction SilentlyContinue)
$HasScoop  = [bool](Get-Command scoop -ErrorAction SilentlyContinue)
$HasWsl    = [bool](Get-Command wsl -ErrorAction SilentlyContinue)
$script:CachedWslPm = $null
$script:CheckedWslPm = $false

function Test-WslRunning {
    if (-not $HasWsl) { return $false }
    try {
        $out = (& wsl --list --running --quiet 2>$null | Out-String).Replace("`0", '').Trim()
        if (-not $out) { return $false }
        if ($Distro) { return ($out -split '\r?\n' | Where-Object { $_.Trim() -ieq $Distro }).Count -gt 0 }
        return $true
    } catch { return $false }
}

function Refresh-EnvPath {
    $machine = [Environment]::GetEnvironmentVariable('Path', 'Machine')
    $user = [Environment]::GetEnvironmentVariable('Path', 'User')
    if ($machine -or $user) {
        $env:Path = ($machine, $user | Where-Object { $_ }) -join ';'
    }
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
    param([switch]$AllowBoot)
    if ($script:CheckedWslPm) { return $script:CachedWslPm }
    if (-not $HasWsl) { $script:CheckedWslPm = $true; return $null }
    if (-not $AllowBoot -and -not $IncludeWsl -and -not (Test-WslRunning)) { return $null }
    $probe = 'if command -v pacman >/dev/null 2>&1; then echo pacman; elif command -v dnf >/dev/null 2>&1; then echo dnf; elif command -v apt-get >/dev/null 2>&1; then echo apt; elif command -v zypper >/dev/null 2>&1; then echo zypper; elif command -v apk >/dev/null 2>&1; then echo apk; else echo none; fi'
    $wslArgs = @()
    if ($Distro) { $wslArgs += @('-d', $Distro) }
    $wslArgs += @('--', 'sh', '-lc', $probe)
    $out = & wsl @wslArgs 2>$null
    $script:CheckedWslPm = $true
    if ($LASTEXITCODE -ne 0 -or -not $out) { return $null }
    $pm = ($out | Select-Object -First 1).Trim()
    if ($pm -eq 'none') { return $null }
    $script:CachedWslPm = $pm
    return $pm
}

function Resolve-Package {
    param([string]$Name)
    $key = $Name.ToLowerInvariant()
    if ($Manifest.ContainsKey($key)) { return $Manifest[$key] }
    return [pscustomobject]@{ Alias = $Name; WingetId = $Name; WslPkg = $Name }
}

function Test-WingetHasPackage {
    param([string]$Id)
    if (-not $Id -or -not $HasWinget) { return $false }
    $argsCheck = @('search', '--id', $Id, '--exact', '--accept-source-agreements')
    if (-not $AllSources) { $argsCheck += @('--source', 'winget') }
    $out = & winget @argsCheck 2>$null
    if ($LASTEXITCODE -eq 0 -and ($out -join "`n") -match [regex]::Escape($Id)) { return $true }
    if (-not $Exact) {
        $argsName = @('search', '--name', $Id, '--exact', '--accept-source-agreements')
        if (-not $AllSources) { $argsName += @('--source', 'winget') }
        $out2 = & winget @argsName 2>$null
        if ($LASTEXITCODE -eq 0 -and ($out2 -join "`n") -match [regex]::Escape($Id)) { return $true }
    }
    return $false
}

function Test-WingetInstalled {
    param([string]$Id)
    if (-not $Id -or -not $HasWinget) { return $false }
    $out = & winget list --id $Id --exact --accept-source-agreements 2>$null
    return ($LASTEXITCODE -eq 0 -and ($out -join "`n") -match [regex]::Escape($Id))
}

function Test-WslInstalled {
    param([string]$Pkg)
    $pm = Get-WslPkgManager -AllowBoot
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
    if (-not $AllSources) { $wArgs += @('--source', 'winget') }
    if ($DryRun) { Write-Host "[dry-run] winget $($wArgs -join ' ')"; return 0 }
    & winget @wArgs
    $rc = $LASTEXITCODE
    if ($rc -eq 0) { Refresh-EnvPath }
    return $rc
}

function Invoke-WslInstall {
    param([string]$Pkg)
    $pm = Get-WslPkgManager -AllowBoot
    if (-not $pm) {
        if ($DryRun) { Write-Host "[dry-run] wsl <auto-pm> install $Pkg"; return 0 }
        Write-Error "No usable WSL distro / package manager found for '$Pkg'."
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
    $pm = Get-WslPkgManager -AllowBoot
    if (-not $pm) {
        if ($DryRun) { Write-Host "[dry-run] wsl <auto-pm> remove $Pkg"; return 0 }
        Write-Error "No usable WSL distro / package manager found for '$Pkg'."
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

function Find-GitHubRelease {
    param([string]$Query)
    $headers = @{ 'User-Agent' = 'wpkg-omalike' }
    try {
        if ($Query -match '^[^/\s]+/[^/\s]+$') {
            $repo = $Query
        } else {
            $sr = Invoke-RestMethod -Uri ("https://api.github.com/search/repositories?q=" + [uri]::EscapeDataString($Query) + "&per_page=3") -Headers $headers -TimeoutSec 5
            if (-not $sr.items -or $sr.items.Count -eq 0) { return $null }
            $repo = $sr.items[0].full_name
        }
        $rel = Invoke-RestMethod -Uri "https://api.github.com/repos/$repo/releases/latest" -Headers $headers -TimeoutSec 4
        $winAssets = @($rel.assets | Where-Object { $_.name -match '\.(exe|msi|zip)$' -and $_.name -notmatch '(arm64|aarch64|linux|darwin|macos|osx)' })
        $asset = $winAssets | Where-Object { $_.name -match '(win|windows).*(x86_64|x64|amd64)|(x86_64|x64|amd64).*(win|windows)' } | Select-Object -First 1
        if (-not $asset) { $asset = $winAssets | Where-Object { $_.name -match '(x86_64|x64|amd64)' } | Select-Object -First 1 }
        if (-not $asset) { $asset = $winAssets | Where-Object { $_.name -match '(win|windows)' } | Select-Object -First 1 }
        return [pscustomobject]@{ Repo = $repo; Tag = $rel.tag_name; Asset = $asset; Url = $rel.html_url }
    } catch { return $null }
}

function Invoke-GitHubInstall {
    param([string]$Repo, [string]$AssetName, [string]$AssetUrl)
    if ($DryRun) { Write-Host "[dry-run] download $AssetUrl"; return 0 }
    $dl = Join-Path $env:USERPROFILE "Downloads\$AssetName"
    Write-Host "[wpkg] Downloading $AssetName..." -ForegroundColor Magenta
    Invoke-WebRequest -Uri $AssetUrl -OutFile $dl -UseBasicParsing
    Write-Host "[wpkg] Saved to $dl" -ForegroundColor Green
    if ($dl -match '\.(exe|msi)$') {
        Start-Process -FilePath $dl
        Write-Host "[wpkg] Launched installer." -ForegroundColor Cyan
    } elseif ($dl -match '\.zip$') {
        $dest = Join-Path $env:USERPROFILE "Downloads\$([IO.Path]::GetFileNameWithoutExtension($AssetName))"
        Expand-Archive -Path $dl -DestinationPath $dest -Force
        Write-Host "[wpkg] Extracted to $dest" -ForegroundColor Green
    }
    return 0
}

function Search-AllSources {
    param([string]$Query)
    $results = New-Object System.Collections.Generic.List[object]
    $wslReady = (-not $WingetOnly -and $HasWsl -and ($IncludeWsl -or (Test-WslRunning)))
    $pool = [runspacefactory]::CreateRunspacePool(1, 5)
    $pool.Open()
    $tasks = @()

    # 1. winget (--source winget is ~4x faster than msstore)
    if (-not $WslOnly -and $HasWinget) {
        $ps = [powershell]::Create()
        $ps.RunspacePool = $pool
        [void]$ps.AddScript({
            param($q, $exact, $allSrc)
            $argsList = @('search', $q, '--accept-source-agreements', '--count', '15')
            if (-not $allSrc) { $argsList += @('--source', 'winget') }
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
                            $items += [pscustomobject]@{ Source = 'winget'; Name = $name; Id = $id; Version = $ver; Url = ''; AssetName = ''; AssetUrl = '' }
                        }
                    }
                }
            }
            return $items
        }).AddArgument($Query).AddArgument($Exact).AddArgument($AllSources)
        $tasks += @{ PS = $ps; Handle = $ps.BeginInvoke() }
    }

    # 2. choco (only if installed)
    if (-not $WslOnly -and -not $WingetOnly -and $HasChoco) {
        $ps = [powershell]::Create()
        $ps.RunspacePool = $pool
        [void]$ps.AddScript({
            param($q)
            $items = @()
            foreach ($ln in (& choco search $q --limit-output 2>$null | Select-Object -First 8)) {
                $parts = $ln -split '\|'
                if ($parts.Count -ge 2) {
                    $items += [pscustomobject]@{ Source = 'choco'; Name = ''; Id = $parts[0]; Version = $parts[1]; Url = ''; AssetName = ''; AssetUrl = '' }
                }
            }
            return $items
        }).AddArgument($Query)
        $tasks += @{ PS = $ps; Handle = $ps.BeginInvoke() }
    }

    # 3. scoop (only if installed)
    if (-not $WslOnly -and -not $WingetOnly -and $HasScoop) {
        $ps = [powershell]::Create()
        $ps.RunspacePool = $pool
        [void]$ps.AddScript({
            param($q)
            $items = @()
            foreach ($ln in (& scoop search $q 2>$null | Select-Object -First 8)) {
                if ($ln -match '^\s*(\S+)\s+\(([^)]+)\)') {
                    $items += [pscustomobject]@{ Source = 'scoop'; Name = ''; Id = $Matches[1]; Version = $Matches[2]; Url = ''; AssetName = ''; AssetUrl = '' }
                }
            }
            return $items
        }).AddArgument($Query)
        $tasks += @{ PS = $ps; Handle = $ps.BeginInvoke() }
    }

    # 4. github (parallel release fetches per candidate!)
    if (-not $WslOnly -and -not $WingetOnly) {
        $ps = [powershell]::Create()
        $ps.RunspacePool = $pool
        [void]$ps.AddScript({
            param($q)
            $headers = @{ 'User-Agent' = 'wpkg-omalike' }
            $items = @()
            try {
                $sr = Invoke-RestMethod -Uri ("https://api.github.com/search/repositories?q=" + [uri]::EscapeDataString($q) + "&per_page=3") -Headers $headers -TimeoutSec 4
                if (-not $sr.items) { return $items }
                $subPool = [runspacefactory]::CreateRunspacePool(1, 3)
                $subPool.Open()
                $subTasks = @()
                foreach ($repoItem in $sr.items) {
                    $sp = [powershell]::Create()
                    $sp.RunspacePool = $subPool
                    [void]$sp.AddScript({
                        param($repo, $desc, $hdrs)
                        try {
                            $rel = Invoke-RestMethod -Uri "https://api.github.com/repos/$repo/releases/latest" -Headers $hdrs -TimeoutSec 3
                            $winAssets = @($rel.assets | Where-Object { $_.name -match '\.(exe|msi|zip)$' -and $_.name -notmatch '(arm64|aarch64|linux|darwin|macos|osx)' })
                            $asset = $winAssets | Where-Object { $_.name -match '(win|windows).*(x86_64|x64|amd64)|(x86_64|x64|amd64).*(win|windows)' } | Select-Object -First 1
                            if (-not $asset) { $asset = $winAssets | Where-Object { $_.name -match '(x86_64|x64|amd64)' } | Select-Object -First 1 }
                            if ($asset) {
                                return [pscustomobject]@{ Source = 'github'; Name = $desc; Id = $repo; Version = "$($rel.tag_name) ($($asset.name))"; Url = $rel.html_url; AssetName = $asset.name; AssetUrl = $asset.browser_download_url }
                            }
                        } catch {}
                        return $null
                    }).AddArgument($repoItem.full_name).AddArgument([string]$repoItem.description).AddArgument($headers)
                    $subTasks += @{ PS = $sp; Handle = $sp.BeginInvoke() }
                }
                foreach ($st in $subTasks) {
                    try {
                        $res = $st.PS.EndInvoke($st.Handle)
                        if ($res) { $items += $res }
                    } catch {}
                    $st.PS.Dispose()
                }
                $subPool.Close(); $subPool.Dispose()
            } catch {}
            return $items
        }).AddArgument($Query)
        $tasks += @{ PS = $ps; Handle = $ps.BeginInvoke() }
    }

    # 5. WSL (only if already running or --wsl passed, so we never stall booting Linux!)
    if ($wslReady) {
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
                    $items += [pscustomobject]@{ Source = 'wsl'; Name = $desc; Id = $pkg; Version = $ver; Url = ''; AssetName = ''; AssetUrl = '' }
                } elseif ($ln -match '^(\S+)\s+-\s+(.+)$') {
                    $items += [pscustomobject]@{ Source = 'wsl'; Name = $Matches[2].Trim(); Id = $Matches[1]; Version = ''; Url = ''; AssetName = ''; AssetUrl = '' }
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
    $pool.Close(); $pool.Dispose()
    return [pscustomobject]@{ Items = $results; WslSearched = $wslReady }
}

function Show-TierBar {
    $tiers = @(
        @{ Name = 'winget'; On = $HasWinget },
        @{ Name = 'choco';  On = $HasChoco },
        @{ Name = 'scoop';  On = $HasScoop },
        @{ Name = 'github'; On = $true },
        @{ Name = 'wsl';    On = ($HasWsl -and ($IncludeWsl -or (Test-WslRunning))) }
    )
    Write-Host '  wpkg ' -NoNewline -ForegroundColor Cyan
    foreach ($t in $tiers) {
        $col = if ($t.On) { 'Green' } else { 'DarkGray' }
        $mark = if ($t.On) { '+' } else { '-' }
        Write-Host "[$($t.Name) $mark] " -NoNewline -ForegroundColor $col
    }
    Write-Host ''
}

function Install-SelectedItem {
    param($sel)
    Write-Host ''
    switch ($sel.Source) {
        'winget' {
            Write-Host "[wpkg] winget -> $($sel.Id)" -ForegroundColor Green
            [void](Invoke-WingetInstall $sel.Id)
        }
        'choco' {
            Write-Host "[wpkg] choco -> $($sel.Id)" -ForegroundColor Cyan
            if ($DryRun) { Write-Host "[dry-run] choco install -y $($sel.Id)" } else { & choco install -y $sel.Id }
        }
        'scoop' {
            Write-Host "[wpkg] scoop -> $($sel.Id)" -ForegroundColor Cyan
            if ($DryRun) { Write-Host "[dry-run] scoop install $($sel.Id)" } else { & scoop install $sel.Id }
        }
        'github' {
            [void](Invoke-GitHubInstall $sel.Id $sel.AssetName $sel.AssetUrl)
        }
        'wsl' {
            [void](Invoke-WslInstall $sel.Id)
        }
    }
}

function Draw-MenuRow {
    param([int]$RowY, [int]$Index, $Item, [bool]$IsSelected, [int]$Width)
    $labelMax = [Math]::Max(20, $Width - 36)
    $label = if ($Item.Name) { "$($Item.Id) - $($Item.Name)" } else { $Item.Id }
    if ($label.Length -gt $labelMax) { $label = $label.Substring(0, $labelMax - 3) + '...' }
    $ver = if ($Item.Version -and $Item.Version.Length -gt 20) { $Item.Version.Substring(0, 17) + '...' } else { $Item.Version }
    $badge = if ($Index -lt 9) { "$($Index + 1)" } else { ' ' }
    [Console]::SetCursorPosition(0, $RowY)
    if ($IsSelected) {
        $line = ("> [{0}] {1,-6} {2,-$labelMax} {3}" -f $badge, $Item.Source, $label, $ver)
        if ($line.Length -lt $Width) { $line = $line.PadRight($Width) }
        elseif ($line.Length -gt $Width) { $line = $line.Substring(0, $Width) }
        Write-Host $line -NoNewline -BackgroundColor DarkBlue -ForegroundColor White
    } else {
        $col = switch ($Item.Source) { 'winget' { 'Green' } 'github' { 'Magenta' } 'wsl' { 'Yellow' } default { 'Cyan' } }
        $prefix = "  [$badge] "
        $srcTxt = ("{0,-6} " -f $Item.Source)
        $rest = ("{0,-$labelMax} {1}" -f $label, $ver)
        $total = $prefix.Length + $srcTxt.Length + $rest.Length
        if ($total -lt $Width) { $rest += (' ' * ($Width - $total)) }
        elseif ($total -gt $Width) { $rest = $rest.Substring(0, [Math]::Max(0, $Width - $prefix.Length - $srcTxt.Length)) }
        Write-Host $prefix -NoNewline -ForegroundColor DarkGray
        Write-Host $srcTxt -NoNewline -ForegroundColor $col
        Write-Host $rest -NoNewline -ForegroundColor Gray
    }
}

function Start-LiveSearch {
    param([string]$Query, [System.Management.Automation.Runspaces.RunspacePool]$Pool)
    $jobs = New-Object System.Collections.Generic.List[object]
    $wslReady = (-not $WingetOnly -and $HasWsl -and ($IncludeWsl -or (Test-WslRunning)))

    if (-not $WslOnly -and $HasWinget) {
        $ps = [powershell]::Create(); $ps.RunspacePool = $Pool
        [void]$ps.AddScript({
            param($q, $exact, $allSrc)
            $argsList = @('search', $q, '--accept-source-agreements', '--count', '15')
            if (-not $allSrc) { $argsList += @('--source', 'winget') }
            if ($exact) { $argsList += '--exact' }
            $lines = @(& winget @argsList 2>$null)
            $items = @()
            $sepIdx = -1
            for ($i = 0; $i -lt $lines.Count; $i++) { if ($lines[$i] -match '^-{5,}$') { $sepIdx = $i; break } }
            if ($sepIdx -gt 0) {
                $hdr = $lines[$sepIdx - 1]; $idPos = $hdr.IndexOf('Id'); $verPos = $hdr.IndexOf('Version')
                if ($idPos -gt 0) {
                    for ($i = $sepIdx + 1; $i -lt $lines.Count; $i++) {
                        $ln = $lines[$i]; if (-not $ln -or $ln.Length -le $idPos) { continue }
                        $name = $ln.Substring(0, [Math]::Min($idPos, $ln.Length)).Trim()
                        if ($verPos -gt $idPos) {
                            $id = $ln.Substring($idPos, [Math]::Min($verPos - $idPos, $ln.Length - $idPos)).Trim()
                            $ver = if ($ln.Length -gt $verPos) { ($ln.Substring($verPos).Trim() -split '\s+')[0] } else { '' }
                        } else { $id = ($ln.Substring($idPos).Trim() -split '\s+')[0]; $ver = '' }
                        if ($id -and $id -notmatch '[\u2026]') {
                            $items += [pscustomobject]@{ Source = 'winget'; Name = $name; Id = $id; Version = $ver; Url = ''; AssetName = ''; AssetUrl = '' }
                        }
                    }
                }
            }
            return $items
        }).AddArgument($Query).AddArgument($Exact).AddArgument($AllSources)
        $jobs.Add(@{ Name = 'winget'; PS = $ps; Handle = $ps.BeginInvoke(); Done = $false })
    }

    if (-not $WslOnly -and -not $WingetOnly) {
        $ps = [powershell]::Create(); $ps.RunspacePool = $Pool
        [void]$ps.AddScript({
            param($q)
            $headers = @{ 'User-Agent' = 'wpkg-omalike' }
            $items = @()
            try {
                $sr = Invoke-RestMethod -Uri ("https://api.github.com/search/repositories?q=" + [uri]::EscapeDataString($q) + "&per_page=3") -Headers $headers -TimeoutSec 4
                if (-not $sr.items) { return $items }
                foreach ($repoItem in $sr.items) {
                    try {
                        $rel = Invoke-RestMethod -Uri "https://api.github.com/repos/$($repoItem.full_name)/releases/latest" -Headers $headers -TimeoutSec 3
                        $winAssets = @($rel.assets | Where-Object { $_.name -match '\.(exe|msi|zip)$' -and $_.name -notmatch '(arm64|aarch64|linux|darwin|macos|osx)' })
                        $asset = $winAssets | Where-Object { $_.name -match '(win|windows).*(x86_64|x64|amd64)|(x86_64|x64|amd64).*(win|windows)' } | Select-Object -First 1
                        if (-not $asset) { $asset = $winAssets | Where-Object { $_.name -match '(x86_64|x64|amd64)' } | Select-Object -First 1 }
                        if ($asset) {
                            $items += [pscustomobject]@{ Source = 'github'; Name = [string]$repoItem.description; Id = $repoItem.full_name; Version = "$($rel.tag_name)"; Url = $rel.html_url; AssetName = $asset.name; AssetUrl = $asset.browser_download_url }
                        }
                    } catch {}
                }
            } catch {}
            return $items
        }).AddArgument($Query)
        $jobs.Add(@{ Name = 'github'; PS = $ps; Handle = $ps.BeginInvoke(); Done = $false })
    }

    if ($wslReady) {
        $ps = [powershell]::Create(); $ps.RunspacePool = $Pool
        [void]$ps.AddScript({
            param($q, $distro)
            $items = @(); $wslArgs = @()
            if ($distro) { $wslArgs += @('-d', $distro) }
            $qq = "'" + ($q -replace "'", "'`"'`"'") + "'"
            $probe = "if command -v pacman >/dev/null 2>&1; then [ -f /var/lib/pacman/sync/core.db ] && pacman -Ss $qq 2>/dev/null | head -n 15; elif command -v apt-cache >/dev/null 2>&1; then apt-cache search $qq 2>/dev/null | head -n 10; fi"
            $out = @(& wsl @wslArgs -- sh -lc $probe 2>$null)
            for ($i = 0; $i -lt $out.Count; $i++) {
                $ln = $out[$i]
                if ($ln -match '^[a-z0-9_-]+/(\S+)\s+(\S+)') {
                    $pkg = $Matches[1]; $ver = $Matches[2]
                    $desc = if ($i + 1 -lt $out.Count -and $out[$i + 1] -match '^\s+') { $out[$i + 1].Trim() } else { '' }
                    $items += [pscustomobject]@{ Source = 'wsl'; Name = $desc; Id = $pkg; Version = $ver; Url = ''; AssetName = ''; AssetUrl = '' }
                }
            }
            return $items
        }).AddArgument($Query).AddArgument($Distro)
        $jobs.Add(@{ Name = 'wsl'; PS = $ps; Handle = $ps.BeginInvoke(); Done = $false })
    }
    return $jobs
}

function Invoke-LiveUI {
    $interactive = $true
    try { [void][Console]::KeyAvailable } catch { $interactive = $false }
    if (-not $interactive) {
        $line = Read-Host 'wpkg>'
        if (-not $line -or $line.Trim() -in @('q','quit','exit')) { return }
        $res = Search-AllSources $line.Trim()
        for ($i = 0; $i -lt $res.Items.Count; $i++) {
            $h = $res.Items[$i]
            Write-Host ("  [{0,2}] {1,-6} {2} {3}" -f ($i + 1), $h.Source, $h.Id, $h.Version)
        }
        return
    }

    $pool = [runspacefactory]::CreateRunspacePool(1, 4)
    $pool.Open()
    $width = [Math]::Max(60, [Console]::WindowWidth - 1)
    $listTop = 3
    $maxShow = [Math]::Max(6, [Console]::WindowHeight - 6)
    $origCursorVis = $true
    try { $origCursorVis = [Console]::CursorVisible; [Console]::CursorVisible = $false } catch {}

    $query = ''
    $items = New-Object System.Collections.Generic.List[object]
    $sel = 0
    $jobs = @()
    $lastKeyTime = [DateTime]::MinValue
    $pendingSearch = $false
    $activeQuery = ''
    $status = 'Type to search  (results stream live)'
    $searchSw = [Diagnostics.Stopwatch]::new()

    $drawHeader = {
        [Console]::SetCursorPosition(0, 0)
        Show-TierBar
        [Console]::SetCursorPosition(0, 1)
        $prompt = "  > $query"
        if ($prompt.Length -lt ($width - 30)) { $prompt = $prompt.PadRight($width - 30) }
        Write-Host $prompt -NoNewline -ForegroundColor White
        $st = $status.PadLeft(28)
        if ($st.Length -gt 28) { $st = $st.Substring(0, 28) }
        Write-Host $st -NoNewline -ForegroundColor DarkCyan
        [Console]::SetCursorPosition(0, 2)
        Write-Host ('  ' + ('-' * [Math]::Min(78, $width - 2))) -NoNewline -ForegroundColor DarkGray
    }

    $drawList = {
        for ($i = 0; $i -lt $maxShow; $i++) {
            if ($i -lt $items.Count) {
                Draw-MenuRow -RowY ($listTop + $i) -Index $i -Item $items[$i] -IsSelected ($i -eq $sel) -Width $width
            } else {
                [Console]::SetCursorPosition(0, $listTop + $i)
                Write-Host (' ' * $width) -NoNewline
            }
        }
        [Console]::SetCursorPosition(0, $listTop + $maxShow)
        Write-Host ('  ' + ('-' * [Math]::Min(78, $width - 2))) -NoNewline -ForegroundColor DarkGray
        [Console]::SetCursorPosition(0, $listTop + $maxShow + 1)
        $hint = '  [Type] Live search  [Up/Dn] Move  [Enter] Install  [Ctrl+I] Info  [Esc] Quit'
        Write-Host $hint.PadRight($width) -NoNewline -ForegroundColor DarkGray
    }

    $cancelJobs = {
        foreach ($j in $jobs) {
            try { if (-not $j.Done) { [void]$j.PS.Stop() } } catch {}
            try { $j.PS.Dispose() } catch {}
        }
        $script:jobs = @()
    }

    try { Clear-Host } catch {}
    & $drawHeader
    & $drawList

    try {
        while ($true) {
            # 1. Poll running background search jobs & stream results live!
            $anyRunning = $false
            $addedAny = $false
            foreach ($j in $jobs) {
                if (-not $j.Done) {
                    if ($j.Handle.IsCompleted) {
                        $j.Done = $true
                        try {
                            $out = $j.PS.EndInvoke($j.Handle)
                            foreach ($x in $out) { if ($x) { $items.Add($x); $addedAny = $true } }
                        } catch {}
                        try { $j.PS.Dispose() } catch {}
                    } else {
                        $anyRunning = $true
                    }
                }
            }
            if ($addedAny) {
                if ($sel -ge $items.Count) { $sel = [Math]::Max(0, $items.Count - 1) }
                $status = if ($anyRunning) { "$($items.Count) hits (searching...)" } else { "$($items.Count) hits in $("{0:0.00}s" -f $searchSw.Elapsed.TotalSeconds)" }
                & $drawHeader
                & $drawList
            } elseif (-not $anyRunning -and $searchSw.IsRunning) {
                $searchSw.Stop()
                $status = "$($items.Count) hits in $("{0:0.00}s" -f $searchSw.Elapsed.TotalSeconds)"
                & $drawHeader
            }

            # 2. Debounced live search trigger (180ms after typing stops)
            if ($pendingSearch -and (([DateTime]::UtcNow - $lastKeyTime).TotalMilliseconds -ge 180)) {
                $pendingSearch = $false
                foreach ($j in $jobs) {
                    try { if (-not $j.Done) { [void]$j.PS.Stop() } } catch {}
                    try { $j.PS.Dispose() } catch {}
                }
                $jobs = @()
                $items.Clear()
                $sel = 0
                if ($query.Trim().Length -ge 2) {
                    $activeQuery = $query.Trim()
                    $status = 'searching...'
                    $searchSw.Restart()
                    $jobs = Start-LiveSearch -Query $activeQuery -Pool $pool
                } else {
                    $searchSw.Stop()
                    $status = 'Type 2+ chars to search'
                }
                & $drawHeader
                & $drawList
            }

            # 3. Non-blocking keyboard handling (flicker-free partial redraws!)
            if ([Console]::KeyAvailable) {
                $key = [Console]::ReadKey($true)
                switch ($key.Key) {
                    'Escape' { return }
                    'UpArrow' {
                        if ($items.Count -gt 0) {
                            $cnt = [Math]::Min($items.Count, $maxShow)
                            $old = $sel
                            $sel = if ($sel -gt 0) { $sel - 1 } else { $cnt - 1 }
                            Draw-MenuRow -RowY ($listTop + $old) -Index $old -Item $items[$old] -IsSelected $false -Width $width
                            Draw-MenuRow -RowY ($listTop + $sel) -Index $sel -Item $items[$sel] -IsSelected $true -Width $width
                        }
                    }
                    'DownArrow' {
                        if ($items.Count -gt 0) {
                            $cnt = [Math]::Min($items.Count, $maxShow)
                            $old = $sel
                            $sel = if ($sel -lt $cnt - 1) { $sel + 1 } else { 0 }
                            Draw-MenuRow -RowY ($listTop + $old) -Index $old -Item $items[$old] -IsSelected $false -Width $width
                            Draw-MenuRow -RowY ($listTop + $sel) -Index $sel -Item $items[$sel] -IsSelected $true -Width $width
                        }
                    }
                    'Enter' {
                        if ($items.Count -gt 0) {
                            $picked = $items[$sel]
                            foreach ($j in $jobs) { try { if (-not $j.Done) { [void]$j.PS.Stop() } } catch {}; try { $j.PS.Dispose() } catch {} }
                            $jobs = @()
                            try { [Console]::CursorVisible = $origCursorVis; Clear-Host } catch {}
                            Install-SelectedItem $picked
                            Write-Host ''
                            [void](Read-Host 'Press Enter to return to wpkg')
                            try { [Console]::CursorVisible = $false; Clear-Host } catch {}
                            & $drawHeader
                            & $drawList
                        }
                    }
                    'Backspace' {
                        if ($query.Length -gt 0) {
                            $query = $query.Substring(0, $query.Length - 1)
                            $lastKeyTime = [DateTime]::UtcNow
                            $pendingSearch = $true
                            & $drawHeader
                        }
                    }
                    default {
                        if ($key.Modifiers -eq 'Control' -and $key.Key -eq 'I' -and $items.Count -gt 0) {
                            $cur = $items[$sel]
                            try { [Console]::CursorVisible = $origCursorVis; Clear-Host } catch {}
                            Write-Host "  Source : $($cur.Source)" -ForegroundColor Cyan
                            Write-Host "  ID     : $($cur.Id)" -ForegroundColor White
                            if ($cur.Name)    { Write-Host "  Name   : $($cur.Name)" }
                            if ($cur.Version) { Write-Host "  Version: $($cur.Version)" }
                            if ($cur.Url)     { Write-Host "  URL    : $($cur.Url)" -ForegroundColor DarkCyan }
                            if ($cur.Source -eq 'winget') {
                                & winget show --id $cur.Id --exact --accept-source-agreements 2>$null | Select-Object -First 16
                            }
                            Write-Host ''
                            [void](Read-Host 'Press Enter to return')
                            try { [Console]::CursorVisible = $false; Clear-Host } catch {}
                            & $drawHeader
                            & $drawList
                        } elseif ($key.KeyChar -and -not [char]::IsControl($key.KeyChar)) {
                            $query += $key.KeyChar
                            $lastKeyTime = [DateTime]::UtcNow
                            $pendingSearch = $true
                            & $drawHeader
                        }
                    }
                }
            } else {
                Start-Sleep -Milliseconds 16
            }
        }
    } finally {
        foreach ($j in $jobs) { try { if (-not $j.Done) { [void]$j.PS.Stop() } } catch {}; try { $j.PS.Dispose() } catch {} }
        $pool.Close(); $pool.Dispose()
        try { [Console]::CursorVisible = $origCursorVis; Clear-Host } catch {}
    }
}

$ExitCode = 0

switch ($Command) {
    'ui' {
        Invoke-LiveUI
    }
    'search' {
        if ($Targets.Count -eq 0) { Write-Error 'Usage: wpkg search <query>'; exit 2 }
        $query = $Targets -join ' '
        $sw = [Diagnostics.Stopwatch]::StartNew()
        $res = Search-AllSources $query
        $sw.Stop()
        if ($res.Items.Count -eq 0) {
            Write-Host ("No matches for '{0}' ({1:0.00}s)." -f $query, $sw.Elapsed.TotalSeconds) -ForegroundColor Yellow
        } else {
            Write-Host ("Found {0} results in {1:0.00}s:" -f $res.Items.Count, $sw.Elapsed.TotalSeconds) -ForegroundColor Green
            for ($i = 0; $i -lt $res.Items.Count; $i++) {
                $h = $res.Items[$i]
                $col = switch ($h.Source) { 'winget' { 'Green' } 'github' { 'Magenta' } 'wsl' { 'Yellow' } default { 'Cyan' } }
                $label = if ($h.Name) { "$($h.Id) - $($h.Name)" } else { $h.Id }
                if ($label.Length -gt 62) { $label = $label.Substring(0, 59) + '...' }
                Write-Host ("  [{0,2}] " -f ($i + 1)) -NoNewline -ForegroundColor DarkGray
                Write-Host ("{0,-6} " -f $h.Source) -NoNewline -ForegroundColor $col
                Write-Host ("{0,-62} {1}" -f $label, $h.Version)
            }
            if (-not $res.WslSearched -and $HasWsl) {
                Write-Host '  (WSL stopped — pass --wsl to include Arch/Linux packages)' -ForegroundColor DarkGray
            }
        }
    }
    'info' {
        if ($Targets.Count -ne 1) { Write-Error 'Usage: wpkg info <pkg>'; exit 2 }
        $spec = Resolve-Package $Targets[0]
        if (-not $WslOnly -and $spec.WingetId -and $HasWinget) {
            & winget show --id $spec.WingetId --exact --accept-source-agreements
            if ($LASTEXITCODE -eq 0) { exit 0 }
        }
        $gh = Find-GitHubRelease $Targets[0]
        if ($gh) {
            Write-Host "GitHub: $($gh.Repo) ($($gh.Tag))" -ForegroundColor Magenta
            Write-Host "URL:    $($gh.Url)"
            if ($gh.Asset) { Write-Host "Asset:  $($gh.Asset.name)" }
            exit 0
        }
        Write-Error "No package info found for: $($Targets[0])"
        exit 1
    }
    'which' {
        if ($Targets.Count -ne 1) { Write-Error 'Usage: wpkg which <pkg>'; exit 2 }
        $spec = Resolve-Package $Targets[0]
        if (-not $WslOnly -and $spec.WingetId -and (Test-WingetHasPackage $spec.WingetId)) {
            Write-Host "winget:$($spec.WingetId)"
        } elseif (-not $WingetOnly -and $spec.WslPkg -and $HasWsl) {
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
                if (-not $WingetOnly -and $spec.WslPkg -and ($IncludeWsl -or (Test-WslRunning)) -and (Test-WslInstalled $spec.WslPkg)) {
                    Write-Host "[skip] Already installed in WSL: $($spec.WslPkg)" -ForegroundColor DarkGray
                    continue
                }
            }
            $done = $false
            if (-not $WslOnly -and $spec.WingetId -and (Test-WingetHasPackage $spec.WingetId)) {
                Write-Host "[wpkg] winget -> $($spec.WingetId)" -ForegroundColor Green
                $rc = Invoke-WingetInstall $spec.WingetId
                if ($rc -ne 0) { $ExitCode = $rc }
                $done = $true
            }
            if (-not $done -and $WingetOnly) {
                Write-Error "[wpkg] Not found in winget (and --winget-only set): $name"
                $ExitCode = 1; continue
            }
            if (-not $done -and -not $WslOnly -and $HasChoco) {
                $cOut = & choco search $name --exact --limit-output 2>$null
                if ($LASTEXITCODE -eq 0 -and ($cOut -join "`n") -match ("^" + [regex]::Escape($name) + "\|")) {
                    Write-Host "[wpkg] choco -> $name" -ForegroundColor Cyan
                    if ($DryRun) { Write-Host "[dry-run] choco install -y $name" } else { & choco install -y $name; if ($LASTEXITCODE -ne 0) { $ExitCode = $LASTEXITCODE } }
                    $done = $true
                }
            }
            if (-not $done -and -not $WslOnly -and $HasScoop) {
                $sOut = & scoop search $name 2>$null
                if ($LASTEXITCODE -eq 0 -and ($sOut -join "`n") -match ("\b" + [regex]::Escape($name) + "\b")) {
                    Write-Host "[wpkg] scoop -> $name" -ForegroundColor Cyan
                    if ($DryRun) { Write-Host "[dry-run] scoop install $name" } else { & scoop install $name; if ($LASTEXITCODE -ne 0) { $ExitCode = $LASTEXITCODE } }
                    $done = $true
                }
            }
            if (-not $done -and -not $WslOnly) {
                $gh = Find-GitHubRelease $name
                if ($gh -and $gh.Asset) {
                    Write-Host "[wpkg] github -> $($gh.Repo) $($gh.Tag): $($gh.Asset.name)" -ForegroundColor Magenta
                    [void](Invoke-GitHubInstall $gh.Repo $gh.Asset.name $gh.Asset.browser_download_url)
                    $done = $true
                }
            }
            if (-not $done) {
                if (-not $spec.WslPkg) {
                    Write-Error "[wpkg] No match for: $name"
                    $ExitCode = 1; continue
                }
                Write-Host "[wpkg] Falling back to WSL: $($spec.WslPkg)" -ForegroundColor Yellow
                $rc = Invoke-WslInstall $spec.WslPkg
                if ($rc -ne 0) { $ExitCode = $rc }
            }
        }
    }
    'remove' {
        if ($Targets.Count -eq 0) { Write-Error 'Usage: wpkg remove <pkg...>'; exit 2 }
        foreach ($name in $Targets) {
            $spec = Resolve-Package $name
            $removed = $false
            if (-not $WslOnly -and $spec.WingetId -and $HasWinget) {
                if ($DryRun) { Write-Host "[dry-run] winget uninstall --id $($spec.WingetId) --exact"; $removed = $true }
                else { & winget uninstall --id $spec.WingetId --exact --accept-source-agreements; if ($LASTEXITCODE -eq 0) { $removed = $true } }
            }
            if (-not $removed -and -not $WingetOnly -and $spec.WslPkg) {
                $rc = Invoke-WslRemove $spec.WslPkg
                if ($rc -ne 0) { $ExitCode = $rc }
            }
        }
    }
    'update' {
        if (-not $WslOnly -and $HasWinget) {
            Write-Host '=== winget upgrade ===' -ForegroundColor Green
            if ($Targets.Count -gt 0) {
                foreach ($name in $Targets) {
                    $spec = Resolve-Package $name
                    if ($spec.WingetId) {
                        $uArgs = @('upgrade', '--id', $spec.WingetId, '--exact', '--accept-package-agreements', '--accept-source-agreements')
                        if ($DryRun) { Write-Host "[dry-run] winget $($uArgs -join ' ')" } else { & winget @uArgs }
                    }
                }
            } else {
                $uArgs = @('upgrade', '--all', '--accept-package-agreements', '--accept-source-agreements')
                if ($DryRun) { Write-Host "[dry-run] winget $($uArgs -join ' ')" } else { & winget @uArgs }
            }
        }
        if (-not $WingetOnly -and $HasWsl -and ($IncludeWsl -or (Test-WslRunning))) {
            $pm = Get-WslPkgManager -AllowBoot
            if ($pm) {
                Write-Host "=== WSL ($pm) upgrade ===" -ForegroundColor Cyan
                $rootRun = 'if [ "$(id -u)" -eq 0 ]; then R=""; elif command -v sudo >/dev/null 2>&1; then R="sudo"; else echo "[wpkg] Need root or sudo inside WSL" >&2; exit 1; fi'
                switch ($pm) {
                    'pacman' { $cmd = "$rootRun; `$R pacman -Syu" }
                    'dnf'    { $cmd = "$rootRun; `$R dnf upgrade -y" }
                    'apt'    { $cmd = "$rootRun; `$R apt-get update && `$R apt-get upgrade -y" }
                    'zypper' { $cmd = "$rootRun; `$R zypper update -y" }
                    'apk'    { $cmd = "$rootRun; `$R apk update && `$R apk upgrade" }
                }
                [void](Invoke-WslShell $cmd)
            }
        }
    }
    'list' {
        if ($HasWinget) {
            Write-Host '=== winget list ===' -ForegroundColor Green
            if ($DryRun) { Write-Host '[dry-run] winget list' } else { & winget list }
        }
        if ($HasWsl) {
            Write-Host '=== WSL distros ===' -ForegroundColor Cyan
            if ($DryRun) { Write-Host '[dry-run] wsl --list --verbose' } else { & wsl --list --verbose }
        }
    }
    default {
        Write-Error "Unknown command: $Command"
        Show-Usage
        exit 2
    }
}

exit $ExitCode
