@echo off
where pwsh.exe >nul 2>&1
if %errorlevel%==0 (
    pwsh.exe -NoProfile -NoLogo -ExecutionPolicy Bypass -File "%~dp0wpkg.ps1" %*
) else (
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0wpkg.ps1" %*
)
