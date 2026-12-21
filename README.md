# omalike-tools (T480s Edition)

Lightweight, native Win32 C desktop shell, extension host, and ThinkPad T480s helper suite built to sit alongside **GlazeWM** and **Tabacritty**.

Split out from `omarchy-setup` so the setup repo stays focused on installers, dotfiles, and manifests while `omalike-tools` holds the standalone tools.

## Screenshots

### Top Bar (`omarchy-shell.exe`, native Win32 C)
![Top Bar](screenshots/topbar.png)

### Desktop (GlazeWM tiling + native Top Bar)
![Desktop](screenshots/desktop.png)

### Full-Screen Multi-Workspace Exposé (`Win+Space` / `Win+Alt+Tab`)
![Exposé](screenshots/expose.png)

### T480s Control (`Win+Shift+O` / `☰` / `⚙`)
![T480s Control](screenshots/control.png)

### Terminal Switcher (`Win+Alt+Enter`)
![Terminal Switcher](screenshots/term-switcher.png)

## Layout

```text
omalike-tools/
├── build.ps1          # One-command MSVC build (+ -Deploy to swap & relaunch)
├── src/
│   ├── omalike-shell.c  # Unified native Win32 C shell (~3 MB WS idle)
│   └── shim.c           # Zero-CLR named-event shims (control.exe, expose.exe)
├── extensions/        # Drop-in TopBar extension pills (*.ext)
│   └── cloudflare-warp.ext
├── icons/             # Multi-res Tokyo Night .ico assets
└── helpers/           # On-demand PowerShell utilities + wpkg
    ├── wpkg.ps1       # 5-tier package manager with parallel numbered UI (wpkg ui)
    ├── wpkg.cmd / wpkg.sh / packages.tsv
    ├── actions.ps1
    ├── expose.ps1
    ├── focus-lock.ps1
    ├── monitor-panel.ps1
    ├── power-panel.ps1
    ├── taskbar-toggle.ps1
    ├── thinkpad-panel.ps1
    └── transparency.ps1
```

## What `omalike-shell.c` includes

- **TopBar:** Win32 AppBar with GlazeWM v3 WebSocket IPC (`ws://127.0.0.1:6123`), numeric workspace sorting, active window title, extension pills, on-demand top-10 CPU/RAM popup, clock, and clickable battery/power chip.
- **T480s Control (`Win+Shift+O`):** G-Helper-inspired 6-tab panel (`1` Power, `2` Fans, `3` Display, `4` Apps, `5` System, `6` Tools) with two-step numbered keyboard picking (`1–6 GROUP` → `1–9 ITEM`, `Esc` back/close), live status strip, and persisted registry toggles.
- **Exposé (`Win+Space` / `Win+Alt+Tab`):** full-screen multi-workspace grid + compact right-side panel with single-click selection and press-drag-release expandable app groups.
- **Terminal Switcher (`Win+Alt+Enter`):** instant launcher for `pwsh`, `wsl`, `cmd` (User/Admin), and Windows Terminal.

## Build & Deploy

Requires **Visual Studio 2022 Build Tools** (Desktop development with C++):

```powershell
.\build.ps1          # Compiles to build\omarchy-shell.exe
.\build.ps1 -Deploy  # Compiles, stops running shell, deploys, and relaunches
```

## CLI Flags

```text
--toggle-control      Toggle T480s Control popup
--open-control <0..6> Open a specific Control tab
--toggle-expose       Toggle Exposé overlay
--toggle-term         Toggle Terminal Switcher
--toggle-transparency Toggle focused window opacity
--toggle-taskbar      Show/hide Windows taskbar
--launch-term <id>    Launch a terminal profile directly
--status              Exit 0 if running, 1 otherwise
--stop                Stop the running daemon
```
