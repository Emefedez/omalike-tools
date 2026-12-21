@echo off
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0wpkg.ps1" %*
