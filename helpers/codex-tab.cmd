@echo off
start "" "D:\Work\alacritty\target\release\tabacritty.exe" -t "Codex" -e pwsh.exe -NoProfile -NoLogo -NoExit -Command "codex %*"
