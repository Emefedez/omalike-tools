# Build and optionally deploy omalike-tools (T480s Edition)
param(
    [switch]$Deploy
)

$ErrorActionPreference = 'Stop'
$Root = Split-Path -Parent $MyInvocation.MyCommand.Path
$OutDir = Join-Path $Root 'build'
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null

$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
if (-not (Test-Path $vswhere)) {
    throw "vswhere.exe not found. Install VS 2022 Build Tools with C++ desktop workload."
}
$vsPath = & $vswhere -latest -products * -property installationPath
$vcvars = Join-Path $vsPath 'VC\Auxiliary\Build\vcvars64.bat'
if (-not (Test-Path $vcvars)) {
    throw "vcvars64.bat not found at $vcvars"
}

$shellSrc = Join-Path $Root 'src\omalike-shell.c'
$shellExe = Join-Path $OutDir 'omalike-shell.exe'
$focusSrc = Join-Path $Root 'src\focus-lock.c'
$focusExe = Join-Path $OutDir 'focus-lock.exe'
$shimSrc  = Join-Path $Root 'src\shim.c'

Write-Host "[omalike-tools] Compiling omalike-shell.exe..." -ForegroundColor Cyan
$cmd = "`"$vcvars`" && cl /nologo /O2 /MD /GL /Gy /Gw /W3 /D_CRT_SECURE_NO_WARNINGS /Fe:`"$shellExe`" `"$shellSrc`" /link /LTCG /OPT:REF /OPT:ICF /SUBSYSTEM:WINDOWS user32.lib gdi32.lib shell32.lib advapi32.lib ws2_32.lib powrprof.lib dwmapi.lib comctl32.lib psapi.lib ole32.lib setupapi.lib"
cmd.exe /c $cmd
if ($LASTEXITCODE -ne 0) { throw "Build failed with exit code $LASTEXITCODE" }

Write-Host "[omalike-tools] Compiling focus-lock.exe..." -ForegroundColor Cyan
$cmdFocus = "`"$vcvars`" && cl /nologo /O2 /MD /GL /Gy /Gw /W3 /D_CRT_SECURE_NO_WARNINGS /Fe:`"$focusExe`" `"$focusSrc`" /link /LTCG /OPT:REF /OPT:ICF /SUBSYSTEM:WINDOWS user32.lib gdi32.lib shell32.lib advapi32.lib"
cmd.exe /c $cmdFocus
if ($LASTEXITCODE -ne 0) { throw "focus-lock build failed with exit code $LASTEXITCODE" }

# Clean up .obj files in repo root
Remove-Item -Force -ErrorAction SilentlyContinue (Join-Path $Root '*.obj'), (Join-Path $OutDir '*.obj')

Write-Host "[omalike-tools] Built: $shellExe, $focusExe" -ForegroundColor Green

if ($Deploy) {
    $deployDir = Join-Path $env:USERPROFILE '.config\omarchy-setup'
    New-Item -ItemType Directory -Force -Path $deployDir | Out-Null
    Write-Host "[omalike-tools] Stopping running omalike-shell / omarchy-shell..." -ForegroundColor Yellow
    Get-Process -Name 'omalike-shell', 'omarchy-shell' -ErrorAction SilentlyContinue | Stop-Process -Force
    Start-Sleep -Milliseconds 800
    Copy-Item -Force $shellExe (Join-Path $deployDir 'omalike-shell.exe')
    Copy-Item -Force $focusExe (Join-Path $deployDir 'focus-lock.exe')
    Copy-Item -Force (Join-Path $Root 'extensions\*') (Join-Path $deployDir 'extensions\') -ErrorAction SilentlyContinue
    Copy-Item -Force (Join-Path $Root 'helpers\wpkg.ps1') (Join-Path $env:USERPROFILE '.local\bin\wpkg.ps1') -ErrorAction SilentlyContinue
    Start-Process -FilePath (Join-Path $deployDir 'omalike-shell.exe')
    Write-Host "[omalike-tools] Deployed & relaunched." -ForegroundColor Green
}
