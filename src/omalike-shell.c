#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <shellapi.h>
#include <powrprof.h>
#include <tlhelp32.h>
#include <psapi.h>
#define COBJMACROS
#include <objbase.h>
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <setupapi.h>
#include <winioctl.h>
#include <batclass.h>
#include <sddl.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include <math.h>

// Unified native Win32 GlazeWM desktop shell (TopBar + T480s Control + Expose)
// Replaces 3 duplicate .NET CLR processes (topbar.exe + control.exe + expose.exe)
// with a single native binary (~2-3 MB Private RAM, 0 process forks/sec, <1ms IPC).
//
// Compile with Zig (Clang):
//   zig cc -O2 -mwindows omarchy-shell.c -o omarchy-shell.exe \
//     -luser32 -lgdi32 -lws2_32 -lshell32 -lpowrprof -ladvapi32 -lole32 -lkernel32

// ---------------- Constants & Messages ----------------
#define WM_APP_BAR_CB          (WM_APP + 42)
#define WM_APP_TRAY            (WM_APP + 43)
#define WM_APP_WS_UPDATED      (WM_APP + 44)
#define WM_APP_WINDOWS_UPDATED (WM_APP + 45)
#define WM_APP_TOGGLE_CTRL     (WM_APP + 46)
#define WM_APP_TOGGLE_EXPOSE   (WM_APP + 47)
#define WM_APP_QUIT            (WM_APP + 48)
#define WM_APP_TOGGLE_TERM     (WM_APP + 49)
#define WM_APP_OPEN_CTRL_PAGE  (WM_APP + 50)
#define WM_APP_NET_UPDATED     (WM_APP + 51)
#define WM_APP_TOGGLE_BAT      (WM_APP + 52)
#define WM_APP_TOGGLE_CLIP     (WM_APP + 53)
#define WM_APP_TOGGLE_EMOJI    (WM_APP + 54)
#define WM_APP_PIN_CLIP        (WM_APP + 55)
#define WM_APP_OCR_CLIP        (WM_APP + 56)
#define WM_APP_MEDIA_UPDATED   (WM_APP + 57)
#define WM_APP_WIN_NUM         (WM_APP + 58)
#define WM_APP_VIVID_STEP      (WM_APP + 59)
#define WM_APP_SECBAR_CB       (WM_APP + 60)
#define WM_APP_HEAL_MODS       (WM_APP + 61)

#define TIMER_STATS            1
#define TIMER_HOTBAR           2
#define TIMER_START_WATCH      3
#define TIMER_PROCMON          4
#define TIMER_BAT_FLYOUT       5
#define TIMER_TOAST            6
#define TIMER_VIVID_OSD        7

#define ID_TRAY_OPEN           1001
#define ID_TRAY_QUIT           1002
#define ID_EXPOSE_FILTER       2001
#define ID_EXPOSE_LIST         2002
#define ID_CLIP_SEARCH         2010
#define ID_CLIP_LIST           2011
#define ID_EMOJI_SEARCH        2020
#define ID_EMOJI_LIST          2021

// Tokyo Night Palette
#define COL_BG      RGB(26, 27, 38)
#define COL_CARD    RGB(36, 40, 59)
#define COL_HOVER   RGB(52, 59, 88)
#define COL_SEL     RGB(65, 72, 104)
#define COL_BORDER  RGB(65, 72, 104)
#define COL_FG      RGB(192, 202, 245)
#define COL_TITLE   RGB(169, 177, 214)
#define COL_MUTED   RGB(86, 95, 137)
#define COL_MUTED2  RGB(115, 125, 165)
#define COL_ACCENT  RGB(122, 162, 247)
#define COL_CYAN    RGB(125, 207, 255)
#define COL_GREEN   RGB(158, 206, 106)
#define COL_AMBER   RGB(224, 175, 104)
#define COL_PURPLE  RGB(187, 154, 247)
#define COL_CRIT    RGB(247, 118, 142)

// Power scheme GUIDs
static const GUID GUID_HIGH_PERF       = { 0x8c5e7fda, 0xe8bf, 0x4a96, { 0x9a, 0x85, 0xa6, 0xe2, 0x3a, 0x8c, 0x63, 0x5c } };
static const GUID GUID_BALANCED        = { 0x381b4222, 0xf694, 0x41f0, { 0x96, 0x85, 0xff, 0x5b, 0xb2, 0x60, 0xdf, 0x2e } };
static const GUID GUID_SAVER           = { 0xa1841308, 0x3541, 0x4fab, { 0xbc, 0x81, 0xf7, 0x15, 0x56, 0xf2, 0x0b, 0x4a } };
static const GUID GUID_SUB_PROCESSOR   = { 0x54533251, 0x82be, 0x4824, { 0x96, 0xc1, 0x47, 0xb6, 0x0b, 0x74, 0x0d, 0x00 } };
static const GUID GUID_PROCTHROTTLEMAX = { 0xbc5038f7, 0x23e0, 0x4960, { 0x96, 0xda, 0x33, 0xab, 0xaf, 0x59, 0x35, 0xec } };
static const GUID GUID_SUB_VIDEO = { 0x7516b95f, 0xf776, 0x4464, { 0x8c, 0x53, 0x06, 0x16, 0x7f, 0x40, 0xcc, 0x99 } };
static const GUID GUID_VIDEO_BRIGHTNESS_NOTIFY = { 0xaded5e82, 0xb909, 0x4619, { 0x99, 0x49, 0xf5, 0xd7, 0x1d, 0xac, 0x0b, 0xcb } };

// Named sync objects (backwards compatible with existing scripts)
#define MUTEX_NAME         L"Global\\OmarchyShellDaemon"
#define EV_CTRL_TOGGLE     L"Global\\OmarchyControlToggle"
#define EV_EXPOSE_TOGGLE   L"Global\\OmarchyExposeToggle"
#define EV_CTRL_STOP       L"Global\\OmarchyControlStop"
#define EV_TERM_TOGGLE     L"Global\\OmarchyTermToggle"
#define EV_BAT_TOGGLE      L"Global\\OmarchyBatteryToggle"
#define EV_CLIP_TOGGLE     L"Global\\OmarchyClipboardToggle"
#define EV_EMOJI_TOGGLE    L"Global\\OmarchyEmojiToggle"
#define EV_PIN_CLIP        L"Global\\OmarchyPinClipboard"
#define EV_OCR_CLIP        L"Global\\OmarchyOcrClipboard"

static const GUID K_GUID_DEVCLASS_BATTERY = { 0x72631e54, 0x78a4, 0x11d0, { 0xbc, 0xf7, 0x00, 0xaa, 0x00, 0xb7, 0xb3, 0x2a } };

// ---------------- Globals ----------------
static HINSTANCE g_hInst = NULL;
static double g_dpiScale = 1.0;
static wchar_t g_configDir[MAX_PATH];

static HWND g_hwndBar = NULL;
static HWND g_hwndCtrl = NULL;
static HWND g_hwndExpose = NULL;
static HWND g_hwndScratch = NULL;
static HWND g_hwndScratchEdit = NULL;
static int g_scratchVisible = 0;
#define ID_SCRATCH_EDIT 2050
#define TIMER_SCRATCH_HIDE 2051
static RECT g_rcOpenDisplay;
static int g_odRunning = 0;
static int g_odPrevRunning = 0;

typedef struct {
    HWND hwnd;
    HMONITOR hMon;
    RECT monRc;
    int dpi;
    int barH;
    HFONT fontBar;
    int fullscreen;
} SecBarSlot;

static SecBarSlot g_secBars[4];
static int g_secBarCount = 0;
static int g_lastMonCount = 0;
static HWND g_dragWinHwnd = NULL;
static HMONITOR g_dragStartMon = NULL;

static int GetMonitorDpiValue(HMONITOR hMon) {
    typedef HRESULT (WINAPI *FnGetDpiForMonitor)(HMONITOR, int, UINT*, UINT*);
    static FnGetDpiForMonitor pGetDpi = NULL;
    static int inited = 0;
    if (!inited) {
        inited = 1;
        HMODULE hSh = LoadLibraryW(L"shcore.dll");
        if (hSh) pGetDpi = (FnGetDpiForMonitor)GetProcAddress(hSh, "GetDpiForMonitor");
    }
    if (pGetDpi && hMon) {
        UINT dx = 96, dy = 96;
        if (SUCCEEDED(pGetDpi(hMon, 0, &dx, &dy)) && dx >= 96) {
            return (int)dx;
        }
    }
    HDC hdc = GetDC(NULL);
    int d = hdc ? GetDeviceCaps(hdc, LOGPIXELSX) : 96;
    if (hdc) ReleaseDC(NULL, hdc);
    return (d >= 96) ? d : 96;
}

static int BarHeightForDpi(int dpi) {
    return MulDiv(24, (dpi >= 96) ? dpi : 96, 96);
}

static int SecPx(int dpi, int v) {
    return MulDiv(v, (dpi >= 96) ? dpi : 96, 96);
}

static COLORREF GetWorkspaceColor(const wchar_t* ws) {
    if (!ws || !ws[0]) return COL_ACCENT;
    if (_wcsicmp(ws, L"scratch") == 0) return RGB(15, 20, 38);
    if (lstrcmpW(ws, L"1") == 0) return RGB(158, 206, 106);
    if (lstrcmpW(ws, L"2") == 0) return RGB(247, 118, 142);
    if (lstrcmpW(ws, L"3") == 0) return RGB(224, 175, 104);
    if (lstrcmpW(ws, L"4") == 0) return RGB(255, 158, 100);
    if (lstrcmpW(ws, L"5") == 0) return RGB(187, 154, 247);
    if (lstrcmpW(ws, L"6") == 0) return RGB(125, 207, 255);
    if (lstrcmpW(ws, L"7") == 0) return RGB(115, 218, 202);
    if (lstrcmpW(ws, L"8") == 0) return RGB(255, 122, 147);
    if (lstrcmpW(ws, L"9") == 0) return RGB(157, 124, 216);
    return COL_ACCENT;
}

static COLORREF BlendColor(COLORREF base, COLORREF tint, double alpha) {
    int r = (int)(GetRValue(base) * (1.0 - alpha) + GetRValue(tint) * alpha + 0.5);
    int g = (int)(GetGValue(base) * (1.0 - alpha) + GetGValue(tint) * alpha + 0.5);
    int b = (int)(GetBValue(base) * (1.0 - alpha) + GetBValue(tint) * alpha + 0.5);
    return RGB(r, g, b);
}

static COLORREF DimColor(COLORREF c, double factor) {
    return BlendColor(COL_BG, c, factor);
}

static int IsProcessRunningW(const wchar_t* exeName) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    PROCESSENTRY32W pe; pe.dwSize = sizeof(pe);
    int found = 0;
    if (Process32FirstW(snap, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, exeName) == 0) { found = 1; break; }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return found;
}

static void KillProcessByNameW(const wchar_t* exeName) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return;
    PROCESSENTRY32W pe; pe.dwSize = sizeof(pe);
    if (Process32FirstW(snap, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, exeName) == 0) {
                HANDLE hp = OpenProcess(PROCESS_TERMINATE, FALSE, pe.th32ProcessID);
                if (hp) { TerminateProcess(hp, 0); CloseHandle(hp); }
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
}
static HWND g_hwndTerm = NULL;
static HWND g_hwndProcMon = NULL;
static HWND g_hwndQuick = NULL;
static HWND g_hwndMedia = NULL;
static HWND g_hwndBat = NULL;
static HWND g_hwndClip = NULL;
static HWND g_hwndClipSearch = NULL;
static HWND g_hwndClipList = NULL;
static HWND g_hwndEmoji = NULL;
static HWND g_hwndEmojiSearch = NULL;
static HWND g_hwndEmojiList = NULL;
static HWND g_hwndPin = NULL;
static HWND g_hwndToast = NULL;
static HWND g_hwndCal = NULL;
static HWND g_hwndExpFilter = NULL;
static HWND g_hwndExpList = NULL;
static UINT g_msgTaskbarCreated = 0;

static WNDPROC g_origFilterProc = NULL;
static WNDPROC g_origListProc = NULL;
static WNDPROC g_origClipSearchProc = NULL;
static WNDPROC g_origClipListProc = NULL;
static WNDPROC g_origEmojiSearchProc = NULL;
static WNDPROC g_origEmojiListProc = NULL;

static HFONT g_fontBar = NULL;
static HFONT g_fontIcon = NULL;
static HFONT g_fontHead = NULL;
static HFONT g_fontRow = NULL;
static HFONT g_fontRowBold = NULL;
static HFONT g_fontSub = NULL;
static HFONT g_fontFilter = NULL;

// Cached static glyph/label sizes (measured once in InitGdiResources)
static SIZE g_szMenu = {0}, g_szTools = {0}, g_szApps = {0}, g_szCtrl = {0}, g_szLock = {0}, g_szUnlock = {0};
static int g_fontBarCy = 0;

// Persistent double-buffer surface to eliminate CreateCompatibleDC/Bitmap churn per frame
typedef struct {
    HDC hdc;
    HBITMAP bmp;
    HBITMAP oldBmp;
    int w;
    int h;
} BackBuf;

static BackBuf g_bbBar = {0};
static int g_barDirty = 1;
static BackBuf g_bbCtrl = {0};
static BackBuf g_bbExp = {0};
static BackBuf g_bbTerm = {0};
static BackBuf g_bbPm = {0};
static BackBuf g_bbQuick = {0};
static BackBuf g_bbMedia = {0};
static BackBuf g_bbBat = {0};
static BackBuf g_bbClip = {0};
static BackBuf g_bbEmoji = {0};
static BackBuf g_bbToast = {0};
static BackBuf g_bbCal = {0};
static BackBuf g_bbTools = {0};
static HDC g_pinMemDc = NULL;
static HBITMAP g_pinMemOldBmp = NULL;

static HDC BackBufEnsure(BackBuf* bb, HDC hdcRef, int w, int h) {
    if (w <= 0 || h <= 0) return NULL;
    if (bb->hdc && bb->bmp && bb->w == w && bb->h == h) return bb->hdc;
    if (bb->hdc) {
        if (bb->oldBmp) SelectObject(bb->hdc, bb->oldBmp);
        if (bb->bmp) DeleteObject(bb->bmp);
        bb->bmp = NULL;
        bb->oldBmp = NULL;
    } else {
        bb->hdc = CreateCompatibleDC(hdcRef);
        if (!bb->hdc) return NULL;
    }
    bb->bmp = CreateCompatibleBitmap(hdcRef, w, h);
    if (!bb->bmp) return NULL;
    bb->oldBmp = (HBITMAP)SelectObject(bb->hdc, bb->bmp);
    bb->w = w;
    bb->h = h;
    return bb->hdc;
}

static void BackBufFree(BackBuf* bb) {
    if (bb->hdc) {
        if (bb->oldBmp) SelectObject(bb->hdc, bb->oldBmp);
        if (bb->bmp) DeleteObject(bb->bmp);
        DeleteDC(bb->hdc);
    }
    bb->hdc = NULL;
    bb->bmp = NULL;
    bb->oldBmp = NULL;
    bb->w = 0;
    bb->h = 0;
}

static HBRUSH g_brBg = NULL;
static HBRUSH g_brCard = NULL;
static HBRUSH g_brHover = NULL;
static HBRUSH g_brSel = NULL;
static HPEN g_penBorder = NULL;
static HPEN g_penAccent = NULL;

static volatile LONG g_running = 1;
static HANDLE g_evCtrlToggle = NULL;
static HANDLE g_evExposeToggle = NULL;
static HANDLE g_evTermToggle = NULL;
static HANDLE g_evBatToggle = NULL;
static HANDLE g_evClipToggle = NULL;
static HANDLE g_evEmojiToggle = NULL;
static HANDLE g_evPinClip = NULL;
static HANDLE g_evOcrClip = NULL;
static HANDLE g_evStop = NULL;
static HANDLE g_evCtrlPage[7] = { NULL, NULL, NULL, NULL, NULL, NULL, NULL };
static const wchar_t* g_evCtrlPageNames[7] = {
    L"Global\\OmarchyControlPage0",
    L"Global\\OmarchyControlPage1",
    L"Global\\OmarchyControlPage2",
    L"Global\\OmarchyControlPage3",
    L"Global\\OmarchyControlPage4",
    L"Global\\OmarchyControlPage5",
    L"Global\\OmarchyControlPage6"
};
static HANDLE g_wsThread = NULL;
static HANDLE g_evThread = NULL;
static HANDLE g_extThread = NULL;
static HANDLE g_evExtRefresh = NULL;

static int Px(double v) {
    int r = (int)(v * g_dpiScale + (v >= 0 ? 0.5 : -0.5));
    return r;
}

static void TrimWorkingSet(void) {
    SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1);
}

// Coalescable idle timer helper (lets Windows keep CPU cores in deep C-states)
typedef UINT_PTR (WINAPI *PFN_SetCoalescableTimer)(HWND, UINT_PTR, UINT, TIMERPROC, ULONG);
static UINT_PTR SetIdleTimer(HWND hwnd, UINT_PTR id, UINT elapseMs, ULONG tolMs) {
    static PFN_SetCoalescableTimer pfn = NULL;
    static int resolved = 0;
    if (!resolved) {
        HMODULE u32 = GetModuleHandleW(L"user32.dll");
        if (u32) pfn = (PFN_SetCoalescableTimer)GetProcAddress(u32, "SetCoalescableTimer");
        resolved = 1;
    }
    if (pfn) return pfn(hwnd, id, elapseMs, NULL, tolMs);
    return SetTimer(hwnd, id, elapseMs, NULL);
}

// ---------------- Data Structures ----------------
#define MAX_WS 24
#define MAX_WINS 128
#define MAX_WS_WINS 32

typedef struct {
    wchar_t name[16];
    int hasFocus;
    int isDisplayed;
    int isScratch;
    RECT hitRect;
} WorkspaceInfo;

typedef struct {
    char id[40];
    HWND hwnd;
    DWORD pid;
    wchar_t procName[40];
    wchar_t title[128];
    wchar_t wsName[16];
    int hasFocus;
    int isMinimized;
    HICON hIcon;
    RECT hitRect;
} WinItem;

typedef struct {
    wchar_t name[16];
    int hasFocus;
    int isDisplayed;
    int winCount;
    WinItem wins[MAX_WS_WINS];
    RECT cardRect;
} WorkspaceGroup;

typedef struct {
    wchar_t procName[40];
    HICON hIcon;
} IconCacheEntry;

// TopBar extensions
#define MAX_EXT 12
typedef struct {
    char name[48];
    wchar_t label[32];
    wchar_t display[32];
    DWORD intervalMs;
    DWORD lastPoll;
    char statusCmd[512];
    char clickCmd[512];
    char onMatch[64];
    int showOutput;
    COLORREF colorOn;
    COLORREF colorOff;
    int isOn;
    int hasResult;
    RECT hitRect;
} BarExt;

static CRITICAL_SECTION g_extLock;
static BarExt g_exts[MAX_EXT];
static int g_extCount = 0;

// TopBar state
static CRITICAL_SECTION g_stateLock;
static WorkspaceInfo g_ws[MAX_WS];
static int g_wsCount = 0;
static wchar_t g_focusedTitle[128];
static int g_focusLocked = 0;
static int g_appBarReg = 0;
static int g_barHeight = 24;

static RECT g_rcMenu, g_rcTools, g_rcApps, g_rcFocus, g_rcCtrl, g_rcTopCpu, g_rcTopMem, g_rcTopBat, g_rcTopClock;
static RECT g_rcTopMedia, g_rcTopVol, g_rcTopNet;
static char g_hoverId[48] = "";
enum {
    HOV_NONE = 0, HOV_MENU, HOV_TOOLS, HOV_APPS, HOV_CPU, HOV_MEM, HOV_BAT, HOV_FOCUS, HOV_CTRL, HOV_WS, HOV_EXT,
    HOV_MEDIA, HOV_VOL, HOV_NET
};
static int g_hoverKind = HOV_NONE;
static int g_hoverIdx = -1;

// Preformatted stat strings (updated only when values change)
static wchar_t g_cpuTxt[32] = L"CPU 0%";
static wchar_t g_memTxt[48] = L"0.0/0.0G";
static wchar_t g_batTxt[32] = L"100%";
static int g_cpuTxtW = 0, g_memTxtW = 0, g_batTxtW = 0, g_clockTxtW = 0;
static int g_extTxtW[MAX_EXT] = {0};
static wchar_t g_extLastDisp[MAX_EXT][32];
static wchar_t g_wsLastName[MAX_WS][32];
static int g_wsTxtW[MAX_WS] = {0};
static int g_prevBatPct = -1;
static int g_prevCpuPct = -1;
static int g_prevMemTenths = -1;
static int g_prevClockSec = -1;
static int g_prevClockMin = -1;
static int g_prevClockHr = -1;

// Native Core Audio / Media / Network + Cloudflare WARP strip state
static const GUID K_CLSID_MMDeviceEnumerator = { 0xBCDE0395, 0xE52F, 0x467C, { 0x8E, 0x3D, 0xC4, 0x57, 0x92, 0x91, 0x69, 0x2E } };
static const GUID K_IID_IMMDeviceEnumerator  = { 0xA95664D2, 0x9614, 0x4F35, { 0xA7, 0x46, 0xDE, 0x8D, 0xB6, 0x36, 0x17, 0xE6 } };
static const GUID K_IID_IAudioEndpointVolume = { 0x5CDF2C82, 0x841E, 0x4546, { 0x97, 0x22, 0x0C, 0xF7, 0x40, 0x78, 0x22, 0x9A } };

static int g_comInited = 0;
static IAudioEndpointVolume* g_pEndpointVol = NULL;
static int g_volPct = -1;
static int g_volMuted = 0;
static int g_prevVolPct = -2;
static int g_prevVolMuted = -1;
static wchar_t g_volTxt[16] = L"VOL --";
static int g_volTxtW = 0;

// Network / Cloudflare WARP state (updated on demand by one-shot worker thread, 0 idle polling)
static CRITICAL_SECTION g_netLock;
static int g_netKind = 0; // 0 = Offline, 1 = Wi-Fi, 2 = Ethernet
static wchar_t g_netName[64] = L"Checking...";
static int g_warpInstalled = 0;
static int g_warpState = 0; // 0 = Unknown, 1 = Disconnected, 2 = Connected
static volatile LONG g_warpBusy = 0;
static volatile LONG g_netRefreshing = 0;
static wchar_t g_netLabelTxt[24] = L"WARP";
static int g_netTxtW = 0;
static wchar_t g_netLastLabel[24] = L"";

// Quick flyout popup state (0 background timer when closed)
static int g_quickVisible = 0;
static int g_quickDragVol = 0;
static int g_quickHover = 0;
static RECT g_qRcSlider, g_qRcMute, g_qRcPrev, g_qRcPlay, g_qRcNext, g_qRcWarp, g_qRcNetSet;

// Native SMTC (GlobalSystemMediaTransportControlsSessionManager) state
static CRITICAL_SECTION g_mediaLock;
static int g_mediaHasSession = 0;
static int g_mediaPlaying = 0;
static wchar_t g_mediaTitle[160] = L"";
static wchar_t g_mediaArtist[128] = L"";
static wchar_t g_mediaApp[64] = L"";
static wchar_t g_mediaPillTxt[96] = L"";
static wchar_t g_mediaLastPillTxt[96] = L"";
static int g_mediaPillW = 0;
static volatile LONG g_mediaRefreshing = 0;
static DWORD g_mediaLastTick = 0;

// Lazy Media Player popup state (OmarchyMediaWnd — 0 background timer when closed)
static int g_mediaVisible = 0;
static int g_mediaHover = 0;
static RECT g_mRcPrev, g_mRcPlay, g_mRcNext;

// On-demand Process Monitor popup (0 background work when closed!)
#define PM_MAX_ROWS 10
typedef struct {
    DWORD pid;
    wchar_t name[64];
    double value; // MB for RAM mode, % for CPU mode
    int isProtected;
    RECT killRect;
} PmRow;

typedef struct {
    DWORD pid;
    ULONGLONG cpuTime;
} PmCpuPrev;

static int g_pmVisible = 0;
static int g_pmMode = 0; // 0 = CPU, 1 = RAM
static int g_pmRowCount = 0;
static int g_pmHoverRow = -1;
static int g_pmHoverKill = -1;
static int g_pmHasDelta = 0;
static ULONGLONG g_pmPrevSysTotal = 0;
static PmRow* g_pmRows = NULL;
static PmCpuPrev* g_pmPrev = NULL;
static int g_pmPrevCount = 0;
static RECT g_pmRcTabCpu, g_pmRcTabMem;

// System stats
static int g_cpuPct = 0;
static double g_memUsedG = 0.0, g_memTotalG = 0.0;
static int g_batPct = 100, g_batCharging = 1;
static wchar_t g_clockText[64];
static ULARGE_INTEGER g_prevIdle, g_prevKernel, g_prevUser;
static int g_hasPrevCpu = 0;

// WebSocket state
static CRITICAL_SECTION g_wsSockLock;
static SOCKET g_wsSock = INVALID_SOCKET;
static volatile LONG g_wsConnected = 0;
static int g_sentInitialRedraw = 0;

// Expose state
static CRITICAL_SECTION g_expLock;
static WinItem g_wsWins[MAX_WINS];
static int g_wsWinCount = 0;
static volatile LONG g_wsWinsFresh = 0;

static void InvalidateTopBar(void) {
    g_barDirty = 1;
    if (g_hwndBar) InvalidateRect(g_hwndBar, NULL, FALSE);
}

static WorkspaceGroup g_wsGroups[MAX_WS];
static int g_wsGroupCount = 0;
static WorkspaceGroup* g_filtGroups = NULL;
static int g_filtGroupCount = 0;

static WinItem* g_allWins = NULL;
static int g_allWinCount = 0;
typedef struct {
    int rowType;    // 0 = single window, 1 = group header, 2 = indented child window
    int groupCount; // number of windows in group (for rowType == 1)
    int isExpanded; // whether group is expanded (for rowType == 1)
} CompactRowMeta;

static WinItem* g_filtWins = NULL;
static CompactRowMeta* g_filtMeta = NULL;
static int g_filtWinCount = 0;
static wchar_t g_expExpandedProcs[16][40];
static int g_expExpandedCount = 0;
static int g_expDragActive = 0;
static int g_expDragStartIdx = -1;
static IconCacheEntry g_iconCache[64];
static int g_iconCacheCount = 0;

static void EnsureExposeBuffers(void) {
    if (!g_filtGroups) g_filtGroups = (WorkspaceGroup*)calloc(MAX_WS, sizeof(WorkspaceGroup));
    if (!g_allWins) g_allWins = (WinItem*)calloc(MAX_WINS, sizeof(WinItem));
    if (!g_filtWins) g_filtWins = (WinItem*)calloc(MAX_WINS, sizeof(WinItem));
    if (!g_filtMeta) g_filtMeta = (CompactRowMeta*)calloc(MAX_WINS, sizeof(CompactRowMeta));
}

static void FreeExposeBuffers(void) {
    for (int i = 0; i < g_iconCacheCount; i++) {
        if (g_iconCache[i].hIcon) {
            DestroyIcon(g_iconCache[i].hIcon);
            g_iconCache[i].hIcon = NULL;
        }
    }
    g_iconCacheCount = 0;
    if (g_filtGroups) { free(g_filtGroups); g_filtGroups = NULL; }
    if (g_allWins) { free(g_allWins); g_allWins = NULL; }
    if (g_filtWins) { free(g_filtWins); g_filtWins = NULL; }
    if (g_filtMeta) { free(g_filtMeta); g_filtMeta = NULL; }
    g_filtGroupCount = 0;
    if (!g_allWins) return;
    g_allWinCount = 0;
    g_filtWinCount = 0;
}
static int g_expAutoShown = 0;
static int g_expVisible = 0;
static int g_expMode = 0; // 0 = compact right-side panel (Start Menu), 1 = full-screen multi-workspace Expose
static int g_expCompactAll = 0;   // 0 = per-desktop (default), 1 = all desktops (persisted in HKCU\Software\OmarchyShell)
static int g_expCompactGroup = 1; // 1 = grouped by app (default), 0 = flat list (persisted in HKCU\Software\OmarchyShell)
static int g_toolTermSwitcher = 1;
static int g_toolStartExpose = 1;
static int g_toolHotbar = 1;
static int g_toolAutoPower = 1;
static int g_toolExtensions = 1;
static int g_toolNoTurboAc = 0;
static int g_toolAutoUnstick = 1;
static int g_brightBoost = 0;
static int g_brightBoostLvl = 0; // 0=normal (100%), 1..10 = 110%..200% Vivid gamma overdrive (10% steps)
static int g_lastHwBright = 100;
static int g_hwBrightInited = 0;
static int g_vividArmed = 0;
static DWORD g_lastVividTick = 0;
static DWORD g_hwSetCooldownUntil = 0;
static HPOWERNOTIFY g_hBrightNotify = NULL;
static HWND g_hwndVividOsd = NULL;
static HHOOK g_kbHook = NULL;
static int g_winNumFired = 0;
static int g_barFullscreen = 0;
static RECT g_rcCompactAllChk;
static RECT g_rcCompactGroupChk;
static int g_expSel = 0;
static int g_expSelWs = 0;
static int g_expSelWin = 0;
static int g_expScrollX = 0;
static int g_expMaxScrollX = 0;

// Control popup state (G-Helper style 2-level group tabs + numbered items)
#define CTRL_TAB_COUNT 6
#define CTRL_MAX_ITEMS 10
static HICON g_trayIcon = NULL;
static int g_trayAdded = 0;
static int g_ctrlVisible = 0;
static int g_ctrlTab = 0;        // 0=Power, 1=Fans, 2=Display, 3=Apps, 4=System, 5=Tools
static int g_ctrlMode = 0;       // 0=group-pick (1-6 switches tab), 1=item-pick (1-9 runs item)
static int g_ctrlSel = 0;        // selected item index within active tab
static int g_ctrlHoverTab = -1;
static int g_ctrlHoverItem = -1;
static int g_ctrlPowerScheme = -1; // 0=Saver, 1=Balanced, 2=High Perf, -1=Other
static int g_ctrlOnAc = 1;
static int g_ctrlBatPct = 100;
static int g_ctrlBatCharging = 0;
static int g_ctrlFanMode = -1;   // 0=BIOS, 1=Smart, 2=Quiet, 3=Cool, 4=Manual, 5=Max, -1=Unknown
static int g_ctrlNightLightOn = -1; // -1=unknown/missing, 0=OFF, 1=ON
static int g_statsTimerOnBat = -1;  // tracks AC/battery timer cadence
static int g_trimmedAfterBoot = 0;
static RECT g_ctrlTabRects[CTRL_TAB_COUNT];
static RECT g_ctrlItemRects[CTRL_MAX_ITEMS];
static DWORD g_dwellStart = 0;
static DWORD g_lastHotbar = 0;
static DWORD g_lastPowerCheck = 0;
static BYTE g_lastAcLine = 255;

// Terminal switcher state
static int g_termVisible = 0;
static int g_termSel = 0;

// Forward declarations
static void ToggleControl(void);
static void ShowControl(void);
static void HideControl(void);
static void ResizeControlForPage(void);
static void ToggleExpose(void);
static void ShowExpose(int autoFromStart);
static void HideExpose(void);
static void ToggleTermSwitcher(void);
static void ShowTermSwitcher(void);
static void HideTermSwitcher(void);
static void ToggleProcMon(int mode);
static void ShowProcMon(int mode);
static void HideProcMon(void);
static void LaunchTermProfile(const wchar_t* profile);
static void AddTrayIcon(HWND owner);
static void SetAppBarPos(HWND hwnd);
static int WsSendText(const char* text);
static void QuitAll(void);

// ---------------- Utility Helpers ----------------
static void Utf8ToWide(const char* src, int srcLen, wchar_t* dst, int dstCap) {
    if (!dst || dstCap <= 0) return;
    dst[0] = L'\0';
    if (!src || srcLen == 0) return;
    int n = MultiByteToWideChar(CP_UTF8, 0, src, srcLen, dst, dstCap - 1);
    if (n > 0) dst[n] = L'\0';
    else dst[0] = L'\0';
}

static void LaunchHidden(const wchar_t* file, const wchar_t* args) {
    wchar_t cmd[2048];
    if (args && args[0])
        wsprintfW(cmd, L"\"%s\" %s", file, args);
    else
        wsprintfW(cmd, L"\"%s\"", file);

    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    ZeroMemory(&pi, sizeof(pi));
    if (CreateProcessW(NULL, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
}

static void ShellOpen(const wchar_t* target, const wchar_t* verb, const wchar_t* args) {
    ShellExecuteW(NULL, verb, target, args, NULL, SW_SHOWNORMAL);
}

static void ToggleActiveWindowTransparency(int targetPct) {
    HWND hwnd = GetForegroundWindow();
    if (!hwnd || !IsWindow(hwnd)) return;
    if (hwnd == g_hwndBar || hwnd == g_hwndCtrl || hwnd == g_hwndExpose || hwnd == g_hwndTerm) return;
    if (targetPct < 40 || targetPct > 100) targetPct = 92;
    BYTE targetAlpha = (BYTE)((255 * targetPct + 50) / 100);
    LONG_PTR ex = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    if (ex & WS_EX_LAYERED) {
        COLORREF key = 0;
        BYTE alpha = 255;
        DWORD flags = 0;
        if (GetLayeredWindowAttributes(hwnd, &key, &alpha, &flags) && alpha < 250) {
            SetLayeredWindowAttributes(hwnd, 0, 255, LWA_ALPHA);
            return;
        }
    } else {
        SetWindowLongPtrW(hwnd, GWL_EXSTYLE, ex | WS_EX_LAYERED);
    }
    SetLayeredWindowAttributes(hwnd, 0, targetAlpha, LWA_ALPHA);
}

static void ToggleTaskbarVisibility(void) {
    HWND tray = FindWindowW(L"Shell_TrayWnd", NULL);
    HWND secTray = FindWindowW(L"Shell_SecondaryTrayWnd", NULL);
    int vis = (tray && IsWindowVisible(tray)) ? 1 : 0;
    int cmd = vis ? SW_HIDE : SW_SHOW;
    if (tray) ShowWindow(tray, cmd);
    if (secTray) ShowWindow(secTray, cmd);
}

static void RunPsHidden(const wchar_t* scriptName, const wchar_t* extraArgs) {
    wchar_t path[MAX_PATH];
    wsprintfW(path, L"%s\\%s", g_configDir, scriptName);
    if (GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES) return;
    wchar_t args[1024];
    if (extraArgs && extraArgs[0])
        wsprintfW(args, L"-NoProfile -ExecutionPolicy Bypass -File \"%s\" %s", path, extraArgs);
    else
        wsprintfW(args, L"-NoProfile -ExecutionPolicy Bypass -File \"%s\"", path);
    LaunchHidden(L"powershell.exe", args);
}

static void RunPsConsole(const wchar_t* scriptName) {
    wchar_t path[MAX_PATH];
    wsprintfW(path, L"%s\\%s", g_configDir, scriptName);
    if (GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES) return;
    wchar_t args[1024];
    wsprintfW(args, L"powershell.exe -NoProfile -ExecutionPolicy Bypass -File \"%s\"", path);
    ShellOpen(L"wt.exe", NULL, args);
}

static void SetPowerScheme(const GUID* scheme) {
    PowerSetActiveScheme(NULL, scheme);
}

static int ReadNoTurboAcState(void) {
    GUID* pActive = NULL;
    DWORD val = 100;
    if (PowerGetActiveScheme(NULL, &pActive) == ERROR_SUCCESS && pActive) {
        PowerReadACValueIndex(NULL, pActive, &GUID_SUB_PROCESSOR, &GUID_PROCTHROTTLEMAX, &val);
        LocalFree(pActive);
    }
    return (val <= 99) ? 1 : 0;
}

static void ApplyNoTurboAcState(int disableTurbo) {
    DWORD target = disableTurbo ? 99 : 100;
    PowerWriteACValueIndex(NULL, &GUID_BALANCED, &GUID_SUB_PROCESSOR, &GUID_PROCTHROTTLEMAX, target);
    PowerWriteACValueIndex(NULL, &GUID_HIGH_PERF, &GUID_SUB_PROCESSOR, &GUID_PROCTHROTTLEMAX, target);
    PowerWriteACValueIndex(NULL, &GUID_SAVER, &GUID_SUB_PROCESSOR, &GUID_PROCTHROTTLEMAX, target);
    GUID* pActive = NULL;
    if (PowerGetActiveScheme(NULL, &pActive) == ERROR_SUCCESS && pActive) {
        PowerWriteACValueIndex(NULL, pActive, &GUID_SUB_PROCESSOR, &GUID_PROCTHROTTLEMAX, target);
        PowerSetActiveScheme(NULL, pActive);
        LocalFree(pActive);
    }
    g_toolNoTurboAc = disableTurbo ? 1 : 0;
    if (g_hwndBat && IsWindowVisible(g_hwndBat)) InvalidateRect(g_hwndBat, NULL, FALSE);
    if (g_hwndCtrl && IsWindowVisible(g_hwndCtrl)) InvalidateRect(g_hwndCtrl, NULL, FALSE);
}

static void ShowVividOsd(int level);

typedef struct {
    BYTE ucDisplayPolicy;
    BYTE ucACBrightness;
    BYTE ucDCBrightness;
} LCD_DISPLAY_BRIGHTNESS;

static int GetHardwareBrightnessPct(void) {
    HANDLE h = CreateFileW(L"\\\\.\\LCD", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return g_lastHwBright;
    LCD_DISPLAY_BRIGHTNESS db;
    ZeroMemory(&db, sizeof(db));
    DWORD ret = 0;
    int pct = g_lastHwBright;
    if (DeviceIoControl(h, 0x00230498u, NULL, 0, &db, sizeof(db), &ret, NULL)) {
        SYSTEM_POWER_STATUS sps;
        int onBat = (GetSystemPowerStatus(&sps) && sps.ACLineStatus == 0);
        pct = onBat ? (int)db.ucDCBrightness : (int)db.ucACBrightness;
    }
    CloseHandle(h);
    return pct;
}

static void SetHardwareBrightnessPct(int pct) {
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    // 1. Update Windows Power Manager (both AC and DC)
    GUID* pActive = NULL;
    if (PowerGetActiveScheme(NULL, &pActive) == ERROR_SUCCESS && pActive) {
        PowerWriteACValueIndex(NULL, pActive, &GUID_SUB_VIDEO, &GUID_VIDEO_BRIGHTNESS_NOTIFY, (DWORD)pct);
        PowerWriteDCValueIndex(NULL, pActive, &GUID_SUB_VIDEO, &GUID_VIDEO_BRIGHTNESS_NOTIFY, (DWORD)pct);
        PowerSetActiveScheme(NULL, pActive);
        LocalFree(pActive);
    }
    // 2. Also notify the \\.\LCD ACPI driver directly so Fn+F6 sees 99% every time
    HANDLE h = CreateFileW(L"\\\\.\\LCD", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           NULL, OPEN_EXISTING, 0, NULL);
    if (h != INVALID_HANDLE_VALUE) {
        LCD_DISPLAY_BRIGHTNESS db;
        db.ucDisplayPolicy = 3;
        db.ucACBrightness = (BYTE)pct;
        db.ucDCBrightness = (BYTE)pct;
        DWORD ret = 0;
        DeviceIoControl(h, 0x0023049Cu, &db, sizeof(db), NULL, 0, &ret, NULL);
        CloseHandle(h);
    }
    g_lastHwBright = pct;
    g_hwSetCooldownUntil = GetTickCount() + 35;
}

static wchar_t g_osdLabel[64] = L"";
static int g_osdPct = 100;
static int g_osdCustom = 0;

// ---------------- Multi-Monitor Info, DDC/CI & Per-Monitor Software Brightness ----------------
#define MAX_DISP_MONS 6

typedef struct {
    HMONITOR hMon;
    wchar_t devName[32];
    wchar_t friendly[64];
    RECT monRc;
    int x, y, w, h;
    int dpi;
    int isPrimary;
    int isInternal;
    int hasDdc;
    DWORD ddcMin, ddcMax;
    int brightPct;
    RECT cardRect;
    RECT sliderRect;
} DispMonInfo;

typedef struct {
    wchar_t devName[32];
    int pct;
} SwBrightEntry;

static SwBrightEntry g_swBright[8];
static int g_swBrightCount = 0;

typedef struct {
    HANDLE hPhysicalMonitor;
    WCHAR szPhysicalMonitorDescription[128];
} DXVA2_PHYS_MON;

typedef BOOL (WINAPI *FnGetNumPhysMon)(HMONITOR, LPDWORD);
typedef BOOL (WINAPI *FnGetPhysMons)(HMONITOR, DWORD, DXVA2_PHYS_MON*);
typedef BOOL (WINAPI *FnDestroyPhysMons)(DWORD, DXVA2_PHYS_MON*);
typedef BOOL (WINAPI *FnGetMonBright)(HANDLE, LPDWORD, LPDWORD, LPDWORD);
typedef BOOL (WINAPI *FnSetMonBright)(HANDLE, DWORD);

static HMODULE g_hDxva2 = NULL;
static int g_dxva2Inited = 0;
static FnGetNumPhysMon   pGetNumPhysMon = NULL;
static FnGetPhysMons     pGetPhysMons = NULL;
static FnDestroyPhysMons pDestroyPhysMons = NULL;
static FnGetMonBright    pGetMonBright = NULL;
static FnSetMonBright    pSetMonBright = NULL;

static void InitDxva2(void) {
    if (g_dxva2Inited) return;
    g_dxva2Inited = 1;
    g_hDxva2 = LoadLibraryW(L"dxva2.dll");
    if (g_hDxva2) {
        pGetNumPhysMon   = (FnGetNumPhysMon)GetProcAddress(g_hDxva2, "GetNumberOfPhysicalMonitorsFromHMONITOR");
        pGetPhysMons     = (FnGetPhysMons)GetProcAddress(g_hDxva2, "GetPhysicalMonitorsFromHMONITOR");
        pDestroyPhysMons = (FnDestroyPhysMons)GetProcAddress(g_hDxva2, "DestroyPhysicalMonitors");
        pGetMonBright    = (FnGetMonBright)GetProcAddress(g_hDxva2, "GetMonitorBrightness");
        pSetMonBright    = (FnSetMonBright)GetProcAddress(g_hDxva2, "SetMonitorBrightness");
    }
}

static int GetSwBrightPct(const wchar_t* devName) {
    for (int i = 0; i < g_swBrightCount; i++) {
        if (_wcsicmp(g_swBright[i].devName, devName) == 0) return g_swBright[i].pct;
    }
    HKEY hk = NULL;
    int pct = 100;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\OmarchyShell\\MonitorBrightness", 0, KEY_QUERY_VALUE, &hk) == ERROR_SUCCESS) {
        DWORD val = 100, sz = sizeof(val), type = 0;
        if (RegQueryValueExW(hk, devName, NULL, &type, (BYTE*)&val, &sz) == ERROR_SUCCESS && type == REG_DWORD) {
            if ((int)val >= 15 && (int)val <= 200) pct = (int)val;
        }
        RegCloseKey(hk);
    }
    if (g_swBrightCount < 8) {
        lstrcpynW(g_swBright[g_swBrightCount].devName, devName, 32);
        g_swBright[g_swBrightCount].pct = pct;
        g_swBrightCount++;
    }
    return pct;
}

static void SaveSwBrightPct(const wchar_t* devName, int pct) {
    if (pct < 15) pct = 15;
    if (pct > 200) pct = 200;
    int found = 0;
    for (int i = 0; i < g_swBrightCount; i++) {
        if (_wcsicmp(g_swBright[i].devName, devName) == 0) {
            g_swBright[i].pct = pct;
            found = 1;
            break;
        }
    }
    if (!found && g_swBrightCount < 8) {
        lstrcpynW(g_swBright[g_swBrightCount].devName, devName, 32);
        g_swBright[g_swBrightCount].pct = pct;
        g_swBrightCount++;
    }
    HKEY hk = NULL;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\OmarchyShell\\MonitorBrightness", 0, NULL, 0, KEY_SET_VALUE, NULL, &hk, NULL) == ERROR_SUCCESS) {
        DWORD v = (DWORD)pct;
        RegSetValueExW(hk, devName, 0, REG_DWORD, (const BYTE*)&v, sizeof(v));
        RegCloseKey(hk);
    }
}

static int ApplyMonitorGammaBrightness(const wchar_t* devName, int pct) {
    if (!devName || !devName[0]) return 0;
    if (pct < 15) pct = 15;
    if (pct > 200) pct = 200;
    WORD ramp[3][256];
    for (int i = 0; i < 256; i++) {
        double v;
        if (pct < 100) {
            double scale = (double)pct / 100.0;
            v = (double)i * 257.0 * scale;
        } else if (pct > 100) {
            double t = (double)(pct - 100) / 100.0;
            double gamma = 1.0 + 0.72 * t;
            double lift  = 1.0 + 0.12 * t;
            double x = (double)i / 255.0;
            double y = pow(x, 1.0 / gamma) * lift;
            if (y > 1.0) y = 1.0;
            v = y * 65535.0;
        } else {
            v = (double)i * 257.0;
        }
        if (v < 0.0) v = 0.0;
        if (v > 65535.0) v = 65535.0;
        WORD w = (WORD)(v + 0.5);
        ramp[0][i] = w;
        ramp[1][i] = w;
        ramp[2][i] = w;
    }
    int ok = 0;
    HDC hdc = CreateDCW(L"DISPLAY", devName, NULL, NULL);
    if (hdc) {
        ok = SetDeviceGammaRamp(hdc, ramp) ? 1 : 0;
        DeleteDC(hdc);
    }
    return ok;
}

static int DdcGetBrightness(HMONITOR hMon, DWORD* outMin, DWORD* outCur, DWORD* outMax) {
    InitDxva2();
    if (!pGetNumPhysMon || !pGetPhysMons || !pDestroyPhysMons || !pGetMonBright) return 0;
    DWORD count = 0;
    if (!pGetNumPhysMon(hMon, &count) || count == 0 || count > 4) return 0;
    DXVA2_PHYS_MON mons[4];
    if (!pGetPhysMons(hMon, count, mons)) return 0;
    DWORD mn = 0, cur = 0, mx = 100;
    int ok = pGetMonBright(mons[0].hPhysicalMonitor, &mn, &cur, &mx) ? 1 : 0;
    pDestroyPhysMons(count, mons);
    if (ok && mx > mn) {
        if (outMin) *outMin = mn;
        if (outCur) *outCur = cur;
        if (outMax) *outMax = mx;
        return 1;
    }
    return 0;
}

static int DdcSetBrightnessPct(HMONITOR hMon, DWORD mn, DWORD mx, int pct) {
    InitDxva2();
    if (!pGetNumPhysMon || !pGetPhysMons || !pDestroyPhysMons || !pSetMonBright) return 0;
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    DWORD count = 0;
    if (!pGetNumPhysMon(hMon, &count) || count == 0 || count > 4) return 0;
    DXVA2_PHYS_MON mons[4];
    if (!pGetPhysMons(hMon, count, mons)) return 0;
    DWORD val = mn + (DWORD)(((mx - mn) * (DWORD)pct + 50) / 100);
    int ok = pSetMonBright(mons[0].hPhysicalMonitor, val) ? 1 : 0;
    pDestroyPhysMons(count, mons);
    return ok;
}

typedef struct {
    wchar_t devName[32];
    int probed;
    int hasDdc;
    DWORD ddcMin;
    DWORD ddcMax;
} DdcCacheEntry;

static DdcCacheEntry g_ddcCache[8];
static int g_ddcCacheCount = 0;

static void ResetDdcCache(void) {
    g_ddcCacheCount = 0;
}

static int DdcGetCached(HMONITOR hMon, const wchar_t* devName, DWORD* outMin, DWORD* outCur, DWORD* outMax) {
    for (int i = 0; i < g_ddcCacheCount; i++) {
        if (_wcsicmp(g_ddcCache[i].devName, devName) == 0) {
            if (!g_ddcCache[i].hasDdc) return 0;
            return DdcGetBrightness(hMon, outMin, outCur, outMax);
        }
    }
    DWORD mn = 0, cur = 100, mx = 100;
    int ok = DdcGetBrightness(hMon, &mn, &cur, &mx);
    if (g_ddcCacheCount < 8) {
        DdcCacheEntry* e = &g_ddcCache[g_ddcCacheCount++];
        lstrcpynW(e->devName, devName, 32);
        e->probed = 1;
        e->hasDdc = ok;
        e->ddcMin = mn;
        e->ddcMax = mx;
    }
    if (ok) {
        if (outMin) *outMin = mn;
        if (outCur) *outCur = cur;
        if (outMax) *outMax = mx;
    }
    return ok;
}

static void LookupDisplayConfigMeta(const wchar_t* gdiName, wchar_t* outFriendly, int friendlyCap, int* outInternal) {
    if (outFriendly && friendlyCap > 0) outFriendly[0] = L'\0';
    if (outInternal) *outInternal = 0;

    UINT32 pathCount = 0, modeCount = 0;
    if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &pathCount, &modeCount) != ERROR_SUCCESS || pathCount == 0)
        return;
    DISPLAYCONFIG_PATH_INFO* paths = (DISPLAYCONFIG_PATH_INFO*)malloc(sizeof(DISPLAYCONFIG_PATH_INFO) * pathCount);
    DISPLAYCONFIG_MODE_INFO* modes = (DISPLAYCONFIG_MODE_INFO*)malloc(sizeof(DISPLAYCONFIG_MODE_INFO) * modeCount);
    if (!paths || !modes) {
        free(paths); free(modes);
        return;
    }
    if (QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &pathCount, paths, &modeCount, modes, NULL) == ERROR_SUCCESS) {
        for (UINT32 i = 0; i < pathCount; i++) {
            DISPLAYCONFIG_SOURCE_DEVICE_NAME srcName;
            ZeroMemory(&srcName, sizeof(srcName));
            srcName.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME;
            srcName.header.size = sizeof(srcName);
            srcName.header.adapterId = paths[i].sourceInfo.adapterId;
            srcName.header.id = paths[i].sourceInfo.id;
            if (DisplayConfigGetDeviceInfo(&srcName.header) == ERROR_SUCCESS &&
                _wcsicmp(srcName.viewGdiDeviceName, gdiName) == 0) {
                DISPLAYCONFIG_TARGET_DEVICE_NAME tgtName;
                ZeroMemory(&tgtName, sizeof(tgtName));
                tgtName.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME;
                tgtName.header.size = sizeof(tgtName);
                tgtName.header.adapterId = paths[i].targetInfo.adapterId;
                tgtName.header.id = paths[i].targetInfo.id;
                if (DisplayConfigGetDeviceInfo(&tgtName.header) == ERROR_SUCCESS) {
                    if (outFriendly && friendlyCap > 0 && tgtName.monitorFriendlyDeviceName[0]) {
                        lstrcpynW(outFriendly, tgtName.monitorFriendlyDeviceName, friendlyCap);
                    }
                    if (outInternal) {
                        DISPLAYCONFIG_VIDEO_OUTPUT_TECHNOLOGY tech = tgtName.outputTechnology;
                        *outInternal = (tech == DISPLAYCONFIG_OUTPUT_TECHNOLOGY_INTERNAL ||
                                        tech == DISPLAYCONFIG_OUTPUT_TECHNOLOGY_DISPLAYPORT_EMBEDDED ||
                                        tech == DISPLAYCONFIG_OUTPUT_TECHNOLOGY_LVDS) ? 1 : 0;
                    }
                }
                break;
            }
        }
    }
    free(paths);
    free(modes);
}

typedef struct {
    DispMonInfo* list;
    int count;
    int maxCount;
    int probeDdc;
} EnumDispCtx;

static BOOL CALLBACK EnumDispMonProc(HMONITOR hMon, HDC hdcMon, LPRECT lprcMon, LPARAM dwData) {
    (void)hdcMon; (void)lprcMon;
    EnumDispCtx* ctx = (EnumDispCtx*)dwData;
    if (!ctx || ctx->count >= ctx->maxCount) return FALSE;
    MONITORINFOEXW mi;
    ZeroMemory(&mi, sizeof(mi));
    mi.cbSize = sizeof(mi);
    if (!GetMonitorInfoW(hMon, (MONITORINFO*)&mi)) return TRUE;

    DispMonInfo* m = &ctx->list[ctx->count++];
    ZeroMemory(m, sizeof(*m));
    m->hMon = hMon;
    lstrcpynW(m->devName, mi.szDevice, 32);
    m->monRc = mi.rcMonitor;
    m->x = mi.rcMonitor.left;
    m->y = mi.rcMonitor.top;
    m->w = mi.rcMonitor.right - mi.rcMonitor.left;
    m->h = mi.rcMonitor.bottom - mi.rcMonitor.top;
    m->dpi = GetMonitorDpiValue(hMon);
    m->isPrimary = (mi.dwFlags & MONITORINFOF_PRIMARY) ? 1 : 0;

    LookupDisplayConfigMeta(m->devName, m->friendly, 64, &m->isInternal);
    if (!m->friendly[0]) {
        if (m->isInternal) lstrcpyW(m->friendly, L"Laptop Display");
        else wsprintfW(m->friendly, L"Display %d", ctx->count);
    }

    if (m->isInternal) {
        int hw = GetHardwareBrightnessPct();
        m->brightPct = (g_brightBoostLvl > 0) ? (100 + g_brightBoostLvl * 10) : hw;
    } else {
        DWORD mn = 0, cur = 100, mx = 100;
        if (ctx->probeDdc && DdcGetCached(hMon, m->devName, &mn, &cur, &mx)) {
            m->hasDdc = 1;
            m->ddcMin = mn;
            m->ddcMax = mx;
            int ddcPct = (mx > mn) ? (int)(((cur - mn) * 100 + (mx - mn) / 2) / (mx - mn)) : 100;
            int swPct = GetSwBrightPct(m->devName);
            m->brightPct = (ddcPct >= 100 && swPct > 100) ? swPct : ddcPct;
        } else {
            m->hasDdc = 0;
            m->brightPct = GetSwBrightPct(m->devName);
        }
    }
    return TRUE;
}

static int QueryDispMonitors(DispMonInfo* outList, int maxCount, int probeDdc) {
    EnumDispCtx ctx;
    ctx.list = outList;
    ctx.count = 0;
    ctx.maxCount = maxCount;
    ctx.probeDdc = probeDdc;
    EnumDisplayMonitors(NULL, NULL, EnumDispMonProc, (LPARAM)&ctx);
    return ctx.count;
}

static int FindInternalDisplayDevice(wchar_t* outDev, int cap) {
    DispMonInfo mons[MAX_DISP_MONS];
    int n = QueryDispMonitors(mons, MAX_DISP_MONS, 0);
    for (int i = 0; i < n; i++) {
        if (mons[i].isInternal) {
            if (outDev && cap > 0) lstrcpynW(outDev, mons[i].devName, cap);
            return 1;
        }
    }
    return 0;
}

static void RestoreSavedExternalBrightness(void) {
    DispMonInfo mons[MAX_DISP_MONS];
    int n = QueryDispMonitors(mons, MAX_DISP_MONS, 0);
    for (int i = 0; i < n; i++) {
        if (!mons[i].isInternal) {
            int pct = GetSwBrightPct(mons[i].devName);
            if (pct != 100) ApplyMonitorGammaBrightness(mons[i].devName, pct);
        }
    }
}

static void ShowMonitorBrightOsd(const wchar_t* label, int pct, HMONITOR hMon);

static void ApplyGammaBrightBoostLevel(int level, int showOsd) {
    if (level < 0) level = 0;
    if (level > 10) level = 10;
    int pct = 100 + level * 10;
    wchar_t intDev[32] = L"";
    int applied = 0;
    if (FindInternalDisplayDevice(intDev, 32)) {
        applied = ApplyMonitorGammaBrightness(intDev, pct);
    }
    if (!applied) {
        DISPLAY_DEVICEW dd;
        ZeroMemory(&dd, sizeof(dd));
        dd.cb = sizeof(dd);
        for (DWORD idx = 0; EnumDisplayDevicesW(NULL, idx, &dd, 0); idx++) {
            if (!(dd.StateFlags & DISPLAY_DEVICE_ACTIVE)) continue;
            if (ApplyMonitorGammaBrightness(dd.DeviceName, pct)) applied = 1;
            ZeroMemory(&dd, sizeof(dd));
            dd.cb = sizeof(dd);
        }
    }
    g_brightBoostLvl = level;
    g_brightBoost = (level > 0) ? 1 : 0;
    if (showOsd) ShowVividOsd(level);
    if (g_hwndCtrl && IsWindowVisible(g_hwndCtrl)) InvalidateRect(g_hwndCtrl, NULL, FALSE);
}

static void ApplyGammaBrightBoost(int enable) {
    if (enable) {
        g_vividArmed = 1;
        SetHardwareBrightnessPct(99);
        ApplyGammaBrightBoostLevel(6, 1); // 160%
    } else {
        ApplyGammaBrightBoostLevel(0, 1);
    }
}

static LRESULT CALLBACK VividOsdProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_TIMER:
            if (wp == TIMER_VIVID_OSD) {
                KillTimer(hwnd, TIMER_VIVID_OSD);
                ShowWindow(hwnd, SW_HIDE);
            }
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc; GetClientRect(hwnd, &rc);
            int w = rc.right - rc.left, h = rc.bottom - rc.top;
            HBRUSH bgBr = CreateSolidBrush(COL_BG);
            HPEN bPen = CreatePen(PS_SOLID, Px(1), g_brightBoostLvl > 0 ? COL_AMBER : COL_CYAN);
            HBRUSH oldBr = (HBRUSH)SelectObject(hdc, bgBr);
            HPEN oldPen = (HPEN)SelectObject(hdc, bPen);
            RoundRect(hdc, 0, 0, w, h, Px(10), Px(10));
            SelectObject(hdc, oldPen);
            SelectObject(hdc, oldBr);
            DeleteObject(bPen);
            DeleteObject(bgBr);

            SetBkMode(hdc, TRANSPARENT);
            int pct = g_osdCustom ? g_osdPct : (100 + g_brightBoostLvl * 10);
            int isOver = (pct > 100);
            wchar_t titleBuf[80], pctBuf[24];
            if (g_osdCustom) {
                if (isOver) wsprintfW(titleBuf, L"\u2600  %s \u00B7 VIVID", g_osdLabel[0] ? g_osdLabel : L"DISPLAY");
                else wsprintfW(titleBuf, L"\u2600  %s", g_osdLabel[0] ? g_osdLabel : L"DISPLAY");
            } else {
                lstrcpyW(titleBuf, g_brightBoostLvl > 0 ? L"\u2600  VIVID BOOST" : L"\u2600  VIVID OFF");
            }
            wsprintfW(pctBuf, L"%d%%", pct);

            HFONT oldF = (HFONT)SelectObject(hdc, g_fontSub ? g_fontSub : (HFONT)GetStockObject(DEFAULT_GUI_FONT));
            SetTextColor(hdc, isOver ? COL_AMBER : COL_CYAN);
            RECT rT = { Px(12), Px(6), w - Px(58), Px(22) };
            DrawTextW(hdc, titleBuf, -1, &rT, DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
            SetTextColor(hdc, COL_FG);
            RECT rP = { w - Px(58), Px(6), w - Px(12), Px(22) };
            DrawTextW(hdc, pctBuf, -1, &rP, DT_RIGHT | DT_SINGLELINE | DT_VCENTER);
            SelectObject(hdc, oldF);

            RECT barBg = { Px(12), Px(28), w - Px(12), Px(36) };
            HBRUSH trackBr = CreateSolidBrush(COL_CARD);
            FillRect(hdc, &barBg, trackBr);
            DeleteObject(trackBr);

            int totalW = barBg.right - barBg.left;
            if (g_osdCustom && !isOver) {
                int clamped = (pct < 0) ? 0 : (pct > 100 ? 100 : pct);
                int fillW = totalW * clamped / 100;
                if (fillW > 0) {
                    RECT ovBar = { barBg.left, barBg.top, barBg.left + fillW, barBg.bottom };
                    HBRUSH cyBr = CreateSolidBrush(COL_CYAN);
                    FillRect(hdc, &ovBar, cyBr);
                    DeleteObject(cyBr);
                }
            } else if (isOver) {
                int lvl = (pct - 100) / 10;
                if (lvl > 10) lvl = 10;
                int fillW = totalW * lvl / 10;
                RECT ovBar = { barBg.left, barBg.top, barBg.left + fillW, barBg.bottom };
                HBRUSH ambBr = CreateSolidBrush(COL_AMBER);
                FillRect(hdc, &ovBar, ambBr);
                DeleteObject(ambBr);
            }

            EndPaint(hwnd, &ps);
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void ShowOsdOnMonitor(HMONITOR hm) {
    int w = Px(248);
    int h = Px(46);
    if (!g_hwndVividOsd) {
        WNDCLASSEXW wc;
        ZeroMemory(&wc, sizeof(wc));
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = VividOsdProc;
        wc.hInstance = g_hInst;
        wc.lpszClassName = L"OmalikeVividOsdWnd";
        RegisterClassExW(&wc);
        g_hwndVividOsd = CreateWindowExW(
            WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
            L"OmalikeVividOsdWnd", L"Vivid Brightness",
            WS_POPUP, 0, 0, w, h,
            NULL, NULL, g_hInst, NULL);
    }
    if (!g_hwndVividOsd) return;
    if (!hm) {
        POINT pt = {0, 0};
        GetCursorPos(&pt);
        hm = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
    }
    MONITORINFO mi; mi.cbSize = sizeof(mi);
    RECT wa;
    if (hm && GetMonitorInfoW(hm, &mi)) wa = mi.rcWork;
    else SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    int monDpi = GetMonitorDpiValue(hm);
    w = SecPx(monDpi, 248);
    h = SecPx(monDpi, 46);
    int x = (wa.left + wa.right - w) / 2;
    // Always sit above Windows 11's native Shell OSD (which renders in a higher Z-band)
    int y = wa.bottom - h - SecPx(monDpi, 78);
    SetWindowPos(g_hwndVividOsd, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    InvalidateRect(g_hwndVividOsd, NULL, FALSE);
    SetTimer(g_hwndVividOsd, TIMER_VIVID_OSD, 1400, NULL);
}

static void ShowVividOsd(int level) {
    (void)level;
    g_osdCustom = 0;
    ShowOsdOnMonitor(NULL);
}

static void ShowMonitorBrightOsd(const wchar_t* label, int pct, HMONITOR hMon) {
    g_osdCustom = 1;
    g_osdPct = pct;
    lstrcpynW(g_osdLabel, label ? label : L"Display", 64);
    ShowOsdOnMonitor(hMon);
}

static int PickTargetMonitorForBrightness(const DispMonInfo* mons, int n, int contrary) {
    if (n <= 0) return -1;
    POINT pt = {0, 0};
    HMONITOR hm = NULL;
    if (GetCursorPos(&pt)) hm = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
    if (!hm) {
        HWND fg = GetForegroundWindow();
        if (fg) hm = MonitorFromWindow(fg, MONITOR_DEFAULTTONEAREST);
    }
    int curIdx = 0;
    for (int i = 0; i < n; i++) {
        if (mons[i].hMon == hm) { curIdx = i; break; }
    }
    if (!contrary || n == 1) return curIdx;
    // Contrary display: internal <-> external (prefer primary external or internal)
    if (mons[curIdx].isInternal) {
        for (int i = 0; i < n; i++) if (!mons[i].isInternal && mons[i].isPrimary) return i;
        for (int i = 0; i < n; i++) if (!mons[i].isInternal) return i;
    } else {
        for (int i = 0; i < n; i++) if (mons[i].isInternal) return i;
        for (int i = 0; i < n; i++) if (i != curIdx && mons[i].isPrimary) return i;
    }
    return (curIdx + 1) % n;
}

static void SetSingleMonitorBrightness(DispMonInfo* m, int pct, int showOsd);
static void RefreshDisplayPopupIfVisible(void);
static DWORD g_lastExtBrightStepTick = 0;

static void HandleHardwareBrightnessChange(int hwNow) {
    DWORD tickNow = GetTickCount();
    if (!g_hwBrightInited) {
        g_hwBrightInited = 1;
        g_lastHwBright = hwNow;
        if (hwNow >= 100) {
            g_vividArmed = 1;
            g_lastVividTick = tickNow;
            SetHardwareBrightnessPct(99);
        }
        return;
    }

    // Ignore our own revert/park echo broadcasts
    if (hwNow == g_lastHwBright) {
        return;
    }

    // Route Fn+F5/F6 based on cursor monitor (Shift inverts to the contrary display)
    int shiftHeld = ((GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0);
    DispMonInfo mons[MAX_DISP_MONS];
    int monCount = QueryDispMonitors(mons, MAX_DISP_MONS, 0);
    if (monCount > 1) {
        int tIdx = PickTargetMonitorForBrightness(mons, monCount, shiftHeld);
        if (tIdx >= 0 && !mons[tIdx].isInternal) {
            int dir = (hwNow > g_lastHwBright || hwNow >= 100) ? 10 : -10;
            int restoreHw = g_lastHwBright;
            // Keep 1..99% headroom so repeated Fn+F6 (up) and Fn+F5 (down) always trigger WM_POWERBROADCAST
            if (restoreHw >= 100) restoreHw = 99;
            else if (restoreHw <= 0) restoreHw = 1;
            if ((tickNow - g_lastExtBrightStepTick) >= 120) {
                g_lastExtBrightStepTick = tickNow;
                DWORD mn = 0, cur = 100, mx = 100;
                if (DdcGetCached(mons[tIdx].hMon, mons[tIdx].devName, &mn, &cur, &mx)) {
                    mons[tIdx].hasDdc = 1;
                    mons[tIdx].ddcMin = mn;
                    mons[tIdx].ddcMax = mx;
                    int ddcPct = (mx > mn) ? (int)(((cur - mn) * 100 + (mx - mn) / 2) / (mx - mn)) : 100;
                    int swPct = GetSwBrightPct(mons[tIdx].devName);
                    mons[tIdx].brightPct = (ddcPct >= 100 && swPct > 100) ? swPct : ddcPct;
                }
                int targetPct = mons[tIdx].brightPct + dir;
                if (targetPct < 15) targetPct = 15;
                if (targetPct > 200) targetPct = 200;
                SetSingleMonitorBrightness(&mons[tIdx], targetPct, 1);
                SetHardwareBrightnessPct(restoreHw);
                RefreshDisplayPopupIfVisible();
            } else if (tickNow >= g_hwSetCooldownUntil) {
                // Self-healing re-park: duplicate event within 120ms debounce window still restores LCD so it never deadlocks at 100%
                SetHardwareBrightnessPct(restoreHw);
            }
            return;
        }
    }

    if (hwNow == 99) {
        g_lastHwBright = 99;
        return;
    }
    if (hwNow >= 100) {
        if (!g_vividArmed) {
            g_vividArmed = 1;
            g_lastVividTick = tickNow;
            SetHardwareBrightnessPct(99);
        } else if ((tickNow - g_lastVividTick) >= 120) {
            g_lastVividTick = tickNow;
            ApplyGammaBrightBoostLevel(g_brightBoostLvl + 1, 1);
            SetHardwareBrightnessPct(99);
        } else if (tickNow >= g_hwSetCooldownUntil) {
            // Duplicate 100% event within debounce window: re-park at 99% so it never deadlocks at 100%
            SetHardwareBrightnessPct(99);
        }
    } else if (hwNow < 99) {
        if (g_brightBoostLvl > 0) {
            if ((tickNow - g_lastVividTick) >= 80) {
                g_lastVividTick = tickNow;
                SetHardwareBrightnessPct(99);
                ApplyGammaBrightBoostLevel(g_brightBoostLvl - 1, 1);
                g_vividArmed = 1;
            } else if (tickNow >= g_hwSetCooldownUntil) {
                SetHardwareBrightnessPct(99);
            }
        } else {
            int wasArmed = g_vividArmed;
            g_vividArmed = 0;
            if (wasArmed && hwNow == 89) {
                SetHardwareBrightnessPct(90);
            } else {
                g_lastHwBright = hwNow;
            }
        }
    }
}

static void EnsureGlazeWMRunning(void) {
    int found = 0;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap != INVALID_HANDLE_VALUE) {
        PROCESSENTRY32W pe;
        pe.dwSize = sizeof(pe);
        if (Process32FirstW(snap, &pe)) {
            do {
                if (_wcsicmp(pe.szExeFile, L"glazewm.exe") == 0) {
                    found = 1;
                    break;
                }
            } while (Process32NextW(snap, &pe));
        }
        CloseHandle(snap);
    }
    if (!found) {
        const wchar_t* exe = L"C:\\Program Files\\glzr.io\\GlazeWM\\glazewm.exe";
        if (GetFileAttributesW(exe) != INVALID_FILE_ATTRIBUTES) {
            STARTUPINFOW si;
            PROCESS_INFORMATION pi;
            ZeroMemory(&si, sizeof(si));
            ZeroMemory(&pi, sizeof(pi));
            si.cb = sizeof(si);
            wchar_t cmd[MAX_PATH + 4];
            wsprintfW(cmd, L"\"%s\"", exe);
            if (CreateProcessW(exe, cmd, NULL, NULL, FALSE, 0, NULL,
                               L"C:\\Program Files\\glzr.io\\GlazeWM", &si, &pi)) {
                CloseHandle(pi.hThread);
                CloseHandle(pi.hProcess);
            }
        }
    }
}

static const WORD K_MOD_VKS[8] = {
    VK_LSHIFT, VK_RSHIFT, VK_LCONTROL, VK_RCONTROL, VK_LMENU, VK_RMENU, VK_LWIN, VK_RWIN
};
static volatile LONG g_physModDown[8] = {0};
static volatile DWORD g_physModTick[8] = {0};

static void ReleaseSingleVk(WORD vk) {
    INPUT inp;
    ZeroMemory(&inp, sizeof(inp));
    inp.type = INPUT_KEYBOARD;
    inp.ki.wVk = vk;
    inp.ki.wScan = (WORD)MapVirtualKeyW(vk, MAPVK_VK_TO_VSC);
    inp.ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput(1, &inp, sizeof(INPUT));
}

static void ShowNativeToast(const wchar_t* title, const wchar_t* msg, COLORREF tone, int durationMs);

static void UnstickModifierKeys(int showToast) {
    for (int i = 0; i < 8; i++) {
        g_physModDown[i] = 0;
        ReleaseSingleVk(K_MOD_VKS[i]);
    }
    ReleaseSingleVk(VK_SHIFT);
    ReleaseSingleVk(VK_CONTROL);
    ReleaseSingleVk(VK_MENU);
    if (showToast) {
        ShowNativeToast(L"Keys Unstuck", L"Released Shift / Ctrl / Alt / Win", COL_CYAN, 1400);
    }
}

static void CheckAndHealStuckModifiers(void) {
    if (!g_toolAutoUnstick) return;
    DWORD now = GetTickCount();
    int anyMouse = ((GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0) ||
                   ((GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0) ||
                   ((GetAsyncKeyState(VK_MBUTTON) & 0x8000) != 0);
    int healedShift = 0;
    for (int i = 0; i < 8; i++) {
        WORD vk = K_MOD_VKS[i];
        int osDown = ((GetAsyncKeyState(vk) & 0x8000) != 0);
        LONG phys = g_physModDown[i];
        if (!phys && osDown) {
            // OS thinks modifier is down even though physical keyup was already observed
            ReleaseSingleVk(vk);
            if (vk == VK_LSHIFT || vk == VK_RSHIFT) healedShift = 1;
        } else if (phys && !anyMouse && (now - g_physModTick[i]) >= 850) {
            // Physical keyup was dropped (no keyboard auto-repeat for >1.2s and no mouse drag)
            g_physModDown[i] = 0;
            if (osDown) {
                ReleaseSingleVk(vk);
                if (vk == VK_LSHIFT || vk == VK_RSHIFT) healedShift = 1;
            }
        }
    }
    if (healedShift) {
        ReleaseSingleVk(VK_SHIFT);
    }
}

static LRESULT CALLBACK LowLevelKeyboardProc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode == HC_ACTION && lParam) {
        KBDLLHOOKSTRUCT* kb = (KBDLLHOOKSTRUCT*)lParam;
        if (!(kb->flags & LLKHF_INJECTED)) {
            DWORD vk = kb->vkCode;
            // Track physical modifier key state for automatic stuck-key healing
            int isModVk = 0;
            for (int mi = 0; mi < 8; mi++) {
                if (vk == K_MOD_VKS[mi]) {
                    isModVk = 1;
                    if (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN) {
                        g_physModDown[mi] = 1;
                        g_physModTick[mi] = GetTickCount();
                    } else if (wParam == WM_KEYUP || wParam == WM_SYSKEYUP) {
                        g_physModDown[mi] = 0;
                    }
                    break;
                }
            }
            // Instant desync heal before a normal key types in ALL CAPS
            if (!isModVk && g_toolAutoUnstick && (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN)) {
                if ((!g_physModDown[0] && (GetAsyncKeyState(VK_LSHIFT) & 0x8000)) ||
                    (!g_physModDown[1] && (GetAsyncKeyState(VK_RSHIFT) & 0x8000))) {
                    if (g_hwndBar) PostMessageW(g_hwndBar, WM_APP_HEAL_MODS, 0, 0);
                }
            }
            if (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN) {
                int winHeld = ((GetAsyncKeyState(VK_LWIN) & 0x8000) != 0) ||
                              ((GetAsyncKeyState(VK_RWIN) & 0x8000) != 0);
                int ctrlHeld = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
                int altHeld = (GetAsyncKeyState(VK_MENU) & 0x8000) != 0;
                if (vk >= '0' && vk <= '9') {
                    if (winHeld && !ctrlHeld && !altHeld) {
                        int wsNum = (vk == '0') ? 10 : (int)(vk - '0');
                        int shiftHeld = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
                        g_winNumFired = 1;
                        if (g_hwndBar) {
                            PostMessageW(g_hwndBar, WM_APP_WIN_NUM, (WPARAM)wsNum, (LPARAM)shiftHeld);
                        }
                        return 1;
                    }
                } else if (winHeld && ctrlHeld && !altHeld && (vk == VK_UP || vk == VK_DOWN)) {
                    int shiftHeld = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
                    g_winNumFired = 1;
                    if (g_hwndBar) {
                        PostMessageW(g_hwndBar, WM_APP_VIVID_STEP, (WPARAM)(vk == VK_UP ? 1 : -1), (LPARAM)shiftHeld);
                    }
                    return 1;
                }
            } else if (wParam == WM_KEYUP || wParam == WM_SYSKEYUP) {
                if ((vk == VK_LWIN || vk == VK_RWIN) && g_winNumFired) {
                    g_winNumFired = 0;
                    INPUT inp[2];
                    ZeroMemory(inp, sizeof(inp));
                    inp[0].type = INPUT_KEYBOARD;
                    inp[0].ki.wVk = 0xFF;
                    inp[1].type = INPUT_KEYBOARD;
                    inp[1].ki.wVk = 0xFF;
                    inp[1].ki.dwFlags = KEYEVENTF_KEYUP;
                    SendInput(2, inp, sizeof(INPUT));
                }
            }
        }
    }
    return CallNextHookEx(g_kbHook, nCode, wParam, lParam);
}

static void SetSingleMonitorBrightness(DispMonInfo* m, int pct, int showOsd) {
    if (!m) return;
    if (m->isInternal) {
        if (pct < 5) pct = 5;
        if (pct > 200) pct = 200;
        if (pct <= 100) {
            if (g_brightBoostLvl > 0) ApplyGammaBrightBoostLevel(0, 0);
            SetHardwareBrightnessPct(pct);
            g_vividArmed = (pct >= 99) ? 1 : 0;
        } else {
            g_vividArmed = 1;
            SetHardwareBrightnessPct(99);
            int lvl = (pct - 100 + 5) / 10;
            if (lvl < 1) lvl = 1;
            if (lvl > 10) lvl = 10;
            ApplyGammaBrightBoostLevel(lvl, 0);
            pct = 100 + lvl * 10;
        }
        m->brightPct = pct;
        if (showOsd) ShowMonitorBrightOsd(m->friendly, pct, m->hMon);
    } else {
        if (pct < 15) pct = 15;
        if (pct > 200) pct = 200;
        if (m->hasDdc && pct <= 100) {
            DdcSetBrightnessPct(m->hMon, m->ddcMin, m->ddcMax, pct);
            if (GetSwBrightPct(m->devName) != 100) {
                ApplyMonitorGammaBrightness(m->devName, 100);
                SaveSwBrightPct(m->devName, 100);
            }
        } else {
            if (m->hasDdc && pct > 100) {
                DdcSetBrightnessPct(m->hMon, m->ddcMin, m->ddcMax, 100);
            }
            ApplyMonitorGammaBrightness(m->devName, pct);
            SaveSwBrightPct(m->devName, pct);
        }
        m->brightPct = pct;
        if (showOsd) ShowMonitorBrightOsd(m->friendly, pct, m->hMon);
    }
}

static void AdjustBrightnessEx(int delta, int contrary) {
    DispMonInfo mons[MAX_DISP_MONS];
    int n = QueryDispMonitors(mons, MAX_DISP_MONS, 1);
    int idx = PickTargetMonitorForBrightness(mons, n, contrary);
    if (idx >= 0) {
        DispMonInfo* m = &mons[idx];
        if (m->isInternal) {
            int hw = GetHardwareBrightnessPct();
            g_lastHwBright = hw;
            if (delta > 0 && (hw >= 99 || g_brightBoostLvl > 0)) {
                SetSingleMonitorBrightness(m, 100 + (g_brightBoostLvl + 1) * 10, 1);
                return;
            }
            if (delta < 0 && g_brightBoostLvl > 0) {
                int nextLvl = g_brightBoostLvl - 1;
                SetSingleMonitorBrightness(m, nextLvl > 0 ? (100 + nextLvl * 10) : 99, 1);
                return;
            }
            int target = hw + delta;
            if (target < 5) target = 5;
            if (target > 100) target = 100;
            SetSingleMonitorBrightness(m, target, 1);
        } else {
            int target = m->brightPct + delta;
            if (target < 15) target = 15;
            if (target > 200) target = 200;
            SetSingleMonitorBrightness(m, target, 1);
        }
        return;
    }
    // Fallback if enumeration failed
    int hw = GetHardwareBrightnessPct();
    int target = hw + delta;
    if (target < 5) target = 5;
    if (target > 100) target = 100;
    SetHardwareBrightnessPct(target);
}

static void AdjustBrightness(int delta) {
    AdjustBrightnessEx(delta, 0);
}

// Native Windows 10/11 Night Light toggle via CloudStore registry binary value
static const wchar_t* K_NIGHTLIGHT_KEY =
    L"Software\\Microsoft\\Windows\\CurrentVersion\\CloudStore\\Store\\DefaultAccount\\Current\\"
    L"default$windows.data.bluelightreduction.bluelightreductionstate\\windows.data.bluelightreduction.bluelightreductionstate";

static HKEY g_hNightLightKey = NULL;

static int IsNightLightOn(void) {
    if (!g_hNightLightKey) {
        if (RegOpenKeyExW(HKEY_CURRENT_USER, K_NIGHTLIGHT_KEY, 0, KEY_QUERY_VALUE, &g_hNightLightKey) != ERROR_SUCCESS) {
            g_hNightLightKey = NULL;
            return -1;
        }
    }
    BYTE buf[128];
    DWORD type = 0, cb = sizeof(buf);
    LONG rc = RegQueryValueExW(g_hNightLightKey, L"Data", NULL, &type, buf, &cb);
    if (rc != ERROR_SUCCESS) {
        RegCloseKey(g_hNightLightKey);
        g_hNightLightKey = NULL;
        return -1;
    }
    if (type != REG_BINARY || cb < 25) return -1;
    if (buf[23] == 0x10 && buf[24] == 0x00) return 1;
    if (buf[23] == 0x10 && buf[24] == 0x01) return 0;
    if (cb >= 41 && buf[18] == 0x13) return 0;
    return -1;
}

static int ToggleNightLight(void) {
    HKEY hKey = NULL;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, K_NIGHTLIGHT_KEY, 0, KEY_QUERY_VALUE | KEY_SET_VALUE, &hKey) != ERROR_SUCCESS)
        return 0;
    BYTE buf[128];
    DWORD type = 0, cb = sizeof(buf);
    LONG rc = RegQueryValueExW(hKey, L"Data", NULL, &type, buf, &cb);
    if (rc != ERROR_SUCCESS || type != REG_BINARY || cb < 25 || cb > sizeof(buf) - 4) {
        RegCloseKey(hKey);
        return 0;
    }

    int newState = -1;
    if (buf[23] == 0x10 && buf[24] == 0x00) {
        // ON -> OFF (remove 0x10 0x00 at offset 23, decrement payload len byte 18)
        memmove(buf + 23, buf + 25, cb - 25);
        cb -= 2;
        if (buf[18] == 0x15) buf[18] = 0x13;
        newState = 0;
    } else if (buf[23] == 0x10 && buf[24] == 0x01) {
        // Alternate OFF -> ON
        buf[24] = 0x00;
        newState = 1;
    } else if (cb >= 41 && buf[18] == 0x13) {
        // OFF -> ON (insert 0x10 0x00 at offset 23, increment payload len byte 18)
        memmove(buf + 25, buf + 23, cb - 23);
        buf[23] = 0x10;
        buf[24] = 0x00;
        cb += 2;
        buf[18] = 0x15;
        newState = 1;
    } else {
        RegCloseKey(hKey);
        return 0;
    }

    // Increment 5-byte LEB128 timestamp bytes [10..13] safely so CloudStore picks up the change
    for (int i = 10; i < 14; i++) {
        if (buf[i] != 0xFF) { buf[i]++; break; }
        buf[i] = 0x80;
    }

    rc = RegSetValueExW(hKey, L"Data", 0, REG_BINARY, buf, cb);
    RegCloseKey(hKey);
    if (rc != ERROR_SUCCESS) return 0;
    g_ctrlNightLightOn = newState;
    return 1;
}

static wchar_t g_cachedTpFanPath[MAX_PATH] = L"";
static int g_cachedTpFanState = -1; // -1=unknown, 0=missing, 1=found

static int FindTPFanControl(wchar_t* outPath, int cap) {
    if (g_cachedTpFanState == 1) {
        if (GetFileAttributesW(g_cachedTpFanPath) != INVALID_FILE_ATTRIBUTES) {
            lstrcpynW(outPath, g_cachedTpFanPath, cap);
            return 1;
        }
        g_cachedTpFanState = -1;
    } else if (g_cachedTpFanState == 0) {
        return 0;
    }
    wchar_t user[MAX_PATH];
    DWORD n = GetEnvironmentVariableW(L"USERPROFILE", user, MAX_PATH);
    const wchar_t* cands[5];
    wchar_t p0[MAX_PATH];
    cands[0] = L"D:\\Apps\\TPFanCtrl2\\TPFanControl.exe";
    if (n > 0 && n < MAX_PATH) {
        wsprintfW(p0, L"%s\\.local\\bin\\TPFanControl.exe", user);
        cands[1] = p0;
    } else {
        cands[1] = NULL;
    }
    cands[2] = L"C:\\Program Files (x86)\\TPFanControl\\TPFanControl.exe";
    cands[3] = L"C:\\Program Files\\TPFanCtrl2\\TPFanControl.exe";
    cands[4] = L"C:\\Tools\\TPFanCtrl2\\TPFanControl.exe";
    for (int i = 0; i < 5; i++) {
        if (cands[i] && GetFileAttributesW(cands[i]) != INVALID_FILE_ATTRIBUTES) {
            lstrcpynW(g_cachedTpFanPath, cands[i], MAX_PATH);
            g_cachedTpFanState = 1;
            lstrcpynW(outPath, cands[i], cap);
            return 1;
        }
    }
    g_cachedTpFanState = 0;
    return 0;
}

static HWND FindTPFanWindow(void) {
    HWND h = FindWindowW(NULL, L"TPFanControl");
    if (h) return h;
    h = FindWindowW(NULL, L"TPFanCtrl2");
    if (h) return h;
    return FindWindowW(L"#32770", L"TPFanControl");
}

static void WriteTPFanIni(int activeVal, int manSpeed) {
    wchar_t exe[MAX_PATH];
    if (!FindTPFanControl(exe, MAX_PATH)) return;
    wchar_t ini[MAX_PATH];
    lstrcpynW(ini, exe, MAX_PATH);
    wchar_t* sl = wcsrchr(ini, L'\\');
    if (sl) lstrcpynW(sl + 1, L"TPFanControl.ini", MAX_PATH - (int)(sl + 1 - ini));
    if (GetFileAttributesW(ini) == INVALID_FILE_ATTRIBUTES) return;

    HANDLE hf = CreateFileW(ini, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hf == INVALID_HANDLE_VALUE) return;
    DWORD sz = GetFileSize(hf, NULL);
    if (sz == INVALID_FILE_SIZE || sz > 262144) { CloseHandle(hf); return; }
    char* buf = (char*)malloc(sz + 1);
    if (!buf) { CloseHandle(hf); return; }
    DWORD rd = 0;
    ReadFile(hf, buf, sz, &rd, NULL);
    CloseHandle(hf);
    buf[rd] = '\0';

    char* out = (char*)malloc(rd + 256);
    if (!out) { free(buf); return; }
    size_t oi = 0;
    char* line = buf;
    while (*line) {
        char* nl = strchr(line, '\n');
        size_t len = nl ? (size_t)(nl - line) : strlen(line);
        while (len > 0 && line[len - 1] == '\r') len--;
        if (strncmp(line, "Active=", 7) == 0) {
            oi += (size_t)snprintf(out + oi, 64, "Active=%d\r\n", activeVal);
        } else if (manSpeed >= 0 && strncmp(line, "ManFanSpeed=", 12) == 0) {
            oi += (size_t)snprintf(out + oi, 64, "ManFanSpeed=%d\r\n", manSpeed);
        } else {
            memcpy(out + oi, line, len);
            oi += len;
            out[oi++] = '\r';
            out[oi++] = '\n';
        }
        if (!nl) break;
        line = nl + 1;
    }
    free(buf);

    hf = CreateFileW(ini, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hf != INVALID_HANDLE_VALUE) {
        DWORD wr = 0;
        WriteFile(hf, out, (DWORD)oi, &wr, NULL);
        CloseHandle(hf);
    }
    free(out);
}

static int g_fanLevel = 4; // 0..7 manual level displayed in Fans submenu

static void ShowNativeToast(const wchar_t* title, const wchar_t* msg, COLORREF tone, int durationMs);

static void SetFanLevel(int level) {
    if (level < 0) level = 0;
    if (level > 7) level = 7;
    g_fanLevel = level;
    g_ctrlFanMode = (level >= 7) ? 5 : 4;
    WriteTPFanIni(3, level); // Active=3 Manual
    HWND h = FindTPFanWindow();
    if (h) {
        wchar_t s[8];
        wsprintfW(s, L"%d", level);
        if (!PostMessageW(h, WM_COMMAND, 5005, 0) && GetLastError() == ERROR_ACCESS_DENIED) {
            ShowNativeToast(L"TPFanCtrl2 (UIPI)", L"Blocked by elevation \u2014 use Control \u2192 Restart as Admin", COL_CRIT, 3200);
            return;
        }
        HWND hRadio = GetDlgItem(h, 8302);
        if (hRadio) {
            SendMessageW(hRadio, BM_SETCHECK, BST_CHECKED, 0);
            PostMessageW(h, WM_COMMAND, 8302, (LPARAM)hRadio);
        }
        HWND hEdit = GetDlgItem(h, 8310);
        if (hEdit) {
            SetWindowTextW(hEdit, s);
            PostMessageW(h, WM_COMMAND, 8310, (LPARAM)hEdit);
        }
    }
}

static void SetFanMode(const char* mode) {
    HWND h = FindTPFanWindow();
    if (strcmp(mode, "bios") == 0) {
        g_ctrlFanMode = 0;
        WriteTPFanIni(0, -1);
        if (h && !PostMessageW(h, WM_COMMAND, 5001, 0) && GetLastError() == ERROR_ACCESS_DENIED)
            ShowNativeToast(L"TPFanCtrl2 (UIPI)", L"Blocked by elevation \u2014 use Control \u2192 Restart as Admin", COL_CRIT, 3200);
    } else if (strcmp(mode, "auto") == 0 || strcmp(mode, "smart") == 0) {
        g_ctrlFanMode = 1;
        WriteTPFanIni(2, -1);
        if (h && !PostMessageW(h, WM_COMMAND, 5002, 0) && GetLastError() == ERROR_ACCESS_DENIED)
            ShowNativeToast(L"TPFanCtrl2 (UIPI)", L"Blocked by elevation \u2014 use Control \u2192 Restart as Admin", COL_CRIT, 3200);
    } else if (strcmp(mode, "smart1") == 0 || strcmp(mode, "quiet") == 0) {
        g_ctrlFanMode = 2;
        WriteTPFanIni(2, 1);
        if (h && !PostMessageW(h, WM_COMMAND, 5003, 0) && GetLastError() == ERROR_ACCESS_DENIED)
            ShowNativeToast(L"TPFanCtrl2 (UIPI)", L"Blocked by elevation \u2014 use Control \u2192 Restart as Admin", COL_CRIT, 3200);
    } else if (strcmp(mode, "cool") == 0) {
        g_ctrlFanMode = 3;
        WriteTPFanIni(2, 4);
        if (h && !PostMessageW(h, WM_COMMAND, 5004, 0) && GetLastError() == ERROR_ACCESS_DENIED)
            ShowNativeToast(L"TPFanCtrl2 (UIPI)", L"Blocked by elevation \u2014 use Control \u2192 Restart as Admin", COL_CRIT, 3200);
    } else if (strcmp(mode, "max") == 0) {
        SetFanLevel(7);
    }
}

static void OpenThrottleStop(void) {
    wchar_t pathEnv[4096];
    DWORD n = GetEnvironmentVariableW(L"PATH", pathEnv, 4096);
    if (n > 0 && n < 4096) {
        wchar_t* ctx = NULL;
        wchar_t* tok = wcstok_s(pathEnv, L";", &ctx);
        while (tok) {
            wchar_t cand[MAX_PATH];
            wsprintfW(cand, L"%s\\ThrottleStop.exe", tok);
            if (GetFileAttributesW(cand) != INVALID_FILE_ATTRIBUTES) {
                ShellOpen(cand, L"runas", NULL);
                return;
            }
            tok = wcstok_s(NULL, L";", &ctx);
        }
    }
    RunPsConsole(L"wpkg.ps1");
}

static void SetVantageServices(const wchar_t* startupType, int startNow) {
    wchar_t args[512];
    if (startNow)
        wsprintfW(args, L"-NoProfile -Command \"foreach($n in 'LenovoVantageService','ImControllerService'){if(Get-Service -Name $n -ErrorAction SilentlyContinue){Set-Service -Name $n -StartupType %s -ErrorAction SilentlyContinue;Start-Service -Name $n -ErrorAction SilentlyContinue}}\"", startupType);
    else
        wsprintfW(args, L"-NoProfile -Command \"foreach($n in 'LenovoVantageService','ImControllerService'){if(Get-Service -Name $n -ErrorAction SilentlyContinue){Stop-Service -Name $n -Force -ErrorAction SilentlyContinue;Set-Service -Name $n -StartupType %s -ErrorAction SilentlyContinue}}\"", startupType);
    ShellOpen(L"powershell.exe", L"runas", args);
}

// ---------------- Minimal JSON Helpers ----------------
static const char* JsonUnescapeToUtf8(const char* p, char* out, int cap) {
    int j = 0;
    int maxJ = cap - 4;
    while (*p && *p != '"' && j < maxJ) {
        if (*p != '\\') {
            // Fast span copy up to next quote or backslash
            const char* start = p;
            int rem = maxJ - j;
            while (rem > 0 && *p && *p != '"' && *p != '\\') { p++; rem--; }
            int span = (int)(p - start);
            memcpy(out + j, start, (size_t)span);
            j += span;
            continue;
        }
        if (p[1]) {
            p++;
            switch (*p) {
                case '"':  out[j++] = '"';  p++; break;
                case '\\': out[j++] = '\\'; p++; break;
                case '/':  out[j++] = '/';  p++; break;
                case 'b':  out[j++] = '\b'; p++; break;
                case 'f':  out[j++] = '\f'; p++; break;
                case 'n':  out[j++] = '\n'; p++; break;
                case 'r':  out[j++] = '\r'; p++; break;
                case 't':  out[j++] = '\t'; p++; break;
                case 'u': {
                    unsigned int cp = 0;
                    if (p[1] && p[2] && p[3] && p[4]) {
                        int ok = 1;
                        for (int k = 1; k <= 4; k++) {
                            unsigned char c = (unsigned char)p[k];
                            unsigned int d;
                            if (c >= '0' && c <= '9') d = c - '0';
                            else if (c >= 'a' && c <= 'f') d = 10 + (c - 'a');
                            else if (c >= 'A' && c <= 'F') d = 10 + (c - 'A');
                            else { ok = 0; break; }
                            cp = (cp << 4) | d;
                        }
                        if (ok) {
                            p += 5;
                            if (cp >= 0xD800 && cp <= 0xDBFF && p[0] == '\\' && p[1] == 'u' &&
                                p[2] && p[3] && p[4] && p[5]) {
                                unsigned int lo = 0;
                                int lok = 1;
                                for (int k = 2; k <= 5; k++) {
                                    unsigned char c = (unsigned char)p[k];
                                    unsigned int d;
                                    if (c >= '0' && c <= '9') d = c - '0';
                                    else if (c >= 'a' && c <= 'f') d = 10 + (c - 'a');
                                    else if (c >= 'A' && c <= 'F') d = 10 + (c - 'A');
                                    else { lok = 0; break; }
                                    lo = (lo << 4) | d;
                                }
                                if (lok && lo >= 0xDC00 && lo <= 0xDFFF) {
                                    cp = 0x10000 + (((cp - 0xD800) << 10) | (lo - 0xDC00));
                                    p += 6;
                                }
                            }
                            if (cp < 0x80) {
                                out[j++] = (char)cp;
                            } else if (cp < 0x800 && j + 2 < cap) {
                                out[j++] = (char)(0xC0 | (cp >> 6));
                                out[j++] = (char)(0x80 | (cp & 0x3F));
                            } else if (cp < 0x10000 && j + 3 < cap) {
                                out[j++] = (char)(0xE0 | (cp >> 12));
                                out[j++] = (char)(0x80 | ((cp >> 6) & 0x3F));
                                out[j++] = (char)(0x80 | (cp & 0x3F));
                            } else if (j + 4 < cap) {
                                out[j++] = (char)(0xF0 | (cp >> 18));
                                out[j++] = (char)(0x80 | ((cp >> 12) & 0x3F));
                                out[j++] = (char)(0x80 | ((cp >> 6) & 0x3F));
                                out[j++] = (char)(0x80 | (cp & 0x3F));
                            }
                        } else {
                            out[j++] = *p++;
                        }
                    } else {
                        out[j++] = *p++;
                    }
                    break;
                }
                default: out[j++] = *p++; break;
            }
        } else {
            out[j++] = *p++;
        }
    }
    // Skip remainder of oversized string up to closing quote
    while (*p && *p != '"') {
        if (*p == '\\' && p[1]) p += 2;
        else p++;
    }
    out[j] = '\0';
    return p;
}

static const char* JsonSkipStrContent(const char* p) {
    while (*p && *p != '"') {
        if (*p == '\\' && p[1]) p += 2;
        else p++;
    }
    return p;
}

static int JsonGetStr(const char* obj, const char* limit, const char* key, char* out, int cap) {
    char pat[80];
    snprintf(pat, sizeof(pat), "\"%s\":\"", key);
    const char* f = strstr(obj, pat);
    if (!f || (limit && f >= limit)) return 0;
    f += strlen(pat);
    JsonUnescapeToUtf8(f, out, cap);
    return 1;
}

static int JsonGetBool(const char* obj, const char* limit, const char* key, int* outVal) {
    char pat[80];
    snprintf(pat, sizeof(pat), "\"%s\":", key);
    const char* f = strstr(obj, pat);
    if (!f || (limit && f >= limit)) return 0;
    f += strlen(pat);
    if (strncmp(f, "true", 4) == 0) { *outVal = 1; return 1; }
    if (strncmp(f, "false", 5) == 0) { *outVal = 0; return 1; }
    return 0;
}

static int JsonGetUInt64(const char* obj, const char* limit, const char* key, unsigned long long* outVal) {
    char pat[80];
    snprintf(pat, sizeof(pat), "\"%s\":", key);
    const char* f = strstr(obj, pat);
    if (!f || (limit && f >= limit)) return 0;
    f += strlen(pat);
    *outVal = _strtoui64(f, NULL, 10);
    return 1;
}

// Skip whitespace in JSON
static const char* JsonSkipWs(const char* p) {
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
    return p;
}

// Given p pointing at '{', return pointer just past matching '}' (or NULL)
static const char* JsonSkipObject(const char* p) {
    if (!p || *p != '{') return NULL;
    int depth = 0;
    int inStr = 0;
    while (*p) {
        char c = *p;
        if (inStr) {
            if (c == '\\' && p[1]) { p += 2; continue; }
            if (c == '"') inStr = 0;
        } else {
            if (c == '"') inStr = 1;
            else if (c == '{') depth++;
            else if (c == '}') {
                depth--;
                if (depth == 0) return p + 1;
            }
        }
        p++;
    }
    return NULL;
}

// Given p pointing at '[', return pointer just past matching ']' (or NULL)
static const char* JsonSkipArray(const char* p) {
    if (!p || *p != '[') return NULL;
    int depth = 0;
    int inStr = 0;
    while (*p) {
        char c = *p;
        if (inStr) {
            if (c == '\\' && p[1]) { p += 2; continue; }
            if (c == '"') inStr = 0;
        } else {
            if (c == '"') inStr = 1;
            else if (c == '[') depth++;
            else if (c == ']') {
                depth--;
                if (depth == 0) return p + 1;
            }
        }
        p++;
    }
    return NULL;
}

// Skip any single JSON value
static const char* JsonSkipValue(const char* p) {
    p = JsonSkipWs(p);
    if (*p == '{') return JsonSkipObject(p);
    if (*p == '[') return JsonSkipArray(p);
    if (*p == '"') {
        p++;
        while (*p) {
            if (*p == '\\' && p[1]) { p += 2; continue; }
            if (*p == '"') return p + 1;
            p++;
        }
        return NULL;
    }
    while (*p && *p != ',' && *p != '}' && *p != ']' && *p != ' ' && *p != '\r' && *p != '\n' && *p != '\t') p++;
    return p;
}

// Read a top-level string field inside object [objStart..objEnd) (does NOT descend into nested objects/arrays)
static int JsonObjGetStr(const char* objStart, const char* objEnd, const char* key, char* out, int cap) {
    size_t klen = strlen(key);
    const char* p = JsonSkipWs(objStart);
    if (p >= objEnd || *p != '{') return 0;
    p++;
    while (p < objEnd) {
        p = JsonSkipWs(p);
        if (p >= objEnd || *p == '}') break;
        if (*p == ',') { p++; continue; }
        if (*p != '"') break;
        char kbuf[80];
        const char* afterKey = JsonUnescapeToUtf8(p + 1, kbuf, sizeof(kbuf));
        if (*afterKey == '"') afterKey++;
        afterKey = JsonSkipWs(afterKey);
        if (afterKey >= objEnd || *afterKey != ':') break;
        const char* val = JsonSkipWs(afterKey + 1);
        if (strlen(kbuf) == klen && strcmp(kbuf, key) == 0) {
            if (*val == '"') {
                JsonUnescapeToUtf8(val + 1, out, cap);
                return 1;
            }
            out[0] = '\0';
            return 0;
        }
        p = JsonSkipValue(val);
        if (!p) break;
    }
    return 0;
}

static int JsonObjGetBool(const char* objStart, const char* objEnd, const char* key, int* outVal) {
    size_t klen = strlen(key);
    const char* p = JsonSkipWs(objStart);
    if (p >= objEnd || *p != '{') return 0;
    p++;
    while (p < objEnd) {
        p = JsonSkipWs(p);
        if (p >= objEnd || *p == '}') break;
        if (*p == ',') { p++; continue; }
        if (*p != '"') break;
        char kbuf[80];
        const char* afterKey = JsonUnescapeToUtf8(p + 1, kbuf, sizeof(kbuf));
        if (*afterKey == '"') afterKey++;
        afterKey = JsonSkipWs(afterKey);
        if (afterKey >= objEnd || *afterKey != ':') break;
        const char* val = JsonSkipWs(afterKey + 1);
        if (strlen(kbuf) == klen && strcmp(kbuf, key) == 0) {
            if (strncmp(val, "true", 4) == 0) { *outVal = 1; return 1; }
            if (strncmp(val, "false", 5) == 0) { *outVal = 0; return 1; }
            return 0;
        }
        p = JsonSkipValue(val);
        if (!p) break;
    }
    return 0;
}

static int JsonObjGetUInt64(const char* objStart, const char* objEnd, const char* key, unsigned long long* outVal) {
    size_t klen = strlen(key);
    const char* p = JsonSkipWs(objStart);
    if (p >= objEnd || *p != '{') return 0;
    p++;
    while (p < objEnd) {
        p = JsonSkipWs(p);
        if (p >= objEnd || *p == '}') break;
        if (*p == ',') { p++; continue; }
        if (*p != '"') break;
        char kbuf[80];
        const char* afterKey = JsonUnescapeToUtf8(p + 1, kbuf, sizeof(kbuf));
        if (*afterKey == '"') afterKey++;
        afterKey = JsonSkipWs(afterKey);
        if (afterKey >= objEnd || *afterKey != ':') break;
        const char* val = JsonSkipWs(afterKey + 1);
        if (strlen(kbuf) == klen && strcmp(kbuf, key) == 0) {
            *outVal = _strtoui64(val, NULL, 10);
            return 1;
        }
        p = JsonSkipValue(val);
        if (!p) break;
    }
    return 0;
}

// Find a top-level value pointer for a key inside [objStart..objEnd)
static const char* JsonObjFindVal(const char* objStart, const char* objEnd, const char* key) {
    size_t klen = strlen(key);
    const char* p = JsonSkipWs(objStart);
    if (p >= objEnd || *p != '{') return NULL;
    p++;
    while (p < objEnd) {
        p = JsonSkipWs(p);
        if (p >= objEnd || *p == '}') break;
        if (*p == ',') { p++; continue; }
        if (*p != '"') break;
        char kbuf[80];
        const char* afterKey = JsonUnescapeToUtf8(p + 1, kbuf, sizeof(kbuf));
        if (*afterKey == '"') afterKey++;
        afterKey = JsonSkipWs(afterKey);
        if (afterKey >= objEnd || *afterKey != ':') break;
        const char* val = JsonSkipWs(afterKey + 1);
        if (strlen(kbuf) == klen && strcmp(kbuf, key) == 0) {
            return val;
        }
        p = JsonSkipValue(val);
        if (!p) break;
    }
    return NULL;
}

static int IsIgnoredProcUtf8(const char* procUtf8) {
    return (_stricmp(procUtf8, "zebar") == 0 ||
            _stricmp(procUtf8, "glazewm") == 0 ||
            _stricmp(procUtf8, "TextInputHost") == 0 ||
            _stricmp(procUtf8, "omarchy-shell") == 0 ||
            _stricmp(procUtf8, "topbar") == 0 ||
            _stricmp(procUtf8, "control") == 0 ||
            _stricmp(procUtf8, "expose") == 0);
}

// Lightweight hwnd -> pid cache to avoid GetWindowThreadProcessId on every WS event
#define PID_CACHE_CAP 128
typedef struct {
    HWND hwnd;
    DWORD pid;
} HwndPidEntry;
static HwndPidEntry s_pidCache[PID_CACHE_CAP];

static DWORD LookupCachedWindowPid(HWND hwnd) {
    if (!hwnd) return 0;
    unsigned int idx = ((unsigned int)((ULONG_PTR)hwnd >> 2)) & (PID_CACHE_CAP - 1);
    if (s_pidCache[idx].hwnd == hwnd) return s_pidCache[idx].pid;
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    s_pidCache[idx].hwnd = hwnd;
    s_pidCache[idx].pid = pid;
    return pid;
}

static __inline const char* JsonReadBool(const char* p, int* outVal) {
    if (p[0] == 't' && p[1] == 'r' && p[2] == 'u' && p[3] == 'e') { *outVal = 1; return p + 4; }
    if (p[0] == 'f' && p[1] == 'a' && p[2] == 'l' && p[3] == 's' && p[4] == 'e') { *outVal = 0; return p + 5; }
    return JsonSkipValue(p);
}

static __inline const char* JsonReadUInt64Fast(const char* p, unsigned long long* outVal) {
    unsigned long long v = 0;
    while ((unsigned char)(*p - '0') <= 9u) {
        v = v * 10u + (unsigned long long)(*p - '0');
        p++;
    }
    *outVal = v;
    return p;
}

static const char* ParseStateObjIsMin(const char* p, int* isMin) {
    if (*p != '{') return JsonSkipValue(p);
    p++;
    while (*p) {
        p = JsonSkipWs(p);
        if (*p == '}') return p + 1;
        if (*p == ',') { p++; continue; }
        if (*p != '"') break;
        const char* ks = p + 1;
        const char* ke = JsonSkipStrContent(ks);
        size_t klen = (size_t)(ke - ks);
        p = (*ke == '"') ? ke + 1 : ke;
        p = JsonSkipWs(p);
        if (*p != ':') break;
        p = JsonSkipWs(p + 1);
        if (klen == 4 && memcmp(ks, "type", 4) == 0 && *p == '"') {
            const char* vs = p + 1;
            const char* ve = JsonSkipStrContent(vs);
            if ((size_t)(ve - vs) == 9 && memcmp(vs, "minimized", 9) == 0) *isMin = 1;
            p = (*ve == '"') ? ve + 1 : ve;
        } else {
            p = JsonSkipValue(p);
        }
        if (!p) break;
    }
    return p;
}

static const char* ParseChildrenArray(const char* p, const wchar_t* wsName, WorkspaceGroup* grp, wchar_t* focusedTitle, int* foundFocus);

// Single-pass parse of a window or container object starting at '{'
static const char* ParseContainerObj(const char* p, const wchar_t* wsName, WorkspaceGroup* grp, wchar_t* focusedTitle, int* foundFocus) {
    if (*p != '{') return JsonSkipValue(p);
    p++;

    int isWindow = -1; // -1=unknown, 0=other, 1=window
    char id[64]; id[0] = '\0';
    char titleUtf8[512]; titleUtf8[0] = '\0';
    char procUtf8[128]; procUtf8[0] = '\0';
    unsigned long long handleVal = 0;
    int hasFocus = 0;
    int isMin = 0;

    while (*p) {
        p = JsonSkipWs(p);
        if (*p == '}') { p++; break; }
        if (*p == ',') { p++; continue; }
        if (*p != '"') break;
        const char* ks = p + 1;
        const char* ke = JsonSkipStrContent(ks);
        size_t klen = (size_t)(ke - ks);
        p = (*ke == '"') ? ke + 1 : ke;
        p = JsonSkipWs(p);
        if (*p != ':') break;
        p = JsonSkipWs(p + 1);

        switch (klen) {
            case 2:
                if (ks[0] == 'i' && ks[1] == 'd' && *p == '"') {
                    p = JsonUnescapeToUtf8(p + 1, id, sizeof(id));
                    if (*p == '"') p++;
                    continue;
                }
                break;
            case 4:
                if (ks[0] == 't' && memcmp(ks, "type", 4) == 0 && *p == '"') {
                    const char* vs = p + 1;
                    const char* ve = JsonSkipStrContent(vs);
                    isWindow = ((size_t)(ve - vs) == 6 && memcmp(vs, "window", 6) == 0) ? 1 : 0;
                    p = (*ve == '"') ? ve + 1 : ve;
                    continue;
                }
                break;
            case 5:
                if (ks[0] == 't' && memcmp(ks, "title", 5) == 0 && *p == '"') {
                    p = JsonUnescapeToUtf8(p + 1, titleUtf8, sizeof(titleUtf8));
                    if (*p == '"') p++;
                    continue;
                }
                if (ks[0] == 's' && memcmp(ks, "state", 5) == 0 && *p == '{') {
                    p = ParseStateObjIsMin(p, &isMin);
                    if (!p) return NULL;
                    continue;
                }
                break;
            case 6:
                if (ks[0] == 'h' && memcmp(ks, "handle", 6) == 0 && (unsigned char)(*p - '0') <= 9u) {
                    p = JsonReadUInt64Fast(p, &handleVal);
                    continue;
                }
                break;
            case 8:
                if (ks[0] == 'h' && memcmp(ks, "hasFocus", 8) == 0) {
                    p = JsonReadBool(p, &hasFocus);
                    if (!p) return NULL;
                    continue;
                }
                if (ks[0] == 'c' && memcmp(ks, "children", 8) == 0 && *p == '[') {
                    // Only recurse if this is not a leaf window
                    if (isWindow == 1) {
                        p = JsonSkipArray(p);
                    } else {
                        p = ParseChildrenArray(p, wsName, grp, focusedTitle, foundFocus);
                    }
                    if (!p) return NULL;
                    continue;
                }
                break;
            case 11:
                if (ks[0] == 'p' && memcmp(ks, "processName", 11) == 0 && *p == '"') {
                    p = JsonUnescapeToUtf8(p + 1, procUtf8, sizeof(procUtf8));
                    if (*p == '"') p++;
                    continue;
                }
                break;
        }
        p = JsonSkipValue(p);
        if (!p) return NULL;
    }

    if (isWindow == 1) {
        if (hasFocus && titleUtf8[0] && !(*foundFocus)) {
            Utf8ToWide(titleUtf8, -1, focusedTitle, 128);
            if (lstrlenW(focusedTitle) > 56) focusedTitle[56] = L'\0';
            *foundFocus = 1;
        }
        if (titleUtf8[0] && handleVal != 0 && !IsIgnoredProcUtf8(procUtf8) && grp->winCount < MAX_WS_WINS) {
            WinItem* it = &grp->wins[grp->winCount++];
            it->hIcon = NULL;
            ZeroMemory(&it->hitRect, sizeof(RECT));
            lstrcpynA(it->id, id, 40);
            it->hwnd = (HWND)(ULONG_PTR)handleVal;
            it->pid = LookupCachedWindowPid(it->hwnd);
            Utf8ToWide(procUtf8, -1, it->procName, 40);
            Utf8ToWide(titleUtf8, -1, it->title, 128);
            lstrcpynW(it->wsName, wsName, 16);
            it->hasFocus = hasFocus;
            it->isMinimized = isMin;
        }
    }
    return p;
}

static const char* ParseChildrenArray(const char* p, const wchar_t* wsName, WorkspaceGroup* grp, wchar_t* focusedTitle, int* foundFocus) {
    if (*p != '[') return JsonSkipValue(p);
    p++;
    while (*p) {
        p = JsonSkipWs(p);
        if (*p == ']') return p + 1;
        if (*p == ',') { p++; continue; }
        if (*p == '{') {
            p = ParseContainerObj(p, wsName, grp, focusedTitle, foundFocus);
        } else {
            p = JsonSkipValue(p);
        }
        if (!p) return NULL;
    }
    return p;
}

static int WsNameRank(const wchar_t* name, int* numOut) {
    if (_wcsicmp(name, L"scratch") == 0) { *numOut = 0; return 2; } // scratch last
    int allDigits = (name[0] != L'\0');
    for (int i = 0; name[i]; i++) {
        if (name[i] < L'0' || name[i] > L'9') { allDigits = 0; break; }
    }
    if (allDigits) { *numOut = _wtoi(name); return 0; } // numeric first
    *numOut = 0;
    return 1; // other named workspaces middle
}

static int CmpWorkspaceInfo(const void* a, const void* b) {
    const WorkspaceInfo* wa = (const WorkspaceInfo*)a;
    const WorkspaceInfo* wb = (const WorkspaceInfo*)b;
    int na = 0, nb = 0;
    int ra = WsNameRank(wa->name, &na);
    int rb = WsNameRank(wb->name, &nb);
    if (ra != rb) return ra - rb;
    if (ra == 0 && na != nb) return na - nb;
    return _wcsicmp(wa->name, wb->name);
}

static int CmpWorkspaceGroup(const void* a, const void* b) {
    const WorkspaceGroup* ga = (const WorkspaceGroup*)a;
    const WorkspaceGroup* gb = (const WorkspaceGroup*)b;
    int na = 0, nb = 0;
    int ra = WsNameRank(ga->name, &na);
    int rb = WsNameRank(gb->name, &nb);
    if (ra != rb) return ra - rb;
    if (ra == 0 && na != nb) return na - nb;
    return _wcsicmp(ga->name, gb->name);
}

// Static zero-alloc scratch buffers for ParseWorkspacesJson (called on WS thread)
static WorkspaceGroup s_parseGroups[MAX_WS];
static WinItem s_parseFlat[MAX_WINS];

static void ParseWorkspacesJson(const char* json) {
    WorkspaceInfo list[MAX_WS];
    int count = 0;
    WorkspaceGroup* groups = s_parseGroups;
    int groupCount = 0;
    WinItem* flat = s_parseFlat;
    int flatCount = 0;
    wchar_t titleW[128]; titleW[0] = L'\0';
    int foundFocus = 0;

    // Locate data.workspaces array directly in one pass
    const char* dataKey = strstr(json, "\"data\":");
    const char* wsKey = dataKey ? strstr(dataKey + 7, "\"workspaces\":") : NULL;
    const char* p = wsKey ? JsonSkipWs(wsKey + 13) : NULL;

    if (p && *p == '[') {
        p++;
        while (*p && groupCount < MAX_WS) {
            p = JsonSkipWs(p);
            if (*p == ']') break;
            if (*p == ',') { p++; continue; }
            if (*p != '{') { p = JsonSkipValue(p); if (!p) break; continue; }

            WorkspaceGroup* grp = &groups[groupCount];
            grp->name[0] = L'\0';
            grp->hasFocus = 0;
            grp->isDisplayed = 0;
            grp->winCount = 0;
            ZeroMemory(&grp->cardRect, sizeof(RECT));

            char nameUtf8[64]; nameUtf8[0] = '\0';
            int hasFocus = 0, isDisplayed = 0;

            p++; // skip '{'
            while (*p) {
                p = JsonSkipWs(p);
                if (*p == '}') { p++; break; }
                if (*p == ',') { p++; continue; }
                if (*p != '"') break;
                const char* ks = p + 1;
                const char* ke = JsonSkipStrContent(ks);
                size_t klen = (size_t)(ke - ks);
                p = (*ke == '"') ? ke + 1 : ke;
                p = JsonSkipWs(p);
                if (*p != ':') break;
                p = JsonSkipWs(p + 1);

                if (klen == 4 && memcmp(ks, "name", 4) == 0 && *p == '"') {
                    p = JsonUnescapeToUtf8(p + 1, nameUtf8, sizeof(nameUtf8));
                    if (*p == '"') p++;
                    Utf8ToWide(nameUtf8, -1, grp->name, 16);
                } else if (klen == 8 && memcmp(ks, "hasFocus", 8) == 0) {
                    p = JsonReadBool(p, &hasFocus);
                } else if (klen == 11 && memcmp(ks, "isDisplayed", 11) == 0) {
                    p = JsonReadBool(p, &isDisplayed);
                } else if (klen == 8 && memcmp(ks, "children", 8) == 0 && *p == '[') {
                    p = ParseChildrenArray(p, grp->name, grp, titleW, &foundFocus);
                } else {
                    p = JsonSkipValue(p);
                }
                if (!p) break;
            }
            if (!p) break;

            if (nameUtf8[0]) {
                int isScratch = (_stricmp(nameUtf8, "scratch") == 0);
                grp->hasFocus = hasFocus;
                grp->isDisplayed = isDisplayed;

                // Append to flat window list for compact Start-Menu panel
                for (int i = 0; i < grp->winCount && flatCount < MAX_WINS; i++) {
                    flat[flatCount++] = grp->wins[i];
                }

                // Keep every workspace in Expose groups (scratch only when populated or active)
                if (!isScratch || grp->winCount > 0 || hasFocus || isDisplayed) {
                    groupCount++;
                }

                // TopBar workspace list: keep scratch hidden when NOT active
                if (count < MAX_WS && (!isScratch || hasFocus || isDisplayed)) {
                    lstrcpynW(list[count].name, grp->name, 16);
                    list[count].hasFocus = hasFocus;
                    list[count].isDisplayed = isDisplayed;
                    list[count].isScratch = isScratch;
                    ZeroMemory(&list[count].hitRect, sizeof(RECT));
                    count++;
                }
            }
        }
    }

    // Always sort workspaces numerically (1, 2, ..., 10, named, scratch)
    if (count > 1) qsort(list, count, sizeof(WorkspaceInfo), CmpWorkspaceInfo);
    if (groupCount > 1) qsort(groups, groupCount, sizeof(WorkspaceGroup), CmpWorkspaceGroup);

    int barChanged = 0;
    EnterCriticalSection(&g_stateLock);
    if (count != g_wsCount || lstrcmpW(titleW, g_focusedTitle) != 0) {
        barChanged = 1;
    } else {
        for (int i = 0; i < count; i++) {
            if (lstrcmpW(list[i].name, g_ws[i].name) != 0 ||
                list[i].hasFocus != g_ws[i].hasFocus ||
                list[i].isDisplayed != g_ws[i].isDisplayed) {
                barChanged = 1;
                break;
            }
        }
    }
    if (barChanged) {
        g_wsCount = count;
        for (int i = 0; i < count; i++) g_ws[i] = list[i];
        lstrcpynW(g_focusedTitle, titleW, 128);
    }
    LeaveCriticalSection(&g_stateLock);

    EnterCriticalSection(&g_expLock);
    g_wsGroupCount = groupCount;
    for (int i = 0; i < groupCount; i++) g_wsGroups[i] = groups[i];
    g_wsWinCount = flatCount;
    for (int i = 0; i < flatCount; i++) g_wsWins[i] = flat[i];
    InterlockedExchange(&g_wsWinsFresh, 1);
    LeaveCriticalSection(&g_expLock);

    if (barChanged && g_hwndBar) {
        PostMessageW(g_hwndBar, WM_APP_WS_UPDATED, 0, 0);
    }
    if (g_hwndExpose && g_expVisible) {
        PostMessageW(g_hwndExpose, WM_APP_WINDOWS_UPDATED, 0, 0);
    }
}

static void ParseBindingModesJson(const char* json) {
    int locked = (strstr(json, "\"name\":\"focus-lock\"") != NULL) ? 1 : 0;
    int changed = 0;
    EnterCriticalSection(&g_stateLock);
    if (locked != g_focusLocked) {
        g_focusLocked = locked;
        changed = 1;
    }
    LeaveCriticalSection(&g_stateLock);
    if (changed && g_hwndBar) {
        PostMessageW(g_hwndBar, WM_APP_WS_UPDATED, 0, 0);
    }
}

static void ParseWindowsJson(const char* json) {
    WinItem tmp[MAX_WINS];
    int count = 0;
    const char* p = json;
    while ((p = strstr(p, "\"type\":\"window\"")) != NULL && count < MAX_WINS) {
        const char* nextW = strstr(p + 15, "\"type\":\"window\"");
        char id[64] = "", titleUtf8[512] = "", procUtf8[128] = "";
        unsigned long long handleVal = 0;

        JsonGetStr(p, nextW, "id", id, sizeof(id));
        JsonGetUInt64(p, nextW, "handle", &handleVal);
        JsonGetStr(p, nextW, "title", titleUtf8, sizeof(titleUtf8));
        JsonGetStr(p, nextW, "processName", procUtf8, sizeof(procUtf8));

        if (titleUtf8[0] && handleVal != 0) {
            if (_stricmp(procUtf8, "zebar") != 0 &&
                _stricmp(procUtf8, "glazewm") != 0 &&
                _stricmp(procUtf8, "TextInputHost") != 0 &&
                _stricmp(procUtf8, "omarchy-shell") != 0 &&
                _stricmp(procUtf8, "topbar") != 0 &&
                _stricmp(procUtf8, "control") != 0 &&
                _stricmp(procUtf8, "expose") != 0) {
                ZeroMemory(&tmp[count], sizeof(WinItem));
                lstrcpynA(tmp[count].id, id, 64);
                tmp[count].hwnd = (HWND)(ULONG_PTR)handleVal;
                DWORD pid = 0;
                GetWindowThreadProcessId(tmp[count].hwnd, &pid);
                tmp[count].pid = pid;
                Utf8ToWide(procUtf8, -1, tmp[count].procName, 64);
                Utf8ToWide(titleUtf8, -1, tmp[count].title, 256);
                count++;
            }
        }
        p += 15;
    }

    EnterCriticalSection(&g_expLock);
    g_wsWinCount = count;
    for (int i = 0; i < count; i++) g_wsWins[i] = tmp[i];
    InterlockedExchange(&g_wsWinsFresh, 1);
    LeaveCriticalSection(&g_expLock);

    if (g_hwndExpose) {
        PostMessageW(g_hwndExpose, WM_APP_WINDOWS_UPDATED, 0, 0);
    }
}

// ---------------- Persistent Winsock2 RFC 6455 WebSocket ----------------
static int SockSendAll(SOCKET s, const char* buf, int len) {
    int sent = 0;
    while (sent < len) {
        int r = send(s, buf + sent, len - sent, 0);
        if (r <= 0) return 0;
        sent += r;
    }
    return 1;
}

static int SockRecvAll(SOCKET s, char* buf, int len) {
    int got = 0;
    while (got < len) {
        int r = recv(s, buf + got, len - got, 0);
        if (r <= 0) return 0;
        got += r;
    }
    return 1;
}

static int WsSendFrameLocked(SOCKET s, BYTE opcode, const char* payload, size_t len) {
    unsigned char hdr[14];
    int hlen = 0;
    hdr[0] = (BYTE)(0x80 | opcode);
    if (len <= 125) {
        hdr[1] = (BYTE)(0x80 | len);
        hlen = 2;
    } else if (len <= 65535) {
        hdr[1] = 0x80 | 126;
        hdr[2] = (BYTE)((len >> 8) & 0xFF);
        hdr[3] = (BYTE)(len & 0xFF);
        hlen = 4;
    } else {
        hdr[1] = 0x80 | 127;
        for (int i = 0; i < 8; i++) hdr[2 + i] = (BYTE)((len >> ((7 - i) * 8)) & 0xFF);
        hlen = 10;
    }
    unsigned int tick = GetTickCount();
    unsigned char mask[4] = {
        (BYTE)(tick & 0xFF),
        (BYTE)((tick >> 8) ^ 0x5A),
        (BYTE)((tick >> 16) ^ 0xA5),
        (BYTE)((tick >> 24) ^ 0x3C)
    };
    memcpy(hdr + hlen, mask, 4);
    hlen += 4;

    if (!SockSendAll(s, (const char*)hdr, hlen)) return 0;
    if (len > 0) {
        char stackBuf[512];
        char* tmp = (len <= sizeof(stackBuf)) ? stackBuf : (char*)malloc(len);
        if (!tmp) return 0;
        for (size_t i = 0; i < len; i++) tmp[i] = (char)(payload[i] ^ mask[i & 3]);
        int ok = SockSendAll(s, tmp, (int)len);
        if (tmp != stackBuf) free(tmp);
        if (!ok) return 0;
    }
    return 1;
}

static int WsSendText(const char* text) {
    if (!InterlockedCompareExchange(&g_wsConnected, 0, 0)) return 0;
    int ok = 0;
    EnterCriticalSection(&g_wsSockLock);
    if (g_wsSock != INVALID_SOCKET) {
        ok = WsSendFrameLocked(g_wsSock, 0x1, text, strlen(text));
    }
    LeaveCriticalSection(&g_wsSockLock);
    return ok;
}

static int WsSendPong(const char* data, size_t len) {
    int ok = 0;
    EnterCriticalSection(&g_wsSockLock);
    if (g_wsSock != INVALID_SOCKET) {
        ok = WsSendFrameLocked(g_wsSock, 0xA, data, len);
    }
    LeaveCriticalSection(&g_wsSockLock);
    return ok;
}

static SOCKET WsConnectGlaze(void) {
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET) return INVALID_SOCKET;

    int nodelay = 1;
    setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (const char*)&nodelay, sizeof(nodelay));

    struct sockaddr_in addr;
    ZeroMemory(&addr, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(6123);
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

    if (connect(s, (struct sockaddr*)&addr, sizeof(addr)) != 0) {
        closesocket(s);
        return INVALID_SOCKET;
    }

    const char* req =
        "GET / HTTP/1.1\r\n"
        "Host: 127.0.0.1:6123\r\n"
        "Upgrade: websocket\r\n"
        "Connection: Upgrade\r\n"
        "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n"
        "Sec-WebSocket-Version: 13\r\n\r\n";

    if (!SockSendAll(s, req, (int)strlen(req))) {
        closesocket(s);
        return INVALID_SOCKET;
    }

    char resp[1024];
    int total = 0;
    while (total < (int)sizeof(resp) - 1) {
        int r = recv(s, resp + total, (int)sizeof(resp) - 1 - total, 0);
        if (r <= 0) { closesocket(s); return INVALID_SOCKET; }
        total += r;
        resp[total] = '\0';
        if (strstr(resp, "\r\n\r\n") != NULL) break;
    }
    if (strstr(resp, "101") == NULL) {
        closesocket(s);
        return INVALID_SOCKET;
    }
    return s;
}

static void HandleWsMessage(const char* msg) {
    if (strstr(msg, "\"clientMessage\":\"query workspaces\"") != NULL) {
        ParseWorkspacesJson(msg);
    } else if (strstr(msg, "\"clientMessage\":\"query binding-modes\"") != NULL) {
        ParseBindingModesJson(msg);
    } else if (strstr(msg, "\"clientMessage\":\"query windows\"") != NULL) {
        ParseWindowsJson(msg);
    } else if (strstr(msg, "\"messageType\":\"event_subscription\"") != NULL) {
        // Instantly refresh workspaces + binding modes on any GlazeWM event (<1ms)
        WsSendText("query workspaces");
        WsSendText("query binding-modes");
    }
}

static DWORD WINAPI WsThreadProc(LPVOID param) {
    (void)param;
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return 1;

    while (InterlockedCompareExchange(&g_running, 0, 0)) {
        SOCKET s = WsConnectGlaze();
        if (s == INVALID_SOCKET) {
            Sleep(500);
            continue;
        }

        EnterCriticalSection(&g_wsSockLock);
        g_wsSock = s;
        LeaveCriticalSection(&g_wsSockLock);
        InterlockedExchange(&g_wsConnected, 1);

        // Subscribe to valid GlazeWM v3 events + initial queries (always redraw on connect/reconnect for boot resilience)
        // Note: 'title_changed' is NOT a valid GlazeWM v3 event and would cause the entire sub command to fail!
        WsSendText("sub -e workspace_activated workspace_deactivated workspace_updated focus_changed focused_container_moved binding_modes_changed window_managed window_unmanaged");
        WsSendText("query workspaces");
        WsSendText("query binding-modes");
        WsSendText("command wm-redraw");
        g_sentInitialRedraw = 1;

        // Receive loop with reusable growable buffer (0 malloc/free per message after warmup)
        char* rxBuf = NULL;
        size_t rxCap = 0;
        while (InterlockedCompareExchange(&g_running, 0, 0)) {
            unsigned char hdr[2];
            if (!SockRecvAll(s, (char*)hdr, 2)) break;

            BYTE opcode = hdr[0] & 0x0F;
            int masked = (hdr[1] & 0x80) != 0;
            unsigned long long plen = hdr[1] & 0x7F;

            if (plen == 126) {
                unsigned char ext[2];
                if (!SockRecvAll(s, (char*)ext, 2)) break;
                plen = ((unsigned long long)ext[0] << 8) | ext[1];
            } else if (plen == 127) {
                unsigned char ext[8];
                if (!SockRecvAll(s, (char*)ext, 8)) break;
                plen = 0;
                for (int i = 0; i < 8; i++) plen = (plen << 8) | ext[i];
            }

            unsigned char mask[4] = {0};
            if (masked) {
                if (!SockRecvAll(s, (char*)mask, 4)) break;
            }

            if (plen > 8 * 1024 * 1024) break; // safety cap 8MB
            if ((size_t)plen + 1 > rxCap) {
                size_t newCap = ((size_t)plen + 4096) & ~(size_t)4095;
                char* nb = (char*)realloc(rxBuf, newCap);
                if (!nb) break;
                rxBuf = nb;
                rxCap = newCap;
            }
            if (plen > 0) {
                if (!SockRecvAll(s, rxBuf, (int)plen)) break;
                if (masked) {
                    for (unsigned long long i = 0; i < plen; i++) rxBuf[i] ^= mask[i & 3];
                }
            }
            rxBuf[plen] = '\0';

            if (opcode == 0x8) {
                break; // close frame
            } else if (opcode == 0x9) {
                WsSendPong(rxBuf, (size_t)plen);
            } else if (opcode == 0x1 || opcode == 0x0) {
                HandleWsMessage(rxBuf);
            }
        }
        free(rxBuf);

        InterlockedExchange(&g_wsConnected, 0);
        EnterCriticalSection(&g_wsSockLock);
        if (g_wsSock == s) {
            closesocket(g_wsSock);
            g_wsSock = INVALID_SOCKET;
        }
        LeaveCriticalSection(&g_wsSockLock);
        if (InterlockedCompareExchange(&g_running, 0, 0)) Sleep(300);
    }

    WSACleanup();
    return 0;
}

// ---------------- Native Core Audio, Media Keys & Network / WARP ----------------
static void AudioFreeEndpoint(void) {
    if (g_pEndpointVol) {
        IAudioEndpointVolume_Release(g_pEndpointVol);
        g_pEndpointVol = NULL;
    }
}

static IAudioEndpointVolume* AudioEnsureEndpoint(void) {
    if (g_pEndpointVol) return g_pEndpointVol;
    if (!g_comInited) {
        HRESULT hri = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
        if (SUCCEEDED(hri) || hri == RPC_E_CHANGED_MODE) g_comInited = 1;
        else return NULL;
    }
    IMMDeviceEnumerator* pEnum = NULL;
    HRESULT hr = CoCreateInstance(&K_CLSID_MMDeviceEnumerator, NULL, CLSCTX_ALL, &K_IID_IMMDeviceEnumerator, (void**)&pEnum);
    if (FAILED(hr) || !pEnum) return NULL;
    IMMDevice* pDev = NULL;
    hr = IMMDeviceEnumerator_GetDefaultAudioEndpoint(pEnum, eRender, eMultimedia, &pDev);
    IMMDeviceEnumerator_Release(pEnum);
    if (FAILED(hr) || !pDev) return NULL;
    IAudioEndpointVolume* pVol = NULL;
    hr = IMMDevice_Activate(pDev, &K_IID_IAudioEndpointVolume, CLSCTX_ALL, NULL, (void**)&pVol);
    IMMDevice_Release(pDev);
    if (FAILED(hr) || !pVol) return NULL;
    g_pEndpointVol = pVol;
    return g_pEndpointVol;
}

static void AudioFormatCached(void) {
    if (g_volPct != g_prevVolPct || g_volMuted != g_prevVolMuted) {
        g_prevVolPct = g_volPct;
        g_prevVolMuted = g_volMuted;
        if (g_volPct < 0) {
            lstrcpyW(g_volTxt, L"VOL --");
        } else if (g_volMuted) {
            lstrcpyW(g_volTxt, L"MUTE");
        } else {
            wsprintfW(g_volTxt, L"VOL %d%%", g_volPct);
        }
        g_volTxtW = 0;
        g_barDirty = 1;
    }
}

static int AudioRefreshState(void) {
    IAudioEndpointVolume* pVol = AudioEnsureEndpoint();
    if (!pVol) {
        if (g_volPct != -1 || g_volMuted != 0) {
            g_volPct = -1;
            g_volMuted = 0;
            AudioFormatCached();
            return 1;
        }
        return 0;
    }
    float level = 0.0f;
    BOOL muted = FALSE;
    HRESULT hr1 = IAudioEndpointVolume_GetMasterVolumeLevelScalar(pVol, &level);
    HRESULT hr2 = IAudioEndpointVolume_GetMute(pVol, &muted);
    if (FAILED(hr1) || FAILED(hr2)) {
        AudioFreeEndpoint();
        pVol = AudioEnsureEndpoint();
        if (!pVol) {
            if (g_volPct != -1 || g_volMuted != 0) {
                g_volPct = -1;
                g_volMuted = 0;
                AudioFormatCached();
                return 1;
            }
            return 0;
        }
        hr1 = IAudioEndpointVolume_GetMasterVolumeLevelScalar(pVol, &level);
        hr2 = IAudioEndpointVolume_GetMute(pVol, &muted);
        if (FAILED(hr1) || FAILED(hr2)) {
            if (g_volPct != -1 || g_volMuted != 0) {
                g_volPct = -1;
                g_volMuted = 0;
                AudioFormatCached();
                return 1;
            }
            return 0;
        }
    }
    int pct = (int)(level * 100.0f + 0.5f);
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    int m = muted ? 1 : 0;
    if (pct != g_volPct || m != g_volMuted) {
        g_volPct = pct;
        g_volMuted = m;
        AudioFormatCached();
        return 1;
    }
    return 0;
}

static void AudioSetVolumePct(int pct) {
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    IAudioEndpointVolume* pVol = AudioEnsureEndpoint();
    if (!pVol) return;
    if (SUCCEEDED(IAudioEndpointVolume_SetMasterVolumeLevelScalar(pVol, (float)pct / 100.0f, NULL))) {
        g_volPct = pct;
        if (pct > 0 && g_volMuted) {
            IAudioEndpointVolume_SetMute(pVol, FALSE, NULL);
            g_volMuted = 0;
        }
        AudioFormatCached();
        InvalidateTopBar();
        if (g_quickVisible && g_hwndQuick) InvalidateRect(g_hwndQuick, NULL, FALSE);
    }
}

static void AudioStepVolume(int deltaPct) {
    if (g_volPct < 0) AudioRefreshState();
    int cur = (g_volPct < 0) ? 0 : g_volPct;
    AudioSetVolumePct(cur + deltaPct);
}

static void AudioToggleMute(void) {
    IAudioEndpointVolume* pVol = AudioEnsureEndpoint();
    if (!pVol) return;
    BOOL muted = FALSE;
    if (FAILED(IAudioEndpointVolume_GetMute(pVol, &muted))) return;
    BOOL next = muted ? FALSE : TRUE;
    if (SUCCEEDED(IAudioEndpointVolume_SetMute(pVol, next, NULL))) {
        g_volMuted = next ? 1 : 0;
        AudioFormatCached();
        InvalidateTopBar();
        if (g_quickVisible && g_hwndQuick) InvalidateRect(g_hwndQuick, NULL, FALSE);
    }
}

static void SendMediaKey(WORD vk) {
    INPUT in[2];
    ZeroMemory(in, sizeof(in));
    in[0].type = INPUT_KEYBOARD;
    in[0].ki.wVk = vk;
    in[1].type = INPUT_KEYBOARD;
    in[1].ki.wVk = vk;
    in[1].ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput(2, in, sizeof(INPUT));
}

// ---------------- Native Windows SMTC (via dynamic combase.dll, zero PowerShell) ----------------
typedef void* OM_HSTRING;
typedef struct OM_HSTRING_HEADER {
    union {
        void* Reserved1;
        char Reserved2[24];
    } Reserved;
} OM_HSTRING_HEADER;

typedef HRESULT (WINAPI *PFN_RoInitialize)(int initType);
typedef void    (WINAPI *PFN_RoUninitialize)(void);
typedef HRESULT (WINAPI *PFN_RoGetActivationFactory)(OM_HSTRING activatableClassId, REFIID iid, void** factory);
typedef HRESULT (WINAPI *PFN_WindowsCreateStringReference)(const wchar_t* src, UINT32 len, OM_HSTRING_HEADER* hdr, OM_HSTRING* out);
typedef PCWSTR  (WINAPI *PFN_WindowsGetStringRawBuffer)(OM_HSTRING str, UINT32* len);
typedef HRESULT (WINAPI *PFN_WindowsDeleteString)(OM_HSTRING str);

static HMODULE g_hCombase = NULL;
static PFN_RoInitialize g_pRoInitialize = NULL;
static PFN_RoUninitialize g_pRoUninitialize = NULL;
static PFN_RoGetActivationFactory g_pRoGetActivationFactory = NULL;
static PFN_WindowsCreateStringReference g_pWinCreateStrRef = NULL;
static PFN_WindowsGetStringRawBuffer g_pWinGetStrBuf = NULL;
static PFN_WindowsDeleteString g_pWinDeleteStr = NULL;

static int SmtcLoadCombase(void) {
    if (g_pRoGetActivationFactory) return 1;
    if (!g_hCombase) g_hCombase = LoadLibraryW(L"combase.dll");
    if (!g_hCombase) return 0;
    g_pRoInitialize = (PFN_RoInitialize)GetProcAddress(g_hCombase, "RoInitialize");
    g_pRoUninitialize = (PFN_RoUninitialize)GetProcAddress(g_hCombase, "RoUninitialize");
    g_pRoGetActivationFactory = (PFN_RoGetActivationFactory)GetProcAddress(g_hCombase, "RoGetActivationFactory");
    g_pWinCreateStrRef = (PFN_WindowsCreateStringReference)GetProcAddress(g_hCombase, "WindowsCreateStringReference");
    g_pWinGetStrBuf = (PFN_WindowsGetStringRawBuffer)GetProcAddress(g_hCombase, "WindowsGetStringRawBuffer");
    g_pWinDeleteStr = (PFN_WindowsDeleteString)GetProcAddress(g_hCombase, "WindowsDeleteString");
    return (g_pRoInitialize && g_pRoUninitialize && g_pRoGetActivationFactory &&
            g_pWinCreateStrRef && g_pWinGetStrBuf && g_pWinDeleteStr);
}

// Verified IIDs from Windows SDK 10.0.26100.0 winrt/asyncinfo.h & winrt/windows.media.control.h
static const GUID K_IID_IAsyncInfo = { 0x00000036, 0x0000, 0x0000, { 0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46 } };
static const GUID K_IID_ISmtcMgrStatics = { 0x2050C4EE, 0x11A0, 0x57DE, { 0xAE, 0xD7, 0xC9, 0x7C, 0x70, 0x33, 0x82, 0x45 } };

typedef struct OM_IAsyncInfo OM_IAsyncInfo;
typedef struct {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(OM_IAsyncInfo*, REFIID, void**);
    ULONG   (STDMETHODCALLTYPE *AddRef)(OM_IAsyncInfo*);
    ULONG   (STDMETHODCALLTYPE *Release)(OM_IAsyncInfo*);
    void* GetIids; void* GetRuntimeClassName; void* GetTrustLevel;
    HRESULT (STDMETHODCALLTYPE *get_Id)(OM_IAsyncInfo*, unsigned int*);
    HRESULT (STDMETHODCALLTYPE *get_Status)(OM_IAsyncInfo*, int*);
    HRESULT (STDMETHODCALLTYPE *get_ErrorCode)(OM_IAsyncInfo*, HRESULT*);
    HRESULT (STDMETHODCALLTYPE *Cancel)(OM_IAsyncInfo*);
    HRESULT (STDMETHODCALLTYPE *Close)(OM_IAsyncInfo*);
} OM_IAsyncInfoVtbl;
struct OM_IAsyncInfo { const OM_IAsyncInfoVtbl* lpVtbl; };

typedef struct OM_IAsyncOp OM_IAsyncOp;
typedef struct {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(OM_IAsyncOp*, REFIID, void**);
    ULONG   (STDMETHODCALLTYPE *AddRef)(OM_IAsyncOp*);
    ULONG   (STDMETHODCALLTYPE *Release)(OM_IAsyncOp*);
    void* GetIids; void* GetRuntimeClassName; void* GetTrustLevel;
    void* put_Completed; void* get_Completed;
    HRESULT (STDMETHODCALLTYPE *GetResults)(OM_IAsyncOp*, void**);
} OM_IAsyncOpVtbl;
struct OM_IAsyncOp { const OM_IAsyncOpVtbl* lpVtbl; };

typedef struct OM_ISmtcMgrStatics OM_ISmtcMgrStatics;
typedef struct {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(OM_ISmtcMgrStatics*, REFIID, void**);
    ULONG   (STDMETHODCALLTYPE *AddRef)(OM_ISmtcMgrStatics*);
    ULONG   (STDMETHODCALLTYPE *Release)(OM_ISmtcMgrStatics*);
    void* GetIids; void* GetRuntimeClassName; void* GetTrustLevel;
    HRESULT (STDMETHODCALLTYPE *RequestAsync)(OM_ISmtcMgrStatics*, OM_IAsyncOp**);
} OM_ISmtcMgrStaticsVtbl;
struct OM_ISmtcMgrStatics { const OM_ISmtcMgrStaticsVtbl* lpVtbl; };

typedef struct OM_ISmtcMgr OM_ISmtcMgr;
typedef struct {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(OM_ISmtcMgr*, REFIID, void**);
    ULONG   (STDMETHODCALLTYPE *AddRef)(OM_ISmtcMgr*);
    ULONG   (STDMETHODCALLTYPE *Release)(OM_ISmtcMgr*);
    void* GetIids; void* GetRuntimeClassName; void* GetTrustLevel;
    HRESULT (STDMETHODCALLTYPE *GetCurrentSession)(OM_ISmtcMgr*, void**);
    void* GetSessions;
    void* add_CurrentSessionChanged; void* remove_CurrentSessionChanged;
    void* add_SessionsChanged; void* remove_SessionsChanged;
} OM_ISmtcMgrVtbl;
struct OM_ISmtcMgr { const OM_ISmtcMgrVtbl* lpVtbl; };

typedef struct OM_ISmtcPlaybackInfo OM_ISmtcPlaybackInfo;
typedef struct {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(OM_ISmtcPlaybackInfo*, REFIID, void**);
    ULONG   (STDMETHODCALLTYPE *AddRef)(OM_ISmtcPlaybackInfo*);
    ULONG   (STDMETHODCALLTYPE *Release)(OM_ISmtcPlaybackInfo*);
    void* GetIids; void* GetRuntimeClassName; void* GetTrustLevel;
    void* get_Controls;
    HRESULT (STDMETHODCALLTYPE *get_PlaybackStatus)(OM_ISmtcPlaybackInfo*, int*);
} OM_ISmtcPlaybackInfoVtbl;
struct OM_ISmtcPlaybackInfo { const OM_ISmtcPlaybackInfoVtbl* lpVtbl; };

typedef struct OM_ISmtcMediaProps OM_ISmtcMediaProps;
typedef struct {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(OM_ISmtcMediaProps*, REFIID, void**);
    ULONG   (STDMETHODCALLTYPE *AddRef)(OM_ISmtcMediaProps*);
    ULONG   (STDMETHODCALLTYPE *Release)(OM_ISmtcMediaProps*);
    void* GetIids; void* GetRuntimeClassName; void* GetTrustLevel;
    HRESULT (STDMETHODCALLTYPE *get_Title)(OM_ISmtcMediaProps*, OM_HSTRING*);
    HRESULT (STDMETHODCALLTYPE *get_Subtitle)(OM_ISmtcMediaProps*, OM_HSTRING*);
    HRESULT (STDMETHODCALLTYPE *get_AlbumArtist)(OM_ISmtcMediaProps*, OM_HSTRING*);
    HRESULT (STDMETHODCALLTYPE *get_Artist)(OM_ISmtcMediaProps*, OM_HSTRING*);
} OM_ISmtcMediaPropsVtbl;
struct OM_ISmtcMediaProps { const OM_ISmtcMediaPropsVtbl* lpVtbl; };

typedef struct OM_ISmtcSession OM_ISmtcSession;
typedef struct {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(OM_ISmtcSession*, REFIID, void**);
    ULONG   (STDMETHODCALLTYPE *AddRef)(OM_ISmtcSession*);
    ULONG   (STDMETHODCALLTYPE *Release)(OM_ISmtcSession*);
    void* GetIids; void* GetRuntimeClassName; void* GetTrustLevel;
    HRESULT (STDMETHODCALLTYPE *get_SourceAppUserModelId)(OM_ISmtcSession*, OM_HSTRING*);
    HRESULT (STDMETHODCALLTYPE *TryGetMediaPropertiesAsync)(OM_ISmtcSession*, OM_IAsyncOp**);
    void* GetTimelineProperties;
    HRESULT (STDMETHODCALLTYPE *GetPlaybackInfo)(OM_ISmtcSession*, OM_ISmtcPlaybackInfo**);
} OM_ISmtcSessionVtbl;
struct OM_ISmtcSession { const OM_ISmtcSessionVtbl* lpVtbl; };

static int SmtcWaitAsyncOp(OM_IAsyncOp* op, void** outResult) {
    *outResult = NULL;
    if (!op) return 0;
    OM_IAsyncInfo* ai = NULL;
    if (FAILED(op->lpVtbl->QueryInterface(op, &K_IID_IAsyncInfo, (void**)&ai)) || !ai) {
        return 0;
    }
    int status = 0;
    DWORD t0 = GetTickCount();
    while (SUCCEEDED(ai->lpVtbl->get_Status(ai, &status)) && status == 0) {
        if (GetTickCount() - t0 > 1500) {
            ai->lpVtbl->Cancel(ai);
            break;
        }
        Sleep(8);
    }
    int ok = 0;
    if (status == 1) { // AsyncStatus::Completed
        if (SUCCEEDED(op->lpVtbl->GetResults(op, outResult)) && *outResult) ok = 1;
    }
    ai->lpVtbl->Close(ai);
    ai->lpVtbl->Release(ai);
    return ok;
}

static void SmtcHumanizeApp(const wchar_t* aumid, wchar_t* out, int cap) {
    if (!aumid || !aumid[0]) { out[0] = L'\0'; return; }
    const wchar_t* p = aumid;
    const wchar_t* slash = wcsrchr(p, L'\\');
    if (slash && slash[1]) p = slash + 1;
    wchar_t tmp[64];
    lstrcpynW(tmp, p, 64);
    wchar_t* bang = wcschr(tmp, L'!');
    if (bang) *bang = L'\0';
    wchar_t* under = wcschr(tmp, L'_');
    if (under && under - tmp >= 3) *under = L'\0';
    int len = lstrlenW(tmp);
    if (len > 4 && _wcsicmp(tmp + len - 4, L".exe") == 0) tmp[len - 4] = L'\0';
    if (_wcsicmp(tmp, L"chrome") == 0) lstrcpynW(out, L"Chrome", cap);
    else if (_wcsicmp(tmp, L"msedge") == 0) lstrcpynW(out, L"Edge", cap);
    else if (_wcsicmp(tmp, L"firefox") == 0) lstrcpynW(out, L"Firefox", cap);
    else if (_wcsicmp(tmp, L"brave") == 0) lstrcpynW(out, L"Brave", cap);
    else if (_wcsicmp(tmp, L"SpotifyAB.SpotifyMusic") == 0 || _wcsicmp(tmp, L"spotify") == 0) lstrcpynW(out, L"Spotify", cap);
    else if (_wcsicmp(tmp, L"vlc") == 0) lstrcpynW(out, L"VLC", cap);
    else if (_wcsicmp(tmp, L"mpv") == 0) lstrcpynW(out, L"mpv", cap);
    else {
        lstrcpynW(out, tmp, cap);
        if (out[0] >= L'a' && out[0] <= L'z') out[0] = (wchar_t)(out[0] - 32);
    }
}

static void MediaTrimCopy(wchar_t* dst, int cap, const wchar_t* src) {
    if (!src) { dst[0] = L'\0'; return; }
    while (*src == L' ' || *src == L'\t' || *src == L'\r' || *src == L'\n') src++;
    int n = 0;
    while (src[n] && n < cap - 1) {
        wchar_t c = src[n];
        dst[n] = (c == L'\r' || c == L'\n' || c == L'\t') ? L' ' : c;
        n++;
    }
    while (n > 0 && dst[n - 1] == L' ') n--;
    dst[n] = L'\0';
}

static DWORD WINAPI MediaRefreshThreadProc(LPVOID param) {
    DWORD delayMs = (DWORD)(UINT_PTR)param;
    if (delayMs > 0) Sleep(delayMs);

    int hasSession = 0, playing = 0;
    wchar_t title[160] = L"";
    wchar_t artist[128] = L"";
    wchar_t app[64] = L"";

    if (SmtcLoadCombase()) {
        HRESULT hrInit = g_pRoInitialize(1 /* RO_INIT_MULTITHREADED */);
        int didInit = SUCCEEDED(hrInit);
        if (didInit || hrInit == RPC_E_CHANGED_MODE) {
            static const wchar_t kClass[] = L"Windows.Media.Control.GlobalSystemMediaTransportControlsSessionManager";
            OM_HSTRING_HEADER hdr;
            OM_HSTRING hClass = NULL;
            if (SUCCEEDED(g_pWinCreateStrRef(kClass, (UINT32)(sizeof(kClass) / sizeof(wchar_t) - 1), &hdr, &hClass)) && hClass) {
                OM_ISmtcMgrStatics* pStatics = NULL;
                if (SUCCEEDED(g_pRoGetActivationFactory(hClass, &K_IID_ISmtcMgrStatics, (void**)&pStatics)) && pStatics) {
                    OM_IAsyncOp* opMgr = NULL;
                    if (SUCCEEDED(pStatics->lpVtbl->RequestAsync(pStatics, &opMgr)) && opMgr) {
                        OM_ISmtcMgr* pMgr = NULL;
                        if (SmtcWaitAsyncOp(opMgr, (void**)&pMgr) && pMgr) {
                            OM_ISmtcSession* pSess = NULL;
                            if (SUCCEEDED(pMgr->lpVtbl->GetCurrentSession(pMgr, (void**)&pSess)) && pSess) {
                                hasSession = 1;
                                OM_HSTRING hApp = NULL;
                                if (SUCCEEDED(pSess->lpVtbl->get_SourceAppUserModelId(pSess, &hApp)) && hApp) {
                                    UINT32 len = 0;
                                    PCWSTR buf = g_pWinGetStrBuf(hApp, &len);
                                    if (buf && len > 0) SmtcHumanizeApp(buf, app, 64);
                                    g_pWinDeleteStr(hApp);
                                }
                                OM_ISmtcPlaybackInfo* pPb = NULL;
                                if (SUCCEEDED(pSess->lpVtbl->GetPlaybackInfo(pSess, &pPb)) && pPb) {
                                    int pbStatus = 0;
                                    if (SUCCEEDED(pPb->lpVtbl->get_PlaybackStatus(pPb, &pbStatus))) {
                                        playing = (pbStatus == 4) ? 1 : 0;
                                    }
                                    pPb->lpVtbl->Release(pPb);
                                }
                                OM_IAsyncOp* opProps = NULL;
                                if (SUCCEEDED(pSess->lpVtbl->TryGetMediaPropertiesAsync(pSess, &opProps)) && opProps) {
                                    OM_ISmtcMediaProps* pProps = NULL;
                                    if (SmtcWaitAsyncOp(opProps, (void**)&pProps) && pProps) {
                                        OM_HSTRING hTitle = NULL, hArtist = NULL;
                                        if (SUCCEEDED(pProps->lpVtbl->get_Title(pProps, &hTitle)) && hTitle) {
                                            UINT32 l = 0;
                                            PCWSTR b = g_pWinGetStrBuf(hTitle, &l);
                                            if (b && l > 0) MediaTrimCopy(title, 160, b);
                                            g_pWinDeleteStr(hTitle);
                                        }
                                        if (SUCCEEDED(pProps->lpVtbl->get_Artist(pProps, &hArtist)) && hArtist) {
                                            UINT32 l = 0;
                                            PCWSTR b = g_pWinGetStrBuf(hArtist, &l);
                                            if (b && l > 0) MediaTrimCopy(artist, 128, b);
                                            g_pWinDeleteStr(hArtist);
                                        }
                                        pProps->lpVtbl->Release(pProps);
                                    }
                                    opProps->lpVtbl->Release(opProps);
                                }
                                pSess->lpVtbl->Release(pSess);
                            }
                            pMgr->lpVtbl->Release(pMgr);
                        }
                        opMgr->lpVtbl->Release(opMgr);
                    }
                    pStatics->lpVtbl->Release(pStatics);
                }
            }
            if (didInit) g_pRoUninitialize();
        }
    }

    int changed = 0;
    EnterCriticalSection(&g_mediaLock);
    if (g_mediaHasSession != hasSession ||
        g_mediaPlaying != playing ||
        lstrcmpW(g_mediaTitle, title) != 0 ||
        lstrcmpW(g_mediaArtist, artist) != 0 ||
        lstrcmpW(g_mediaApp, app) != 0) {
        g_mediaHasSession = hasSession;
        g_mediaPlaying = playing;
        lstrcpynW(g_mediaTitle, title, 160);
        lstrcpynW(g_mediaArtist, artist, 128);
        lstrcpynW(g_mediaApp, app, 64);
        if (hasSession && title[0]) {
            if (artist[0] && lstrlenW(title) + lstrlenW(artist) <= 32) {
                wsprintfW(g_mediaPillTxt, L"%s \u2013 %s", artist, title);
            } else {
                lstrcpynW(g_mediaPillTxt, title, 96);
            }
        } else {
            g_mediaPillTxt[0] = L'\0';
        }
        g_mediaPillW = 0;
        changed = 1;
    }
    LeaveCriticalSection(&g_mediaLock);

    InterlockedExchange(&g_mediaRefreshing, 0);
    if (changed && g_hwndBar) {
        PostMessageW(g_hwndBar, WM_APP_MEDIA_UPDATED, 0, 0);
    }
    return 0;
}

static void RefreshMediaDelayedAsync(DWORD delayMs) {
    if (InterlockedCompareExchange(&g_mediaRefreshing, 1, 0) != 0) return;
    g_mediaLastTick = GetTickCount();
    HANDLE ht = CreateThread(NULL, 128 * 1024, MediaRefreshThreadProc,
                             (LPVOID)(UINT_PTR)delayMs, STACK_SIZE_PARAM_IS_A_RESERVATION, NULL);
    if (ht) CloseHandle(ht);
    else InterlockedExchange(&g_mediaRefreshing, 0);
}

static void RefreshMediaAsync(void) {
    RefreshMediaDelayedAsync(0);
}

// Minimal ABI-compatible subset of IP_ADAPTER_ADDRESSES for dynamic iphlpapi.dll loading
typedef struct _MIN_AA {
    union {
        ULONGLONG Alignment;
        struct { ULONG Length; DWORD IfIndex; };
    };
    struct _MIN_AA* Next;
    PCHAR AdapterName;
    void* FirstUnicastAddress;
    void* FirstAnycastAddress;
    void* FirstMulticastAddress;
    void* FirstDnsServerAddress;
    PWCHAR DnsSuffix;
    PWCHAR Description;
    PWCHAR FriendlyName;
    BYTE PhysicalAddress[8];
    DWORD PhysicalAddressLength;
    DWORD Flags;
    DWORD Mtu;
    DWORD IfType;
    DWORD OperStatus;
} MIN_AA;

typedef ULONG (WINAPI *PFN_GetAdaptersAddresses)(ULONG, ULONG, PVOID, PVOID, PULONG);
typedef void (WINAPI *PFN_IpInterfaceChangeCallback)(PVOID, PVOID, ULONG);
typedef LONG (WINAPI *PFN_NotifyIpInterfaceChange)(ULONG, PFN_IpInterfaceChangeCallback, PVOID, BOOLEAN, HANDLE*);
typedef LONG (WINAPI *PFN_CancelMibChangeNotify2)(HANDLE);

static volatile LONG g_netCacheDirty = 1;
static HANDLE g_netNotifyHandle = NULL;
static PFN_CancelMibChangeNotify2 g_pfnCancelMibNotify = NULL;

static void WINAPI OnIpInterfaceChanged(PVOID callerCtx, PVOID row, ULONG notificationType) {
    (void)callerCtx; (void)row; (void)notificationType;
    InterlockedExchange(&g_netCacheDirty, 1);
}

static void QueryNetAdapterStatus(int* outKind, wchar_t* outName, int outNameCap) {
    static HMODULE s_hIp = NULL;
    static PFN_GetAdaptersAddresses s_pfn = NULL;
    static BYTE* s_buf = NULL;
    static ULONG s_cap = 0;
    static int s_notifyInit = 0;
    static int s_cachedKind = 0;
    static wchar_t s_cachedName[64] = L"Offline";

    if (!s_pfn) {
        if (!s_hIp) s_hIp = LoadLibraryW(L"iphlpapi.dll");
        if (!s_hIp) { *outKind = 0; lstrcpynW(outName, L"Offline", outNameCap); return; }
        s_pfn = (PFN_GetAdaptersAddresses)GetProcAddress(s_hIp, "GetAdaptersAddresses");
        if (!s_pfn) { *outKind = 0; lstrcpynW(outName, L"Offline", outNameCap); return; }
    }

    if (!s_notifyInit) {
        s_notifyInit = 1;
        PFN_NotifyIpInterfaceChange pfnNotify = (PFN_NotifyIpInterfaceChange)GetProcAddress(s_hIp, "NotifyIpInterfaceChange");
        g_pfnCancelMibNotify = (PFN_CancelMibChangeNotify2)GetProcAddress(s_hIp, "CancelMibChangeNotify2");
        if (pfnNotify) {
            if (pfnNotify(AF_UNSPEC, OnIpInterfaceChanged, NULL, FALSE, &g_netNotifyHandle) != NO_ERROR) {
                g_netNotifyHandle = NULL;
            }
        }
    }

    // Fast path: OS-notified cache hit (<0.0001 ms, zero kernel walk!)
    if (g_netNotifyHandle && !InterlockedExchange(&g_netCacheDirty, 0)) {
        *outKind = s_cachedKind;
        lstrcpynW(outName, s_cachedName, outNameCap);
        return;
    }

    if (!s_buf) {
        s_cap = 16384;
        s_buf = (BYTE*)malloc(s_cap);
        if (!s_buf) { s_cap = 0; *outKind = 0; lstrcpynW(outName, L"Offline", outNameCap); return; }
    }

    ULONG bufLen = s_cap;
    // GAA_FLAG_SKIP_ANYCAST (0x2) | SKIP_MULTICAST (0x4) | SKIP_DNS_SERVER (0x8) = 0xE
    ULONG ret = s_pfn(AF_UNSPEC, 0x000E, NULL, s_buf, &bufLen);
    if (ret == ERROR_BUFFER_OVERFLOW && bufLen <= 262144) {
        BYTE* nb = (BYTE*)realloc(s_buf, bufLen);
        if (!nb) { *outKind = s_cachedKind; lstrcpynW(outName, s_cachedName, outNameCap); return; }
        s_buf = nb;
        s_cap = bufLen;
        ret = s_pfn(AF_UNSPEC, 0x000E, NULL, s_buf, &bufLen);
    }

    int bestKind = 0;
    wchar_t bestName[64] = L"Offline";
    if (ret == NO_ERROR) {
        for (MIN_AA* aa = (MIN_AA*)s_buf; aa; aa = aa->Next) {
            if (aa->OperStatus != 1) continue; // IfOperStatusUp == 1
            if (aa->IfType != 71 && aa->IfType != 6) continue; // IEEE80211 or Ethernet
            if (aa->Description) {
                if (wcsstr(aa->Description, L"Virtual") || wcsstr(aa->Description, L"Bluetooth") ||
                    wcsstr(aa->Description, L"Cloudflare") || wcsstr(aa->Description, L"WARP") ||
                    wcsstr(aa->Description, L"Wintun") || wcsstr(aa->Description, L"VMware") ||
                    wcsstr(aa->Description, L"Hyper-V") || wcsstr(aa->Description, L"Npcap")) {
                    continue;
                }
            }
            if (!aa->FirstUnicastAddress) continue;
            int kind = (aa->IfType == 71) ? 1 : 2;
            if (kind > bestKind) {
                bestKind = kind;
                if (aa->FriendlyName && aa->FriendlyName[0])
                    lstrcpynW(bestName, aa->FriendlyName, 64);
                else
                    lstrcpynW(bestName, kind == 1 ? L"Wi-Fi" : L"Ethernet", 64);
            }
        }
    }
    s_cachedKind = bestKind;
    lstrcpynW(s_cachedName, bestName, 64);
    *outKind = bestKind;
    lstrcpynW(outName, bestName, outNameCap);
}

static const wchar_t* K_WARP_CLI = L"C:\\Program Files\\Cloudflare\\Cloudflare WARP\\warp-cli.exe";

static int RunWarpCliDirect(const wchar_t* args, char* outBuf, int outCap) {
    if (outBuf && outCap > 0) outBuf[0] = '\0';
    DWORD attr = GetFileAttributesW(K_WARP_CLI);
    if (attr == INVALID_FILE_ATTRIBUTES) return -1; // not installed

    wchar_t cmdLine[512];
    wsprintfW(cmdLine, L"\"%s\" %s", K_WARP_CLI, args);

    SECURITY_ATTRIBUTES sa = { sizeof(sa), NULL, TRUE };
    HANDLE hRead = NULL, hWrite = NULL;
    if (outBuf && outCap > 0) {
        if (!CreatePipe(&hRead, &hWrite, &sa, 0)) return 0;
        SetHandleInformation(hRead, HANDLE_FLAG_INHERIT, 0);
    }

    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW | (hWrite ? STARTF_USESTDHANDLES : 0);
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = hWrite;
    si.hStdError = hWrite;
    ZeroMemory(&pi, sizeof(pi));

    if (!CreateProcessW(K_WARP_CLI, cmdLine, NULL, NULL, hWrite ? TRUE : FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
        if (hRead) CloseHandle(hRead);
        if (hWrite) CloseHandle(hWrite);
        return 0;
    }
    if (hWrite) CloseHandle(hWrite);

    if (hRead && outBuf && outCap > 0) {
        int total = 0;
        DWORD avail = 0;
        DWORD start = GetTickCount();
        while (total < outCap - 1) {
            if (PeekNamedPipe(hRead, NULL, 0, NULL, &avail, NULL) && avail > 0) {
                DWORD rd = 0;
                if (!ReadFile(hRead, outBuf + total, (DWORD)(outCap - 1 - total), &rd, NULL) || rd == 0) break;
                total += (int)rd;
            } else {
                if (WaitForSingleObject(pi.hProcess, 50) == WAIT_OBJECT_0) {
                    while (total < outCap - 1 && PeekNamedPipe(hRead, NULL, 0, NULL, &avail, NULL) && avail > 0) {
                        DWORD rd = 0;
                        if (!ReadFile(hRead, outBuf + total, (DWORD)(outCap - 1 - total), &rd, NULL) || rd == 0) break;
                        total += (int)rd;
                    }
                    break;
                }
                if (GetTickCount() - start > 4000) {
                    TerminateProcess(pi.hProcess, 1);
                    break;
                }
            }
        }
        outBuf[total] = '\0';
        CloseHandle(hRead);
    } else {
        WaitForSingleObject(pi.hProcess, 6000);
    }
    DWORD ec = 1;
    GetExitCodeProcess(pi.hProcess, &ec);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return (ec == 0) ? 1 : 0;
}

static void NetUpdateLabelLocked(void) {
    const wchar_t* lbl = L"NET";
    if (g_warpInstalled) {
        if (InterlockedCompareExchange(&g_warpBusy, 0, 0)) lbl = L"WARP..";
        else lbl = (g_warpState == 2) ? L"WARP" : L"WARP";
    } else {
        if (g_netKind == 1) lbl = L"WIFI";
        else if (g_netKind == 2) lbl = L"ETH";
        else lbl = L"OFF";
    }
    lstrcpynW(g_netLabelTxt, lbl, 24);
}

static int StrContainsCaseInsensitive(const char* hay, const char* needle);

static DWORD WINAPI WarpRefreshThreadProc(LPVOID param) {
    (void)param;
    int kind = 0;
    wchar_t name[64];
    QueryNetAdapterStatus(&kind, name, 64);

    char out[512];
    int rc = RunWarpCliDirect(L"status", out, sizeof(out));
    int installed = (rc >= 0) ? 1 : 0;
    int wstate = 0;
    if (installed) {
        wstate = StrContainsCaseInsensitive(out, ": Connected") ? 2 : 1;
    }

    EnterCriticalSection(&g_netLock);
    g_netKind = kind;
    lstrcpynW(g_netName, name, 64);
    g_warpInstalled = installed;
    g_warpState = wstate;
    NetUpdateLabelLocked();
    LeaveCriticalSection(&g_netLock);

    InterlockedExchange(&g_netRefreshing, 0);
    if (g_hwndBar) PostMessageW(g_hwndBar, WM_APP_NET_UPDATED, 0, 0);
    return 0;
}

static void RefreshNetAndWarpAsync(void) {
    if (InterlockedCompareExchange(&g_netRefreshing, 1, 0) != 0) return;
    HANDLE ht = CreateThread(NULL, 64 * 1024, WarpRefreshThreadProc, NULL, STACK_SIZE_PARAM_IS_A_RESERVATION, NULL);
    if (ht) CloseHandle(ht);
    else InterlockedExchange(&g_netRefreshing, 0);
}

static DWORD WINAPI WarpToggleThreadProc(LPVOID param) {
    (void)param;
    char out[512];
    int rc = RunWarpCliDirect(L"status", out, sizeof(out));
    if (rc >= 0) {
        int isConn = StrContainsCaseInsensitive(out, ": Connected");
        RunWarpCliDirect(isConn ? L"disconnect" : L"connect", NULL, 0);
        Sleep(250);
        rc = RunWarpCliDirect(L"status", out, sizeof(out));
        int newState = (rc >= 0 && StrContainsCaseInsensitive(out, ": Connected")) ? 2 : 1;
        EnterCriticalSection(&g_netLock);
        g_warpInstalled = 1;
        g_warpState = newState;
        LeaveCriticalSection(&g_netLock);
    } else {
        EnterCriticalSection(&g_netLock);
        g_warpInstalled = 0;
        g_warpState = 0;
        LeaveCriticalSection(&g_netLock);
    }
    InterlockedExchange(&g_warpBusy, 0);
    EnterCriticalSection(&g_netLock);
    NetUpdateLabelLocked();
    LeaveCriticalSection(&g_netLock);
    if (g_hwndBar) PostMessageW(g_hwndBar, WM_APP_NET_UPDATED, 0, 0);
    return 0;
}

static void ToggleWarpAsync(void) {
    if (InterlockedCompareExchange(&g_warpBusy, 1, 0) != 0) return;
    EnterCriticalSection(&g_netLock);
    NetUpdateLabelLocked();
    LeaveCriticalSection(&g_netLock);
    InvalidateTopBar();
    if (g_quickVisible && g_hwndQuick) InvalidateRect(g_hwndQuick, NULL, FALSE);
    HANDLE ht = CreateThread(NULL, 64 * 1024, WarpToggleThreadProc, NULL, STACK_SIZE_PARAM_IS_A_RESERVATION, NULL);
    if (ht) CloseHandle(ht);
    else InterlockedExchange(&g_warpBusy, 0);
}

// ---------------- System Stats (Zero PerformanceCounter) ----------------
static int UpdateSystemStats(void) {
    int changed = 0;
    // Clock (reformat only when hh:mm:ss changes)
    static const wchar_t* DAYS[7] = { L"Sun", L"Mon", L"Tue", L"Wed", L"Thu", L"Fri", L"Sat" };
    SYSTEMTIME st;
    GetLocalTime(&st);
    if (st.wSecond != g_prevClockSec || st.wMinute != g_prevClockMin || st.wHour != g_prevClockHr) {
        g_prevClockSec = st.wSecond;
        g_prevClockMin = st.wMinute;
        g_prevClockHr = st.wHour;
        wsprintfW(g_clockText, L"%s %02d:%02d:%02d", DAYS[st.wDayOfWeek % 7], st.wHour, st.wMinute, st.wSecond);
        g_clockTxtW = 0; // invalidate cached width
        changed = 1;
    }

    // CPU % via GetSystemTimes
    FILETIME ftIdle, ftKernel, ftUser;
    if (GetSystemTimes(&ftIdle, &ftKernel, &ftUser)) {
        ULARGE_INTEGER idle, kernel, user;
        idle.LowPart = ftIdle.dwLowDateTime; idle.HighPart = ftIdle.dwHighDateTime;
        kernel.LowPart = ftKernel.dwLowDateTime; kernel.HighPart = ftKernel.dwHighDateTime;
        user.LowPart = ftUser.dwLowDateTime; user.HighPart = ftUser.dwHighDateTime;
        if (g_hasPrevCpu) {
            ULONGLONG dIdle = idle.QuadPart - g_prevIdle.QuadPart;
            ULONGLONG dKern = kernel.QuadPart - g_prevKernel.QuadPart;
            ULONGLONG dUser = user.QuadPart - g_prevUser.QuadPart;
            ULONGLONG dTotal = dKern + dUser;
            if (dTotal > 0) {
                double pct = (double)(dTotal - dIdle) * 100.0 / (double)dTotal;
                if (pct < 0) pct = 0;
                if (pct > 100) pct = 100;
                g_cpuPct = (int)(pct + 0.5);
            }
        }
        g_prevIdle = idle; g_prevKernel = kernel; g_prevUser = user;
        g_hasPrevCpu = 1;
        if (g_cpuPct != g_prevCpuPct) {
            g_prevCpuPct = g_cpuPct;
            wsprintfW(g_cpuTxt, L"CPU %d%%", g_cpuPct);
            g_cpuTxtW = 0;
            changed = 1;
        }
    }

    // RAM via GlobalMemoryStatusEx
    MEMORYSTATUSEX ms;
    ms.dwLength = sizeof(ms);
    if (GlobalMemoryStatusEx(&ms)) {
        g_memTotalG = (double)ms.ullTotalPhys / 1e9;
        g_memUsedG = (double)(ms.ullTotalPhys - ms.ullAvailPhys) / 1e9;
        int tenths = (int)(g_memUsedG * 10.0 + 0.5);
        if (tenths != g_prevMemTenths) {
            g_prevMemTenths = tenths;
            swprintf(g_memTxt, 48, L"%.1f/%.1fG", g_memUsedG, g_memTotalG);
            g_memTxtW = 0;
            changed = 1;
        }
    }

    // Battery via GetSystemPowerStatus
    SYSTEM_POWER_STATUS sps;
    if (GetSystemPowerStatus(&sps)) {
        if (sps.BatteryLifePercent <= 100) g_batPct = sps.BatteryLifePercent;
        int chg = (sps.ACLineStatus == 1) || ((sps.BatteryFlag & 8) != 0);
        if (chg != g_batCharging) { g_batCharging = chg; changed = 1; }
        if (g_batPct != g_prevBatPct) {
            g_prevBatPct = g_batPct;
            wsprintfW(g_batTxt, L"%d%%", g_batPct);
            g_batTxtW = 0;
            changed = 1;
        }
        int onBat = (sps.ACLineStatus == 0) ? 1 : 0;
        if (g_hwndBar && onBat != g_statsTimerOnBat) {
            g_statsTimerOnBat = onBat;
            if (onBat) SetIdleTimer(g_hwndBar, TIMER_STATS, 3000, 1000);
            else       SetIdleTimer(g_hwndBar, TIMER_STATS, 1000, 500);
        }
    }

    // Master Volume (Core Audio IAudioEndpointVolume — zero subprocess, zero extra thread)
    if (AudioRefreshState()) changed = 1;

    // Low-frequency coalesced SMTC refresh (4s on AC / 8s on battery)
    {
        DWORD now = GetTickCount();
        DWORD interval = g_statsTimerOnBat ? 8000 : 4000;
        if (now - g_mediaLastTick >= interval) {
            RefreshMediaAsync();
        }
    }
    return changed;
}

// ---------------- Lightweight TopBar Extensions ----------------
static COLORREF ParseHexColor(const char* s, COLORREF defVal) {
    while (*s == ' ' || *s == '\t') s++;
    if (*s == '#') s++;
    unsigned int r = 0, g = 0, b = 0;
    if (strlen(s) >= 6 && sscanf(s, "%02x%02x%02x", &r, &g, &b) == 3) {
        return RGB(r, g, b);
    }
    return defVal;
}

static void TrimAscii(char* s) {
    size_t len = strlen(s);
    while (len > 0 && (s[len - 1] == '\r' || s[len - 1] == '\n' || s[len - 1] == ' ' || s[len - 1] == '\t')) {
        s[--len] = '\0';
    }
    char* p = s;
    while (*p == ' ' || *p == '\t') p++;
    if (p != s) memmove(s, p, strlen(p) + 1);
}

static int StrContainsCaseInsensitive(const char* hay, const char* needle) {
    if (!needle || !needle[0]) return 1;
    size_t nlen = strlen(needle);
    for (const char* p = hay; *p; p++) {
        if (_strnicmp(p, needle, nlen) == 0) return 1;
    }
    return 0;
}

static int CmpBarExt(const void* a, const void* b) {
    return _stricmp(((const BarExt*)a)->name, ((const BarExt*)b)->name);
}

static void LoadBarExtFile(const wchar_t* path) {
    if (g_extCount >= MAX_EXT) return;
    HANDLE hf = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hf == INVALID_HANDLE_VALUE) return;
    DWORD sz = GetFileSize(hf, NULL);
    if (sz == INVALID_FILE_SIZE || sz > 65536) { CloseHandle(hf); return; }
    char stackBuf[4096];
    char* buf = (sz < sizeof(stackBuf)) ? stackBuf : (char*)malloc(sz + 1);
    if (!buf) { CloseHandle(hf); return; }
    DWORD rd = 0;
    ReadFile(hf, buf, sz, &rd, NULL);
    CloseHandle(hf);
    buf[rd] = '\0';

    BarExt ext;
    ZeroMemory(&ext, sizeof(ext));
    ext.intervalMs = 10000;
    ext.colorOn = COL_CYAN;
    ext.colorOff = COL_MUTED;

    char* line = buf;
    while (*line) {
        char* nl = strchr(line, '\n');
        if (nl) *nl = '\0';
        TrimAscii(line);
        if (line[0] && line[0] != '#' && line[0] != ';') {
            char* eq = strchr(line, '=');
            if (eq) {
                *eq = '\0';
                char* key = line;
                char* val = eq + 1;
                TrimAscii(key);
                TrimAscii(val);
                if (_stricmp(key, "name") == 0) lstrcpynA(ext.name, val, sizeof(ext.name));
                else if (_stricmp(key, "label") == 0) Utf8ToWide(val, -1, ext.label, 32);
                else if (_stricmp(key, "interval_sec") == 0) {
                    int sec = atoi(val);
                    if (sec < 2) sec = 2;
                    if (sec > 3600) sec = 3600;
                    ext.intervalMs = (DWORD)sec * 1000;
                }
                else if (_stricmp(key, "status_cmd") == 0) lstrcpynA(ext.statusCmd, val, sizeof(ext.statusCmd));
                else if (_stricmp(key, "click_cmd") == 0) lstrcpynA(ext.clickCmd, val, sizeof(ext.clickCmd));
                else if (_stricmp(key, "on_match") == 0) lstrcpynA(ext.onMatch, val, sizeof(ext.onMatch));
                else if (_stricmp(key, "show_output") == 0) ext.showOutput = atoi(val) ? 1 : 0;
                else if (_stricmp(key, "color_on") == 0) ext.colorOn = ParseHexColor(val, COL_CYAN);
                else if (_stricmp(key, "color_off") == 0) ext.colorOff = ParseHexColor(val, COL_MUTED);
            }
        }
        if (!nl) break;
        line = nl + 1;
    }
    if (buf != stackBuf) free(buf);

    if (ext.label[0] && ext.statusCmd[0]) {
        if (!ext.name[0]) WideCharToMultiByte(CP_UTF8, 0, ext.label, -1, ext.name, sizeof(ext.name), NULL, NULL);
        // Built-in native WARP strip replaces legacy cloudflare-warp.ext box
        if (_stricmp(ext.name, "cloudflare-warp") == 0) return;
        lstrcpynW(ext.display, ext.label, 32);
        g_exts[g_extCount++] = ext;
    }
}

static void LoadBarExtensions(void) {
    g_extCount = 0;
    wchar_t pat[MAX_PATH];
    wsprintfW(pat, L"%s\\extensions\\*", g_configDir);

    WIN32_FIND_DATAW fd;
    HANDLE hf = FindFirstFileW(pat, &fd);
    if (hf != INVALID_HANDLE_VALUE) {
        wchar_t dir[MAX_PATH];
        wsprintfW(dir, L"%s\\extensions", g_configDir);
        do {
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && g_extCount < MAX_EXT) {
                const wchar_t* dot = wcsrchr(fd.cFileName, L'.');
                if (dot && (_wcsicmp(dot, L".ext") == 0 || _wcsicmp(dot, L".ini") == 0)) {
                    wchar_t full[MAX_PATH];
                    wsprintfW(full, L"%s\\%s", dir, fd.cFileName);
                    LoadBarExtFile(full);
                }
            }
        } while (FindNextFileW(hf, &fd));
        FindClose(hf);
    }
    if (g_extCount > 1) qsort(g_exts, g_extCount, sizeof(BarExt), CmpBarExt);
}

static int RunCmdCaptureUtf8(const char* cmdUtf8, char* outBuf, int outCap, DWORD* exitCodeOut) {
    outBuf[0] = '\0';
    if (exitCodeOut) *exitCodeOut = 1;
    wchar_t cmdW[1024];
    Utf8ToWide(cmdUtf8, -1, cmdW, 1024);
    if (!cmdW[0]) return 0;

    SECURITY_ATTRIBUTES sa;
    sa.nLength = sizeof(sa);
    sa.lpSecurityDescriptor = NULL;
    sa.bInheritHandle = TRUE;

    HANDLE hRead = NULL, hWrite = NULL;
    if (!CreatePipe(&hRead, &hWrite, &sa, 0)) return 0;
    SetHandleInformation(hRead, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW | STARTF_USESTDHANDLES;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = hWrite;
    si.hStdError = hWrite;
    si.hStdInput = NULL;
    ZeroMemory(&pi, sizeof(pi));

    if (!CreateProcessW(NULL, cmdW, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
        CloseHandle(hRead);
        CloseHandle(hWrite);
        return 0;
    }
    CloseHandle(hWrite);

    int total = 0;
    DWORD avail = 0;
    DWORD waitStart = GetTickCount();
    while (total < outCap - 1) {
        if (PeekNamedPipe(hRead, NULL, 0, NULL, &avail, NULL) && avail > 0) {
            DWORD rd = 0;
            if (!ReadFile(hRead, outBuf + total, (DWORD)(outCap - 1 - total), &rd, NULL) || rd == 0) break;
            total += (int)rd;
        } else {
            if (WaitForSingleObject(pi.hProcess, 50) == WAIT_OBJECT_0) {
                // Drain remaining bytes
                while (total < outCap - 1 && PeekNamedPipe(hRead, NULL, 0, NULL, &avail, NULL) && avail > 0) {
                    DWORD rd = 0;
                    if (!ReadFile(hRead, outBuf + total, (DWORD)(outCap - 1 - total), &rd, NULL) || rd == 0) break;
                    total += (int)rd;
                }
                break;
            }
            if (GetTickCount() - waitStart > 3500) {
                TerminateProcess(pi.hProcess, 1);
                break;
            }
        }
    }
    outBuf[total] = '\0';
    DWORD ec = 1;
    GetExitCodeProcess(pi.hProcess, &ec);
    if (exitCodeOut) *exitCodeOut = ec;
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    CloseHandle(hRead);
    TrimAscii(outBuf);
    return 1;
}

static DWORD WINAPI ExtThreadProc(LPVOID param) {
    (void)param;
    while (InterlockedCompareExchange(&g_running, 0, 0)) {
        if (!g_toolExtensions) {
            if (g_evExtRefresh) WaitForSingleObject(g_evExtRefresh, 1000);
            else Sleep(1000);
            continue;
        }
        DWORD now = GetTickCount();
        int anyChanged = 0;
        for (int i = 0; i < g_extCount && InterlockedCompareExchange(&g_running, 0, 0); i++) {
            char statusCmd[512] = "", onMatch[64] = "";
            wchar_t label[32] = L"";
            int showOut = 0, prevOn = 0, prevHas = 0;
            wchar_t prevDisp[32] = L"";
            DWORD intervalMs = 10000, lastPoll = 0;

            EnterCriticalSection(&g_extLock);
            lstrcpynA(statusCmd, g_exts[i].statusCmd, sizeof(statusCmd));
            lstrcpynA(onMatch, g_exts[i].onMatch, sizeof(onMatch));
            lstrcpynW(label, g_exts[i].label, 32);
            showOut = g_exts[i].showOutput;
            prevOn = g_exts[i].isOn;
            prevHas = g_exts[i].hasResult;
            lstrcpynW(prevDisp, g_exts[i].display, 32);
            intervalMs = g_exts[i].intervalMs;
            lastPoll = g_exts[i].lastPoll;
            LeaveCriticalSection(&g_extLock);

            if (prevHas && (now - lastPoll < intervalMs)) continue;

            char out[1024];
            DWORD ec = 1;
            int ok = RunCmdCaptureUtf8(statusCmd, out, sizeof(out), &ec);
            int isOn = 0;
            wchar_t newDisp[32];
            lstrcpynW(newDisp, label, 32);
            if (ok) {
                if (onMatch[0]) isOn = StrContainsCaseInsensitive(out, onMatch);
                else isOn = (ec == 0);
                if (showOut && out[0]) {
                    char* nl = strchr(out, '\n');
                    if (nl) *nl = '\0';
                    TrimAscii(out);
                    Utf8ToWide(out, -1, newDisp, 32);
                }
            }

            EnterCriticalSection(&g_extLock);
            g_exts[i].lastPoll = GetTickCount();
            g_exts[i].hasResult = 1;
            g_exts[i].isOn = isOn;
            lstrcpynW(g_exts[i].display, newDisp, 32);
            LeaveCriticalSection(&g_extLock);

            if (!prevHas || isOn != prevOn || lstrcmpW(newDisp, prevDisp) != 0) {
                anyChanged = 1;
            }
        }
        if (anyChanged && g_hwndBar) {
            PostMessageW(g_hwndBar, WM_APP_WS_UPDATED, 0, 0);
        }
        // Sleep exactly until the next extension is due (instead of waking every 1000ms)
        DWORD waitMs = 60000;
        now = GetTickCount();
        EnterCriticalSection(&g_extLock);
        for (int i = 0; i < g_extCount; i++) {
            if (!g_exts[i].hasResult) { waitMs = 0; break; }
            DWORD elapsed = now - g_exts[i].lastPoll;
            DWORD rem = (elapsed >= g_exts[i].intervalMs) ? 0 : (g_exts[i].intervalMs - elapsed);
            if (rem < waitMs) waitMs = rem;
        }
        LeaveCriticalSection(&g_extLock);
        if (waitMs > 0) {
            if (g_evExtRefresh) WaitForSingleObject(g_evExtRefresh, waitMs);
            else Sleep(waitMs);
        }
    }
    return 0;
}

static DWORD WINAPI ExtClickThreadProc(LPVOID param) {
    int idx = (int)(INT_PTR)param;
    char clickCmd[512] = "";
    EnterCriticalSection(&g_extLock);
    if (idx >= 0 && idx < g_extCount) {
        lstrcpynA(clickCmd, g_exts[idx].clickCmd, sizeof(clickCmd));
    }
    LeaveCriticalSection(&g_extLock);

    if (clickCmd[0]) {
        wchar_t cmdW[1024];
        Utf8ToWide(clickCmd, -1, cmdW, 1024);
        STARTUPINFOW si;
        PROCESS_INFORMATION pi;
        ZeroMemory(&si, sizeof(si));
        si.cb = sizeof(si);
        si.dwFlags = STARTF_USESHOWWINDOW;
        si.wShowWindow = SW_HIDE;
        ZeroMemory(&pi, sizeof(pi));
        if (CreateProcessW(NULL, cmdW, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
            WaitForSingleObject(pi.hProcess, 8000);
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
        }
        EnterCriticalSection(&g_extLock);
        if (idx >= 0 && idx < g_extCount) g_exts[idx].lastPoll = 0; // force immediate re-poll
        LeaveCriticalSection(&g_extLock);
        if (g_evExtRefresh) SetEvent(g_evExtRefresh);
    }
    return 0;
}

static void ToggleDisplayPopup(HWND anchorBar);
static void HideDisplayPopup(void);
static void RefreshDisplayPopupIfVisible(void);

// ---------------- AppBar & TopBar ----------------
static void SetAppBarPos(HWND hwnd) {
    POINT ptZero = { 0, 0 };
    HMONITOR hPrim = MonitorFromPoint(ptZero, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO mi;
    ZeroMemory(&mi, sizeof(mi));
    mi.cbSize = sizeof(mi);
    RECT monRc = { 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN) };
    if (hPrim && GetMonitorInfoW(hPrim, &mi)) {
        monRc = mi.rcMonitor;
    }
    int primDpi = GetMonitorDpiValue(hPrim);
    g_barHeight = BarHeightForDpi(primDpi);

    APPBARDATA abd;
    ZeroMemory(&abd, sizeof(abd));
    abd.cbSize = sizeof(abd);
    abd.hWnd = hwnd;
    abd.uEdge = ABE_TOP;
    abd.rc.left = monRc.left;
    abd.rc.top = monRc.top;
    abd.rc.right = monRc.right;
    abd.rc.bottom = monRc.top + g_barHeight;
    SHAppBarMessage(ABM_QUERYPOS, &abd);
    abd.rc.bottom = abd.rc.top + g_barHeight;
    SHAppBarMessage(ABM_SETPOS, &abd);
    SetWindowPos(hwnd, g_barFullscreen ? HWND_BOTTOM : HWND_TOPMOST,
                 abd.rc.left, abd.rc.top, abd.rc.right - abd.rc.left, g_barHeight,
                 SWP_NOACTIVATE | SWP_SHOWWINDOW);
    WsSendText("command wm-redraw");
    TrimWorkingSet();
}

static void RegisterAppBar(HWND hwnd) {
    if (g_appBarReg) return;
    APPBARDATA abd;
    ZeroMemory(&abd, sizeof(abd));
    abd.cbSize = sizeof(abd);
    abd.hWnd = hwnd;
    abd.uCallbackMessage = WM_APP_BAR_CB;
    SHAppBarMessage(ABM_NEW, &abd);
    g_appBarReg = 1;
    SetAppBarPos(hwnd);
}

static void UnregisterAppBar(HWND hwnd) {
    if (!g_appBarReg) return;
    APPBARDATA abd;
    ZeroMemory(&abd, sizeof(abd));
    abd.cbSize = sizeof(abd);
    abd.hWnd = hwnd;
    SHAppBarMessage(ABM_REMOVE, &abd);
    g_appBarReg = 0;
}

static int MeasureTextW(HDC hdc, HFONT font, const wchar_t* text) {
    HFONT old = (HFONT)SelectObject(hdc, font);
    SIZE sz = {0, 0};
    GetTextExtentPoint32W(hdc, text, lstrlenW(text), &sz);
    SelectObject(hdc, old);
    return sz.cx;
}

static void DrawTextCell(HDC hdc, HFONT font, const wchar_t* text, RECT* rc, COLORREF color, UINT fmt) {
    HFONT old = (HFONT)SelectObject(hdc, font);
    SetTextColor(hdc, color);
    SetBkMode(hdc, TRANSPARENT);
    DrawTextW(hdc, text, -1, rc, fmt | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
    SelectObject(hdc, old);
}

static const char* BarHitTest(int x, int y) {
    POINT pt = { x, y };
    if (PtInRect(&g_rcMenu, pt)) return "menu";
    if (PtInRect(&g_rcTools, pt)) return "tools";
    if (PtInRect(&g_rcApps, pt)) return "apps";
    if (PtInRect(&g_rcOpenDisplay, pt)) return "od";
    if (PtInRect(&g_rcTopCpu, pt)) return "cpu";
    if (PtInRect(&g_rcTopMem, pt)) return "mem";
    if (PtInRect(&g_rcTopBat, pt)) return "bat";
    if (PtInRect(&g_rcTopClock, pt)) return "clock";
    if (PtInRect(&g_rcFocus, pt)) return "focus";
    if (PtInRect(&g_rcCtrl, pt)) return "ctrl";
    if (PtInRect(&g_rcTopMedia, pt)) return "media";
    if (PtInRect(&g_rcTopVol, pt)) return "vol";
    if (PtInRect(&g_rcTopNet, pt)) return "net";

    static char wsBuf[48];
    EnterCriticalSection(&g_stateLock);
    for (int i = 0; i < g_wsCount; i++) {
        if (PtInRect(&g_ws[i].hitRect, pt)) {
            char nm[32];
            WideCharToMultiByte(CP_UTF8, 0, g_ws[i].name, -1, nm, sizeof(nm), NULL, NULL);
            snprintf(wsBuf, sizeof(wsBuf), "ws:%s", nm);
            LeaveCriticalSection(&g_stateLock);
            return wsBuf;
        }
    }
    LeaveCriticalSection(&g_stateLock);

    EnterCriticalSection(&g_extLock);
    for (int i = 0; i < g_extCount; i++) {
        if (PtInRect(&g_exts[i].hitRect, pt)) {
            snprintf(wsBuf, sizeof(wsBuf), "ext:%d", i);
            LeaveCriticalSection(&g_extLock);
            return wsBuf;
        }
    }
    LeaveCriticalSection(&g_extLock);
    return "";
}

static void ParseHoverState(const char* id) {
    if (!id || !id[0]) { g_hoverKind = HOV_NONE; g_hoverIdx = -1; return; }
    if (strcmp(id, "menu") == 0)       { g_hoverKind = HOV_MENU; g_hoverIdx = -1; }
    else if (strcmp(id, "tools") == 0) { g_hoverKind = HOV_TOOLS; g_hoverIdx = -1; }
    else if (strcmp(id, "apps") == 0)  { g_hoverKind = HOV_APPS; g_hoverIdx = -1; }
    else if (strcmp(id, "cpu") == 0)   { g_hoverKind = HOV_CPU; g_hoverIdx = -1; }
    else if (strcmp(id, "mem") == 0)   { g_hoverKind = HOV_MEM; g_hoverIdx = -1; }
    else if (strcmp(id, "bat") == 0)   { g_hoverKind = HOV_BAT; g_hoverIdx = -1; }
    else if (strcmp(id, "focus") == 0) { g_hoverKind = HOV_FOCUS; g_hoverIdx = -1; }
    else if (strcmp(id, "ctrl") == 0)  { g_hoverKind = HOV_CTRL; g_hoverIdx = -1; }
    else if (strcmp(id, "media") == 0) { g_hoverKind = HOV_MEDIA; g_hoverIdx = -1; }
    else if (strcmp(id, "vol") == 0)   { g_hoverKind = HOV_VOL; g_hoverIdx = -1; }
    else if (strcmp(id, "net") == 0)   { g_hoverKind = HOV_NET; g_hoverIdx = -1; }
    else if (strncmp(id, "ext:", 4) == 0) { g_hoverKind = HOV_EXT; g_hoverIdx = atoi(id + 4); }
    else if (strncmp(id, "ws:", 3) == 0)  { g_hoverKind = HOV_WS; g_hoverIdx = -1; }
    else { g_hoverKind = HOV_NONE; g_hoverIdx = -1; }
}

static __inline void DrawTextCellFastSz(HDC hdc, const wchar_t* text, int len, int cx, int cy, const RECT* rc, COLORREF color, UINT align) {
    if (len <= 0) return;
    SetTextColor(hdc, color);
    int rw = rc->right - rc->left;
    int y = rc->top + ((rc->bottom - rc->top - cy) / 2);
    int x = rc->left;
    if (align == DT_CENTER) x = rc->left + ((rw - cx) / 2);
    else if (align == DT_RIGHT) x = rc->right - cx;
    ExtTextOutW(hdc, x, y, (cx > rw) ? ETO_CLIPPED : 0, (cx > rw) ? rc : NULL, text, (UINT)len, NULL);
}

static void PaintTopBar(HWND hwnd, HDC hdcOut) {
    RECT rc;
    GetClientRect(hwnd, &rc);
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) return;

    int resized = (!g_bbBar.hdc || !g_bbBar.bmp || g_bbBar.w != w || g_bbBar.h != h);
    HDC hdc = BackBufEnsure(&g_bbBar, hdcOut, w, h);
    if (!hdc) return;

    // Fast path: if nothing changed and size matches, just blit cached backbuffer!
    if (!g_barDirty && !resized) {
        BitBlt(hdcOut, 0, 0, w, h, hdc, 0, 0, SRCCOPY);
        return;
    }
    g_barDirty = 0;

    FillRect(hdc, &rc, g_brBg);
    SetBkMode(hdc, TRANSPARENT);

    int padX = Px(8);
    int hKind = g_hoverKind;
    int hIdx = g_hoverIdx;

    // Copy workspace state once
    WorkspaceInfo wsCopy[MAX_WS];
    int wsCount = 0;
    wchar_t titleCopy[128];
    int lockedCopy = 0;
    EnterCriticalSection(&g_stateLock);
    wsCount = g_wsCount;
    for (int i = 0; i < wsCount; i++) wsCopy[i] = g_ws[i];
    lstrcpynW(titleCopy, g_focusedTitle, 128);
    lockedCopy = g_focusLocked;
    LeaveCriticalSection(&g_stateLock);

    // Group icon-font draws together to minimize SelectObject churn
    HFONT oldFont = (HFONT)SelectObject(hdc, g_fontIcon);

    // Left: Menu icon (cached size)
    const wchar_t* menuTxt = L"\u2630";
    int menuW = g_szMenu.cx + Px(10);
    g_rcMenu.left = padX; g_rcMenu.top = 0; g_rcMenu.right = padX + menuW; g_rcMenu.bottom = h;
    DrawTextCellFastSz(hdc, menuTxt, 1, g_szMenu.cx, g_szMenu.cy, &g_rcMenu, (hKind == HOV_MENU) ? COL_CYAN : COL_ACCENT, DT_CENTER);
    int lx = g_rcMenu.right + Px(2);

    // Left: Quick Tools dropdown button (1-click access to Clipboard/Emoji/OCR/Pin/Focus/Battery/Calendar)
    const wchar_t* toolsTxt = L"\u229E";
    int toolsW = g_szTools.cx + Px(10);
    g_rcTools.left = lx; g_rcTools.top = 0; g_rcTools.right = lx + toolsW; g_rcTools.bottom = h;
    if (hKind == HOV_TOOLS) {
        RECT pill = { g_rcTools.left, Px(3), g_rcTools.right, h - Px(3) };
        FillRect(hdc, &pill, g_brCard);
    }
    DrawTextCellFastSz(hdc, toolsTxt, 1, g_szTools.cx, g_szTools.cy, &g_rcTools, (hKind == HOV_TOOLS) ? COL_CYAN : COL_TITLE, DT_CENTER);
    lx = g_rcTools.right + Px(4);

    // Right: Gear + Focus lock (still with g_fontIcon selected!)
    int rx = w - padX;
    int rGap = Px(10);
    const wchar_t* ctrlTxt = L"\u2699";
    int ctrlW = g_szCtrl.cx + Px(10);
    g_rcCtrl.right = rx; g_rcCtrl.left = rx - ctrlW; g_rcCtrl.top = 0; g_rcCtrl.bottom = h;
    DrawTextCellFastSz(hdc, ctrlTxt, 1, g_szCtrl.cx, g_szCtrl.cy, &g_rcCtrl, (hKind == HOV_CTRL) ? COL_CYAN : COL_ACCENT, DT_CENTER);
    rx = g_rcCtrl.left - Px(4);

    // OpenDisplay vector monitor icon (left-click opens dropdown menu)
    {
        int odW = Px(18);
        g_rcOpenDisplay.right = rx; g_rcOpenDisplay.left = rx - odW; g_rcOpenDisplay.top = 0; g_rcOpenDisplay.bottom = h;
        COLORREF odCol = g_odRunning ? RGB(158, 206, 106) : (strcmp(g_hoverId, "od") == 0 ? COL_CYAN : COL_MUTED);
        HPEN odPen = CreatePen(PS_SOLID, 1, odCol);
        HPEN oldP = (HPEN)SelectObject(hdc, odPen);
        HBRUSH oldBr = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
        int mw = Px(11), mh = Px(7);
        int mx = g_rcOpenDisplay.left + (odW - mw) / 2;
        int my = (h - (mh + Px(2))) / 2;
        Rectangle(hdc, mx, my, mx + mw, my + mh);
        int cx = mx + mw / 2;
        MoveToEx(hdc, cx, my + mh, NULL);
        LineTo(hdc, cx, my + mh + Px(2));
        MoveToEx(hdc, cx - Px(3), my + mh + Px(2), NULL);
        LineTo(hdc, cx + Px(3) + 1, my + mh + Px(2));
        SelectObject(hdc, oldBr);
        SelectObject(hdc, oldP);
        DeleteObject(odPen);
        rx = g_rcOpenDisplay.left - Px(4);
    }

    const wchar_t* lockTxt = lockedCopy ? L"\U0001F512" : L"\U0001F513";
    int lockLen = lstrlenW(lockTxt);
    SIZE lockSz = lockedCopy ? g_szLock : g_szUnlock;
    int lockW = lockSz.cx + Px(10);
    g_rcFocus.right = rx; g_rcFocus.left = rx - lockW; g_rcFocus.top = 0; g_rcFocus.bottom = h;
    DrawTextCellFastSz(hdc, lockTxt, lockLen, lockSz.cx, lockSz.cy, &g_rcFocus,
                       lockedCopy ? COL_ACCENT : ((hKind == HOV_FOCUS) ? COL_FG : COL_CYAN), DT_CENTER);
    rx = g_rcFocus.left - rGap;

    // Switch ONCE to g_fontBar for all remaining text elements
    SelectObject(hdc, g_fontBar);
    int barCy = g_fontBarCy;

    // Left: Workspaces (cached widths)
    wchar_t wHovWs[32] = L"";
    if (hKind == HOV_WS && g_hoverId[0] == 'w') Utf8ToWide(g_hoverId + 3, -1, wHovWs, 32);
    for (int i = 0; i < wsCount; i++) {
        const wchar_t* label = wsCopy[i].isScratch ? L"\u25C6" : wsCopy[i].name;
        int lLen = lstrlenW(label);
        if (g_wsTxtW[i] == 0 || lstrcmpW(g_wsLastName[i], label) != 0) {
            SIZE sz;
            GetTextExtentPoint32W(hdc, label, lLen, &sz);
            g_wsTxtW[i] = sz.cx;
            lstrcpynW(g_wsLastName[i], label, 32);
        }
        int cx = g_wsTxtW[i];
        int tw = cx + Px(12);
        RECT wr = { lx, 0, lx + tw, h };
        wsCopy[i].hitRect = wr;

        if (wsCopy[i].isScratch) {
            RECT pill = { wr.left + Px(2), Px(4), wr.right - Px(2), h - Px(4) };
            HBRUSH scratchBr = CreateSolidBrush(RGB(15, 20, 38));
            FillRect(hdc, &pill, scratchBr);
            DeleteObject(scratchBr);
            HPEN oldP = (HPEN)SelectObject(hdc, wsCopy[i].hasFocus ? g_penAccent : g_penBorder);
            HBRUSH oldBr = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
            Rectangle(hdc, pill.left, pill.top, pill.right, pill.bottom);
            SelectObject(hdc, oldBr);
            SelectObject(hdc, oldP);
            DrawTextCellFastSz(hdc, label, lLen, cx, barCy, &wr, wsCopy[i].hasFocus ? COL_CYAN : COL_FG, DT_CENTER);
        } else {
            int isWsHov = (hKind == HOV_WS && wHovWs[0] && lstrcmpW(wsCopy[i].name, wHovWs) == 0);
            COLORREF wsCol = GetWorkspaceColor(wsCopy[i].name);
            COLORREF c = wsCopy[i].hasFocus ? wsCol :
                         wsCopy[i].isDisplayed ? DimColor(wsCol, 0.85) :
                         (isWsHov ? wsCol : DimColor(wsCol, 0.50));
            DrawTextCellFastSz(hdc, label, lLen, cx, barCy, &wr, c, DT_CENTER);
            if (wsCopy[i].hasFocus) {
                HPEN wsPen = CreatePen(PS_SOLID, 1, wsCol);
                HPEN oldP = (HPEN)SelectObject(hdc, wsPen);
                MoveToEx(hdc, wr.left + Px(3), h - Px(1), NULL);
                LineTo(hdc, wr.right - Px(3), h - Px(1));
                SelectObject(hdc, oldP);
                DeleteObject(wsPen);
            }
        }
        lx = wr.right + Px(2);
    }
    if (wsCount > 0) {
        EnterCriticalSection(&g_stateLock);
        for (int i = 0; i < wsCount && i < g_wsCount; i++) {
            g_ws[i].hitRect = wsCopy[i].hitRect;
        }
        LeaveCriticalSection(&g_stateLock);
    }

    // Center: Apps button (cached size)
    int appsW = g_szApps.cx + Px(24);
    g_rcApps.left = (w - appsW) / 2; g_rcApps.top = 0; g_rcApps.right = g_rcApps.left + appsW; g_rcApps.bottom = h;
    if (hKind == HOV_APPS || (g_expVisible && g_expMode == 1)) {
        RECT pill = { g_rcApps.left, Px(3), g_rcApps.right, h - Px(3) };
        FillRect(hdc, &pill, g_brCard);
    }
    DrawTextCellFastSz(hdc, L"Apps", 4, g_szApps.cx, barCy, &g_rcApps,
                       (g_expVisible && g_expMode == 1) ? COL_CYAN :
                       ((hKind == HOV_APPS) ? COL_ACCENT : COL_TITLE), DT_CENTER);

    // Left: Active window title (clamped to never overlap center Apps)
    if (titleCopy[0]) {
        int maxW = g_rcApps.left - lx - Px(18);
        if (maxW > Px(48)) {
            RECT tr = { lx + Px(10), 0, lx + Px(10) + maxW, h };
            SetTextColor(hdc, COL_TITLE);
            DrawTextW(hdc, titleCopy, -1, &tr, DT_LEFT | DT_END_ELLIPSIS | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
        }
    }

    // Battery (preformatted + cached width)
    int batLen = lstrlenW(g_batTxt);
    if (g_batTxtW == 0) {
        SIZE sz; GetTextExtentPoint32W(hdc, g_batTxt, batLen, &sz);
        g_batTxtW = sz.cx;
    }
    int batW = g_batTxtW + Px(6);
    RECT batR = { rx - batW, 0, rx, h };
    g_rcTopBat = batR;
    {
        int hov = (hKind == HOV_BAT);
        int act = (g_ctrlVisible && g_ctrlTab == 0);
        if (hov || act) {
            RECT pill = { batR.left, Px(3), batR.right, h - Px(3) };
            FillRect(hdc, &pill, g_brCard);
        }
        COLORREF batCol = (g_batPct <= 15 && !g_batCharging) ? COL_CRIT : (act ? COL_CYAN : (hov ? COL_ACCENT : COL_FG));
        DrawTextCellFastSz(hdc, g_batTxt, batLen, g_batTxtW, barCy, &batR, batCol, DT_CENTER);
    }
    rx = batR.left - rGap;

    // RAM (preformatted + cached width)
    int memLen = lstrlenW(g_memTxt);
    if (g_memTxtW == 0) {
        SIZE sz; GetTextExtentPoint32W(hdc, g_memTxt, memLen, &sz);
        g_memTxtW = sz.cx;
    }
    int memW = g_memTxtW + Px(6);
    RECT memR = { rx - memW, 0, rx, h };
    g_rcTopMem = memR;
    {
        int hov = (hKind == HOV_MEM);
        int act = (g_pmVisible && g_pmMode == 1);
        if (hov || act) {
            RECT pill = { memR.left, Px(3), memR.right, h - Px(3) };
            FillRect(hdc, &pill, g_brCard);
        }
        DrawTextCellFastSz(hdc, g_memTxt, memLen, g_memTxtW, barCy, &memR, act ? COL_CYAN : (hov ? COL_ACCENT : COL_FG), DT_CENTER);
    }
    rx = memR.left - rGap;

    // CPU (preformatted + cached width)
    int cpuLen = lstrlenW(g_cpuTxt);
    if (g_cpuTxtW == 0) {
        SIZE sz; GetTextExtentPoint32W(hdc, g_cpuTxt, cpuLen, &sz);
        g_cpuTxtW = sz.cx;
    }
    int cpuW = g_cpuTxtW + Px(6);
    RECT cpuR = { rx - cpuW, 0, rx, h };
    g_rcTopCpu = cpuR;
    {
        int hov = (hKind == HOV_CPU);
        int act = (g_pmVisible && g_pmMode == 0);
        if (hov || act) {
            RECT pill = { cpuR.left, Px(3), cpuR.right, h - Px(3) };
            FillRect(hdc, &pill, g_brCard);
        }
        DrawTextCellFastSz(hdc, g_cpuTxt, cpuLen, g_cpuTxtW, barCy, &cpuR, act ? COL_CYAN : (hov ? COL_ACCENT : COL_FG), DT_CENTER);
    }
    rx = cpuR.left - rGap;

    // Clock (cached width, never overlap center Apps)
    int clkLen = lstrlenW(g_clockText);
    if (g_clockTxtW == 0 && clkLen > 0) {
        SIZE sz; GetTextExtentPoint32W(hdc, g_clockText, clkLen, &sz);
        g_clockTxtW = sz.cx;
    }
    int clkW = g_clockTxtW + Px(10);
    if (rx - clkW > g_rcApps.right + Px(12)) {
        RECT clkR = { rx - clkW, 0, rx, h };
        g_rcTopClock = clkR;
        if (strcmp(g_hoverId, "clock") == 0) {
            RECT pill = { clkR.left, Px(3), clkR.right, h - Px(3) };
            FillRect(hdc, &pill, g_brCard);
        }
        DrawTextCellFastSz(hdc, g_clockText, clkLen, g_clockTxtW, barCy, &clkR,
                           strcmp(g_hoverId, "clock") == 0 ? COL_FG : COL_CYAN, DT_CENTER);
        rx = clkR.left - rGap;
    } else {
        SetRectEmpty(&g_rcTopClock);
    }

    // Unified Right-Side TopBar Strip: [ |<  >/||  >|  |  VOL %  |  o WARP ]
    {
        wchar_t netLbl[24];
        int warpInst = 0, warpState = 0, netKind = 0;
        int warpBusy = InterlockedCompareExchange(&g_warpBusy, 0, 0) ? 1 : 0;
        EnterCriticalSection(&g_netLock);
        lstrcpynW(netLbl, g_netLabelTxt, 24);
        warpInst = g_warpInstalled;
        warpState = g_warpState;
        netKind = g_netKind;
        LeaveCriticalSection(&g_netLock);

        int volLen = lstrlenW(g_volTxt);
        if (g_volTxtW == 0 && volLen > 0) {
            SIZE sz; GetTextExtentPoint32W(hdc, g_volTxt, volLen, &sz);
            g_volTxtW = sz.cx;
        }
        int netLen = lstrlenW(netLbl);
        if (g_netTxtW == 0 || lstrcmpW(g_netLastLabel, netLbl) != 0) {
            SIZE sz; GetTextExtentPoint32W(hdc, netLbl, netLen, &sz);
            g_netTxtW = sz.cx;
            lstrcpynW(g_netLastLabel, netLbl, 24);
        }

        int volPillW = g_volTxtW + Px(14);
        int dotSz = Px(6);
        int netSegW = Px(7) + dotSz + Px(4) + g_netTxtW + Px(7);
        int pillGap = Px(6);
        int netPillW = netSegW + Px(2);
        int stripW = volPillW + pillGap + netPillW;

        if (rx - stripW > g_rcApps.right + Px(12)) {
            int sTop = Px(3);
            int sBot = h - Px(3);
            RECT netPill = { rx - netPillW, sTop, rx, sBot };
            RECT volPill = { netPill.left - pillGap - volPillW, sTop, netPill.left - pillGap, sBot };

            HBRUSH dcBr = (HBRUSH)GetStockObject(DC_BRUSH);
            HPEN nullPen = (HPEN)GetStockObject(NULL_PEN);

            // Pill 1: Master Volume (independent pill — wheel ±4%, left-click mute, right-click audio flyout)
            RECT rVol = { volPill.left, 0, volPill.right, h };
            g_rcTopVol = rVol;
            FillRect(hdc, &volPill, (hKind == HOV_VOL) ? g_brHover : g_brCard);
            {
                HPEN oldP = (HPEN)SelectObject(hdc, (g_quickVisible || hKind == HOV_VOL) ? g_penAccent : g_penBorder);
                HBRUSH oldBr = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
                Rectangle(hdc, volPill.left, volPill.top, volPill.right, volPill.bottom);
                SelectObject(hdc, oldBr);
                SelectObject(hdc, oldP);
            }
            COLORREF volCol = g_volMuted ? COL_CRIT : ((hKind == HOV_VOL) ? COL_CYAN : COL_FG);
            DrawTextCellFastSz(hdc, g_volTxt, volLen, g_volTxtW, barCy, &rVol, volCol, DT_CENTER);

            // Pill 2: Network + Cloudflare WARP (independent pill right of Volume)
            RECT rNet = { netPill.left, 0, netPill.right, h };
            g_rcTopNet = rNet;
            FillRect(hdc, &netPill, (hKind == HOV_NET) ? g_brHover : g_brCard);
            {
                HPEN oldP = (HPEN)SelectObject(hdc, (hKind == HOV_NET) ? g_penAccent : g_penBorder);
                HBRUSH oldBr = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
                Rectangle(hdc, netPill.left, netPill.top, netPill.right, netPill.bottom);
                SelectObject(hdc, oldBr);
                SelectObject(hdc, oldP);
            }

            COLORREF dotCol = COL_MUTED;
            COLORREF lblCol = (hKind == HOV_NET) ? COL_FG : COL_MUTED2;
            if (warpBusy) {
                dotCol = COL_ACCENT;
                lblCol = COL_ACCENT;
            } else if (warpInst && warpState == 2) {
                dotCol = COL_CYAN;
                lblCol = COL_CYAN;
            } else if (!warpInst && netKind > 0) {
                dotCol = COL_ACCENT;
                lblCol = (hKind == HOV_NET || g_quickVisible) ? COL_CYAN : COL_FG;
            } else if (netKind == 0) {
                dotCol = COL_CRIT;
            }

            int dx = rNet.left + Px(6);
            int dy = (h - dotSz) / 2;
            HBRUSH oldBrM = (HBRUSH)SelectObject(hdc, dcBr);
            HPEN oldPM = (HPEN)SelectObject(hdc, nullPen);
            SetDCBrushColor(hdc, dotCol);
            Ellipse(hdc, dx, dy, dx + dotSz, dy + dotSz);
            SelectObject(hdc, oldPM);
            SelectObject(hdc, oldBrM);

            RECT netTr = { dx + dotSz + Px(4), 0, rNet.right - Px(4), h };
            DrawTextCellFastSz(hdc, netLbl, netLen, g_netTxtW, barCy, &netTr, lblCol, DT_LEFT);

            rx = volPill.left - pillGap;

            // Pill 3: Omarchy-style Media pill (♪ Track Title or subtle ♪ icon when idle)
            int mHas = 0, mPlaying = 0;
            wchar_t mTxt[96];
            EnterCriticalSection(&g_mediaLock);
            mHas = g_mediaHasSession;
            mPlaying = g_mediaPlaying;
            lstrcpynW(mTxt, g_mediaPillTxt, 96);
            LeaveCriticalSection(&g_mediaLock);

            int mLen = lstrlenW(mTxt);
            int noteW = Px(10);
            int maxTxtAvail = rx - (g_rcApps.right + Px(16)) - Px(28);
            int mediaPillW = Px(24);
            int showText = 0;
            int drawTxtW = 0;

            if (mHas && mLen > 0 && maxTxtAvail > Px(40)) {
                if (g_mediaPillW == 0 || lstrcmpW(g_mediaLastPillTxt, mTxt) != 0) {
                    SIZE sz;
                    GetTextExtentPoint32W(hdc, mTxt, mLen, &sz);
                    g_mediaPillW = sz.cx;
                    lstrcpynW(g_mediaLastPillTxt, mTxt, 96);
                }
                int maxCap = Px(168);
                if (maxCap > maxTxtAvail) maxCap = maxTxtAvail;
                drawTxtW = (g_mediaPillW > maxCap) ? maxCap : g_mediaPillW;
                mediaPillW = Px(7) + noteW + Px(4) + drawTxtW + Px(8);
                showText = 1;
            }

            if (rx - mediaPillW > g_rcApps.right + Px(12)) {
                RECT mediaPill = { rx - mediaPillW, sTop, rx, sBot };
                RECT rMedia = { mediaPill.left, 0, mediaPill.right, h };
                g_rcTopMedia = rMedia;
                FillRect(hdc, &mediaPill, (hKind == HOV_MEDIA) ? g_brHover : g_brCard);
                {
                    HPEN oldP = (HPEN)SelectObject(hdc, (g_mediaVisible || hKind == HOV_MEDIA) ? g_penAccent : g_penBorder);
                    HBRUSH oldBr = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
                    Rectangle(hdc, mediaPill.left, mediaPill.top, mediaPill.right, mediaPill.bottom);
                    SelectObject(hdc, oldBr);
                    SelectObject(hdc, oldP);
                }

                // Crisp music note glyph (♪)
                HFONT oldFm = (HFONT)SelectObject(hdc, g_fontIcon);
                COLORREF noteCol = mPlaying ? COL_CYAN : ((hKind == HOV_MEDIA || g_mediaVisible) ? COL_ACCENT : COL_MUTED2);
                SetTextColor(hdc, noteCol);
                RECT noteRc = showText
                    ? (RECT){ mediaPill.left + Px(6), 0, mediaPill.left + Px(6) + noteW + Px(2), h }
                    : (RECT){ mediaPill.left, 0, mediaPill.right, h };
                DrawTextW(hdc, L"\u266A", 1, &noteRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
                SelectObject(hdc, oldFm);

                if (showText) {
                    RECT txtRc = { mediaPill.left + Px(7) + noteW + Px(4), 0, mediaPill.right - Px(7), h };
                    COLORREF txtCol = mPlaying ? ((hKind == HOV_MEDIA) ? COL_CYAN : COL_FG) : COL_MUTED2;
                    SetTextColor(hdc, txtCol);
                    DrawTextW(hdc, mTxt, mLen, &txtRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
                }
                rx = mediaPill.left - rGap;
            } else {
                ZeroMemory(&g_rcTopMedia, sizeof(RECT));
            }
        } else {
            ZeroMemory(&g_rcTopMedia, sizeof(RECT));
            ZeroMemory(&g_rcTopVol, sizeof(RECT));
            ZeroMemory(&g_rcTopNet, sizeof(RECT));
        }
    }

    // Extension pills (cached text width + stock DC_BRUSH!)
    if (g_extCount > 0 && g_toolExtensions) {
        BarExt extCopy[MAX_EXT];
        int extCnt = 0;
        EnterCriticalSection(&g_extLock);
        extCnt = g_extCount;
        for (int i = 0; i < extCnt; i++) extCopy[i] = g_exts[i];
        LeaveCriticalSection(&g_extLock);

        HBRUSH dcBr = (HBRUSH)GetStockObject(DC_BRUSH);
        HPEN nullPen = (HPEN)GetStockObject(NULL_PEN);

        for (int i = extCnt - 1; i >= 0; i--) {
            int hovered = (hKind == HOV_EXT && hIdx == i);
            int dotSz = Px(5);
            int dLen = lstrlenW(extCopy[i].display);
            if (g_extTxtW[i] == 0 || lstrcmpW(g_extLastDisp[i], extCopy[i].display) != 0) {
                SIZE sz; GetTextExtentPoint32W(hdc, extCopy[i].display, dLen, &sz);
                g_extTxtW[i] = sz.cx;
                lstrcpynW(g_extLastDisp[i], extCopy[i].display, 32);
            }
            int pillW = Px(6) + dotSz + Px(4) + g_extTxtW[i] + Px(6);
            if (rx - pillW <= g_rcApps.right + Px(10)) {
                ZeroMemory(&extCopy[i].hitRect, sizeof(RECT));
                continue;
            }
            RECT er = { rx - pillW, Px(4), rx, h - Px(4) };
            RECT hrExt = { er.left, 0, er.right, h };
            extCopy[i].hitRect = hrExt;

            if (hovered || extCopy[i].isOn) {
                FillRect(hdc, &er, hovered ? g_brHover : g_brCard);
                HPEN oldP = (HPEN)SelectObject(hdc, hovered ? g_penAccent : g_penBorder);
                HBRUSH oldBr = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
                Rectangle(hdc, er.left, er.top, er.right, er.bottom);
                SelectObject(hdc, oldBr);
                SelectObject(hdc, oldP);
            }

            COLORREF dotCol = extCopy[i].isOn ? extCopy[i].colorOn : extCopy[i].colorOff;
            HBRUSH oldBr = (HBRUSH)SelectObject(hdc, dcBr);
            HPEN oldP = (HPEN)SelectObject(hdc, nullPen);
            SetDCBrushColor(hdc, dotCol);
            int dx = er.left + Px(6);
            int dy = (h - dotSz) / 2;
            Ellipse(hdc, dx, dy, dx + dotSz, dy + dotSz);
            SelectObject(hdc, oldP);
            SelectObject(hdc, oldBr);

            RECT tr = { dx + dotSz + Px(4), 0, er.right - Px(4), h };
            DrawTextCellFastSz(hdc, extCopy[i].display, dLen, g_extTxtW[i], barCy, &tr,
                               extCopy[i].isOn ? extCopy[i].colorOn : (hovered ? COL_FG : COL_MUTED2), DT_LEFT);

            rx = er.left - Px(8);
        }

        EnterCriticalSection(&g_extLock);
        for (int i = 0; i < extCnt && i < g_extCount; i++) g_exts[i].hitRect = extCopy[i].hitRect;
        LeaveCriticalSection(&g_extLock);
    }

    SelectObject(hdc, oldFont);

    // Subtle bottom hairline separator
    {
        HPEN oldP = (HPEN)SelectObject(hdc, g_penBorder);
        MoveToEx(hdc, 0, h - 1, NULL);
        LineTo(hdc, w, h - 1);
        SelectObject(hdc, oldP);
    }

    BitBlt(hdcOut, 0, 0, w, h, hdc, 0, 0, SRCCOPY);
}

static void ToggleQuickFlyout(void);
static void HideQuickFlyout(void);
static void ToggleMediaPopup(void);
static void HideMediaPopup(void);
static void ToggleBatteryFlyout(void);
static void HideBatteryFlyout(void);
static void ToggleClipboardPicker(void);
static void HideClipboardPicker(void);
static void ClipboardCaptureCurrent(void);
static void ToggleEmojiPicker(void);
static void HideEmojiPicker(void);
static void PinClipboardImage(void);
static void OcrClipboardImage(void);
static void ShowNativeToast(const wchar_t* title, const wchar_t* msg, COLORREF tone, int durationMs);
static void ToggleCalendarPopup(void);
static void HideCalendarPopup(void);
static int IsProcessElevated(void);
static void RestartAsAdmin(void);
static void ForceForegroundWindow(HWND hwnd);
static void FillRoundBox(HDC hdc, const RECT* rc, int radius, COLORREF fillCol, COLORREF borderCol, int borderPx);

typedef struct {
    int id;               // 0 = separator
    const wchar_t* label;
    const wchar_t* hint;
    COLORREF iconCol;
} ToolsMenuItem;

static const ToolsMenuItem g_toolsMenuItems[] = {
    { 3001, L"Clipboard History",    L"Alt+Shift+V",    RGB(0x7a, 0xa2, 0xf7) },
    { 3002, L"Emoji & Glyphs",       L"Alt+Ctrl+.",     RGB(0xe0, 0xaf, 0x68) },
    { 3003, L"OCR Clipboard Image",  L"Alt+Shift+O",    RGB(0x7d, 0xcf, 0xff) },
    { 3004, L"Pin Clipboard Image",  L"Alt+Ctrl+I",     RGB(0xbb, 0x9a, 0xf7) },
    { 0,    NULL,                    NULL,              0 },
    { 3005, L"Focus Lock",           L"Alt+Ctrl+9",     RGB(0xf7, 0x76, 0x8e) },
    { 3006, L"Battery & Fan Health", L"Alt+Ctrl+B",     RGB(0x9e, 0xce, 0x6a) },
    { 3007, L"Calendar",             L"Clock",          RGB(0x7d, 0xcf, 0xff) },
    { 0,    NULL,                    NULL,              0 },
    { 3008, L"All Apps (Expose)",    L"Win+Space",      RGB(0x7a, 0xa2, 0xf7) },
    { 3009, L"Terminal Switcher",    L"Win+Alt+Enter",  RGB(0x9e, 0xce, 0x6a) },
    { 3010, L"T480s Control",        L"Win+Shift+O",    RGB(0xc0, 0xca, 0xf5) },
    { 3011, L"Unstick Shift / Mods", L"Fix stuck keys", RGB(0xf7, 0x76, 0x8e) },
};
#define TOOLS_MENU_COUNT ((int)(sizeof(g_toolsMenuItems) / sizeof(g_toolsMenuItems[0])))

static HWND g_hwndToolsMenu = NULL;
static int g_tmHover = -1;
static int g_tmResult = 0;
static DWORD g_tmOpenTick = 0;

static void ExecuteToolsMenuCmd(int cmd) {
    switch (cmd) {
        case 3001: ToggleClipboardPicker(); break;
        case 3002: ToggleEmojiPicker(); break;
        case 3003: OcrClipboardImage(); break;
        case 3004: PinClipboardImage(); break;
        case 3005: {
            int locked = 0;
            EnterCriticalSection(&g_stateLock);
            locked = g_focusLocked;
            LeaveCriticalSection(&g_stateLock);
            wchar_t exe[MAX_PATH];
            wsprintfW(exe, L"%s\\focus-lock.exe", g_configDir);
            LaunchHidden(exe, locked ? L"stop" : L"prompt");
            break;
        }
        case 3006: ToggleBatteryFlyout(); break;
        case 3007: ToggleCalendarPopup(); break;
        case 3008: ToggleExpose(); break;
        case 3009: ToggleTermSwitcher(); break;
        case 3010: ToggleControl(); break;
        case 3011: UnstickModifierKeys(1); break;
    }
}

static void DrawToolsMenuIcon(HDC hdc, int id, int cx, int cy, COLORREF col) {
    int r = Px(5);
    HPEN op = (HPEN)SelectObject(hdc, GetStockObject(DC_PEN));
    SetDCPenColor(hdc, col);
    HBRUSH obr = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
    switch (id) {
        case 3001: // Clipboard
            Rectangle(hdc, cx - r + 1, cy - r + 2, cx + r - 1, cy + r);
            MoveToEx(hdc, cx - 2, cy - r + 1, NULL); LineTo(hdc, cx + 2, cy - r + 1);
            MoveToEx(hdc, cx - 2, cy + 0, NULL); LineTo(hdc, cx + 2, cy + 0);
            break;
        case 3002: // Emoji / Smile
            Ellipse(hdc, cx - r, cy - r, cx + r, cy + r);
            SetPixelV(hdc, cx - 2, cy - 1, col);
            SetPixelV(hdc, cx + 2, cy - 1, col);
            Arc(hdc, cx - 3, cy - 2, cx + 3, cy + 3, cx - 3, cy + 1, cx + 3, cy + 1);
            break;
        case 3003: // OCR scan brackets
            MoveToEx(hdc, cx - r, cy - 2, NULL); LineTo(hdc, cx - r, cy - r); LineTo(hdc, cx - 2, cy - r);
            MoveToEx(hdc, cx + 2, cy - r, NULL); LineTo(hdc, cx + r, cy - r); LineTo(hdc, cx + r, cy - 2);
            MoveToEx(hdc, cx - r, cy + 2, NULL); LineTo(hdc, cx - r, cy + r); LineTo(hdc, cx - 2, cy + r);
            MoveToEx(hdc, cx + 2, cy + r, NULL); LineTo(hdc, cx + r, cy + r); LineTo(hdc, cx + r, cy + 2);
            MoveToEx(hdc, cx - 3, cy, NULL); LineTo(hdc, cx + 3, cy);
            break;
        case 3004: // Pin
            Ellipse(hdc, cx - 3, cy - r, cx + 3, cy + 1);
            MoveToEx(hdc, cx, cy + 1, NULL); LineTo(hdc, cx, cy + r + 1);
            break;
        case 3005: // Lock
            Rectangle(hdc, cx - 4, cy - 1, cx + 4, cy + r);
            Arc(hdc, cx - 3, cy - r, cx + 3, cy + 1, cx + 3, cy - 1, cx - 3, cy - 1);
            break;
        case 3006: // Battery
            Rectangle(hdc, cx - r, cy - 3, cx + r - 1, cy + 4);
            MoveToEx(hdc, cx + r, cy - 1, NULL); LineTo(hdc, cx + r, cy + 2);
            MoveToEx(hdc, cx - r + 2, cy, NULL); LineTo(hdc, cx + 1, cy);
            break;
        case 3007: // Calendar
            Rectangle(hdc, cx - r, cy - r + 1, cx + r, cy + r);
            MoveToEx(hdc, cx - r, cy - 1, NULL); LineTo(hdc, cx + r, cy - 1);
            MoveToEx(hdc, cx - 2, cy - r, NULL); LineTo(hdc, cx - 2, cy - r + 2);
            MoveToEx(hdc, cx + 2, cy - r, NULL); LineTo(hdc, cx + 2, cy - r + 2);
            break;
        case 3008: // Grid / Expose
            Rectangle(hdc, cx - r, cy - r, cx - 1, cy - 1);
            Rectangle(hdc, cx + 1, cy - r, cx + r, cy - 1);
            Rectangle(hdc, cx - r, cy + 1, cx - 1, cy + r);
            Rectangle(hdc, cx + 1, cy + 1, cx + r, cy + r);
            break;
        case 3009: // Terminal >_
            MoveToEx(hdc, cx - r, cy - 3, NULL); LineTo(hdc, cx - 1, cy); LineTo(hdc, cx - r, cy + 3);
            MoveToEx(hdc, cx + 1, cy + 3, NULL); LineTo(hdc, cx + r, cy + 3);
            break;
        case 3011: // Unstick Shift (up-arrow keycap)
            MoveToEx(hdc, cx, cy - r, NULL);
            LineTo(hdc, cx - r + 1, cy);
            LineTo(hdc, cx - 2, cy);
            LineTo(hdc, cx - 2, cy + r - 1);
            LineTo(hdc, cx + 2, cy + r - 1);
            LineTo(hdc, cx + 2, cy);
            LineTo(hdc, cx + r - 1, cy);
            LineTo(hdc, cx, cy - r);
            break;
        default: // Sliders / Control
            MoveToEx(hdc, cx - r, cy - 2, NULL); LineTo(hdc, cx + r, cy - 2);
            MoveToEx(hdc, cx - r, cy + 2, NULL); LineTo(hdc, cx + r, cy + 2);
            Ellipse(hdc, cx - 3, cy - 4, cx + 1, cy);
            Ellipse(hdc, cx - 1, cy, cx + 3, cy + 4);
            break;
    }
    SelectObject(hdc, obr);
    SelectObject(hdc, op);
}

static int ToolsMenuRowY(int idx) {
    int y = Px(6);
    for (int i = 0; i < idx; i++) {
        y += g_toolsMenuItems[i].id == 0 ? Px(9) : Px(28);
    }
    return y;
}

static int ToolsMenuHitTest(int my) {
    int y = Px(6);
    for (int i = 0; i < TOOLS_MENU_COUNT; i++) {
        int rh = g_toolsMenuItems[i].id == 0 ? Px(9) : Px(28);
        if (g_toolsMenuItems[i].id != 0 && my >= y && my < y + rh) return i;
        y += rh;
    }
    return -1;
}

static void ToolsMenuRowRect(int idx, int w, RECT* out) {
    int y = ToolsMenuRowY(idx);
    int rh = g_toolsMenuItems[idx].id == 0 ? Px(9) : Px(28);
    out->left = 1;
    out->top = y;
    out->right = w - 1;
    out->bottom = y + rh;
}

static LRESULT CALLBACK ToolsMenuProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    static int s_cyRow = 0, s_cySub = 0;
    static int s_hintW[TOOLS_MENU_COUNT];
    switch (msg) {
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdcOut = BeginPaint(hwnd, &ps);
            RECT rc; GetClientRect(hwnd, &rc);
            int w = rc.right, h = rc.bottom;
            HDC hdc = BackBufEnsure(&g_bbTools, hdcOut, w, h);
            if (!hdc) { EndPaint(hwnd, &ps); return 0; }

            if (!s_cyRow) {
                TEXTMETRICW tm;
                SelectObject(hdc, g_fontRow);
                GetTextMetricsW(hdc, &tm); s_cyRow = tm.tmHeight;
                SelectObject(hdc, g_fontSub);
                GetTextMetricsW(hdc, &tm); s_cySub = tm.tmHeight;
                for (int i = 0; i < TOOLS_MENU_COUNT; i++) {
                    if (g_toolsMenuItems[i].hint) {
                        SIZE sz = {0};
                        GetTextExtentPoint32W(hdc, g_toolsMenuItems[i].hint, lstrlenW(g_toolsMenuItems[i].hint), &sz);
                        s_hintW[i] = sz.cx;
                    } else s_hintW[i] = 0;
                }
            }

            RECT dirty = ps.rcPaint;
            if (dirty.right <= dirty.left || dirty.bottom <= dirty.top) dirty = rc;
            int fullPaint = (dirty.left <= 0 && dirty.top <= 0 && dirty.right >= w && dirty.bottom >= h);
            if (fullPaint) {
                FillRect(hdc, &rc, g_brBg);
                HPEN op = (HPEN)SelectObject(hdc, g_penAccent);
                HBRUSH obr = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
                Rectangle(hdc, 0, 0, w, h);
                SelectObject(hdc, obr);
                SelectObject(hdc, op);
            } else {
                FillRect(hdc, &dirty, g_brBg);
            }

            SetBkMode(hdc, TRANSPARENT);
            int y = Px(6);
            for (int i = 0; i < TOOLS_MENU_COUNT; i++) {
                const ToolsMenuItem* it = &g_toolsMenuItems[i];
                int rh = (it->id == 0) ? Px(9) : Px(28);
                if (y + rh <= dirty.top || y >= dirty.bottom) {
                    y += rh;
                    continue;
                }
                if (it->id == 0) {
                    int sy = y + Px(4);
                    HPEN sp = (HPEN)SelectObject(hdc, g_penBorder);
                    MoveToEx(hdc, Px(10), sy, NULL);
                    LineTo(hdc, w - Px(10), sy);
                    SelectObject(hdc, sp);
                    y += rh;
                    continue;
                }
                if (i == g_tmHover) {
                    RECT hr = { Px(5), y, w - Px(5), y + rh };
                    FillRoundBox(hdc, &hr, Px(5), COL_HOVER, COL_BORDER, 1);
                }
                DrawToolsMenuIcon(hdc, it->id, Px(20), y + rh / 2, it->iconCol);
                SelectObject(hdc, g_fontRow);
                SetTextColor(hdc, (i == g_tmHover) ? COL_CYAN : COL_FG);
                RECT lr = { Px(34), y, w - Px(92), y + rh };
                ExtTextOutW(hdc, Px(34), y + (rh - s_cyRow) / 2, ETO_CLIPPED, &lr, it->label, lstrlenW(it->label), NULL);
                if (it->hint) {
                    SelectObject(hdc, g_fontSub);
                    SetTextColor(hdc, COL_MUTED);
                    RECT hr2 = { w - Px(96), y, w - Px(12), y + rh };
                    int hx = w - Px(12) - s_hintW[i];
                    ExtTextOutW(hdc, hx, y + (rh - s_cySub) / 2, ETO_CLIPPED, &hr2, it->hint, lstrlenW(it->hint), NULL);
                }
                y += rh;
            }
            if (!fullPaint) {
                // Ensure accent border stays intact if dirty touched edges
                HPEN op = (HPEN)SelectObject(hdc, g_penAccent);
                HBRUSH obr = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
                Rectangle(hdc, 0, 0, w, h);
                SelectObject(hdc, obr);
                SelectObject(hdc, op);
            }
            BitBlt(hdcOut, dirty.left, dirty.top, dirty.right - dirty.left, dirty.bottom - dirty.top,
                   hdc, dirty.left, dirty.top, SRCCOPY);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_MOUSEMOVE: {
            int nh = ToolsMenuHitTest((short)HIWORD(lp));
            if (nh != g_tmHover) {
                int old = g_tmHover;
                g_tmHover = nh;
                RECT rc; GetClientRect(hwnd, &rc);
                RECT rr;
                if (old >= 0) { ToolsMenuRowRect(old, rc.right, &rr); InvalidateRect(hwnd, &rr, FALSE); }
                if (nh >= 0)  { ToolsMenuRowRect(nh,  rc.right, &rr); InvalidateRect(hwnd, &rr, FALSE); }
            }
            SetCursor(LoadCursorW(NULL, nh >= 0 ? IDC_HAND : IDC_ARROW));
            return 0;
        }
        case WM_LBUTTONDOWN: {
            int idx = ToolsMenuHitTest((short)HIWORD(lp));
            if (idx >= 0) g_tmResult = g_toolsMenuItems[idx].id;
            DestroyWindow(hwnd);
            return 0;
        }
        case WM_KEYDOWN: {
            if (wp == VK_ESCAPE) { DestroyWindow(hwnd); return 0; }
            if (wp == VK_RETURN && g_tmHover >= 0 && g_toolsMenuItems[g_tmHover].id != 0) {
                g_tmResult = g_toolsMenuItems[g_tmHover].id;
                DestroyWindow(hwnd);
                return 0;
            }
            if (wp == VK_DOWN || wp == VK_UP) {
                int dir = (wp == VK_DOWN) ? 1 : -1;
                int old = g_tmHover;
                int cur = g_tmHover;
                for (int tries = 0; tries < TOOLS_MENU_COUNT; tries++) {
                    cur = (cur + dir + TOOLS_MENU_COUNT) % TOOLS_MENU_COUNT;
                    if (g_toolsMenuItems[cur].id != 0) { g_tmHover = cur; break; }
                }
                if (g_tmHover != old) {
                    RECT rc; GetClientRect(hwnd, &rc);
                    RECT rr;
                    if (old >= 0) { ToolsMenuRowRect(old, rc.right, &rr); InvalidateRect(hwnd, &rr, FALSE); }
                    if (g_tmHover >= 0) { ToolsMenuRowRect(g_tmHover, rc.right, &rr); InvalidateRect(hwnd, &rr, FALSE); }
                }
                return 0;
            }
            return 0;
        }
        case WM_ACTIVATE:
            if (LOWORD(wp) == WA_INACTIVE && (GetTickCount() - g_tmOpenTick) >= 150) DestroyWindow(hwnd);
            return 0;
        case WM_DESTROY:
            BackBufFree(&g_bbTools);
            g_hwndToolsMenu = NULL;
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void ShowToolsQuickMenu(HWND owner, const RECT* anchor) {
    if (g_hwndToolsMenu) {
        DestroyWindow(g_hwndToolsMenu);
        return;
    }
    static int s_reg = 0;
    if (!s_reg) {
        WNDCLASSEXW wc = { sizeof(wc) };
        wc.lpfnWndProc = ToolsMenuProc;
        wc.hInstance = g_hInst;
        wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
        wc.lpszClassName = L"OmarchyToolsMenuWnd";
        RegisterClassExW(&wc);
        s_reg = 1;
    }
    int w = Px(268);
    int h = ToolsMenuRowY(TOOLS_MENU_COUNT) + Px(6);
    POINT pt;
    if (anchor && anchor->right > anchor->left) {
        pt.x = anchor->left;
        pt.y = anchor->bottom + Px(2);
        ClientToScreen(owner, &pt);
    } else {
        GetCursorPos(&pt);
    }
    HMONITOR hm = owner ? MonitorFromWindow(owner, MONITOR_DEFAULTTONEAREST) : MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi;
    ZeroMemory(&mi, sizeof(mi));
    mi.cbSize = sizeof(mi);
    RECT wa;
    if (hm && GetMonitorInfoW(hm, &mi)) wa = mi.rcWork;
    else SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    if (pt.x + w > wa.right - Px(6)) pt.x = wa.right - w - Px(6);
    if (pt.x < wa.left + Px(6)) pt.x = wa.left + Px(6);
    if (pt.y + h > wa.bottom - Px(6)) pt.y = wa.bottom - h - Px(6);

    g_tmHover = -1;
    g_tmResult = 0;
    g_tmOpenTick = GetTickCount();
    g_hwndToolsMenu = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
        L"OmarchyToolsMenuWnd", L"Tools",
        WS_POPUP,
        pt.x, pt.y, w, h, NULL, NULL, g_hInst, NULL);
    if (!g_hwndToolsMenu) return;
    ShowWindow(g_hwndToolsMenu, SW_SHOW);
    ForceForegroundWindow(g_hwndToolsMenu);
    SetFocus(g_hwndToolsMenu);

    MSG msg;
    while (g_hwndToolsMenu && GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    int cmd = g_tmResult;
    g_tmResult = 0;
    if (cmd) ExecuteToolsMenuCmd(cmd);
}

static HWINEVENTHOOK g_fgHook = NULL;

static int IsPointInTaskbar(POINT pt) {
    HWND tray = FindWindowW(L"Shell_TrayWnd", NULL);
    if (tray) {
        RECT r;
        if (GetWindowRect(tray, &r) && PtInRect(&r, pt)) return 1;
    }
    HWND sec = NULL;
    while ((sec = FindWindowExW(NULL, sec, L"Shell_SecondaryTrayWnd", NULL)) != NULL) {
        RECT r;
        if (GetWindowRect(sec, &r) && PtInRect(&r, pt)) return 1;
    }
    return 0;
}

static void CALLBACK TaskbarJumpWinEventProc(HWINEVENTHOOK hHook, DWORD event, HWND hwnd,
                                             LONG idObject, LONG idChild, DWORD dwEventThread, DWORD dwmsEventTime) {
    (void)hHook; (void)idObject; (void)idChild; (void)dwEventThread; (void)dwmsEventTime;
    if (event != EVENT_SYSTEM_FOREGROUND || !hwnd) return;
    if (g_toolAutoUnstick) CheckAndHealStuckModifiers();
    if (!IsWindowVisible(hwnd) || IsIconic(hwnd)) return;
    POINT pt;
    if (!GetCursorPos(&pt) || !IsPointInTaskbar(pt)) return;
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid == GetCurrentProcessId()) return;
    wchar_t cls[64];
    if (GetClassNameW(hwnd, cls, 64) > 0) {
        if (wcscmp(cls, L"Shell_TrayWnd") == 0 ||
            wcscmp(cls, L"Shell_SecondaryTrayWnd") == 0 ||
            wcscmp(cls, L"Progman") == 0 ||
            wcscmp(cls, L"WorkerW") == 0 ||
            wcscmp(cls, L"Windows.UI.Core.CoreWindow") == 0) return;
    }
    RECT r;
    if (!GetWindowRect(hwnd, &r)) return;
    int w = r.right - r.left, h = r.bottom - r.top;
    if (w < 80 || h < 60) return;
    SetCursorPos(r.left + w / 2, r.top + h / 2);
}

static void SyncSecondaryBars(void);

static void SyncOpenDisplayCursorState(void) {
    int nowRunning = IsProcessRunningW(L"od-sender.exe") || IsProcessRunningW(L"OpenDisplay.exe");
    g_odRunning = nowRunning;
    if (nowRunning && !g_odPrevRunning) {
        SystemParametersInfoW(SPI_SETMOUSETRAILS, 2, NULL, SPIF_SENDCHANGE);
    } else if (!nowRunning && g_odPrevRunning) {
        SystemParametersInfoW(SPI_SETMOUSETRAILS, 0, NULL, SPIF_SENDCHANGE);
    }
    g_odPrevRunning = nowRunning;
}

static void PositionSecondaryMonitor(int dir) {
    int primW = GetSystemMetrics(SM_CXSCREEN);
    int primH = GetSystemMetrics(SM_CYSCREEN);
    DISPLAY_DEVICEW dd;
    ZeroMemory(&dd, sizeof(dd));
    dd.cb = sizeof(dd);
    int changed = 0;
    for (DWORD i = 0; EnumDisplayDevicesW(NULL, i, &dd, 0); i++) {
        if ((dd.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP) && !(dd.StateFlags & DISPLAY_DEVICE_PRIMARY_DEVICE)) {
            DEVMODEW dm;
            ZeroMemory(&dm, sizeof(dm));
            dm.dmSize = sizeof(dm);
            if (EnumDisplaySettingsW(dd.DeviceName, ENUM_CURRENT_SETTINGS, &dm)) {
                int sw = (int)dm.dmPelsWidth;
                int sh = (int)dm.dmPelsHeight;
                dm.dmFields = DM_POSITION;
                if (dir == 0) { dm.dmPosition.x = -sw; dm.dmPosition.y = (primH - sh) / 2; }
                else if (dir == 1) { dm.dmPosition.x = primW; dm.dmPosition.y = (primH - sh) / 2; }
                else if (dir == 2) { dm.dmPosition.x = (primW - sw) / 2; dm.dmPosition.y = -sh; }
                else { dm.dmPosition.x = (primW - sw) / 2; dm.dmPosition.y = primH; }
                if (ChangeDisplaySettingsExW(dd.DeviceName, &dm, NULL, CDS_UPDATEREGISTRY | CDS_NORESET, NULL) == DISP_CHANGE_SUCCESSFUL) {
                    changed = 1;
                }
            }
        }
        ZeroMemory(&dd, sizeof(dd));
        dd.cb = sizeof(dd);
    }
    if (changed) {
        ChangeDisplaySettingsExW(NULL, NULL, NULL, 0, NULL);
        SyncSecondaryBars();
    }
}

// ---------------- Native Display Placement & Per-Monitor Brightness Popup ----------------
static HWND g_hwndDisplay = NULL;
static int g_dispVisible = 0;
static DispMonInfo g_dispMons[MAX_DISP_MONS];
static int g_dispCount = 0;
static int g_dispSel = 0;
static int g_dispDirty = 0;
static int g_dispDragMon = -1;
static int g_dispDragSlider = -1;
static POINT g_dispDragStartPt = {0, 0};
static int g_dispDragOrigX = 0, g_dispDragOrigY = 0;
static double g_dispCanvasScale = 0.05;
static RECT g_dispCanvasRc = {0};
static RECT g_dispBtnRects[8]; // 0=Left, 1=Right, 2=Above, 3=Below, 4=Primary, 5=Apply, 6=OpenDisplay, 7=WinSettings
static int g_dispHoverBtn = -1;

static void SnapMonitorToAnchor(int idx) {
    if (idx < 0 || idx >= g_dispCount || g_dispCount < 2) return;
    DispMonInfo* m = &g_dispMons[idx];
    // Find nearest other monitor by center distance
    int best = -1;
    double bestDist = 1e18;
    double mcx = m->x + m->w * 0.5;
    double mcy = m->y + m->h * 0.5;
    for (int i = 0; i < g_dispCount; i++) {
        if (i == idx) continue;
        double ocx = g_dispMons[i].x + g_dispMons[i].w * 0.5;
        double ocy = g_dispMons[i].y + g_dispMons[i].h * 0.5;
        double dx = mcx - ocx, dy = mcy - ocy;
        double d = dx * dx + dy * dy;
        if (d < bestDist) { bestDist = d; best = i; }
    }
    if (best < 0) return;
    DispMonInfo* a = &g_dispMons[best];
    // Determine dominant axis relative to anchor
    double dx = mcx - (a->x + a->w * 0.5);
    double dy = mcy - (a->y + a->h * 0.5);
    double normX = fabs(dx) / (double)(a->w + m->w + 1);
    double normY = fabs(dy) / (double)(a->h + m->h + 1);
    if (normX >= normY) {
        // Snap Left or Right
        m->x = (dx < 0) ? (a->x - m->w) : (a->x + a->w);
        // Clamp vertical overlap so cursor can cross smoothly
        int minY = a->y - m->h + 80;
        int maxY = a->y + a->h - 80;
        if (m->y < minY) m->y = minY;
        if (m->y > maxY) m->y = maxY;
        // Snap top/bottom/center alignment if close
        if (abs(m->y - a->y) < 90) m->y = a->y;
        else if (abs((m->y + m->h) - (a->y + a->h)) < 90) m->y = a->y + a->h - m->h;
        else if (abs((m->y + m->h / 2) - (a->y + a->h / 2)) < 90) m->y = a->y + (a->h - m->h) / 2;
    } else {
        // Snap Above or Below
        m->y = (dy < 0) ? (a->y - m->h) : (a->y + a->h);
        int minX = a->x - m->w + 80;
        int maxX = a->x + a->w - 80;
        if (m->x < minX) m->x = minX;
        if (m->x > maxX) m->x = maxX;
        if (abs(m->x - a->x) < 90) m->x = a->x;
        else if (abs((m->x + m->w) - (a->x + a->w)) < 90) m->x = a->x + a->w - m->w;
        else if (abs((m->x + m->w / 2) - (a->x + a->w / 2)) < 90) m->x = a->x + (a->w - m->w) / 2;
    }
}

static void PlaceSelectedMonitor(int dir) {
    if (g_dispCount < 2 || g_dispSel < 0 || g_dispSel >= g_dispCount) return;
    int anchor = -1;
    for (int i = 0; i < g_dispCount; i++) {
        if (i != g_dispSel && g_dispMons[i].isPrimary) { anchor = i; break; }
    }
    if (anchor < 0) anchor = (g_dispSel == 0) ? 1 : 0;
    DispMonInfo* m = &g_dispMons[g_dispSel];
    DispMonInfo* a = &g_dispMons[anchor];
    if (dir == 0)      { m->x = a->x - m->w;               m->y = a->y + (a->h - m->h) / 2; }
    else if (dir == 1) { m->x = a->x + a->w;               m->y = a->y + (a->h - m->h) / 2; }
    else if (dir == 2) { m->x = a->x + (a->w - m->w) / 2;  m->y = a->y - m->h; }
    else               { m->x = a->x + (a->w - m->w) / 2;  m->y = a->y + a->h; }
    g_dispDirty = 1;
}

static void ApplyDisplayLayout(void) {
    if (g_dispCount <= 0) return;
    int primIdx = 0;
    for (int i = 0; i < g_dispCount; i++) {
        if (g_dispMons[i].isPrimary) { primIdx = i; break; }
    }
    int offX = g_dispMons[primIdx].x;
    int offY = g_dispMons[primIdx].y;
    int changed = 0;
    for (int i = 0; i < g_dispCount; i++) {
        DEVMODEW dm;
        ZeroMemory(&dm, sizeof(dm));
        dm.dmSize = sizeof(dm);
        if (EnumDisplaySettingsW(g_dispMons[i].devName, ENUM_CURRENT_SETTINGS, &dm)) {
            dm.dmFields = DM_POSITION;
            dm.dmPosition.x = g_dispMons[i].x - offX;
            dm.dmPosition.y = g_dispMons[i].y - offY;
            DWORD flags = CDS_UPDATEREGISTRY | CDS_NORESET;
            if (i == primIdx) flags |= CDS_SET_PRIMARY;
            if (ChangeDisplaySettingsExW(g_dispMons[i].devName, &dm, NULL, flags, NULL) == DISP_CHANGE_SUCCESSFUL) {
                changed = 1;
            }
        }
    }
    if (changed) {
        ChangeDisplaySettingsExW(NULL, NULL, NULL, 0, NULL);
        g_dispDirty = 0;
        SetAppBarPos(g_hwndBar);
        SyncSecondaryBars();
        g_dispCount = QueryDispMonitors(g_dispMons, MAX_DISP_MONS, 1);
        if (g_dispSel >= g_dispCount) g_dispSel = 0;
        if (g_hwndDisplay && g_dispVisible) InvalidateRect(g_hwndDisplay, NULL, FALSE);
    }
}

static void PaintDisplayPopup(HWND hwnd, HDC hdcOut) {
    RECT rc; GetClientRect(hwnd, &rc);
    int w = rc.right - rc.left, h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) return;
    HDC hdc = CreateCompatibleDC(hdcOut);
    HBITMAP bmp = CreateCompatibleBitmap(hdcOut, w, h);
    HBITMAP oldBmp = (HBITMAP)SelectObject(hdc, bmp);

    FillRect(hdc, &rc, g_brBg);
    SetBkMode(hdc, TRANSPARENT);
    {
        HPEN op = (HPEN)SelectObject(hdc, g_penBorder);
        HBRUSH ob = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
        Rectangle(hdc, 0, 0, w, h);
        SelectObject(hdc, ob);
        SelectObject(hdc, op);
    }

    int padX = Px(14);
    int curY = Px(12);
    int innerW = w - padX * 2;

    // Header
    RECT hdrR = { padX, curY, padX + Px(200), curY + Px(20) };
    DrawTextCell(hdc, g_fontHead, L"Displays & Brightness", &hdrR, COL_FG, DT_LEFT);
    RECT subR = { padX + Px(170), curY, w - padX, curY + Px(20) };
    DrawTextCell(hdc, g_fontSub, g_dispDirty ? L"Unsaved layout" : L"Drag to arrange",
                 &subR, g_dispDirty ? COL_AMBER : COL_MUTED2, DT_RIGHT);
    curY += Px(26);

    // Interactive Monitor Map Canvas
    int canvasH = Px(154);
    RECT canvas = { padX, curY, w - padX, curY + canvasH };
    g_dispCanvasRc = canvas;
    FillRect(hdc, &canvas, g_brCard);
    {
        HPEN op = (HPEN)SelectObject(hdc, g_penBorder);
        HBRUSH ob = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
        Rectangle(hdc, canvas.left, canvas.top, canvas.right, canvas.bottom);
        SelectObject(hdc, ob);
        SelectObject(hdc, op);
    }

    if (g_dispCount > 0) {
        int minX = g_dispMons[0].x, minY = g_dispMons[0].y;
        int maxX = g_dispMons[0].x + g_dispMons[0].w, maxY = g_dispMons[0].y + g_dispMons[0].h;
        for (int i = 1; i < g_dispCount; i++) {
            if (g_dispMons[i].x < minX) minX = g_dispMons[i].x;
            if (g_dispMons[i].y < minY) minY = g_dispMons[i].y;
            if (g_dispMons[i].x + g_dispMons[i].w > maxX) maxX = g_dispMons[i].x + g_dispMons[i].w;
            if (g_dispMons[i].y + g_dispMons[i].h > maxY) maxY = g_dispMons[i].y + g_dispMons[i].h;
        }
        int spanX = maxX - minX; if (spanX < 1) spanX = 1;
        int spanY = maxY - minY; if (spanY < 1) spanY = 1;
        int cPad = Px(16);
        double sx = (double)(innerW - cPad * 2) / (double)spanX;
        double sy = (double)(canvasH - cPad * 2) / (double)spanY;
        double sc = (sx < sy) ? sx : sy;
        if (sc > 0.08) sc = 0.08;
        g_dispCanvasScale = sc;
        int drawW = (int)(spanX * sc);
        int drawH = (int)(spanY * sc);
        int ox = canvas.left + (innerW - drawW) / 2;
        int oy = canvas.top + (canvasH - drawH) / 2;

        for (int i = 0; i < g_dispCount; i++) {
            DispMonInfo* m = &g_dispMons[i];
            int rx1 = ox + (int)((m->x - minX) * sc);
            int ry1 = oy + (int)((m->y - minY) * sc);
            int rx2 = rx1 + (int)(m->w * sc);
            int ry2 = ry1 + (int)(m->h * sc);
            if (rx2 - rx1 < Px(42)) rx2 = rx1 + Px(42);
            if (ry2 - ry1 < Px(30)) ry2 = ry1 + Px(30);
            RECT cr = { rx1, ry1, rx2, ry2 };
            m->cardRect = cr;

            int isSel = (i == g_dispSel);
            COLORREF fillC = isSel ? COL_SEL : COL_HOVER;
            COLORREF bordC = isSel ? COL_CYAN : (m->isPrimary ? COL_ACCENT : COL_BORDER);
            FillRoundBox(hdc, &cr, Px(4), fillC, bordC, isSel ? Px(2) : 1);

            wchar_t line1[64], line2[48];
            wsprintfW(line1, L"%d%s %s", i + 1, m->isPrimary ? L"\u2605" : L"", m->friendly);
            wsprintfW(line2, L"%dx%d \u00B7 %d%%", m->w, m->h, m->dpi * 100 / 96);

            RECT r1 = { cr.left + Px(4), cr.top + Px(4), cr.right - Px(4), cr.top + (cr.bottom - cr.top) / 2 };
            RECT r2 = { cr.left + Px(4), cr.top + (cr.bottom - cr.top) / 2, cr.right - Px(4), cr.bottom - Px(3) };
            DrawTextCell(hdc, g_fontSub, line1, &r1, isSel ? COL_CYAN : COL_FG, DT_CENTER | DT_END_ELLIPSIS);
            DrawTextCell(hdc, g_fontSub, line2, &r2, COL_MUTED2, DT_CENTER | DT_END_ELLIPSIS);
        }
    }
    curY += canvasH + Px(10);

    // Quick Placement Buttons Row: [<- Left] [-> Right] [^ Above] [v Below] [* Primary] [Apply]
    {
        const wchar_t* lbls[6] = { L"\u2190 Left", L"\u2192 Right", L"\u2191 Above", L"\u2193 Below", L"\u2605 Main", L"Apply" };
        int gap = Px(5);
        int btnW = (innerW - gap * 5) / 6;
        int btnH = Px(26);
        for (int i = 0; i < 6; i++) {
            int bx = padX + i * (btnW + gap);
            int bw = (i == 5) ? (w - padX - bx) : btnW;
            RECT br = { bx, curY, bx + bw, curY + btnH };
            g_dispBtnRects[i] = br;
            int hov = (g_dispHoverBtn == i);
            int isApply = (i == 5 && g_dispDirty);
            COLORREF fillC = isApply ? RGB(42, 68, 52) : (hov ? COL_HOVER : COL_CARD);
            COLORREF bordC = isApply ? COL_GREEN : (hov ? COL_CYAN : COL_BORDER);
            COLORREF txtC  = isApply ? COL_GREEN : (hov ? COL_CYAN : COL_FG);
            FillRoundBox(hdc, &br, Px(4), fillC, bordC, 1);
            DrawTextCell(hdc, g_fontSub, lbls[i], &br, txtC, DT_CENTER);
        }
        curY += btnH + Px(12);
    }

    // Per-Monitor Brightness Sliders
    {
        RECT lblR = { padX, curY, w - padX, curY + Px(16) };
        DrawTextCell(hdc, g_fontSub, L"BRIGHTNESS  (PER MONITOR)", &lblR, COL_MUTED2, DT_LEFT);
        curY += Px(18);

        HBRUSH dcBr = (HBRUSH)GetStockObject(DC_BRUSH);
        HPEN nullPen = (HPEN)GetStockObject(NULL_PEN);
        for (int i = 0; i < g_dispCount; i++) {
            DispMonInfo* m = &g_dispMons[i];
            const wchar_t* tag = m->isInternal ? L"LCD" : (m->hasDdc ? L"DDC" : L"SW");
            wchar_t nameBuf[80], pctBuf[24];
            wsprintfW(nameBuf, L"%d. %s  [%s]", i + 1, m->friendly, tag);
            wsprintfW(pctBuf, L"%d%%", m->brightPct);

            RECT nr = { padX, curY, w - padX - Px(54), curY + Px(16) };
            RECT pr = { w - padX - Px(54), curY, w - padX, curY + Px(16) };
            DrawTextCell(hdc, g_fontSub, nameBuf, &nr, (i == g_dispSel) ? COL_CYAN : COL_FG, DT_LEFT | DT_END_ELLIPSIS);
            DrawTextCell(hdc, g_fontSub, pctBuf, &pr, (m->brightPct > 100) ? COL_AMBER : COL_CYAN, DT_RIGHT);
            curY += Px(17);

            int rowH = Px(20);
            RECT sr = { padX, curY, w - padX, curY + rowH };
            m->sliderRect = sr;
            int trackH = Px(5);
            int trackY = curY + (rowH - trackH) / 2;
            RECT trk = { sr.left + Px(4), trackY, sr.right - Px(4), trackY + trackH };
            FillRect(hdc, &trk, g_brCard);
            int trkW = trk.right - trk.left;
            int showPct = m->brightPct;
            if (showPct < 0) showPct = 0;
            if (showPct > 100) showPct = 100;
            int fillW = trkW * showPct / 100;

            HBRUSH oldBr = (HBRUSH)SelectObject(hdc, dcBr);
            HPEN oldP = (HPEN)SelectObject(hdc, nullPen);
            if (fillW > 0) {
                SetDCBrushColor(hdc, (m->brightPct > 100) ? COL_AMBER : ((g_dispDragSlider == i) ? COL_CYAN : COL_ACCENT));
                Rectangle(hdc, trk.left, trk.top, trk.left + fillW, trk.bottom);
            }
            int knobX = trk.left + fillW;
            int knobR = Px(5);
            int cy = curY + rowH / 2;
            SetDCBrushColor(hdc, (m->brightPct > 100) ? COL_AMBER : COL_FG);
            Ellipse(hdc, knobX - knobR, cy - knobR, knobX + knobR, cy + knobR);
            SelectObject(hdc, oldP);
            SelectObject(hdc, oldBr);

            curY += rowH + Px(6);
        }
    }

    // Footer: [OpenDisplay] [Windows Display Settings]
    curY += Px(4);
    {
        int gap = Px(8);
        int halfW = (innerW - gap) / 2;
        int btnH = Px(28);
        RECT bOd  = { padX, curY, padX + halfW, curY + btnH };
        RECT bWin = { bOd.right + gap, curY, w - padX, curY + btnH };
        g_dispBtnRects[6] = bOd;
        g_dispBtnRects[7] = bWin;

        FillRoundBox(hdc, &bOd, Px(4), (g_dispHoverBtn == 6) ? COL_HOVER : COL_CARD,
                     g_odRunning ? COL_GREEN : ((g_dispHoverBtn == 6) ? COL_CYAN : COL_BORDER), 1);
        DrawTextCell(hdc, g_fontSub, g_odRunning ? L"OpenDisplay: On (Stop)" : L"Start OpenDisplay",
                     &bOd, g_odRunning ? COL_GREEN : COL_FG, DT_CENTER);

        FillRoundBox(hdc, &bWin, Px(4), (g_dispHoverBtn == 7) ? COL_HOVER : COL_CARD,
                     (g_dispHoverBtn == 7) ? COL_CYAN : COL_BORDER, 1);
        DrawTextCell(hdc, g_fontSub, L"Display Settings", &bWin,
                     (g_dispHoverBtn == 7) ? COL_CYAN : COL_FG, DT_CENTER);
    }

    BitBlt(hdcOut, 0, 0, w, h, hdc, 0, 0, SRCCOPY);
    SelectObject(hdc, oldBmp);
    DeleteObject(bmp);
    DeleteDC(hdc);
}

static void DisplayApplySliderX(int idx, int x) {
    if (idx < 0 || idx >= g_dispCount) return;
    DispMonInfo* m = &g_dispMons[idx];
    int left = m->sliderRect.left + Px(4);
    int right = m->sliderRect.right - Px(4);
    if (right <= left) return;
    int pct = (x - left) * 100 / (right - left);
    int minP = m->isInternal ? 5 : 15;
    if (pct < minP) pct = minP;
    if (pct > 100) pct = 100;
    SetSingleMonitorBrightness(m, pct, 0);
    if (g_hwndDisplay) InvalidateRect(g_hwndDisplay, NULL, FALSE);
}

static LRESULT CALLBACK DisplayPopupProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            PaintDisplayPopup(hwnd, hdc);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_ACTIVATE:
            if (LOWORD(wp) == WA_INACTIVE) {
                HideDisplayPopup();
            }
            return 0;
        case WM_KEYDOWN:
            if (wp == VK_ESCAPE) { HideDisplayPopup(); return 0; }
            if (wp == VK_RETURN && g_dispDirty) { ApplyDisplayLayout(); return 0; }
            return 0;
        case WM_LBUTTONDOWN: {
            int x = (short)LOWORD(lp), y = (short)HIWORD(lp);
            POINT pt = { x, y };
            // 1. Check monitor cards on canvas
            for (int i = g_dispCount - 1; i >= 0; i--) {
                if (PtInRect(&g_dispMons[i].cardRect, pt)) {
                    g_dispSel = i;
                    g_dispDragMon = i;
                    g_dispDragStartPt = pt;
                    g_dispDragOrigX = g_dispMons[i].x;
                    g_dispDragOrigY = g_dispMons[i].y;
                    SetCapture(hwnd);
                    InvalidateRect(hwnd, NULL, FALSE);
                    return 0;
                }
            }
            // 2. Check brightness sliders
            for (int i = 0; i < g_dispCount; i++) {
                if (PtInRect(&g_dispMons[i].sliderRect, pt)) {
                    g_dispSel = i;
                    g_dispDragSlider = i;
                    SetCapture(hwnd);
                    DisplayApplySliderX(i, x);
                    return 0;
                }
            }
            // 3. Check buttons
            for (int i = 0; i < 8; i++) {
                if (PtInRect(&g_dispBtnRects[i], pt)) {
                    if (i >= 0 && i <= 3) {
                        PlaceSelectedMonitor(i);
                        InvalidateRect(hwnd, NULL, FALSE);
                    } else if (i == 4 && g_dispSel >= 0 && g_dispSel < g_dispCount) {
                        for (int k = 0; k < g_dispCount; k++) g_dispMons[k].isPrimary = (k == g_dispSel) ? 1 : 0;
                        g_dispDirty = 1;
                        InvalidateRect(hwnd, NULL, FALSE);
                    } else if (i == 5) {
                        ApplyDisplayLayout();
                    } else if (i == 6) {
                        if (g_odRunning) {
                            KillProcessByNameW(L"od-sender.exe");
                            KillProcessByNameW(L"OpenDisplay.exe");
                            SystemParametersInfoW(SPI_SETMOUSETRAILS, 0, NULL, SPIF_SENDCHANGE);
                            g_odRunning = 0;
                            g_odPrevRunning = 0;
                        } else {
                            wchar_t odGui[MAX_PATH];
                            wsprintfW(odGui, L"%s\\opendisplay\\od-sender-x86_64-pc-windows-msvc\\OpenDisplay.exe", g_configDir);
                            LaunchHidden(odGui, L"");
                            SystemParametersInfoW(SPI_SETMOUSETRAILS, 2, NULL, SPIF_SENDCHANGE);
                            g_odRunning = 1;
                            g_odPrevRunning = 1;
                        }
                        InvalidateTopBar();
                        InvalidateRect(hwnd, NULL, FALSE);
                    } else if (i == 7) {
                        HideDisplayPopup();
                        ShellOpen(L"ms-settings:display", NULL, NULL);
                    }
                    return 0;
                }
            }
            return 0;
        }
        case WM_MOUSEMOVE: {
            int x = (short)LOWORD(lp), y = (short)HIWORD(lp);
            if (g_dispDragMon >= 0 && g_dispDragMon < g_dispCount) {
                double sc = (g_dispCanvasScale > 0.001) ? g_dispCanvasScale : 0.05;
                g_dispMons[g_dispDragMon].x = g_dispDragOrigX + (int)((x - g_dispDragStartPt.x) / sc);
                g_dispMons[g_dispDragMon].y = g_dispDragOrigY + (int)((y - g_dispDragStartPt.y) / sc);
                g_dispDirty = 1;
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (g_dispDragSlider >= 0 && g_dispDragSlider < g_dispCount) {
                DisplayApplySliderX(g_dispDragSlider, x);
                return 0;
            }
            POINT pt = { x, y };
            int hov = -1;
            for (int i = 0; i < 8; i++) {
                if (PtInRect(&g_dispBtnRects[i], pt)) { hov = i; break; }
            }
            if (hov != g_dispHoverBtn) {
                g_dispHoverBtn = hov;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }
        case WM_LBUTTONUP: {
            if (g_dispDragMon >= 0) {
                SnapMonitorToAnchor(g_dispDragMon);
                g_dispDragMon = -1;
                if (GetCapture() == hwnd) ReleaseCapture();
                InvalidateRect(hwnd, NULL, FALSE);
            }
            if (g_dispDragSlider >= 0) {
                g_dispDragSlider = -1;
                if (GetCapture() == hwnd) ReleaseCapture();
            }
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void HideDisplayPopup(void) {
    if (!g_dispVisible) return;
    g_dispVisible = 0;
    g_dispDragMon = -1;
    g_dispDragSlider = -1;
    if (g_hwndDisplay) {
        if (GetCapture() == g_hwndDisplay) ReleaseCapture();
        ShowWindow(g_hwndDisplay, SW_HIDE);
    }
    InvalidateTopBar();
}

static void RefreshDisplayPopupIfVisible(void) {
    if (!g_dispVisible || !g_hwndDisplay) return;
    g_dispCount = QueryDispMonitors(g_dispMons, MAX_DISP_MONS, 1);
    if (g_dispSel >= g_dispCount) g_dispSel = 0;
    InvalidateRect(g_hwndDisplay, NULL, FALSE);
}

static void ToggleDisplayPopup(HWND anchorBar) {
    if (g_dispVisible) {
        HideDisplayPopup();
        return;
    }
    static int dispClassReg = 0;
    if (!dispClassReg) {
        WNDCLASSEXW wc = { sizeof(wc) };
        wc.lpfnWndProc = DisplayPopupProc;
        wc.hInstance = g_hInst;
        wc.lpszClassName = L"OmalikeDisplayWnd";
        wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
        RegisterClassExW(&wc);
        dispClassReg = 1;
    }
    if (!g_hwndDisplay) {
        g_hwndDisplay = CreateWindowExW(
            WS_EX_TOOLWINDOW | WS_EX_TOPMOST,
            L"OmalikeDisplayWnd", L"Displays & Brightness",
            WS_POPUP, 0, 0, Px(440), Px(360),
            NULL, NULL, g_hInst, NULL);
    }
    if (!g_hwndDisplay) return;

    g_dispCount = QueryDispMonitors(g_dispMons, MAX_DISP_MONS, 1);
    if (g_dispSel >= g_dispCount) g_dispSel = 0;
    g_dispDirty = 0;
    g_dispHoverBtn = -1;
    g_dispDragMon = -1;
    g_dispDragSlider = -1;

    int w = Px(440);
    int h = Px(280) + g_dispCount * Px(43);

    HMONITOR hm = anchorBar ? MonitorFromWindow(anchorBar, MONITOR_DEFAULTTONEAREST) : NULL;
    MONITORINFO mi; mi.cbSize = sizeof(mi);
    RECT wa;
    if (hm && GetMonitorInfoW(hm, &mi)) wa = mi.rcWork;
    else SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);

    int x = wa.right - w - Px(12);
    int y = wa.top + Px(6);
    if (x < wa.left + Px(8)) x = wa.left + Px(8);

    g_dispVisible = 1;
    SetWindowPos(g_hwndDisplay, HWND_TOPMOST, x, y, w, h, SWP_SHOWWINDOW);
    ForceForegroundWindow(g_hwndDisplay);
    InvalidateRect(g_hwndDisplay, NULL, FALSE);
    InvalidateTopBar();
}

static void ShowOpenDisplayMenu(HWND hwnd) {
    HMENU menu = CreatePopupMenu();
    if (!menu) return;
    AppendMenuW(menu, MF_STRING, 2101, g_odRunning ? L"Open OpenDisplay GUI" : L"Start OpenDisplay GUI");
    if (g_odRunning) AppendMenuW(menu, MF_STRING, 2102, L"Stop OpenDisplay");
    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(menu, MF_STRING, 2103, L"Display Position: Left of Main");
    AppendMenuW(menu, MF_STRING, 2104, L"Display Position: Right of Main");
    AppendMenuW(menu, MF_STRING, 2105, L"Display Position: Above Main");
    AppendMenuW(menu, MF_STRING, 2106, L"Display Position: Below Main");

    RECT br; GetWindowRect(hwnd, &br);
    int mx = br.left + g_rcOpenDisplay.left;
    int my = br.bottom;
    if (hwnd != g_hwndBar) {
        POINT pt; GetCursorPos(&pt);
        mx = pt.x; my = br.bottom;
    }
    SetForegroundWindow(hwnd);
    UINT cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTALIGN, mx + Px(18), my, 0, hwnd, NULL);
    DestroyMenu(menu);

    if (cmd == 2101) {
        wchar_t odGui[MAX_PATH];
        wsprintfW(odGui, L"%s\\opendisplay\\od-sender-x86_64-pc-windows-msvc\\OpenDisplay.exe", g_configDir);
        LaunchHidden(odGui, L"");
        SystemParametersInfoW(SPI_SETMOUSETRAILS, 2, NULL, SPIF_SENDCHANGE);
        g_odRunning = 1;
        g_odPrevRunning = 1;
        InvalidateTopBar();
    } else if (cmd == 2102) {
        KillProcessByNameW(L"od-sender.exe");
        KillProcessByNameW(L"OpenDisplay.exe");
        SystemParametersInfoW(SPI_SETMOUSETRAILS, 0, NULL, SPIF_SENDCHANGE);
        g_odRunning = 0;
        g_odPrevRunning = 0;
        InvalidateTopBar();
    } else if (cmd >= 2103 && cmd <= 2106) {
        PositionSecondaryMonitor((int)(cmd - 2103));
    }
}

static void PositionSecAppBar(SecBarSlot* slot) {
    if (!slot || !slot->hwnd) return;
    MONITORINFO mi;
    ZeroMemory(&mi, sizeof(mi));
    mi.cbSize = sizeof(mi);
    if (slot->hMon && GetMonitorInfoW(slot->hMon, &mi)) {
        slot->monRc = mi.rcMonitor;
    }
    int dpi = GetMonitorDpiValue(slot->hMon);
    slot->dpi = dpi;
    slot->barH = BarHeightForDpi(dpi);

    APPBARDATA abd;
    ZeroMemory(&abd, sizeof(abd));
    abd.cbSize = sizeof(abd);
    abd.hWnd = slot->hwnd;
    abd.uEdge = ABE_TOP;
    abd.rc.left = slot->monRc.left;
    abd.rc.top = slot->monRc.top;
    abd.rc.right = slot->monRc.right;
    abd.rc.bottom = slot->monRc.top + slot->barH;
    SHAppBarMessage(ABM_QUERYPOS, &abd);
    abd.rc.bottom = abd.rc.top + slot->barH;
    SHAppBarMessage(ABM_SETPOS, &abd);
    SetWindowPos(slot->hwnd, slot->fullscreen ? HWND_BOTTOM : HWND_TOPMOST,
                 abd.rc.left, abd.rc.top, abd.rc.right - abd.rc.left, slot->barH,
                 SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

static LRESULT CALLBACK SecBarProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    SecBarSlot* slot = (SecBarSlot*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    int dpi = (slot && slot->dpi >= 96) ? slot->dpi : 96;
    HFONT fBar = (slot && slot->fontBar) ? slot->fontBar : g_fontBar;

    switch (msg) {
        case WM_APP_SECBAR_CB:
            if (wp == ABN_POSCHANGED && slot) {
                PositionSecAppBar(slot);
            } else if (wp == ABN_FULLSCREENAPP && slot) {
                slot->fullscreen = (lp != 0) ? 1 : 0;
                SetWindowPos(hwnd, slot->fullscreen ? HWND_BOTTOM : HWND_TOPMOST,
                             0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            }
            return 0;

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdcOut = BeginPaint(hwnd, &ps);
            RECT rc; GetClientRect(hwnd, &rc);
            int w = rc.right, h = rc.bottom;
            HDC hdc = CreateCompatibleDC(hdcOut);
            HBITMAP bmp = CreateCompatibleBitmap(hdcOut, w, h);
            HBITMAP oldBmp = (HBITMAP)SelectObject(hdc, bmp);
            FillRect(hdc, &rc, g_brBg);

            int lx = SecPx(dpi, 10);
            WorkspaceInfo wsCopy[MAX_WS];
            int wsCount = 0;
            wchar_t titleCopy[64] = {0};
            EnterCriticalSection(&g_stateLock);
            wsCount = g_wsCount;
            if (wsCount > MAX_WS) wsCount = MAX_WS;
            memcpy(wsCopy, g_ws, sizeof(WorkspaceInfo) * wsCount);
            lstrcpynW(titleCopy, g_focusedTitle, 64);
            LeaveCriticalSection(&g_stateLock);

            for (int i = 0; i < wsCount; i++) {
                const wchar_t* label = wsCopy[i].isScratch ? L"\u25C6" : wsCopy[i].name;
                int tw = MeasureTextW(hdc, fBar, label) + SecPx(dpi, 12);
                RECT wr = { lx, 0, lx + tw, h };
                if (wsCopy[i].isScratch) {
                    RECT pill = { wr.left + SecPx(dpi, 2), SecPx(dpi, 4), wr.right - SecPx(dpi, 2), h - SecPx(dpi, 4) };
                    HBRUSH sBr = CreateSolidBrush(RGB(15, 20, 38));
                    FillRect(hdc, &pill, sBr);
                    DeleteObject(sBr);
                    DrawTextCell(hdc, fBar, label, &wr, wsCopy[i].hasFocus ? COL_CYAN : COL_FG, DT_CENTER);
                } else {
                    COLORREF wsCol = GetWorkspaceColor(wsCopy[i].name);
                    COLORREF c = wsCopy[i].hasFocus ? wsCol : (wsCopy[i].isDisplayed ? DimColor(wsCol, 0.85) : DimColor(wsCol, 0.50));
                    DrawTextCell(hdc, fBar, label, &wr, c, DT_CENTER);
                    if (wsCopy[i].hasFocus) {
                        HPEN p = CreatePen(PS_SOLID, 1, wsCol);
                        HPEN op = (HPEN)SelectObject(hdc, p);
                        MoveToEx(hdc, wr.left + SecPx(dpi, 3), h - SecPx(dpi, 1), NULL);
                        LineTo(hdc, wr.right - SecPx(dpi, 3), h - SecPx(dpi, 1));
                        SelectObject(hdc, op);
                        DeleteObject(p);
                    }
                }
                lx = wr.right + SecPx(dpi, 2);
            }

            int rx = w - SecPx(dpi, 10);
            int odW = SecPx(dpi, 18);
            RECT odR = { rx - odW, 0, rx, h };
            {
                COLORREF odCol = g_odRunning ? RGB(158, 206, 106) : COL_MUTED;
                HPEN odPen = CreatePen(PS_SOLID, 1, odCol);
                HPEN oldP = (HPEN)SelectObject(hdc, odPen);
                HBRUSH oldBr = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
                int mw = SecPx(dpi, 11), mh = SecPx(dpi, 7);
                int mx = odR.left + (odW - mw) / 2;
                int my = (h - (mh + SecPx(dpi, 2))) / 2;
                Rectangle(hdc, mx, my, mx + mw, my + mh);
                int cx = mx + mw / 2;
                MoveToEx(hdc, cx, my + mh, NULL);
                LineTo(hdc, cx, my + mh + SecPx(dpi, 2));
                MoveToEx(hdc, cx - SecPx(dpi, 3), my + mh + SecPx(dpi, 2), NULL);
                LineTo(hdc, cx + SecPx(dpi, 3) + 1, my + mh + SecPx(dpi, 2));
                SelectObject(hdc, oldBr);
                SelectObject(hdc, oldP);
                DeleteObject(odPen);
            }
            rx = odR.left - SecPx(dpi, 8);

            if (g_clockText[0]) {
                int clkW = MeasureTextW(hdc, fBar, g_clockText) + SecPx(dpi, 6);
                RECT clkR = { rx - clkW, 0, rx, h };
                DrawTextCell(hdc, fBar, g_clockText, &clkR, COL_CYAN, DT_RIGHT);
                rx = clkR.left - SecPx(dpi, 12);
            }

            if (titleCopy[0] && rx - lx > SecPx(dpi, 60)) {
                RECT tr = { lx + SecPx(dpi, 10), 0, rx, h };
                DrawTextCell(hdc, fBar, titleCopy, &tr, COL_TITLE, DT_LEFT | DT_END_ELLIPSIS);
            }

            {
                HPEN oldP = (HPEN)SelectObject(hdc, g_penBorder);
                MoveToEx(hdc, 0, h - 1, NULL);
                LineTo(hdc, w, h - 1);
                SelectObject(hdc, oldP);
            }

            BitBlt(hdcOut, 0, 0, w, h, hdc, 0, 0, SRCCOPY);
            SelectObject(hdc, oldBmp);
            DeleteObject(bmp);
            DeleteDC(hdc);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_RBUTTONDOWN: {
            int x = (short)LOWORD(lp);
            RECT rc; GetClientRect(hwnd, &rc);
            if (x >= rc.right - SecPx(dpi, 32)) {
                ShowOpenDisplayMenu(hwnd);
                return 0;
            }
            return 0;
        }
        case WM_LBUTTONDOWN: {
            int x = (short)LOWORD(lp);
            RECT rc; GetClientRect(hwnd, &rc);
            if (x >= rc.right - SecPx(dpi, 32)) {
                ToggleDisplayPopup(hwnd);
                return 0;
            }
            int lx = SecPx(dpi, 10);
            HDC hdc = GetDC(hwnd);
            EnterCriticalSection(&g_stateLock);
            for (int i = 0; i < g_wsCount; i++) {
                const wchar_t* label = g_ws[i].isScratch ? L"\u25C6" : g_ws[i].name;
                int tw = MeasureTextW(hdc, fBar, label) + SecPx(dpi, 12);
                if (x >= lx && x < lx + tw) {
                    char nm[32], cmd[96];
                    WideCharToMultiByte(CP_UTF8, 0, g_ws[i].name, -1, nm, sizeof(nm), NULL, NULL);
                    snprintf(cmd, sizeof(cmd), "command focus --workspace %s", nm);
                    LeaveCriticalSection(&g_stateLock);
                    ReleaseDC(hwnd, hdc);
                    WsSendText(cmd);
                    return 0;
                }
                lx += tw + SecPx(dpi, 2);
            }
            LeaveCriticalSection(&g_stateLock);
            ReleaseDC(hwnd, hdc);
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void RegisterSecAppBar(SecBarSlot* slot) {
    if (!slot || !slot->hwnd) return;
    APPBARDATA abd;
    ZeroMemory(&abd, sizeof(abd));
    abd.cbSize = sizeof(abd);
    abd.hWnd = slot->hwnd;
    abd.uCallbackMessage = WM_APP_SECBAR_CB;
    SHAppBarMessage(ABM_NEW, &abd);
    PositionSecAppBar(slot);
}

static void UnregisterSecAppBar(HWND hwnd) {
    APPBARDATA abd;
    ZeroMemory(&abd, sizeof(abd));
    abd.cbSize = sizeof(abd);
    abd.hWnd = hwnd;
    SHAppBarMessage(ABM_REMOVE, &abd);
}

static BOOL CALLBACK EnumSecMonProc(HMONITOR hMon, HDC hdcMon, LPRECT lprcMon, LPARAM dwData) {
    (void)hdcMon; (void)lprcMon; (void)dwData;
    MONITORINFO mi; mi.cbSize = sizeof(mi);
    if (GetMonitorInfoW(hMon, &mi) && !(mi.dwFlags & MONITORINFOF_PRIMARY)) {
        if (g_secBarCount < 4) {
            int dpi = GetMonitorDpiValue(hMon);
            int barH = BarHeightForDpi(dpi);
            int x = mi.rcMonitor.left;
            int y = mi.rcMonitor.top;
            int w = mi.rcMonitor.right - mi.rcMonitor.left;
            HWND hSec = CreateWindowExW(
                WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TOPMOST,
                L"OmalikeSecBarWnd", L"OmalikeSecBar",
                WS_POPUP | WS_VISIBLE,
                x, y, w, barH,
                NULL, NULL, g_hInst, NULL);
            if (hSec) {
                SecBarSlot* slot = &g_secBars[g_secBarCount++];
                ZeroMemory(slot, sizeof(*slot));
                slot->hwnd = hSec;
                slot->hMon = hMon;
                slot->monRc = mi.rcMonitor;
                slot->dpi = dpi;
                slot->barH = barH;
                slot->fontBar = CreateFontW(-MulDiv(9, dpi, 72), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                            DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Consolas");
                SetWindowLongPtrW(hSec, GWLP_USERDATA, (LONG_PTR)slot);
                RegisterSecAppBar(slot);
            }
        }
    }
    return TRUE;
}

static void SyncSecondaryBars(void) {
    static int classReg = 0;
    if (!classReg) {
        WNDCLASSEXW wc = { sizeof(wc) };
        wc.lpfnWndProc = SecBarProc;
        wc.hInstance = g_hInst;
        wc.lpszClassName = L"OmalikeSecBarWnd";
        wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
        RegisterClassExW(&wc);
        classReg = 1;
    }
    for (int i = 0; i < g_secBarCount; i++) {
        if (g_secBars[i].hwnd) {
            UnregisterSecAppBar(g_secBars[i].hwnd);
            DestroyWindow(g_secBars[i].hwnd);
        }
        if (g_secBars[i].fontBar) {
            DeleteObject(g_secBars[i].fontBar);
        }
        ZeroMemory(&g_secBars[i], sizeof(g_secBars[i]));
    }
    g_secBarCount = 0;
    g_lastMonCount = GetSystemMetrics(SM_CMONITORS);
    if (g_lastMonCount > 1) {
        EnumDisplayMonitors(NULL, NULL, EnumSecMonProc, 0);
        WsSendText("command wm-redraw");
    }
}

static int g_scratchPinned = 0;
static RECT g_rcScratchPin = {0};
static WNDPROC g_origScratchEditProc = NULL;

static LRESULT CALLBACK ScratchEditSubclassProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_DROPFILES) {
        return SendMessageW(GetParent(hwnd), WM_DROPFILES, wp, lp);
    }
    return CallWindowProcW(g_origScratchEditProc, hwnd, msg, wp, lp);
}

static void AllowElevatedFileDrop(HWND hwnd) {
    ChangeWindowMessageFilterEx(hwnd, WM_DROPFILES, MSGFLT_ALLOW, NULL);
    ChangeWindowMessageFilterEx(hwnd, WM_COPYDATA, MSGFLT_ALLOW, NULL);
    ChangeWindowMessageFilterEx(hwnd, 0x0049, MSGFLT_ALLOW, NULL); // WM_COPYGLOBALDATA
    DragAcceptFiles(hwnd, TRUE);
}

static LRESULT CALLBACK ScratchWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CREATE: {
            AllowElevatedFileDrop(hwnd);
            g_hwndScratchEdit = CreateWindowExW(
                0, L"EDIT", L"",
                WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN,
                Px(10), Px(28), Px(320), Px(220),
                hwnd, (HMENU)ID_SCRATCH_EDIT, g_hInst, NULL);
            if (g_hwndScratchEdit) {
                AllowElevatedFileDrop(g_hwndScratchEdit);
                g_origScratchEditProc = (WNDPROC)SetWindowLongPtrW(g_hwndScratchEdit, GWLP_WNDPROC, (LONG_PTR)ScratchEditSubclassProc);
            }
            if (g_fontBar) SendMessageW(g_hwndScratchEdit, WM_SETFONT, (WPARAM)g_fontBar, TRUE);
            wchar_t spath[MAX_PATH];
            wsprintfW(spath, L"%s\\scratchpad.txt", g_configDir);
            HANDLE hf = CreateFileW(spath, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
            if (hf != INVALID_HANDLE_VALUE) {
                DWORD sz = GetFileSize(hf, NULL);
                if (sz > 0 && sz < 65536) {
                    char* buf = (char*)calloc(1, sz + 1);
                    DWORD rd = 0;
                    if (buf && ReadFile(hf, buf, sz, &rd, NULL)) {
                        int wlen = MultiByteToWideChar(CP_UTF8, 0, buf, (int)rd, NULL, 0);
                        if (wlen > 0) {
                            wchar_t* wbuf = (wchar_t*)calloc(wlen + 1, sizeof(wchar_t));
                            if (wbuf) {
                                MultiByteToWideChar(CP_UTF8, 0, buf, (int)rd, wbuf, wlen);
                                SetWindowTextW(g_hwndScratchEdit, wbuf);
                                free(wbuf);
                            }
                        }
                    }
                    free(buf);
                }
                CloseHandle(hf);
            }
            return 0;
        }
        case WM_COMMAND:
            if (LOWORD(wp) == ID_SCRATCH_EDIT && HIWORD(wp) == EN_CHANGE) {
                int len = GetWindowTextLengthW(g_hwndScratchEdit);
                if (len >= 0 && len < 32768) {
                    wchar_t* wbuf = (wchar_t*)calloc(len + 1, sizeof(wchar_t));
                    if (wbuf) {
                        GetWindowTextW(g_hwndScratchEdit, wbuf, len + 1);
                        int ulen = WideCharToMultiByte(CP_UTF8, 0, wbuf, len, NULL, 0, NULL, NULL);
                        char* ubuf = (char*)calloc(ulen + 1, 1);
                        if (ubuf) {
                            WideCharToMultiByte(CP_UTF8, 0, wbuf, len, ubuf, ulen, NULL, NULL);
                            wchar_t spath[MAX_PATH];
                            wsprintfW(spath, L"%s\\scratchpad.txt", g_configDir);
                            HANDLE hf = CreateFileW(spath, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
                            if (hf != INVALID_HANDLE_VALUE) {
                                DWORD wr = 0;
                                WriteFile(hf, ubuf, (DWORD)ulen, &wr, NULL);
                                CloseHandle(hf);
                            }
                            free(ubuf);
                        }
                        free(wbuf);
                    }
                }
            }
            return 0;
        case WM_DROPFILES: {
            HDROP hDrop = (HDROP)wp;
            UINT count = DragQueryFileW(hDrop, 0xFFFFFFFF, NULL, 0);
            for (UINT i = 0; i < count; i++) {
                wchar_t fpath[MAX_PATH];
                if (DragQueryFileW(hDrop, i, fpath, MAX_PATH) > 0) {
                    int len = GetWindowTextLengthW(g_hwndScratchEdit);
                    SendMessageW(g_hwndScratchEdit, EM_SETSEL, len, len);
                    if (len > 0) SendMessageW(g_hwndScratchEdit, EM_REPLACESEL, TRUE, (LPARAM)L"\r\n");
                    SendMessageW(g_hwndScratchEdit, EM_REPLACESEL, TRUE, (LPARAM)fpath);
                }
            }
            DragFinish(hDrop);
            return 0;
        }
        case WM_CTLCOLOREDIT: {
            HDC hdc = (HDC)wp;
            SetTextColor(hdc, COL_FG);
            SetBkColor(hdc, COL_CARD);
            return (LRESULT)g_brCard;
        }
        case WM_LBUTTONDOWN: {
            POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
            if (PtInRect(&g_rcScratchPin, pt)) {
                g_scratchPinned = !g_scratchPinned;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc; GetClientRect(hwnd, &rc);
            FillRect(hdc, &rc, g_brBg);
            HPEN oldP = (HPEN)SelectObject(hdc, g_penAccent);
            HBRUSH oldBr = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
            Rectangle(hdc, 0, 0, rc.right, rc.bottom);
            SelectObject(hdc, oldBr);
            SelectObject(hdc, oldP);
            RECT hr = { Px(10), Px(5), rc.right - Px(86), Px(24) };
            DrawTextCell(hdc, g_fontBar, L"SCRATCHPAD  (drop files)", &hr, COL_ACCENT, DT_LEFT);
            // Pin checkbox
            RECT pinR = { rc.right - Px(78), Px(4), rc.right - Px(8), Px(23) };
            g_rcScratchPin = pinR;
            RECT boxR = { pinR.left + Px(2), pinR.top + Px(3), pinR.left + Px(15), pinR.top + Px(16) };
            FillRoundBox(hdc, &boxR, Px(3), g_scratchPinned ? COL_CYAN : COL_CARD,
                         g_scratchPinned ? COL_CYAN : COL_BORDER, Px(1));
            if (g_scratchPinned) {
                DrawTextCell(hdc, g_fontSub, L"\u2713", &boxR, COL_BG, DT_CENTER);
            }
            RECT lblR = { boxR.right + Px(4), pinR.top, pinR.right, pinR.bottom };
            DrawTextCell(hdc, g_fontSub, L"Keep open", &lblR, g_scratchPinned ? COL_CYAN : COL_MUTED2, DT_LEFT);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_TIMER:
            if (wp == TIMER_SCRATCH_HIDE && g_scratchVisible) {
                if (g_scratchPinned) return 0;
                POINT cur; GetCursorPos(&cur);
                POINT local = cur;
                ScreenToClient(g_hwndBar, &local);
                RECT src; GetWindowRect(hwnd, &src);
                HWND fg = GetForegroundWindow();
                if (!PtInRect(&g_rcApps, local) && !PtInRect(&src, cur) && fg != hwnd) {
                    ShowWindow(hwnd, SW_HIDE);
                    g_scratchVisible = 0;
                    KillTimer(hwnd, TIMER_SCRATCH_HIDE);
                }
            }
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void EnsureScratchpadCreated(void) {
    if (g_hwndScratch) return;
    WNDCLASSEXW wc = { sizeof(wc) };
    wc.lpfnWndProc = ScratchWndProc;
    wc.hInstance = g_hInst;
    wc.lpszClassName = L"OmalikeScratchpad";
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = g_brBg;
    RegisterClassExW(&wc);
    g_hwndScratch = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
        L"OmalikeScratchpad", L"Scratchpad",
        WS_POPUP,
        0, 0, Px(340), Px(260),
        NULL, NULL, g_hInst, NULL);
}

static void ShowScratchpadAtApps(void) {
    EnsureScratchpadCreated();
    if (!g_hwndScratch) return;
    RECT br; GetWindowRect(g_hwndBar, &br);
    int sw = Px(340), sh = Px(260);
    int x = br.left + (g_rcApps.left + g_rcApps.right - sw) / 2;
    if (x < br.left) x = br.left;
    int y = br.bottom;
    SetWindowPos(g_hwndScratch, HWND_TOPMOST, x, y, sw, sh, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    g_scratchVisible = 1;
    SetTimer(g_hwndScratch, TIMER_SCRATCH_HIDE, 250, NULL);
}

static LRESULT CALLBACK TopBarProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CREATE: {
            RegisterAppBar(hwnd);
            AddClipboardFormatListener(hwnd);
            g_hBrightNotify = RegisterPowerSettingNotification(hwnd, &GUID_VIDEO_BRIGHTNESS_NOTIFY, DEVICE_NOTIFY_WINDOW_HANDLE);
            g_fgHook = SetWinEventHook(
                EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND,
                NULL, TaskbarJumpWinEventProc, 0, 0,
                WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
            SYSTEM_POWER_STATUS sps;
            int onBat = (GetSystemPowerStatus(&sps) && sps.ACLineStatus == 0) ? 1 : 0;
            g_statsTimerOnBat = onBat;
            if (onBat) SetIdleTimer(hwnd, TIMER_STATS, 3000, 1000);
            else       SetIdleTimer(hwnd, TIMER_STATS, 1000, 500);
            SetIdleTimer(hwnd, TIMER_HOTBAR, 200, 150);
            SetIdleTimer(hwnd, TIMER_START_WATCH, 200, 150);
            return 0;
        }

        case WM_CLIPBOARDUPDATE:
            ClipboardCaptureCurrent();
            return 0;

        case WM_TIMER:
            if (wp == TIMER_STATS) {
                SyncOpenDisplayCursorState();
                int mc = GetSystemMetrics(SM_CMONITORS);
                if (mc != g_lastMonCount) SyncSecondaryBars();
                if (!g_barFullscreen) {
                    SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
                }
                if (UpdateSystemStats()) InvalidateTopBar();
                for (int i = 0; i < g_secBarCount; i++) {
                    if (g_secBars[i].hwnd) {
                        if (!g_secBars[i].fullscreen) {
                            SetWindowPos(g_secBars[i].hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
                        }
                        InvalidateRect(g_secBars[i].hwnd, NULL, FALSE);
                    }
                }
            } else if (wp == TIMER_HOTBAR) {
                CheckAndHealStuckModifiers();
                // Native elevated focus-follows-cursor (only when cursor actually moves, never steals from popups/menus)
                {
                    static POINT s_lastHoverPt = { -99999, -99999 };
                    static HWND s_lastHoverHwnd = NULL;
                    POINT hPt;
                    int anyBtn = ((GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0) ||
                                 ((GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0);
                    if (!anyBtn && !g_ctrlVisible && !g_expVisible && !g_scratchVisible && !g_dispVisible && !g_hwndToolsMenu &&
                        GetCursorPos(&hPt) && (hPt.x != s_lastHoverPt.x || hPt.y != s_lastHoverPt.y)) {
                        s_lastHoverPt = hPt;
                        if (!IsPointInTaskbar(hPt)) {
                            HWND hUnder = WindowFromPoint(hPt);
                            HWND hRoot = hUnder ? GetAncestor(hUnder, GA_ROOT) : NULL;
                            if (hRoot && hRoot != s_lastHoverHwnd && hRoot != GetForegroundWindow() &&
                                IsWindowVisible(hRoot) && !IsIconic(hRoot)) {
                                DWORD pid = 0;
                                GetWindowThreadProcessId(hRoot, &pid);
                                if (pid != 0 && pid != GetCurrentProcessId()) {
                                    LONG ex = GetWindowLongW(hRoot, GWL_EXSTYLE);
                                    wchar_t cls[64] = {0};
                                    GetClassNameW(hRoot, cls, 64);
                                    int skip = ((ex & (WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE)) != 0) ||
                                               wcscmp(cls, L"Shell_TrayWnd") == 0 ||
                                               wcscmp(cls, L"Shell_SecondaryTrayWnd") == 0 ||
                                               wcscmp(cls, L"Progman") == 0 ||
                                               wcscmp(cls, L"WorkerW") == 0 ||
                                               wcscmp(cls, L"#32768") == 0 ||
                                               wcscmp(cls, L"Windows.UI.Core.CoreWindow") == 0;
                                    if (!skip) {
                                        s_lastHoverHwnd = hRoot;
                                        ForceForegroundWindow(hRoot);
                                    }
                                }
                            } else if (hRoot) {
                                s_lastHoverHwnd = hRoot;
                            }
                        }
                    }
                }
                // Vivid Brightness fallback poll (WM_POWERBROADCAST handles instant <1ms response)
                HandleHardwareBrightnessChange(GetHardwareBrightnessPct());
                // Auto AC / Battery power plan (zero powercfg.exe subprocess!)
                DWORD now = GetTickCount();
                if (g_toolAutoPower && (now - g_lastPowerCheck >= 2500)) {
                    g_lastPowerCheck = now;
                    SYSTEM_POWER_STATUS sps;
                    if (GetSystemPowerStatus(&sps) && sps.ACLineStatus != 255 && sps.ACLineStatus != g_lastAcLine) {
                        g_lastAcLine = sps.ACLineStatus;
                        SetPowerScheme(sps.ACLineStatus == 1 ? &GUID_HIGH_PERF : &GUID_BALANCED);
                    }
                }
                // Win+drag cross-monitor detection: move window as soon as cursor touches another monitor
                {
                    int lbtn = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
                    if (lbtn) {
                        if (!g_dragWinHwnd) {
                            int winHeld = ((GetAsyncKeyState(VK_LWIN) & 0x8000) != 0) || ((GetAsyncKeyState(VK_RWIN) & 0x8000) != 0);
                            if (winHeld) {
                                HWND fg = GetForegroundWindow();
                                if (fg && fg != g_hwndBar && fg != g_hwndExpose && fg != g_hwndCtrl && fg != g_hwndScratch) {
                                    g_dragWinHwnd = fg;
                                    g_dragStartMon = MonitorFromWindow(fg, MONITOR_DEFAULTTONEAREST);
                                }
                            }
                        } else {
                            POINT curPt;
                            if (GetCursorPos(&curPt)) {
                                HMONITOR curMon = MonitorFromPoint(curPt, MONITOR_DEFAULTTONEAREST);
                                if (curMon && g_dragStartMon && curMon != g_dragStartMon) {
                                    MONITORINFO mi0; mi0.cbSize = sizeof(mi0);
                                    MONITORINFO mi1; mi1.cbSize = sizeof(mi1);
                                    if (GetMonitorInfoW(g_dragStartMon, &mi0) && GetMonitorInfoW(curMon, &mi1)) {
                                        int cx0 = (mi0.rcMonitor.left + mi0.rcMonitor.right) / 2;
                                        int cy0 = (mi0.rcMonitor.top + mi0.rcMonitor.bottom) / 2;
                                        int cx1 = (mi1.rcMonitor.left + mi1.rcMonitor.right) / 2;
                                        int cy1 = (mi1.rcMonitor.top + mi1.rcMonitor.bottom) / 2;
                                        int dx = cx1 - cx0, dy = cy1 - cy0;
                                        const char* dir = (abs(dx) >= abs(dy))
                                            ? (dx > 0 ? "right" : "left")
                                            : (dy > 0 ? "down" : "up");
                                        char cmd[96];
                                        snprintf(cmd, sizeof(cmd), "command move --workspace-in-direction %s", dir);
                                        WsSendText(cmd);
                                        g_dragStartMon = curMon;
                                    }
                                }
                            }
                        }
                    } else {
                        g_dragWinHwnd = NULL;
                        g_dragStartMon = NULL;
                    }
                }
                // Top-center hotzone dwell trigger for Scratchpad (skip MonitorFromPoint when far from top)
                if (!g_toolHotbar) { g_dwellStart = 0; return 0; }
                POINT pt;
                if (GetCursorPos(&pt)) {
                    if (pt.y > 16) {
                        g_dwellStart = 0;
                    } else {
                        HMONITOR hm = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
                        MONITORINFO mi; mi.cbSize = sizeof(mi);
                        if (GetMonitorInfoW(hm, &mi)) {
                            int mw = mi.rcMonitor.right - mi.rcMonitor.left;
                            int midMin = mi.rcMonitor.left + (int)(mw * 0.35);
                            int midMax = mi.rcMonitor.left + (int)(mw * 0.65);
                            int inZone = (pt.y <= mi.rcMonitor.top + 8 && pt.x >= midMin && pt.x <= midMax);
                            if (inZone) {
                                if (g_dwellStart == 0) g_dwellStart = now;
                                else if ((now - g_dwellStart >= 180) && (now - g_lastHotbar >= 1200)) {
                                    g_lastHotbar = now;
                                    g_dwellStart = 0;
                                    ShowScratchpadAtApps();
                                }
                            } else {
                                g_dwellStart = 0;
                            }
                        }
                    }
                }
            } else if (wp == TIMER_START_WATCH) {
                if (!g_toolStartExpose) {
                    if (g_expVisible && g_expAutoShown) HideExpose();
                    return 0;
                }
                static HWND s_lastFg = NULL;
                static int s_lastFgIsStart = 0;
                static int s_lastFgIsSelf = 0;
                HWND fg = GetForegroundWindow();
                int isStart = s_lastFgIsStart;
                int isSelf = s_lastFgIsSelf;
                if (fg != s_lastFg) {
                    s_lastFg = fg;
                    isStart = 0;
                    isSelf = 0;
                    if (fg) {
                        DWORD pid = 0;
                        GetWindowThreadProcessId(fg, &pid);
                        if (pid == GetCurrentProcessId()) {
                            isSelf = 1;
                        } else if (pid != 0) {
                            HANDLE hp = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
                            if (hp) {
                                wchar_t path[MAX_PATH];
                                DWORD sz = MAX_PATH;
                                if (QueryFullProcessImageNameW(hp, 0, path, &sz)) {
                                    const wchar_t* base = wcsrchr(path, L'\\');
                                    base = base ? base + 1 : path;
                                    if (_wcsicmp(base, L"StartMenuExperienceHost.exe") == 0 ||
                                        _wcsicmp(base, L"SearchHost.exe") == 0) {
                                        isStart = 1;
                                    }
                                }
                                CloseHandle(hp);
                            }
                        }
                    }
                    s_lastFgIsStart = isStart;
                    s_lastFgIsSelf = isSelf;
                }
                if (isStart && !g_expVisible) {
                    ShowExpose(1);
                } else if (!isStart && g_expVisible && g_expAutoShown && !isSelf) {
                    HideExpose();
                }
            }
            return 0;

        case WM_APP_WS_UPDATED:
            InvalidateTopBar();
            return 0;

        case WM_APP_NET_UPDATED:
            InvalidateTopBar();
            if (g_quickVisible && g_hwndQuick) InvalidateRect(g_hwndQuick, NULL, FALSE);
            if (!g_trimmedAfterBoot) {
                g_trimmedAfterBoot = 1;
                TrimWorkingSet();
            }
            return 0;

        case WM_APP_MEDIA_UPDATED:
            InvalidateTopBar();
            if (g_mediaVisible && g_hwndMedia) InvalidateRect(g_hwndMedia, NULL, FALSE);
            return 0;

        case WM_APP_TOGGLE_CTRL:
            ToggleControl();
            return 0;

        case WM_APP_OPEN_CTRL_PAGE: {
            int pg = (int)wp;
            int tab = 0, mode = 0;
            if (pg == 1)      { tab = 0; mode = 1; } // Power
            else if (pg == 2) { tab = 2; mode = 1; } // Display
            else if (pg == 3) { tab = 1; mode = 1; } // Fans
            else if (pg == 4) { tab = 4; mode = 1; } // System (Taskbar/Vantage)
            else if (pg == 5) { tab = 4; mode = 1; } // Session (inside System)
            else if (pg == 6) { tab = 5; mode = 1; } // Tools
            else              { tab = 0; mode = 0; } // Default root -> group-pick
            if (g_ctrlVisible && g_ctrlTab == tab && g_ctrlMode == mode) {
                HideControl();
            } else {
                g_ctrlTab = tab;
                g_ctrlMode = mode;
                g_ctrlSel = 0;
                g_ctrlHoverTab = -1;
                g_ctrlHoverItem = -1;
                g_ctrlVisible = 1;
                ResizeControlForPage();
                ShowWindow(g_hwndCtrl, SW_SHOW);
                SetForegroundWindow(g_hwndCtrl);
                SetFocus(g_hwndCtrl);
            }
            return 0;
        }

        case WM_APP_TOGGLE_EXPOSE:
            ToggleExpose();
            return 0;

        case WM_APP_TOGGLE_TERM:
            if (g_toolTermSwitcher) ToggleTermSwitcher();
            return 0;

        case WM_APP_TOGGLE_BAT:
            ToggleBatteryFlyout();
            return 0;

        case WM_APP_TOGGLE_CLIP:
            ToggleClipboardPicker();
            return 0;

        case WM_APP_TOGGLE_EMOJI:
            ToggleEmojiPicker();
            return 0;

        case WM_APP_PIN_CLIP:
            PinClipboardImage();
            return 0;

        case WM_APP_OCR_CLIP:
            OcrClipboardImage();
            return 0;

        case WM_DISPLAYCHANGE:
            ResetDdcCache();
            SetAppBarPos(hwnd);
            SyncSecondaryBars();
            RefreshDisplayPopupIfVisible();
            InvalidateTopBar();
            return 0;

        case WM_APP_QUIT:
            QuitAll();
            return 0;

        case WM_APP_BAR_CB:
            if (wp == ABN_POSCHANGED) SetAppBarPos(hwnd);
            else if (wp == ABN_FULLSCREENAPP) {
                g_barFullscreen = (lp != 0) ? 1 : 0;
                SetWindowPos(hwnd, g_barFullscreen ? HWND_BOTTOM : HWND_TOPMOST,
                             0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            }
            return 0;

        case WM_POWERBROADCAST:
            if (wp == PBT_POWERSETTINGCHANGE && lp) {
                POWERBROADCAST_SETTING* pbs = (POWERBROADCAST_SETTING*)lp;
                if (IsEqualGUID(&pbs->PowerSetting, &GUID_VIDEO_BRIGHTNESS_NOTIFY) && pbs->DataLength >= sizeof(DWORD)) {
                    HandleHardwareBrightnessChange((int)(*(DWORD*)pbs->Data));
                }
            }
            return TRUE;

        case WM_APP_HEAL_MODS:
            CheckAndHealStuckModifiers();
            return 0;

        case WM_APP_VIVID_STEP: {
            int dir = (int)wp;
            int contrary = (int)lp;
            AdjustBrightnessEx(dir > 0 ? 10 : -10, contrary);
            RefreshDisplayPopupIfVisible();
            return 0;
        }

        case WM_APP_WIN_NUM: {
            int wsNum = (int)wp;
            int moveWin = (int)lp;
            if (wsNum >= 1 && wsNum <= 10) {
                char cmd[96];
                if (moveWin) {
                    snprintf(cmd, sizeof(cmd), "command move --workspace %d", wsNum);
                    if (!WsSendText(cmd)) {
                        wchar_t args[96];
                        wsprintfW(args, L"command move --workspace %d", wsNum);
                        LaunchHidden(L"C:\\Program Files\\glzr.io\\GlazeWM\\cli\\glazewm.exe", args);
                    }
                }
                snprintf(cmd, sizeof(cmd), "command focus --workspace %d", wsNum);
                if (WsSendText(cmd)) {
                    WsSendText("query workspaces");
                } else {
                    wchar_t args[96];
                    wsprintfW(args, L"command focus --workspace %d", wsNum);
                    LaunchHidden(L"C:\\Program Files\\glzr.io\\GlazeWM\\cli\\glazewm.exe", args);
                }
            }
            return 0;
        }

        case WM_APP_TRAY:
            if (LOWORD(lp) == WM_LBUTTONUP) {
                ToggleControl();
            } else if (LOWORD(lp) == WM_RBUTTONUP) {
                POINT pt;
                GetCursorPos(&pt);
                HMENU menu = CreatePopupMenu();
                AppendMenuW(menu, MF_STRING, ID_TRAY_OPEN, L"Open Control (Win+Shift+O)");
                AppendMenuW(menu, MF_STRING, ID_TRAY_QUIT, L"Quit T480s Control");
                SetForegroundWindow(hwnd);
                UINT cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY, pt.x, pt.y, 0, hwnd, NULL);
                DestroyMenu(menu);
                if (cmd == ID_TRAY_OPEN) ShowControl();
                else if (cmd == ID_TRAY_QUIT) QuitAll();
            }
            return 0;

        case WM_MOUSEMOVE: {
            int x = (short)LOWORD(lp), y = (short)HIWORD(lp);
            const char* id = BarHitTest(x, y);
            if (strcmp(id, g_hoverId) != 0) {
                lstrcpynA(g_hoverId, id, sizeof(g_hoverId));
                ParseHoverState(g_hoverId);
                if (strcmp(id, "apps") == 0) ShowScratchpadAtApps();
                InvalidateTopBar();
                TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
                TrackMouseEvent(&tme);
            }
            SetCursor(LoadCursorW(NULL, id[0] ? IDC_HAND : IDC_ARROW));
            return 0;
        }

        case WM_MOUSELEAVE:
            if (g_hoverId[0]) {
                g_hoverId[0] = '\0';
                g_hoverKind = HOV_NONE;
                g_hoverIdx = -1;
                InvalidateTopBar();
            }
            return 0;

        case WM_MOUSEWHEEL: {
            POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
            ScreenToClient(hwnd, &pt);
            if (PtInRect(&g_rcTopVol, pt)) {
                int delta = GET_WHEEL_DELTA_WPARAM(wp);
                AudioStepVolume(delta > 0 ? 4 : -4);
                return 0;
            }
            break;
        }

        case WM_RBUTTONDOWN: {
            int x = (short)LOWORD(lp), y = (short)HIWORD(lp);
            const char* id = BarHitTest(x, y);
            if (strcmp(id, "media") == 0) {
                SendMediaKey(VK_MEDIA_PLAY_PAUSE);
                RefreshMediaDelayedAsync(280);
            } else if (strcmp(id, "vol") == 0) {
                ToggleQuickFlyout();
            } else if (strcmp(id, "net") == 0) {
                ShellOpen(L"ms-settings:network-wifi", NULL, NULL);
            } else if (strcmp(id, "bat") == 0) {
                HideBatteryFlyout();
                PostMessageW(hwnd, WM_APP_OPEN_CTRL_PAGE, 1, 0);
            } else if (strcmp(id, "menu") == 0) {
                ShowToolsQuickMenu(hwnd, &g_rcMenu);
            } else if (strcmp(id, "apps") == 0) {
                ShowToolsQuickMenu(hwnd, &g_rcApps);
            } else if (strcmp(id, "tools") == 0) {
                ShowToolsQuickMenu(hwnd, &g_rcTools);
            } else if (strcmp(id, "od") == 0) {
                ShowOpenDisplayMenu(hwnd);
            }
            return 0;
        }

        case WM_LBUTTONDOWN: {
            int x = (short)LOWORD(lp), y = (short)HIWORD(lp);
            const char* id = BarHitTest(x, y);
            if (strcmp(id, "menu") == 0 || strcmp(id, "ctrl") == 0) {
                ToggleControl();
            } else if (strcmp(id, "tools") == 0) {
                ShowToolsQuickMenu(hwnd, &g_rcTools);
            } else if (strcmp(id, "od") == 0) {
                ToggleDisplayPopup(hwnd);
            } else if (strcmp(id, "apps") == 0) {
                ToggleExpose();
            } else if (strcmp(id, "cpu") == 0) {
                ToggleProcMon(0);
            } else if (strcmp(id, "mem") == 0) {
                ToggleProcMon(1);
            } else if (strcmp(id, "bat") == 0) {
                ToggleBatteryFlyout();
            } else if (strcmp(id, "clock") == 0) {
                ToggleCalendarPopup();
            } else if (strcmp(id, "media") == 0) {
                ToggleMediaPopup();
            } else if (strcmp(id, "vol") == 0) {
                AudioToggleMute();
            } else if (strcmp(id, "net") == 0) {
                ToggleWarpAsync();
            } else if (strcmp(id, "focus") == 0) {
                int locked = 0;
                EnterCriticalSection(&g_stateLock);
                locked = g_focusLocked;
                LeaveCriticalSection(&g_stateLock);
                wchar_t exe[MAX_PATH];
                wsprintfW(exe, L"%s\\focus-lock.exe", g_configDir);
                LaunchHidden(exe, locked ? L"stop" : L"prompt");
            } else if (strncmp(id, "ws:", 3) == 0) {
                char cmd[96];
                snprintf(cmd, sizeof(cmd), "command focus --workspace %s", id + 3);
                if (WsSendText(cmd)) {
                    WsSendText("query workspaces");
                } else {
                    // Fallback only if WS disconnected
                    wchar_t wname[32];
                    Utf8ToWide(id + 3, -1, wname, 32);
                    wchar_t args[96];
                    wsprintfW(args, L"command focus --workspace %s", wname);
                    LaunchHidden(L"C:\\Program Files\\glzr.io\\GlazeWM\\cli\\glazewm.exe", args);
                }
            } else if (strncmp(id, "ext:", 4) == 0) {
                int idx = atoi(id + 4);
                HANDLE ht = CreateThread(NULL, 0, ExtClickThreadProc, (LPVOID)(INT_PTR)idx, 0, NULL);
                if (ht) CloseHandle(ht);
            }
            return 0;
        }

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            PaintTopBar(hwnd, hdc);
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_ERASEBKGND:
            return 1;

        case WM_DESTROY:
            if (g_fgHook) { UnhookWinEvent(g_fgHook); g_fgHook = NULL; }
            RemoveClipboardFormatListener(hwnd);
            if (g_hBrightNotify) { UnregisterPowerSettingNotification(g_hBrightNotify); g_hBrightNotify = NULL; }
            if (g_hwndVividOsd) { DestroyWindow(g_hwndVividOsd); g_hwndVividOsd = NULL; }
            KillTimer(hwnd, TIMER_STATS);
            KillTimer(hwnd, TIMER_HOTBAR);
            KillTimer(hwnd, TIMER_START_WATCH);
            UnregisterAppBar(hwnd);
            PostQuitMessage(0);
            return 0;
    }
    if (g_msgTaskbarCreated != 0 && msg == g_msgTaskbarCreated) {
        g_appBarReg = 0;
        RegisterAppBar(hwnd);
        g_trayAdded = 0;
        AddTrayIcon(hwnd);
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// ---------------- Control Popup (T480s Control - G-Helper Style) ----------------
typedef struct {
    const wchar_t* key;
    const wchar_t* label;
    const wchar_t* hint;
    int subMenu; // reserved (-1 = action)
    int actionId;
} CtrlItem;

typedef struct {
    const wchar_t* key;
    const wchar_t* shortName;
    const wchar_t* title;
    const CtrlItem* items;
    int count;
} CtrlPage;

enum {
    ACT_NONE = 0,
    ACT_TRANSP, ACT_FOCUSLOCK, ACT_EXPOSE,
    ACT_TERM_SWITCH, ACT_TABACRITTY, ACT_TABACRITTY_ADMIN,
    ACT_CLIPBOARD, ACT_EMOJI, ACT_OCR, ACT_PIN, ACT_BATTERY,
    ACT_PWR_SAVER, ACT_PWR_BAL, ACT_PWR_HIGH,
    ACT_BRI_UP, ACT_BRI_DN, ACT_NIGHT, ACT_MON_PANEL, ACT_DISPLAY_SETTINGS, ACT_BRIGHT_BOOST,
    ACT_FAN_BIOS, ACT_FAN_AUTO, ACT_FAN_QUIET, ACT_FAN_COOL, ACT_FAN_LVL_DN, ACT_FAN_LVL_UP, ACT_FAN_MAX, ACT_FAN_APP, ACT_THROTTLE,
    ACT_TASKBAR, ACT_VANTAGE_OFF, ACT_VANTAGE_ON, ACT_RESTART_ADMIN, ACT_UNSTICK_KEYS,
    ACT_LOCK, ACT_SLEEP, ACT_RESTART, ACT_POWEROFF,
    ACT_TOOL_TERM, ACT_TOOL_START, ACT_TOOL_HOTBAR, ACT_TOOL_AUTOPWR, ACT_TOOL_EXT, ACT_TOOL_NO_TURBO, ACT_TOOL_UNSTICK
};

static const CtrlItem g_pagePower[] = {
    { L"1", L"Power Saver",      L"quiet",   -1, ACT_PWR_SAVER },
    { L"2", L"Balanced",         L"default", -1, ACT_PWR_BAL },
    { L"3", L"High Performance", L"max",     -1, ACT_PWR_HIGH },
    { L"4", L"Lock",             L"Win+L",   -1, ACT_LOCK },
    { L"5", L"Suspend",          L"sleep",   -1, ACT_SLEEP }
};
static const CtrlItem g_pageFans[] = {
    { L"1", L"BIOS (Auto)",     L"EC",     -1, ACT_FAN_BIOS },
    { L"2", L"Smart",           L"curve",  -1, ACT_FAN_AUTO },
    { L"3", L"Smart 1 (Quiet)", L"mode 1", -1, ACT_FAN_QUIET },
    { L"4", L"Smart 2 (Cool)",  L"mode 2", -1, ACT_FAN_COOL },
    { L"5", L"Max (Level 7)",   L"full",   -1, ACT_FAN_MAX },
    { L"6", L"Open TPFanCtrl2", L"app",    -1, ACT_FAN_APP },
    { L"7", L"ThrottleStop",    L"CPU",    -1, ACT_THROTTLE }
};
static const CtrlItem g_pageDisplay[] = {
    { L"1", L"Brightness & Monitor",     L"slider",   -1, ACT_MON_PANEL },
    { L"2", L"Night Light",              L"toggle",   -1, ACT_NIGHT },
    { L"3", L"Transparency",             L"toggle",   -1, ACT_TRANSP },
    { L"4", L"Display Settings",         L"system",   -1, ACT_DISPLAY_SETTINGS },
    { L"5", L"Brightness Boost (Gamma)", L"fake HDR", -1, ACT_BRIGHT_BOOST }
};
static const CtrlItem g_pageApps[] = {
    { L"1", L"All Apps",            L"expose",        -1, ACT_EXPOSE },
    { L"2", L"Terminal Switcher",   L"Win+Alt+Enter", -1, ACT_TERM_SWITCH },
    { L"3", L"Tabacritty",          L"shell",         -1, ACT_TABACRITTY },
    { L"4", L"Tabacritty (Admin)",  L"UAC",           -1, ACT_TABACRITTY_ADMIN },
    { L"5", L"Focus Lock",          L"25m",           -1, ACT_FOCUSLOCK },
    { L"6", L"Clipboard History",   L"Win+Shift+V",   -1, ACT_CLIPBOARD },
    { L"7", L"Emoji & Glyphs",      L"picker",        -1, ACT_EMOJI },
    { L"8", L"OCR Clipboard Image", L"text",          -1, ACT_OCR },
    { L"9", L"Pin Clipboard Image", L"float",         -1, ACT_PIN },
    { L"0", L"Battery & Fan Health",L"flyout",        -1, ACT_BATTERY }
};
static const CtrlItem g_pageSystem[] = {
    { L"1", L"Toggle Taskbar",   L"Win+B", -1, ACT_TASKBAR },
    { L"2", L"Disable Vantage",  L"Admin", -1, ACT_VANTAGE_OFF },
    { L"3", L"Restore Vantage",  L"Admin", -1, ACT_VANTAGE_ON },
    { L"4", L"Restart as Admin", L"UAC",   -1, ACT_RESTART_ADMIN },
    { L"5", L"Unstick Shift / Mods", L"keys", -1, ACT_UNSTICK_KEYS },
    { L"6", L"Restart",          L"now",   -1, ACT_RESTART },
    { L"7", L"Power off",        L"now",   -1, ACT_POWEROFF }
};
static const CtrlItem g_pageTools[] = {
    { L"1", L"Terminal Switcher",       L"", -1, ACT_TOOL_TERM },
    { L"2", L"Start Menu Expose",       L"", -1, ACT_TOOL_START },
    { L"3", L"Top-Center Hotbar",       L"", -1, ACT_TOOL_HOTBAR },
    { L"4", L"Auto AC/DC Power",        L"", -1, ACT_TOOL_AUTOPWR },
    { L"5", L"Bar Extensions",          L"", -1, ACT_TOOL_EXT },
    { L"6", L"Disable Turbo (AC 99%)",  L"", -1, ACT_TOOL_NO_TURBO },
    { L"7", L"Brightness Boost (Gamma)",L"", -1, ACT_BRIGHT_BOOST },
    { L"8", L"Auto-Unstick Shift/Mods", L"", -1, ACT_TOOL_UNSTICK }
};

static const CtrlPage g_pages[CTRL_TAB_COUNT] = {
    { L"1", L"Power",   L"Power & Session",            g_pagePower,   5 },
    { L"2", L"Fans",    L"Fans \u00B7 ThinkPad T480s", g_pageFans,    7 },
    { L"3", L"Display", L"Display & Appearance",       g_pageDisplay, 5 },
    { L"4", L"Apps",    L"Apps & Tools",               g_pageApps,   10 },
    { L"5", L"System",  L"System & Services",          g_pageSystem,  7 },
    { L"6", L"Tools",   L"Tools (Enable / Disable)",   g_pageTools,   8 }
};

static void RefreshControlStatus(void) {
    // 0. Live Night Light status (CloudStore registry binary read)
    g_ctrlNightLightOn = IsNightLightOn();

    // 1. Live AC / Battery status (only when Control opens or updates)
    SYSTEM_POWER_STATUS sps;
    if (GetSystemPowerStatus(&sps)) {
        g_ctrlOnAc = (sps.ACLineStatus == 1);
        g_ctrlBatPct = (sps.BatteryLifePercent <= 100) ? (int)sps.BatteryLifePercent : g_batPct;
        g_ctrlBatCharging = ((sps.BatteryFlag & 8) != 0);
    }

    // 2. Active Windows power scheme
    GUID* pActive = NULL;
    g_ctrlPowerScheme = -1;
    if (PowerGetActiveScheme(NULL, &pActive) == ERROR_SUCCESS && pActive) {
        if (IsEqualGUID(pActive, &GUID_SAVER)) g_ctrlPowerScheme = 0;
        else if (IsEqualGUID(pActive, &GUID_BALANCED)) g_ctrlPowerScheme = 1;
        else if (IsEqualGUID(pActive, &GUID_HIGH_PERF)) g_ctrlPowerScheme = 2;
        LocalFree(pActive);
    }
    g_toolNoTurboAc = ReadNoTurboAcState();

    // 3. Read TPFanControl.ini only if modified since last read (stack buffer, zero malloc)
    static FILETIME s_iniLastWrite = {0, 0};
    static wchar_t s_iniPath[MAX_PATH] = L"";
    wchar_t exe[MAX_PATH];
    if (FindTPFanControl(exe, MAX_PATH)) {
        wchar_t ini[MAX_PATH];
        lstrcpynW(ini, exe, MAX_PATH);
        wchar_t* sl = wcsrchr(ini, L'\\');
        if (sl) lstrcpynW(sl + 1, L"TPFanControl.ini", MAX_PATH - (int)(sl + 1 - ini));
        WIN32_FILE_ATTRIBUTE_DATA fad;
        if (GetFileAttributesExW(ini, GetFileExInfoStandard, &fad)) {
            if (lstrcmpiW(ini, s_iniPath) == 0 &&
                fad.ftLastWriteTime.dwLowDateTime == s_iniLastWrite.dwLowDateTime &&
                fad.ftLastWriteTime.dwHighDateTime == s_iniLastWrite.dwHighDateTime) {
                return;
            }
            HANDLE hf = CreateFileW(ini, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
            if (hf != INVALID_HANDLE_VALUE) {
                DWORD sz = fad.nFileSizeLow;
                if (fad.nFileSizeHigh == 0 && sz < 131072) {
                    char stackBuf[8192];
                    char* buf = (sz < sizeof(stackBuf)) ? stackBuf : (char*)malloc(sz + 1);
                    if (buf) {
                        DWORD rd = 0;
                        ReadFile(hf, buf, sz, &rd, NULL);
                        buf[rd] = '\0';
                        int activeVal = -1, manVal = -1;
                        char* line = buf;
                        while (*line) {
                            char* nl = strchr(line, '\n');
                            if (strncmp(line, "Active=", 7) == 0) activeVal = atoi(line + 7);
                            else if (strncmp(line, "ManFanSpeed=", 12) == 0) manVal = atoi(line + 12);
                            if (!nl) break;
                            line = nl + 1;
                        }
                        if (buf != stackBuf) free(buf);
                        if (manVal >= 0 && manVal <= 7) g_fanLevel = manVal;
                        if (activeVal == 0) g_ctrlFanMode = 0;
                        else if (activeVal == 2) {
                            if (manVal == 1) g_ctrlFanMode = 2;
                            else if (manVal == 4) g_ctrlFanMode = 3;
                            else g_ctrlFanMode = 1;
                        } else if (activeVal == 3) {
                            g_ctrlFanMode = (g_fanLevel >= 7) ? 5 : 4;
                        }
                        lstrcpynW(s_iniPath, ini, MAX_PATH);
                        s_iniLastWrite = fad.ftLastWriteTime;
                    }
                }
                CloseHandle(hf);
            }
        }
    }
}

static const wchar_t* GetCtrlPowerShortLabel(void) {
    if (g_ctrlPowerScheme == 0) return L"Saver";
    if (g_ctrlPowerScheme == 1) return L"Balanced";
    if (g_ctrlPowerScheme == 2) return L"High Perf";
    return L"Custom";
}

static void GetCtrlFanShortLabel(wchar_t* out, int cap) {
    switch (g_ctrlFanMode) {
        case 0:  lstrcpynW(out, L"BIOS", cap); break;
        case 1:  lstrcpynW(out, L"Smart", cap); break;
        case 2:  lstrcpynW(out, L"Quiet", cap); break;
        case 3:  lstrcpynW(out, L"Cool", cap); break;
        case 4:  wsprintfW(out, L"Man L%d", g_fanLevel); break;
        case 5:  lstrcpynW(out, L"Max", cap); break;
        default: lstrcpynW(out, L"Fan --", cap); break;
    }
}

static void FillRoundBox(HDC hdc, const RECT* rc, int radius, COLORREF fillCol, COLORREF borderCol, int borderPx) {
    HBRUSH oldBr = (HBRUSH)SelectObject(hdc, GetStockObject(DC_BRUSH));
    SetDCBrushColor(hdc, fillCol);
    HPEN pen = NULL;
    HPEN oldPen;
    if (borderPx <= 0) {
        oldPen = (HPEN)SelectObject(hdc, GetStockObject(NULL_PEN));
    } else if (borderPx == 1) {
        oldPen = (HPEN)SelectObject(hdc, GetStockObject(DC_PEN));
        SetDCPenColor(hdc, borderCol);
    } else {
        pen = CreatePen(PS_SOLID, borderPx, borderCol);
        oldPen = (HPEN)SelectObject(hdc, pen);
    }
    RoundRect(hdc, rc->left, rc->top, rc->right, rc->bottom, radius, radius);
    SelectObject(hdc, oldPen);
    SelectObject(hdc, oldBr);
    if (pen) DeleteObject(pen);
}

static void ResizeControlForPage(void) {
    RefreshControlStatus();
    const CtrlPage* pg = &g_pages[g_ctrlTab];
    int w = Px(520);
    int headH = Px(44);
    int tabBarH = Px(56);
    int stripH = (g_ctrlTab == 0 || g_ctrlTab == 1) ? Px(38) : 0;
    int cardPad = Px(10);
    int rowStep = Px(38);
    int footerH = Px(30);
    int h = headH + tabBarH + Px(6) + cardPad + stripH + pg->count * rowStep + cardPad + footerH + Px(6);

    RECT wa;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    int x = wa.right - w - Px(10);
    int y = wa.top + Px(6);
    if (y + h > wa.bottom - Px(8)) y = wa.bottom - h - Px(8);
    if (y < wa.top) y = wa.top;
    SetWindowPos(g_hwndCtrl, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE);
    InvalidateRect(g_hwndCtrl, NULL, FALSE);
}

static void RunControlAction(int act) {
    switch (act) {
        case ACT_TRANSP:      ToggleActiveWindowTransparency(92); break;
        case ACT_FOCUSLOCK: {
            wchar_t exe[MAX_PATH];
            wsprintfW(exe, L"%s\\focus-lock.exe", g_configDir);
            LaunchHidden(exe, L"prompt");
            break;
        }
        case ACT_EXPOSE:      ToggleExpose(); break;
        case ACT_TERM_SWITCH: ToggleTermSwitcher(); break;
        case ACT_TABACRITTY:       LaunchTermProfile(L"ps"); break;
        case ACT_TABACRITTY_ADMIN: LaunchTermProfile(L"ps-admin"); break;
        case ACT_CLIPBOARD:   ToggleClipboardPicker(); break;
        case ACT_EMOJI:       ToggleEmojiPicker(); break;
        case ACT_OCR:         OcrClipboardImage(); break;
        case ACT_PIN:         PinClipboardImage(); break;
        case ACT_BATTERY:     ToggleBatteryFlyout(); break;
        case ACT_RESTART_ADMIN:    RestartAsAdmin(); break;
        case ACT_UNSTICK_KEYS:     UnstickModifierKeys(1); break;
        case ACT_PWR_SAVER:   SetPowerScheme(&GUID_SAVER); g_ctrlPowerScheme = 0; break;
        case ACT_PWR_BAL:     SetPowerScheme(&GUID_BALANCED); g_ctrlPowerScheme = 1; break;
        case ACT_PWR_HIGH:    SetPowerScheme(&GUID_HIGH_PERF); g_ctrlPowerScheme = 2; break;
        case ACT_BRI_UP:      AdjustBrightness(10); break;
        case ACT_BRI_DN:      AdjustBrightness(-10); break;
        case ACT_NIGHT:
            if (!ToggleNightLight()) ShellOpen(L"ms-settings:nightlight", NULL, NULL);
            break;
        case ACT_MON_PANEL:   HideControl(); ToggleDisplayPopup(g_hwndBar); break;
        case ACT_DISPLAY_SETTINGS: ShellOpen(L"ms-settings:display", NULL, NULL); break;
        case ACT_BRIGHT_BOOST: ApplyGammaBrightBoost(!g_brightBoost); break;
        case ACT_FAN_BIOS:    SetFanMode("bios"); break;
        case ACT_FAN_AUTO:    SetFanMode("auto"); break;
        case ACT_FAN_QUIET:   SetFanMode("quiet"); break;
        case ACT_FAN_COOL:    SetFanMode("cool"); break;
        case ACT_FAN_LVL_DN:  SetFanLevel(g_fanLevel - 1); break;
        case ACT_FAN_LVL_UP:  SetFanLevel(g_fanLevel + 1); break;
        case ACT_FAN_MAX:     SetFanLevel(7); break;
        case ACT_FAN_APP: {
            wchar_t exe[MAX_PATH];
            if (FindTPFanControl(exe, MAX_PATH)) ShellOpen(exe, L"runas", NULL);
            else ShellOpen(L"https://github.com/Shuzhengz/TPFanCtrl2/releases", NULL, NULL);
            break;
        }
        case ACT_THROTTLE:    OpenThrottleStop(); break;
        case ACT_TASKBAR:     ToggleTaskbarVisibility(); break;
        case ACT_VANTAGE_OFF: SetVantageServices(L"Manual", 0); break;
        case ACT_VANTAGE_ON:  SetVantageServices(L"Automatic", 1); break;
        case ACT_LOCK:        LockWorkStation(); break;
        case ACT_SLEEP:       SetSystemPowerState(TRUE, FALSE); break;
        case ACT_RESTART:     LaunchHidden(L"shutdown.exe", L"/r /t 0 /f"); break;
        case ACT_POWEROFF:    LaunchHidden(L"shutdown.exe", L"/s /t 0 /f"); break;
        case ACT_TOOL_TERM:
            g_toolTermSwitcher = !g_toolTermSwitcher;
            if (!g_toolTermSwitcher) HideTermSwitcher();
            break;
        case ACT_TOOL_START:
            g_toolStartExpose = !g_toolStartExpose;
            if (!g_toolStartExpose && g_expVisible && g_expAutoShown) HideExpose();
            break;
        case ACT_TOOL_HOTBAR:
            g_toolHotbar = !g_toolHotbar;
            if (!g_toolHotbar) g_dwellStart = 0;
            break;
        case ACT_TOOL_AUTOPWR:
            g_toolAutoPower = !g_toolAutoPower;
            break;
        case ACT_TOOL_EXT:
            g_toolExtensions = !g_toolExtensions;
            if (g_toolExtensions && g_evExtRefresh) SetEvent(g_evExtRefresh);
            InvalidateTopBar();
            break;
        case ACT_TOOL_NO_TURBO:
            ApplyNoTurboAcState(!g_toolNoTurboAc);
            break;
        case ACT_TOOL_UNSTICK:
            g_toolAutoUnstick = !g_toolAutoUnstick;
            if (g_toolAutoUnstick) UnstickModifierKeys(0);
            break;
    }
}

static void SaveShellState(void);

static int IsStickyCtrlAction(int act) {
    return (act >= ACT_TOOL_TERM && act <= ACT_TOOL_UNSTICK) ||
           (act >= ACT_PWR_SAVER && act <= ACT_PWR_HIGH) ||
           (act >= ACT_FAN_BIOS && act <= ACT_FAN_MAX) ||
           (act == ACT_NIGHT) || (act == ACT_BRIGHT_BOOST);
}

static void ExecuteCtrlItem(const CtrlItem* item) {
    if (IsStickyCtrlAction(item->actionId)) {
        // Update power/fan/tool state in-place so G-Helper active pills refresh live
        RunControlAction(item->actionId);
        if (item->actionId >= ACT_TOOL_TERM && item->actionId <= ACT_TOOL_EXT) SaveShellState();
        InvalidateRect(g_hwndCtrl, NULL, FALSE);
    } else {
        HideControl();
        RunControlAction(item->actionId);
    }
}

static void ShowControl(void) {
    g_ctrlTab = 0;
    g_ctrlMode = 0; // Start in group-pick mode: 1-6 jumps straight to a group
    g_ctrlSel = 0;
    g_ctrlHoverTab = -1;
    g_ctrlHoverItem = -1;
    g_ctrlVisible = 1;
    ResizeControlForPage();
    ShowWindow(g_hwndCtrl, SW_SHOW);
    SetForegroundWindow(g_hwndCtrl);
    SetFocus(g_hwndCtrl);
}

static void HideControl(void) {
    if (!g_ctrlVisible) return;
    g_ctrlVisible = 0;
    g_ctrlMode = 0;
    g_ctrlHoverTab = -1;
    g_ctrlHoverItem = -1;
    ShowWindow(g_hwndCtrl, SW_HIDE);
    BackBufFree(&g_bbCtrl);
    TrimWorkingSet();
}

static void ToggleControl(void) {
    if (g_ctrlVisible) HideControl();
    else ShowControl();
}

static HICON CreateTrayIcon(void) {
    int sz = 16;
    BITMAPV5HEADER bi;
    ZeroMemory(&bi, sizeof(bi));
    bi.bV5Size = sizeof(bi);
    bi.bV5Width = sz;
    bi.bV5Height = -sz; // top-down
    bi.bV5Planes = 1;
    bi.bV5BitCount = 32;
    bi.bV5Compression = BI_BITFIELDS;
    bi.bV5RedMask   = 0x00FF0000;
    bi.bV5GreenMask = 0x0000FF00;
    bi.bV5BlueMask  = 0x000000FF;
    bi.bV5AlphaMask = 0xFF000000;

    DWORD* bits = NULL;
    HDC hdc = GetDC(NULL);
    HBITMAP hColor = CreateDIBSection(hdc, (BITMAPINFO*)&bi, DIB_RGB_COLORS, (void**)&bits, NULL, 0);
    ReleaseDC(NULL, hdc);
    if (!hColor || !bits) return LoadIconW(NULL, IDI_APPLICATION);

    for (int y = 0; y < sz; y++) {
        for (int x = 0; x < sz; x++) {
            float dx = (float)x - 7.5f;
            float dy = (float)y - 7.5f;
            float d2 = dx * dx + dy * dy;
            if (d2 <= 4.0f) {
                bits[y * sz + x] = 0xFF7DCFFF; // cyan dot
            } else if (d2 <= 30.25f) {
                bits[y * sz + x] = 0xFF1A1B26; // bg fill
            } else if (d2 <= 56.25f) {
                bits[y * sz + x] = 0xFF7AA2F7; // accent ring
            } else {
                bits[y * sz + x] = 0x00000000;
            }
        }
    }
    HBITMAP hMask = CreateBitmap(sz, sz, 1, 1, NULL);
    ICONINFO ii = { TRUE, 0, 0, hMask, hColor };
    HICON hi = CreateIconIndirect(&ii);
    DeleteObject(hMask);
    DeleteObject(hColor);
    return hi;
}

static void AddTrayIcon(HWND owner) {
    if (g_trayAdded) return;
    g_trayIcon = CreateTrayIcon();
    NOTIFYICONDATAW nid;
    ZeroMemory(&nid, sizeof(nid));
    nid.cbSize = sizeof(nid);
    nid.hWnd = owner;
    nid.uID = 1;
    nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    nid.uCallbackMessage = WM_APP_TRAY;
    nid.hIcon = g_trayIcon;
    lstrcpynW(nid.szTip, L"T480s Control (click or Win+Shift+O)", 128);
    Shell_NotifyIconW(NIM_ADD, &nid);
    g_trayAdded = 1;
}

static void RemoveTrayIcon(HWND owner) {
    if (!g_trayAdded) return;
    NOTIFYICONDATAW nid;
    ZeroMemory(&nid, sizeof(nid));
    nid.cbSize = sizeof(nid);
    nid.hWnd = owner;
    nid.uID = 1;
    Shell_NotifyIconW(NIM_DELETE, &nid);
    if (g_trayIcon) { DestroyIcon(g_trayIcon); g_trayIcon = NULL; }
    g_trayAdded = 0;
}

static LRESULT CALLBACK ControlProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_ACTIVATE:
            if (LOWORD(wp) == WA_INACTIVE && g_ctrlVisible) HideControl();
            return 0;

        case WM_KEYDOWN: {
            const CtrlPage* pg = &g_pages[g_ctrlTab];
            if (wp == VK_ESCAPE) {
                if (g_ctrlMode == 1) {
                    // Step back from item-pick mode to group-pick mode
                    g_ctrlMode = 0;
                    InvalidateRect(hwnd, NULL, FALSE);
                } else {
                    HideControl();
                }
                return 0;
            }
            if (wp == VK_TAB) {
                int shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
                if (g_ctrlMode == 0) {
                    g_ctrlTab = (g_ctrlTab + (shift ? CTRL_TAB_COUNT - 1 : 1)) % CTRL_TAB_COUNT;
                    g_ctrlSel = 0;
                    ResizeControlForPage();
                } else {
                    g_ctrlMode = 0;
                    InvalidateRect(hwnd, NULL, FALSE);
                }
                return 0;
            }
            if (wp == VK_LEFT || wp == VK_RIGHT) {
                int dir = (wp == VK_RIGHT) ? 1 : -1;
                g_ctrlTab = (g_ctrlTab + dir + CTRL_TAB_COUNT) % CTRL_TAB_COUNT;
                g_ctrlSel = 0;
                ResizeControlForPage();
                return 0;
            }
            if (wp == VK_DOWN) {
                if (g_ctrlMode == 0) {
                    g_ctrlMode = 1;
                    g_ctrlSel = 0;
                } else {
                    g_ctrlSel = (g_ctrlSel + 1) % pg->count;
                }
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (wp == VK_UP) {
                if (g_ctrlMode == 1) {
                    g_ctrlSel = (g_ctrlSel - 1 + pg->count) % pg->count;
                    InvalidateRect(hwnd, NULL, FALSE);
                }
                return 0;
            }
            if (wp == VK_RETURN || wp == VK_SPACE) {
                if (g_ctrlMode == 0) {
                    g_ctrlMode = 1;
                    g_ctrlSel = 0;
                    InvalidateRect(hwnd, NULL, FALSE);
                } else {
                    ExecuteCtrlItem(&pg->items[g_ctrlSel]);
                }
                return 0;
            }
            int digit = 0;
            if (wp >= '1' && wp <= '9') digit = (int)(wp - '0');
            else if (wp >= VK_NUMPAD1 && wp <= VK_NUMPAD9) digit = (int)(wp - VK_NUMPAD0);
            if (digit > 0) {
                if (g_ctrlMode == 0) {
                    if (digit <= CTRL_TAB_COUNT) {
                        g_ctrlTab = digit - 1;
                        g_ctrlSel = 0;
                        g_ctrlMode = 1; // Jump into item-pick mode immediately!
                        ResizeControlForPage();
                    }
                } else {
                    if (digit <= pg->count) {
                        g_ctrlSel = digit - 1;
                        ExecuteCtrlItem(&pg->items[digit - 1]);
                    }
                }
                return 0;
            }
            return 0;
        }

        case WM_MOUSEMOVE: {
            POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
            const CtrlPage* pg = &g_pages[g_ctrlTab];
            int newHTab = -1, newHItem = -1;
            for (int t = 0; t < CTRL_TAB_COUNT; t++) {
                if (PtInRect(&g_ctrlTabRects[t], pt)) { newHTab = t; break; }
            }
            if (newHTab < 0) {
                for (int i = 0; i < pg->count; i++) {
                    if (PtInRect(&g_ctrlItemRects[i], pt)) { newHItem = i; break; }
                }
            }
            if (newHTab != g_ctrlHoverTab || newHItem != g_ctrlHoverItem) {
                g_ctrlHoverTab = newHTab;
                g_ctrlHoverItem = newHItem;
                if (newHItem >= 0) g_ctrlSel = newHItem;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            SetCursor(LoadCursorW(NULL, (newHTab >= 0 || newHItem >= 0) ? IDC_HAND : IDC_ARROW));
            return 0;
        }

        case WM_LBUTTONDOWN: {
            POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
            const CtrlPage* pg = &g_pages[g_ctrlTab];
            for (int t = 0; t < CTRL_TAB_COUNT; t++) {
                if (PtInRect(&g_ctrlTabRects[t], pt)) {
                    g_ctrlTab = t;
                    g_ctrlSel = 0;
                    g_ctrlMode = 1;
                    ResizeControlForPage();
                    return 0;
                }
            }
            for (int i = 0; i < pg->count; i++) {
                if (PtInRect(&g_ctrlItemRects[i], pt)) {
                    g_ctrlMode = 1;
                    g_ctrlSel = i;
                    ExecuteCtrlItem(&pg->items[i]);
                    return 0;
                }
            }
            return 0;
        }

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdcOut = BeginPaint(hwnd, &ps);
            RECT rc; GetClientRect(hwnd, &rc);
            int w = rc.right, h = rc.bottom;
            HDC hdc = BackBufEnsure(&g_bbCtrl, hdcOut, w, h);
            if (!hdc) { EndPaint(hwnd, &ps); return 0; }

            FillRect(hdc, &rc, g_brBg);
            int padX = Px(12);

            // ---- Top Header + Live Status Strip ----
            int headH = Px(44);
            RECT titleRc = { padX, Px(8), Px(156), headH - Px(6) };
            DrawTextCell(hdc, g_fontHead, L"T480s Control", &titleRc, COL_ACCENT, DT_LEFT);

            // Mode badge pill ("GROUPS" vs "ITEMS")
            RECT modeRc = { Px(156), Px(13), Px(218), headH - Px(11) };
            if (g_ctrlMode == 0) {
                FillRoundBox(hdc, &modeRc, Px(6), COL_CYAN, COL_CYAN, 0);
                DrawTextCell(hdc, g_fontSub, L"1-6 GROUP", &modeRc, COL_BG, DT_CENTER);
            } else {
                FillRoundBox(hdc, &modeRc, Px(6), COL_CARD, COL_ACCENT, Px(1));
                DrawTextCell(hdc, g_fontSub, L"1-9 ITEM", &modeRc, COL_CYAN, DT_CENTER);
            }
            if (IsProcessElevated()) {
                RECT admRc = { Px(224), Px(13), Px(268), headH - Px(11) };
                FillRoundBox(hdc, &admRc, Px(6), COL_CARD, COL_AMBER, Px(1));
                DrawTextCell(hdc, g_fontSub, L"ADMIN", &admRc, COL_AMBER, DT_CENTER);
            }

            // Right live status summary chips: Fan | Plan | AC/BAT %
            wchar_t fanLbl[24];
            GetCtrlFanShortLabel(fanLbl, 24);
            wchar_t pwrLbl[32];
            wsprintfW(pwrLbl, L"%s %d%%%s", g_ctrlOnAc ? L"AC" : L"BAT", g_ctrlBatPct, g_ctrlBatCharging ? L"+" : L"");

            int rx = w - padX;
            int chipY = Px(12), chipH = Px(20);
            int pwW = MeasureTextW(hdc, g_fontSub, pwrLbl) + Px(14);
            RECT pwrChip = { rx - pwW, chipY, rx, chipY + chipH };
            COLORREF pwrCol = (g_ctrlBatPct <= 15 && !g_ctrlOnAc) ? COL_CRIT : (g_ctrlOnAc ? COL_CYAN : COL_FG);
            FillRoundBox(hdc, &pwrChip, Px(6), COL_CARD, COL_BORDER, Px(1));
            DrawTextCell(hdc, g_fontSub, pwrLbl, &pwrChip, pwrCol, DT_CENTER);
            rx = pwrChip.left - Px(6);

            const wchar_t* schLbl = GetCtrlPowerShortLabel();
            int scW = MeasureTextW(hdc, g_fontSub, schLbl) + Px(14);
            RECT schChip = { rx - scW, chipY, rx, chipY + chipH };
            FillRoundBox(hdc, &schChip, Px(6), COL_CARD, COL_BORDER, Px(1));
            DrawTextCell(hdc, g_fontSub, schLbl, &schChip, COL_ACCENT, DT_CENTER);
            rx = schChip.left - Px(6);

            int fnW = MeasureTextW(hdc, g_fontSub, fanLbl) + Px(14);
            RECT fnChip = { rx - fnW, chipY, rx, chipY + chipH };
            FillRoundBox(hdc, &fnChip, Px(6), COL_CARD, COL_BORDER, Px(1));
            DrawTextCell(hdc, g_fontSub, fanLbl, &fnChip, COL_TITLE, DT_CENTER);

            // ---- Big Numbered Group Tabs (1..6) ----
            int tabY = headH;
            int tabH = Px(52);
            int tabGap = Px(6);
            int availW = w - padX * 2 - tabGap * (CTRL_TAB_COUNT - 1);
            int tabW = availW / CTRL_TAB_COUNT;
            int tx = padX;

            for (int t = 0; t < CTRL_TAB_COUNT; t++) {
                int tw = (t == CTRL_TAB_COUNT - 1) ? (w - padX - tx) : tabW;
                RECT tr = { tx, tabY, tx + tw, tabY + tabH };
                g_ctrlTabRects[t] = tr;

                int isAct = (t == g_ctrlTab);
                int isHov = (t == g_ctrlHoverTab);
                COLORREF bgCol = isAct ? COL_SEL : (isHov ? COL_HOVER : COL_CARD);
                COLORREF bdCol = isAct ? (g_ctrlMode == 0 ? COL_CYAN : COL_ACCENT) : COL_BORDER;
                FillRoundBox(hdc, &tr, Px(8), bgCol, bdCol, Px(1));

                // Number badge at top-center of each tab card
                int bSz = Px(18);
                int bx = tr.left + (tw - bSz) / 2;
                int by = tr.top + Px(6);
                RECT br = { bx, by, bx + bSz, by + bSz };
                if (g_ctrlMode == 0) {
                    // Armed: bright solid pill badge so 1-6 immediately pops out
                    COLORREF badgeFill = isAct ? COL_CYAN : COL_ACCENT;
                    FillRoundBox(hdc, &br, Px(6), badgeFill, badgeFill, 0);
                    DrawTextCell(hdc, g_fontRowBold, g_pages[t].key, &br, COL_BG, DT_CENTER);
                } else {
                    // Disarmed: subtle badge while item level is armed
                    COLORREF badgeFill = isAct ? COL_CARD : COL_BG;
                    COLORREF badgeText = isAct ? COL_ACCENT : COL_MUTED;
                    FillRoundBox(hdc, &br, Px(6), badgeFill, isAct ? COL_ACCENT : COL_BORDER, Px(1));
                    DrawTextCell(hdc, g_fontSub, g_pages[t].key, &br, badgeText, DT_CENTER);
                }

                // Tab short label below badge
                RECT lr = { tr.left + Px(2), tr.top + Px(26), tr.right - Px(2), tr.bottom - Px(5) };
                COLORREF lCol = isAct ? RGB(255, 255, 255) : (isHov ? COL_FG : COL_MUTED2);
                DrawTextCell(hdc, isAct ? g_fontRowBold : g_fontRow, g_pages[t].shortName, &lr, lCol, DT_CENTER);

                // Active bottom accent underline (stock DC_BRUSH)
                if (isAct) {
                    RECT ul = { tr.left + Px(8), tr.bottom - Px(3), tr.right - Px(8), tr.bottom };
                    SetDCBrushColor(hdc, g_ctrlMode == 0 ? COL_CYAN : COL_ACCENT);
                    FillRect(hdc, &ul, (HBRUSH)GetStockObject(DC_BRUSH));
                }

                tx += tw + tabGap;
            }

            // ---- Main Content Card ----
            const CtrlPage* pg = &g_pages[g_ctrlTab];
            int cardTop = tabY + tabH + Px(10);
            int stripH = (g_ctrlTab == 0 || g_ctrlTab == 1) ? Px(38) : 0;
            int cardPad = Px(10);
            int rowH = Px(34);
            int rowStep = Px(38);
            int cardBot = cardTop + cardPad + stripH + pg->count * rowStep + cardPad;
            RECT cardRc = { padX, cardTop, w - padX, cardBot };
            FillRoundBox(hdc, &cardRc, Px(8), COL_CARD, COL_BORDER, Px(1));

            int y = cardTop + cardPad;

            // Optional G-Helper quick summary strip on Power / Fans tabs
            if (g_ctrlTab == 0) {
                RECT sr = { cardRc.left + Px(10), y, cardRc.right - Px(10), y + Px(30) };
                FillRoundBox(hdc, &sr, Px(6), COL_BG, COL_BORDER, Px(1));
                wchar_t sum[128];
                wsprintfW(sum, L"%s Power  \u00B7  Battery %d%%%s  \u00B7  Active Plan: %s",
                    g_ctrlOnAc ? L"AC" : L"Battery",
                    g_ctrlBatPct,
                    g_ctrlBatCharging ? L" (charging)" : L"",
                    GetCtrlPowerShortLabel());
                RECT sText = { sr.left + Px(10), sr.top, sr.right - Px(10), sr.bottom };
                DrawTextCell(hdc, g_fontSub, sum, &sText, COL_TITLE, DT_LEFT);
                y += stripH;
            } else if (g_ctrlTab == 1) {
                RECT sr = { cardRc.left + Px(10), y, cardRc.right - Px(10), y + Px(30) };
                FillRoundBox(hdc, &sr, Px(6), COL_BG, COL_BORDER, Px(1));
                wchar_t sum[128];
                wsprintfW(sum, L"TPFanCtrl2 Mode: %s  \u00B7  Manual Level: %d / 7", fanLbl, g_fanLevel);
                RECT sText = { sr.left + Px(10), sr.top, sr.right - Px(10), sr.bottom };
                DrawTextCell(hdc, g_fontSub, sum, &sText, COL_TITLE, DT_LEFT);
                y += stripH;
            }

            // Item rows inside card
            for (int i = 0; i < pg->count; i++) {
                RECT rr = { cardRc.left + Px(8), y, cardRc.right - Px(8), y + rowH };
                g_ctrlItemRects[i] = rr;

                int isSel = (g_ctrlMode == 1 && i == g_ctrlSel) || (i == g_ctrlHoverItem);
                if (isSel) {
                    FillRoundBox(hdc, &rr, Px(6), COL_HOVER, g_ctrlMode == 1 ? COL_ACCENT : COL_BORDER, Px(1));
                } else {
                    FillRoundBox(hdc, &rr, Px(6), COL_BG, COL_BG, 0);
                }

                // Item number badge (bright when item-pick mode is active!)
                int kbSz = Px(20);
                RECT kr = { rr.left + Px(8), y + (rowH - kbSz) / 2, rr.left + Px(8) + kbSz, y + (rowH - kbSz) / 2 + kbSz };
                if (g_ctrlMode == 1) {
                    COLORREF kbFill = isSel ? COL_CYAN : COL_ACCENT;
                    FillRoundBox(hdc, &kr, Px(5), kbFill, kbFill, 0);
                    DrawTextCell(hdc, g_fontRowBold, pg->items[i].key, &kr, COL_BG, DT_CENTER);
                } else {
                    FillRoundBox(hdc, &kr, Px(5), COL_CARD, COL_BORDER, Px(1));
                    DrawTextCell(hdc, g_fontSub, pg->items[i].key, &kr, COL_MUTED2, DT_CENTER);
                }

                // Item label
                int hintW = Px(110);
                RECT lr = { kr.right + Px(10), y, rr.right - hintW - Px(10), y + rowH };
                DrawTextCell(hdc, isSel ? g_fontRowBold : g_fontRow, pg->items[i].label, &lr,
                    isSel ? RGB(255, 255, 255) : COL_FG, DT_LEFT | DT_END_ELLIPSIS);

                // Right status/hint pill
                int act = pg->items[i].actionId;
                RECT hnr = { rr.right - hintW - Px(10), y, rr.right - Px(10), y + rowH };
                if (act == ACT_NIGHT && g_ctrlNightLightOn >= 0) {
                    int on = (g_ctrlNightLightOn == 1);
                    int pw = Px(46);
                    RECT pill = { rr.right - Px(10) - pw, y + Px(7), rr.right - Px(10), y + rowH - Px(7) };
                    FillRoundBox(hdc, &pill, Px(5), on ? COL_SEL : COL_CARD, on ? COL_AMBER : COL_BORDER, Px(1));
                    DrawTextCell(hdc, g_fontSub, on ? L"ON" : L"OFF", &pill, on ? COL_AMBER : COL_MUTED, DT_CENTER);
                } else if (act == ACT_BRIGHT_BOOST) {
                    int on = g_brightBoost;
                    int pw = Px(46);
                    RECT pill = { rr.right - Px(10) - pw, y + Px(7), rr.right - Px(10), y + rowH - Px(7) };
                    FillRoundBox(hdc, &pill, Px(5), on ? COL_SEL : COL_CARD, on ? COL_AMBER : COL_BORDER, Px(1));
                    DrawTextCell(hdc, g_fontSub, on ? L"ON" : L"OFF", &pill, on ? COL_AMBER : COL_MUTED, DT_CENTER);
                } else if (g_ctrlTab == 5) {
                    int on = 0;
                    switch (act) {
                        case ACT_TOOL_TERM:    on = g_toolTermSwitcher; break;
                        case ACT_TOOL_START:   on = g_toolStartExpose; break;
                        case ACT_TOOL_HOTBAR:  on = g_toolHotbar; break;
                        case ACT_TOOL_AUTOPWR: on = g_toolAutoPower; break;
                        case ACT_TOOL_EXT:     on = g_toolExtensions; break;
                        case ACT_TOOL_NO_TURBO: on = g_toolNoTurboAc; break;
                        case ACT_TOOL_UNSTICK:  on = g_toolAutoUnstick; break;
                    }
                    int pw = Px(46);
                    RECT pill = { rr.right - Px(10) - pw, y + Px(7), rr.right - Px(10), y + rowH - Px(7) };
                    FillRoundBox(hdc, &pill, Px(5), on ? COL_SEL : COL_CARD, on ? COL_CYAN : COL_BORDER, Px(1));
                    DrawTextCell(hdc, g_fontSub, on ? L"ON" : L"OFF", &pill, on ? COL_CYAN : COL_MUTED, DT_CENTER);
                } else {
                    int isActive = 0;
                    if (act == ACT_PWR_SAVER && g_ctrlPowerScheme == 0) isActive = 1;
                    else if (act == ACT_PWR_BAL && g_ctrlPowerScheme == 1) isActive = 1;
                    else if (act == ACT_PWR_HIGH && g_ctrlPowerScheme == 2) isActive = 1;
                    else if (act == ACT_FAN_BIOS && g_ctrlFanMode == 0) isActive = 1;
                    else if (act == ACT_FAN_AUTO && g_ctrlFanMode == 1) isActive = 1;
                    else if (act == ACT_FAN_QUIET && g_ctrlFanMode == 2) isActive = 1;
                    else if (act == ACT_FAN_COOL && g_ctrlFanMode == 3) isActive = 1;
                    else if (act == ACT_FAN_MAX && g_ctrlFanMode == 5) isActive = 1;

                    if (isActive) {
                        int pw = Px(60);
                        RECT pill = { rr.right - Px(10) - pw, y + Px(7), rr.right - Px(10), y + rowH - Px(7) };
                        FillRoundBox(hdc, &pill, Px(5), COL_SEL, COL_CYAN, Px(1));
                        DrawTextCell(hdc, g_fontSub, L"ACTIVE", &pill, COL_CYAN, DT_CENTER);
                    } else {
                        DrawTextCell(hdc, g_fontSub, pg->items[i].hint, &hnr, isSel ? COL_TITLE : COL_MUTED2, DT_RIGHT);
                    }
                }

                y += rowStep;
            }

            // ---- Footer Hint Bar ----
            wchar_t foot[128];
            if (g_ctrlMode == 0) {
                lstrcpynW(foot, L"1-6 Group  \u00B7  \u2190\u2192 Move  \u00B7  Enter Items  \u00B7  Esc Close", 128);
            } else {
                wsprintfW(foot, L"1-%d Action  \u00B7  \u2191\u2193 Enter  \u00B7  Tab Groups  \u00B7  Esc Back", pg->count);
            }
            RECT fr = { padX + Px(2), cardBot + Px(4), w - Px(110), h - Px(6) };
            DrawTextCell(hdc, g_fontSub, foot, &fr, COL_MUTED2, DT_LEFT);

            RECT scRc = { w - Px(108), cardBot + Px(4), w - padX - Px(2), h - Px(6) };
            DrawTextCell(hdc, g_fontSub, L"Win+Shift+O", &scRc, COL_MUTED, DT_RIGHT);

            // Outer border
            HBRUSH oldBr = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
            HPEN oldP = (HPEN)SelectObject(hdc, g_penBorder);
            Rectangle(hdc, 0, 0, w, h);
            SelectObject(hdc, oldP);
            SelectObject(hdc, oldBr);

            BitBlt(hdcOut, 0, 0, w, h, hdc, 0, 0, SRCCOPY);
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_ERASEBKGND:
            return 1;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// ---------------- Expose Overlay ----------------
static HICON GetCachedProcIcon(DWORD pid, const wchar_t* procName) {
    for (int i = 0; i < g_iconCacheCount; i++) {
        if (_wcsicmp(g_iconCache[i].procName, procName) == 0)
            return g_iconCache[i].hIcon;
    }
    HICON hIcon = NULL;
    if (pid != 0) {
        HANDLE hp = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (hp) {
            wchar_t path[MAX_PATH];
            DWORD sz = MAX_PATH;
            if (QueryFullProcessImageNameW(hp, 0, path, &sz)) {
                // Use lightweight user32 PrivateExtractIconsW instead of SHGetFileInfoW:
                // avoids initializing Windows Shell/COM/System ImageList (+2 RPC threads, +2.5 MB Priv, +59 GDI)!
                UINT iconId = 0;
                if (PrivateExtractIconsW(path, 0, 32, 32, &hIcon, &iconId, 1, 0) == 0) {
                    hIcon = NULL;
                }
            }
            CloseHandle(hp);
        }
    }
    if (g_iconCacheCount < 64) {
        lstrcpynW(g_iconCache[g_iconCacheCount].procName, procName, 40);
        g_iconCache[g_iconCacheCount].hIcon = hIcon;
        g_iconCacheCount++;
    }
    return hIcon;
}

static BOOL CALLBACK EnumWinsFallbackCb(HWND hwnd, LPARAM lp) {
    (void)lp;
    if (g_allWinCount >= MAX_WINS) return FALSE;
    if (!IsWindowVisible(hwnd)) return TRUE;
    wchar_t title[256];
    if (GetWindowTextW(hwnd, title, 256) <= 0) return TRUE;
    LONG_PTR ex = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    if (ex & WS_EX_TOOLWINDOW) return TRUE;

    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid == GetCurrentProcessId() || pid == 0) return TRUE;

    wchar_t pname[64] = L"app";
    HANDLE hp = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (hp) {
        wchar_t path[MAX_PATH];
        DWORD sz = MAX_PATH;
        if (QueryFullProcessImageNameW(hp, 0, path, &sz)) {
            const wchar_t* base = wcsrchr(path, L'\\');
            base = base ? base + 1 : path;
            lstrcpynW(pname, base, 64);
            wchar_t* dot = wcsrchr(pname, L'.');
            if (dot && _wcsicmp(dot, L".exe") == 0) *dot = L'\0';
        }
        CloseHandle(hp);
    }
    if (_wcsicmp(pname, L"zebar") == 0 ||
        _wcsicmp(pname, L"glazewm") == 0 ||
        _wcsicmp(pname, L"TextInputHost") == 0) return TRUE;

    WinItem* it = &g_allWins[g_allWinCount++];
    ZeroMemory(it, sizeof(WinItem));
    it->hwnd = hwnd;
    it->pid = pid;
    lstrcpynW(it->procName, pname, 64);
    lstrcpynW(it->title, title, 256);
    it->hIcon = GetCachedProcIcon(pid, pname);
    return TRUE;
}

static int CmpWinItem(const void* a, const void* b) {
    return _wcsicmp(((const WinItem*)a)->procName, ((const WinItem*)b)->procName);
}

static void ApplyExposeFilter(void) {
    if (!g_filtGroups || !g_allWins || !g_filtWins || !g_filtMeta) return;
    wchar_t q[128] = L"";
    GetWindowTextW(g_hwndExpFilter, q, 128);
    int qlen = lstrlenW(q);
    _wcslwr_s(q, 128);

    if (g_expMode == 1) {
        // Full-screen multi-workspace Expose filter
        g_filtGroupCount = 0;
        for (int g = 0; g < g_wsGroupCount && g_filtGroupCount < MAX_WS; g++) {
            WorkspaceGroup* src = &g_wsGroups[g];
            wchar_t wsl[32];
            lstrcpynW(wsl, src->name, 32);
            _wcslwr_s(wsl, 32);
            int wsMatches = (qlen == 0) || (wcsstr(wsl, q) != NULL);

            WorkspaceGroup dst;
            ZeroMemory(&dst, sizeof(dst));
            lstrcpynW(dst.name, src->name, 32);
            dst.hasFocus = src->hasFocus;
            dst.isDisplayed = src->isDisplayed;

            for (int i = 0; i < src->winCount && dst.winCount < MAX_WS_WINS; i++) {
                WinItem* w = &src->wins[i];
                int match = wsMatches;
                if (!match) {
                    wchar_t tl[256], pl[64];
                    lstrcpynW(tl, w->title, 256);
                    lstrcpynW(pl, w->procName, 64);
                    _wcslwr_s(tl, 256);
                    _wcslwr_s(pl, 64);
                    if (wcsstr(tl, q) || wcsstr(pl, q)) match = 1;
                }
                if (match) dst.wins[dst.winCount++] = *w;
            }

            if (qlen == 0 || dst.winCount > 0 || (wsMatches && src->winCount > 0)) {
                g_filtGroups[g_filtGroupCount++] = dst;
            }
        }

        // Clamp selection cleanly
        if (g_filtGroupCount == 0) {
            g_expSelWs = 0;
            g_expSelWin = 0;
        } else {
            if (g_expSelWs < 0) g_expSelWs = 0;
            if (g_expSelWs >= g_filtGroupCount) g_expSelWs = g_filtGroupCount - 1;
            // Prefer a workspace that has at least 1 window when filtering
            if (g_filtGroups[g_expSelWs].winCount == 0) {
                for (int g = 0; g < g_filtGroupCount; g++) {
                    if (g_filtGroups[g].winCount > 0) {
                        g_expSelWs = g;
                        break;
                    }
                }
            }
            if (g_expSelWin < 0) g_expSelWin = 0;
            if (g_expSelWin >= g_filtGroups[g_expSelWs].winCount) {
                g_expSelWin = g_filtGroups[g_expSelWs].winCount > 0 ? g_filtGroups[g_expSelWs].winCount - 1 : 0;
            }
        }
        InvalidateRect(g_hwndExpose, NULL, FALSE);
        return;
    }

    // Compact right-side Start Menu list mode
    g_filtWinCount = 0;
    SendMessageW(g_hwndExpList, WM_SETREDRAW, FALSE, 0);
    SendMessageW(g_hwndExpList, LB_RESETCONTENT, 0, 0);

    // First collect matching windows (already sorted by procName via CmpWinItem)
    WinItem matched[MAX_WINS];
    int matchCnt = 0;
    for (int i = 0; i < g_allWinCount && matchCnt < MAX_WINS; i++) {
        int match = (qlen == 0);
        if (!match) {
            wchar_t tl[256], pl[64], wl[32];
            lstrcpynW(tl, g_allWins[i].title, 256);
            lstrcpynW(pl, g_allWins[i].procName, 64);
            lstrcpynW(wl, g_allWins[i].wsName, 32);
            _wcslwr_s(tl, 256);
            _wcslwr_s(pl, 64);
            _wcslwr_s(wl, 32);
            if (wcsstr(tl, q) || wcsstr(pl, q) || wcsstr(wl, q)) match = 1;
        }
        if (match) matched[matchCnt++] = g_allWins[i];
    }

    if (!g_expCompactGroup) {
        // Flat list
        for (int i = 0; i < matchCnt && g_filtWinCount < MAX_WINS; i++) {
            g_filtWins[g_filtWinCount] = matched[i];
            g_filtMeta[g_filtWinCount].rowType = 0;
            g_filtMeta[g_filtWinCount].groupCount = 1;
            g_filtMeta[g_filtWinCount].isExpanded = 0;
            SendMessageW(g_hwndExpList, LB_ADDSTRING, 0, (LPARAM)matched[i].title);
            g_filtWinCount++;
        }
    } else {
        // Grouped by processName with inline expand/collapse
        int i = 0;
        while (i < matchCnt && g_filtWinCount < MAX_WINS) {
            int j = i + 1;
            while (j < matchCnt && _wcsicmp(matched[j].procName, matched[i].procName) == 0) j++;
            int cnt = j - i;
            if (cnt == 1) {
                g_filtWins[g_filtWinCount] = matched[i];
                g_filtMeta[g_filtWinCount].rowType = 0;
                g_filtMeta[g_filtWinCount].groupCount = 1;
                g_filtMeta[g_filtWinCount].isExpanded = 0;
                SendMessageW(g_hwndExpList, LB_ADDSTRING, 0, (LPARAM)matched[i].title);
                g_filtWinCount++;
            } else {
                int exp = 0;
                for (int e = 0; e < g_expExpandedCount; e++) {
                    if (_wcsicmp(g_expExpandedProcs[e], matched[i].procName) == 0) { exp = 1; break; }
                }
                g_filtWins[g_filtWinCount] = matched[i];
                g_filtMeta[g_filtWinCount].rowType = 1;
                g_filtMeta[g_filtWinCount].groupCount = cnt;
                g_filtMeta[g_filtWinCount].isExpanded = exp;
                SendMessageW(g_hwndExpList, LB_ADDSTRING, 0, (LPARAM)matched[i].procName);
                g_filtWinCount++;

                if (exp) {
                    for (int k = i; k < j && g_filtWinCount < MAX_WINS; k++) {
                        g_filtWins[g_filtWinCount] = matched[k];
                        g_filtMeta[g_filtWinCount].rowType = 2;
                        g_filtMeta[g_filtWinCount].groupCount = cnt;
                        g_filtMeta[g_filtWinCount].isExpanded = 1;
                        SendMessageW(g_hwndExpList, LB_ADDSTRING, 0, (LPARAM)matched[k].title);
                        g_filtWinCount++;
                    }
                }
            }
            i = j;
        }
    }
    SendMessageW(g_hwndExpList, WM_SETREDRAW, TRUE, 0);
    if (g_filtWinCount > 0) {
        if (g_expSel < 0 || g_expSel >= g_filtWinCount) g_expSel = 0;
        SendMessageW(g_hwndExpList, LB_SETCURSEL, g_expSel, 0);
    }
    InvalidateRect(g_hwndExpList, NULL, TRUE);
}

static void ToggleExpandedGroup(const wchar_t* procName) {
    for (int i = 0; i < g_expExpandedCount; i++) {
        if (_wcsicmp(g_expExpandedProcs[i], procName) == 0) {
            for (int j = i; j < g_expExpandedCount - 1; j++) {
                lstrcpynW(g_expExpandedProcs[j], g_expExpandedProcs[j + 1], 64);
            }
            g_expExpandedCount--;
            return;
        }
    }
    if (g_expExpandedCount < 16) {
        lstrcpynW(g_expExpandedProcs[g_expExpandedCount++], procName, 64);
    }
}

static void LoadShellState(void) {
    HKEY hk = NULL;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\OmarchyShell", 0, KEY_READ, &hk) == ERROR_SUCCESS) {
        DWORD val = 0, sz = sizeof(val), type = 0;
        if (RegQueryValueExW(hk, L"CompactAllDesktops", NULL, &type, (BYTE*)&val, &sz) == ERROR_SUCCESS && type == REG_DWORD)
            g_expCompactAll = val ? 1 : 0;
        sz = sizeof(val);
        if (RegQueryValueExW(hk, L"CompactGroupApps", NULL, &type, (BYTE*)&val, &sz) == ERROR_SUCCESS && type == REG_DWORD)
            g_expCompactGroup = val ? 1 : 0;
        sz = sizeof(val);
        if (RegQueryValueExW(hk, L"ToolTermSwitcher", NULL, &type, (BYTE*)&val, &sz) == ERROR_SUCCESS && type == REG_DWORD)
            g_toolTermSwitcher = val ? 1 : 0;
        sz = sizeof(val);
        if (RegQueryValueExW(hk, L"ToolStartExpose", NULL, &type, (BYTE*)&val, &sz) == ERROR_SUCCESS && type == REG_DWORD)
            g_toolStartExpose = val ? 1 : 0;
        sz = sizeof(val);
        if (RegQueryValueExW(hk, L"ToolHotbar", NULL, &type, (BYTE*)&val, &sz) == ERROR_SUCCESS && type == REG_DWORD)
            g_toolHotbar = val ? 1 : 0;
        sz = sizeof(val);
        if (RegQueryValueExW(hk, L"ToolAutoPower", NULL, &type, (BYTE*)&val, &sz) == ERROR_SUCCESS && type == REG_DWORD)
            g_toolAutoPower = val ? 1 : 0;
        sz = sizeof(val);
        if (RegQueryValueExW(hk, L"ToolExtensions", NULL, &type, (BYTE*)&val, &sz) == ERROR_SUCCESS && type == REG_DWORD)
            g_toolExtensions = val ? 1 : 0;
        RegCloseKey(hk);
    }
}

static void SaveShellState(void) {
    HKEY hk = NULL;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\OmarchyShell", 0, NULL, 0, KEY_WRITE, NULL, &hk, NULL) == ERROR_SUCCESS) {
        DWORD vAll = g_expCompactAll ? 1 : 0;
        DWORD vGrp = g_expCompactGroup ? 1 : 0;
        DWORD vTerm = g_toolTermSwitcher ? 1 : 0;
        DWORD vStart = g_toolStartExpose ? 1 : 0;
        DWORD vHot = g_toolHotbar ? 1 : 0;
        DWORD vPwr = g_toolAutoPower ? 1 : 0;
        DWORD vExt = g_toolExtensions ? 1 : 0;
        RegSetValueExW(hk, L"CompactAllDesktops", 0, REG_DWORD, (const BYTE*)&vAll, sizeof(vAll));
        RegSetValueExW(hk, L"CompactGroupApps", 0, REG_DWORD, (const BYTE*)&vGrp, sizeof(vGrp));
        RegSetValueExW(hk, L"ToolTermSwitcher", 0, REG_DWORD, (const BYTE*)&vTerm, sizeof(vTerm));
        RegSetValueExW(hk, L"ToolStartExpose", 0, REG_DWORD, (const BYTE*)&vStart, sizeof(vStart));
        RegSetValueExW(hk, L"ToolHotbar", 0, REG_DWORD, (const BYTE*)&vHot, sizeof(vHot));
        RegSetValueExW(hk, L"ToolAutoPower", 0, REG_DWORD, (const BYTE*)&vPwr, sizeof(vPwr));
        RegSetValueExW(hk, L"ToolExtensions", 0, REG_DWORD, (const BYTE*)&vExt, sizeof(vExt));
        RegCloseKey(hk);
    }
}

static void LoadExposeWindowsFromCache(void) {
    if (!g_allWins) return;
    g_allWinCount = 0;
    EnterCriticalSection(&g_expLock);
    for (int g = 0; g < g_wsGroupCount; g++) {
        for (int i = 0; i < g_wsGroups[g].winCount; i++) {
            g_wsGroups[g].wins[i].hIcon = GetCachedProcIcon(g_wsGroups[g].wins[i].pid, g_wsGroups[g].wins[i].procName);
        }
    }
    if (g_expMode == 0 && !g_expCompactAll) {
        // Per-desktop mode: only include windows from focused/displayed workspace(s)
        for (int g = 0; g < g_wsGroupCount; g++) {
            if (!g_wsGroups[g].hasFocus && !g_wsGroups[g].isDisplayed) continue;
            for (int i = 0; i < g_wsGroups[g].winCount && g_allWinCount < MAX_WINS; i++) {
                g_allWins[g_allWinCount++] = g_wsGroups[g].wins[i];
            }
        }
    } else {
        for (int i = 0; i < g_wsWinCount && g_allWinCount < MAX_WINS; i++) {
            WinItem it = g_wsWins[i];
            it.hIcon = GetCachedProcIcon(it.pid, it.procName);
            g_allWins[g_allWinCount++] = it;
        }
    }
    LeaveCriticalSection(&g_expLock);

    if (g_allWinCount == 0 && g_expMode == 0 && g_expCompactAll) {
        EnumWindows(EnumWinsFallbackCb, 0);
    }
    qsort(g_allWins, g_allWinCount, sizeof(WinItem), CmpWinItem);
    ApplyExposeFilter();
}

static void LayoutExpose(void) {
    RECT rc; GetClientRect(g_hwndExpose, &rc);
    int w = rc.right, h = rc.bottom;
    if (g_expMode == 1) {
        // Full-screen multi-workspace Expose: centered search bar in header, hide listbox
        int fw = Px(380);
        if (fw > w - Px(400)) fw = w - Px(400);
        if (fw < Px(200)) fw = Px(200);
        int fx = (w - fw) / 2;
        int fy = Px(14);
        SetWindowPos(g_hwndExpFilter, NULL, fx, fy, fw, Px(30), SWP_NOZORDER);
        ShowWindow(g_hwndExpList, SW_HIDE);
    } else {
        // Compact right-side panel for Start Menu
        int pad = Px(16);
        SetWindowPos(g_hwndExpFilter, NULL, pad, Px(38), w - pad * 2, Px(28), SWP_NOZORDER);
        SetWindowPos(g_hwndExpList, NULL, pad, Px(74), w - pad * 2, h - Px(110), SWP_NOZORDER);
        ShowWindow(g_hwndExpList, SW_SHOW);
    }
}

static void GetFocusedMonitorWorkArea(RECT* outWork, int* outIsPrimary) {
    HMONITOR hm = NULL;
    POINT pt;
    if (GetCursorPos(&pt)) hm = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
    if (!hm) {
        HWND fg = GetForegroundWindow();
        if (fg && fg != g_hwndExpose && fg != g_hwndBar && fg != g_hwndScratch) {
            hm = MonitorFromWindow(fg, MONITOR_DEFAULTTONEAREST);
        }
    }
    MONITORINFO mi; mi.cbSize = sizeof(mi);
    if (hm && GetMonitorInfoW(hm, &mi)) {
        *outWork = mi.rcWork;
        if (outIsPrimary) *outIsPrimary = (mi.dwFlags & MONITORINFOF_PRIMARY) != 0;
        return;
    }
    SystemParametersInfoW(SPI_GETWORKAREA, 0, outWork, 0);
    if (outIsPrimary) *outIsPrimary = 1;
}

static void PositionExposeOnRight(void) {
    RECT wa;
    int isPrim = 1;
    GetFocusedMonitorWorkArea(&wa, &isPrim);
    int waW = wa.right - wa.left;
    int margin = Px(12);
    int taskbarReserve = Px(56);
    int topY = wa.top + margin;
    int availH = wa.bottom - taskbarReserve - margin - topY;
    if (availH < Px(260)) availH = Px(260);
    int w = waW * 2 / 5;
    if (w < Px(360)) w = Px(360);
    if (w > Px(560)) w = Px(560);
    if (w > waW - margin * 2) w = waW - margin * 2;
    int x = wa.right - w - margin;
    SetWindowPos(g_hwndExpose, HWND_TOPMOST, x, topY, w, availH, SWP_NOACTIVATE);
    LayoutExpose();
}

static void PositionExposeFullscreen(void) {
    RECT wa;
    int isPrim = 1;
    GetFocusedMonitorWorkArea(&wa, &isPrim);
    int topY = wa.top;
    int x = wa.left;
    int y = topY;
    int w = wa.right - wa.left;
    int h = wa.bottom - topY;
    SetWindowPos(g_hwndExpose, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE);
    LayoutExpose();
}

static void FocusWinItem(const WinItem* it) {
    if (!it) return;
    HideExpose();
    if (it->wsName[0]) {
        char wsUtf8[64], cmd[128];
        WideCharToMultiByte(CP_UTF8, 0, it->wsName, -1, wsUtf8, sizeof(wsUtf8), NULL, NULL);
        snprintf(cmd, sizeof(cmd), "command focus --workspace %s", wsUtf8);
        WsSendText(cmd);
    }
    if (it->id[0]) {
        char cmd[128];
        snprintf(cmd, sizeof(cmd), "command --id %s focus", it->id);
        WsSendText(cmd);
    }
    if (it->hwnd && IsWindow(it->hwnd)) {
        if (IsIconic(it->hwnd)) ShowWindow(it->hwnd, SW_RESTORE);
        DWORD fgTid = GetWindowThreadProcessId(GetForegroundWindow(), NULL);
        DWORD myTid = GetCurrentThreadId();
        DWORD targetTid = GetWindowThreadProcessId(it->hwnd, NULL);
        if (fgTid && fgTid != myTid) AttachThreadInput(myTid, fgTid, TRUE);
        if (targetTid && targetTid != myTid) AttachThreadInput(myTid, targetTid, TRUE);
        BringWindowToTop(it->hwnd);
        SetForegroundWindow(it->hwnd);
        if (targetTid && targetTid != myTid) AttachThreadInput(myTid, targetTid, FALSE);
        if (fgTid && fgTid != myTid) AttachThreadInput(myTid, fgTid, FALSE);

        POINT cur;
        RECT wr;
        if (GetCursorPos(&cur) && GetWindowRect(it->hwnd, &wr)) {
            HMONITOR hCur = MonitorFromPoint(cur, MONITOR_DEFAULTTONEAREST);
            HMONITOR hWin = MonitorFromWindow(it->hwnd, MONITOR_DEFAULTTONEAREST);
            if (hCur && hWin && hCur != hWin) {
                SetCursorPos((wr.left + wr.right) / 2, (wr.top + wr.bottom) / 2);
            }
        }
    }
}

static void FocusSelectedExpose(void) {
    if (g_expMode == 1) {
        if (g_expSelWs < 0 || g_expSelWs >= g_filtGroupCount) return;
        WorkspaceGroup* grp = &g_filtGroups[g_expSelWs];
        if (g_expSelWin < 0 || g_expSelWin >= grp->winCount) {
            // Empty workspace card selected: just switch to that workspace
            if (grp->name[0]) {
                char wsUtf8[64], cmd[128];
                WideCharToMultiByte(CP_UTF8, 0, grp->name, -1, wsUtf8, sizeof(wsUtf8), NULL, NULL);
                HideExpose();
                snprintf(cmd, sizeof(cmd), "command focus --workspace %s", wsUtf8);
                WsSendText(cmd);
            }
            return;
        }
        WinItem copy = grp->wins[g_expSelWin];
        FocusWinItem(&copy);
        return;
    }
    int idx = (int)SendMessageW(g_hwndExpList, LB_GETCURSEL, 0, 0);
    if (idx < 0 || idx >= g_filtWinCount) return;
    if (g_filtMeta[idx].rowType == 1) {
        // Group header: expand/collapse inline instead of closing panel
        g_expSel = idx;
        ToggleExpandedGroup(g_filtWins[idx].procName);
        ApplyExposeFilter();
        return;
    }
    WinItem it = g_filtWins[idx];
    FocusWinItem(&it);
}

static void CloseSelectedExpose(void) {
    if (g_expMode == 1) {
        if (g_expSelWs < 0 || g_expSelWs >= g_filtGroupCount) return;
        WorkspaceGroup* grp = &g_filtGroups[g_expSelWs];
        if (g_expSelWin < 0 || g_expSelWin >= grp->winCount) return;
        WinItem target = grp->wins[g_expSelWin];
        if (target.hwnd && IsWindow(target.hwnd)) PostMessageW(target.hwnd, WM_CLOSE, 0, 0);
        if (target.id[0]) {
            char cmd[128];
            snprintf(cmd, sizeof(cmd), "command --id %s close", target.id);
            WsSendText(cmd);
        }
        // Optimistically remove from g_wsGroups
        EnterCriticalSection(&g_expLock);
        for (int g = 0; g < g_wsGroupCount; g++) {
            for (int i = 0; i < g_wsGroups[g].winCount; i++) {
                if (g_wsGroups[g].wins[i].hwnd == target.hwnd) {
                    for (int j = i; j < g_wsGroups[g].winCount - 1; j++) g_wsGroups[g].wins[j] = g_wsGroups[g].wins[j + 1];
                    g_wsGroups[g].winCount--;
                    break;
                }
            }
        }
        LeaveCriticalSection(&g_expLock);
        ApplyExposeFilter();
        return;
    }
    int idx = (int)SendMessageW(g_hwndExpList, LB_GETCURSEL, 0, 0);
    if (idx < 0 || idx >= g_filtWinCount) return;
    if (g_filtMeta[idx].rowType == 1) return; // Don't mass-close group header
    HWND target = g_filtWins[idx].hwnd;
    if (target && IsWindow(target)) PostMessageW(target, WM_CLOSE, 0, 0);
    for (int i = 0; i < g_allWinCount; i++) {
        if (g_allWins[i].hwnd == target) {
            for (int j = i; j < g_allWinCount - 1; j++) g_allWins[j] = g_allWins[j + 1];
            g_allWinCount--;
            break;
        }
    }
    ApplyExposeFilter();
}

static void EnsureSelectedWsVisible(void) {
    if (g_expMode != 1 || g_expSelWs < 0 || g_expSelWs >= g_filtGroupCount) return;
    RECT rc; GetClientRect(g_hwndExpose, &rc);
    int pad = Px(24);
    RECT cr = g_filtGroups[g_expSelWs].cardRect;
    if (cr.right <= cr.left) return;
    // cr is already shifted by -g_expScrollX
    if (cr.left < pad) {
        g_expScrollX -= (pad - cr.left);
    } else if (cr.right > rc.right - pad) {
        g_expScrollX += (cr.right - (rc.right - pad));
    }
    if (g_expScrollX < 0) g_expScrollX = 0;
    if (g_expScrollX > g_expMaxScrollX) g_expScrollX = g_expMaxScrollX;
}

static void StepExposeSel(int delta) {
    if (g_expMode == 1) {
        if (g_filtGroupCount <= 0) return;
        WorkspaceGroup* grp = &g_filtGroups[g_expSelWs];
        if (grp->winCount <= 0) return;
        int next = g_expSelWin + delta;
        if (next < 0) {
            if (g_expSelWs > 0) {
                g_expSelWs--;
                int prevCnt = g_filtGroups[g_expSelWs].winCount;
                g_expSelWin = prevCnt > 0 ? prevCnt - 1 : 0;
            } else {
                g_expSelWin = 0;
            }
        } else if (next >= grp->winCount) {
            if (g_expSelWs < g_filtGroupCount - 1) {
                g_expSelWs++;
                g_expSelWin = 0;
            } else {
                g_expSelWin = grp->winCount - 1;
            }
        } else {
            g_expSelWin = next;
        }
        EnsureSelectedWsVisible();
        InvalidateRect(g_hwndExpose, NULL, FALSE);
        return;
    }
    if (g_filtWinCount <= 0) return;
    int cur = (int)SendMessageW(g_hwndExpList, LB_GETCURSEL, 0, 0);
    if (cur < 0) cur = 0;
    int next = cur + delta;
    if (next < 0) next = 0;
    if (next >= g_filtWinCount) next = g_filtWinCount - 1;
    g_expSel = next;
    SendMessageW(g_hwndExpList, LB_SETCURSEL, next, 0);
}

static void StepExposeWs(int delta) {
    if (g_expMode != 1 || g_filtGroupCount <= 0) return;
    int nextWs = g_expSelWs + delta;
    if (nextWs < 0) nextWs = 0;
    if (nextWs >= g_filtGroupCount) nextWs = g_filtGroupCount - 1;
    if (nextWs == g_expSelWs) return;
    g_expSelWs = nextWs;
    int cnt = g_filtGroups[g_expSelWs].winCount;
    if (cnt <= 0) g_expSelWin = 0;
    else if (g_expSelWin >= cnt) g_expSelWin = cnt - 1;
    EnsureSelectedWsVisible();
    InvalidateRect(g_hwndExpose, NULL, FALSE);
}

static void ScrollExposeX(int dx) {
    if (g_expMode != 1 || g_expMaxScrollX <= 0) return;
    g_expScrollX += dx;
    if (g_expScrollX < 0) g_expScrollX = 0;
    if (g_expScrollX > g_expMaxScrollX) g_expScrollX = g_expMaxScrollX;
    InvalidateRect(g_hwndExpose, NULL, FALSE);
}

static void ShowExpose(int autoFromStart) {
    EnsureExposeBuffers();
    g_expAutoShown = autoFromStart;
    g_expMode = autoFromStart ? 0 : 1;
    g_expVisible = 1;
    g_expScrollX = 0;
    g_expSelWs = 0;
    g_expSelWin = 0;
    // Request fresh workspaces+windows tree over persistent WS (zero subprocess fork, <1ms!)
    WsSendText("query workspaces");
    if (g_expMode == 1) PositionExposeFullscreen();
    else PositionExposeOnRight();
    SetWindowTextW(g_hwndExpFilter, L"");
    LoadExposeWindowsFromCache();
    // Pre-select the focused workspace / window
    if (g_expMode == 1 && g_filtGroupCount > 0) {
        for (int g = 0; g < g_filtGroupCount; g++) {
            if (g_filtGroups[g].hasFocus) {
                g_expSelWs = g;
                for (int i = 0; i < g_filtGroups[g].winCount; i++) {
                    if (g_filtGroups[g].wins[i].hasFocus) {
                        g_expSelWin = i;
                        break;
                    }
                }
                break;
            }
        }
    }
    ShowWindow(g_hwndExpose, autoFromStart ? SW_SHOWNOACTIVATE : SW_SHOW);
    InvalidateRect(g_hwndExpose, NULL, FALSE);
    InvalidateTopBar();
    if (!autoFromStart) {
        ForceForegroundWindow(g_hwndExpose);
        if (g_hwndExpFilter && IsWindowVisible(g_hwndExpFilter)) {
            SetFocus(g_hwndExpFilter);
        } else {
            SetFocus(g_hwndExpose);
        }
    }
}

static void HideExpose(void) {
    if (!g_expVisible) return;
    g_expAutoShown = 0;
    g_expVisible = 0;
    ShowWindow(g_hwndExpose, SW_HIDE);
    BackBufFree(&g_bbExp);
    FreeExposeBuffers();
    InvalidateTopBar();
    TrimWorkingSet();
}

static void ToggleExpose(void) {
    if (g_expVisible && g_expMode == 1) HideExpose();
    else ShowExpose(0);
}

static LRESULT CALLBACK ExposeFilterProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_KEYDOWN) {
        if (wp == VK_ESCAPE) { HideExpose(); return 0; }
        if (wp == VK_RETURN) { FocusSelectedExpose(); return 0; }
        if (wp == VK_DOWN)   { StepExposeSel(1); return 0; }
        if (wp == VK_UP)     { StepExposeSel(-1); return 0; }
        if (wp == VK_RIGHT && g_expMode == 1 && GetWindowTextLengthW(hwnd) == 0) { StepExposeWs(1); return 0; }
        if (wp == VK_LEFT  && g_expMode == 1 && GetWindowTextLengthW(hwnd) == 0) { StepExposeWs(-1); return 0; }
        if (wp == VK_DELETE && GetWindowTextLengthW(hwnd) == 0) { CloseSelectedExpose(); return 0; }
    } else if (msg == WM_MOUSEHWHEEL) {
        short delta = GET_WHEEL_DELTA_WPARAM(wp);
        if (g_expMode == 1 && g_expMaxScrollX > 0) ScrollExposeX(delta > 0 ? Px(120) : -Px(120));
        else if (delta > 0) StepExposeSel(1);
        else if (delta < 0) StepExposeSel(-1);
        return 0;
    } else if (msg == WM_XBUTTONDOWN) {
        WORD btn = GET_XBUTTON_WPARAM(wp);
        if (btn == XBUTTON1) HideExpose();
        else if (btn == XBUTTON2) FocusSelectedExpose();
        return 0;
    }
    return CallWindowProcW(g_origFilterProc, hwnd, msg, wp, lp);
}

static LRESULT CALLBACK ExposeListProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_MOUSEMOVE) {
        LRESULT idx = SendMessageW(hwnd, LB_ITEMFROMPOINT, 0, lp);
        if (HIWORD(idx) == 0) {
            int i = LOWORD(idx);
            int cur = (int)SendMessageW(hwnd, LB_GETCURSEL, 0, 0);
            if (i >= 0 && i < g_filtWinCount && i != cur) {
                g_expSel = i;
                SendMessageW(hwnd, LB_SETCURSEL, i, 0);
            }
        }
        return 0;
    } else if (msg == WM_LBUTTONDOWN) {
        LRESULT idx = SendMessageW(hwnd, LB_ITEMFROMPOINT, 0, lp);
        if (HIWORD(idx) == 0) {
            int i = LOWORD(idx);
            if (i >= 0 && i < g_filtWinCount) {
                g_expSel = i;
                SendMessageW(hwnd, LB_SETCURSEL, i, 0);
                if (g_filtMeta[i].rowType == 1) {
                    // Group header dropdown: open immediately on mouse DOWN and track drag-release
                    if (!g_filtMeta[i].isExpanded) {
                        ToggleExpandedGroup(g_filtWins[i].procName);
                        ApplyExposeFilter();
                        g_expDragActive = 1;
                        g_expDragStartIdx = i;
                        SetCapture(hwnd);
                    } else {
                        // Already open: collapse on click
                        ToggleExpandedGroup(g_filtWins[i].procName);
                        ApplyExposeFilter();
                    }
                    return 0;
                }
                // Regular window item: single-click focus!
                FocusSelectedExpose();
                return 0;
            }
        }
    } else if (msg == WM_LBUTTONUP) {
        if (g_expDragActive) {
            g_expDragActive = 0;
            ReleaseCapture();
            LRESULT idx = SendMessageW(hwnd, LB_ITEMFROMPOINT, 0, lp);
            if (HIWORD(idx) == 0) {
                int i = LOWORD(idx);
                if (i >= 0 && i < g_filtWinCount && i != g_expDragStartIdx && g_filtMeta[i].rowType != 1) {
                    g_expSel = i;
                    SendMessageW(hwnd, LB_SETCURSEL, i, 0);
                    g_expDragStartIdx = -1;
                    FocusSelectedExpose();
                    return 0;
                }
            }
            // Released on trigger header (or outside): keep expanded!
            g_expDragStartIdx = -1;
            return 0;
        }
    } else if (msg == WM_CAPTURECHANGED) {
        g_expDragActive = 0;
        g_expDragStartIdx = -1;
    } else if (msg == WM_KEYDOWN) {
        if (wp == VK_ESCAPE) { HideExpose(); return 0; }
        if (wp == VK_RETURN) { FocusSelectedExpose(); return 0; }
        if (wp == VK_DELETE) { CloseSelectedExpose(); return 0; }
    } else if (msg == WM_CHAR && wp >= 32 && wp != 127 && g_hwndExpFilter && IsWindowVisible(g_hwndExpFilter)) {
        SetFocus(g_hwndExpFilter);
        SendMessageW(g_hwndExpFilter, WM_CHAR, wp, lp);
        return 0;
    } else if (msg == WM_MOUSEHWHEEL) {
        short delta = GET_WHEEL_DELTA_WPARAM(wp);
        if (delta > 0) StepExposeSel(1);
        else if (delta < 0) StepExposeSel(-1);
        return 0;
    } else if (msg == WM_XBUTTONDOWN) {
        WORD btn = GET_XBUTTON_WPARAM(wp);
        if (btn == XBUTTON1) HideExpose();
        else if (btn == XBUTTON2) FocusSelectedExpose();
        return 0;
    }
    return CallWindowProcW(g_origListProc, hwnd, msg, wp, lp);
}

static void PaintExposeFullscreen(HWND hwnd, HDC hdcOut) {
    RECT rc; GetClientRect(hwnd, &rc);
    int w = rc.right, h = rc.bottom;
    if (w <= 0 || h <= 0) return;

    HDC hdc = BackBufEnsure(&g_bbExp, hdcOut, w, h);
    if (!hdc) return;

    FillRect(hdc, &rc, g_brBg);

    int hdrH = Px(58);
    int footH = Px(34);
    int padX = Px(28);
    int padTop = hdrH + Px(14);
    int availH = h - padTop - footH - Px(14);

    // Header bar background + hairline
    RECT hdrRc = { 0, 0, w, hdrH };
    FillRect(hdc, &hdrRc, g_brCard);
    {
        HPEN oldP = (HPEN)SelectObject(hdc, g_penBorder);
        MoveToEx(hdc, 0, hdrH - 1, NULL);
        LineTo(hdc, w, hdrH - 1);
        SelectObject(hdc, oldP);
    }

    // Header left: title + count
    int totalWins = 0;
    for (int g = 0; g < g_filtGroupCount; g++) totalWins += g_filtGroups[g].winCount;
    RECT hr = { padX, 0, w / 2 - Px(200), hdrH };
    DrawTextCell(hdc, g_fontHead, L"WORKSPACES \u00B7 EXPOSE", &hr, COL_ACCENT, DT_LEFT);

    wchar_t summary[64];
    wsprintfW(summary, L"%d workspaces \u00B7 %d windows", g_filtGroupCount, totalWins);
    RECT sr = { w / 2 + Px(206), 0, w - padX, hdrH };
    DrawTextCell(hdc, g_fontSub, summary, &sr, COL_MUTED2, DT_RIGHT);

    // Workspace responsive wrapping grid (always fits inside ClientSize.Width symmetrically)
    int wsCnt = g_filtGroupCount;
    if (wsCnt == 0) {
        RECT emptyRc = { padX, padTop, w - padX, padTop + availH };
        DrawTextCell(hdc, g_fontHead, L"No matching windows", &emptyRc, COL_MUTED2, DT_CENTER);
        g_expMaxScrollX = 0;
        g_expScrollX = 0;
    } else {
        int colGap = Px(16);
        int rowGapGrid = Px(16);
        int availW = w - padX * 2;
        int minColW = Px(260);
        int maxCols = (availW + colGap) / (minColW + colGap);
        if (maxCols < 1) maxCols = 1;
        if (maxCols > 5) maxCols = 5;
        int cols = (wsCnt < maxCols) ? wsCnt : maxCols;
        int rows = (wsCnt + cols - 1) / cols;

        int colW = (availW - (cols - 1) * colGap) / cols;
        if (cols == 1 && colW > Px(820)) colW = Px(820);
        int totalW = cols * colW + (cols - 1) * colGap;
        int startX = padX + (availW - totalW) / 2;

        g_expMaxScrollX = 0;
        g_expScrollX = 0;

        int wsHdrH = Px(42);
        int rowH = Px(58);
        int rowGap = Px(8);
        int maxCardH = (availH - (rows - 1) * rowGapGrid) / rows;
        if (maxCardH < Px(120)) maxCardH = Px(120);

        for (int r = 0; r < rows; r++) {
            int rowStart = r * cols;
            int rowEnd = rowStart + cols;
            if (rowEnd > wsCnt) rowEnd = wsCnt;
            int rowCols = rowEnd - rowStart;
            int rowTotalW = rowCols * colW + (rowCols - 1) * colGap;
            int rowStartX = (rows > 1 && rowCols < cols) ? (padX + (availW - rowTotalW) / 2) : startX;
            int cy = padTop + r * (maxCardH + rowGapGrid);

            for (int g = rowStart; g < rowEnd; g++) {
                WorkspaceGroup* grp = &g_filtGroups[g];
                int colIdx = g - rowStart;
                int cx = rowStartX + colIdx * (colW + colGap);

                // Compute tight card height when fewer windows, clamped so nothing clips past bottom footer
                int needH = wsHdrH + Px(14) + (grp->winCount > 0 ? grp->winCount * (rowH + rowGap) - rowGap : Px(56)) + Px(14);
                int ch = needH < maxCardH ? needH : maxCardH;
                if (ch < Px(120)) ch = Px(120);
                if (cy + ch > h - footH - Px(8)) ch = (h - footH - Px(8)) - cy;
                if (ch < Px(60)) continue;

                RECT cr = { cx, cy, cx + colW, cy + ch };
                grp->cardRect = cr;

            // Skip completely offscreen cards
            if (cr.right < 0 || cr.left > w) continue;

            // Card background
            FillRect(hdc, &cr, g_brCard);

            // Workspace header strip
            RECT whr = { cr.left, cr.top, cr.right, cr.top + wsHdrH };
            FillRect(hdc, &whr, (grp->hasFocus || g == g_expSelWs) ? g_brHover : g_brBg);

            // Badge text
            wchar_t badge[40];
            int isScratch = (_wcsicmp(grp->name, L"scratch") == 0);
            if (isScratch) wsprintfW(badge, L"Scratch");
            else wsprintfW(badge, L"WS %s", grp->name);

            COLORREF wsCol = GetWorkspaceColor(grp->name);
            int bw = MeasureTextW(hdc, g_fontHead, badge) + Px(20);
            RECT brc = { cr.left + Px(12), cr.top + Px(8), cr.left + Px(12) + bw, cr.top + wsHdrH - Px(8) };
            SetDCBrushColor(hdc, wsCol);
            FillRect(hdc, &brc, (HBRUSH)GetStockObject(DC_BRUSH));
            DrawTextCell(hdc, g_fontHead, badge, &brc, isScratch ? COL_FG : COL_BG, DT_CENTER);

            // Window count / state on right of workspace header
            wchar_t meta[48];
            if (grp->hasFocus) wsprintfW(meta, L"ACTIVE \u00B7 %d", grp->winCount);
            else if (grp->isDisplayed) wsprintfW(meta, L"SHOWN \u00B7 %d", grp->winCount);
            else wsprintfW(meta, L"%d", grp->winCount);
            RECT mrc = { brc.right + Px(8), cr.top, cr.right - Px(14), cr.top + wsHdrH };
            DrawTextCell(hdc, g_fontSub, meta, &mrc, grp->hasFocus ? COL_CYAN : COL_MUTED2, DT_RIGHT);

            // Divider under workspace header
            {
                HPEN oldP = (HPEN)SelectObject(hdc, grp->hasFocus ? g_penAccent : g_penBorder);
                MoveToEx(hdc, cr.left, cr.top + wsHdrH, NULL);
                LineTo(hdc, cr.right, cr.top + wsHdrH);
                SelectObject(hdc, oldP);
            }

            // Windows inside workspace card
            int wy = cr.top + wsHdrH + Px(12);
            int innerPad = Px(12);
            if (grp->winCount == 0) {
                RECT er = { cr.left + innerPad, wy, cr.right - innerPad, wy + Px(44) };
                DrawTextCell(hdc, g_fontSub, L"Empty workspace", &er, COL_MUTED, DT_CENTER);
            } else {
                for (int i = 0; i < grp->winCount; i++) {
                    WinItem* it = &grp->wins[i];
                    if (wy + rowH > cr.bottom - Px(8)) {
                        ZeroMemory(&it->hitRect, sizeof(RECT));
                        continue;
                    }
                    RECT wr = { cr.left + innerPad, wy, cr.right - innerPad, wy + rowH };
                    it->hitRect = wr;

                    int isSel = (g == g_expSelWs && i == g_expSelWin);
                    FillRect(hdc, &wr, isSel ? g_brSel : g_brBg);

                    if (isSel) {
                        RECT bar = { wr.left, wr.top, wr.left + Px(3), wr.bottom };
                        SetDCBrushColor(hdc, COL_ACCENT);
                        FillRect(hdc, &bar, (HBRUSH)GetStockObject(DC_BRUSH));
                    } else if (it->hasFocus) {
                        RECT bar = { wr.left, wr.top, wr.left + Px(3), wr.bottom };
                        SetDCBrushColor(hdc, COL_CYAN);
                        FillRect(hdc, &bar, (HBRUSH)GetStockObject(DC_BRUSH));
                    }

                    // Cached icon
                    int iconSz = Px(28);
                    int ix = wr.left + Px(12);
                    int iy = wr.top + (rowH - iconSz) / 2;
                    if (it->hIcon) {
                        DrawIconEx(hdc, ix, iy, it->hIcon, iconSz, iconSz, 0, NULL, DI_NORMAL);
                    } else {
                        HBRUSH oldBr = (HBRUSH)SelectObject(hdc, g_brHover);
                        Ellipse(hdc, ix + Px(4), iy + Px(4), ix + iconSz - Px(4), iy + iconSz - Px(4));
                        SelectObject(hdc, oldBr);
                    }

                    // Title + process name
                    int tx = ix + iconSz + Px(12);
                    int tagW = (it->hasFocus || it->isMinimized) ? Px(46) : 0;
                    int trRight = wr.right - Px(12) - tagW;
                    RECT tr1 = { tx, wr.top + Px(9), trRight, wr.top + Px(31) };
                    RECT tr2 = { tx, wr.top + Px(30), trRight, wr.top + Px(49) };
                    DrawTextCell(hdc, g_fontRowBold, it->title, &tr1, isSel ? RGB(255,255,255) : COL_FG, DT_LEFT | DT_END_ELLIPSIS);
                    DrawTextCell(hdc, g_fontSub, it->procName, &tr2, isSel ? COL_CYAN : COL_MUTED2, DT_LEFT | DT_END_ELLIPSIS);

                    if (tagW > 0) {
                        RECT tg = { trRight + Px(4), wr.top, wr.right - Px(10), wr.bottom };
                        DrawTextCell(hdc, g_fontSub, it->hasFocus ? L"FOCUS" : L"MIN", &tg,
                                     it->hasFocus ? COL_CYAN : COL_MUTED, DT_RIGHT);
                    }

                    wy += rowH + rowGap;
                }
            }

            // Card border
            HBRUSH oldBr = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
            HPEN oldP = (HPEN)SelectObject(hdc, (g == g_expSelWs || grp->hasFocus) ? g_penAccent : g_penBorder);
            Rectangle(hdc, cr.left, cr.top, cr.right, cr.bottom);
            SelectObject(hdc, oldP);
            SelectObject(hdc, oldBr);
            }
        }
    }

    // Footer bar
    RECT ftrRc = { 0, h - footH, w, h };
    FillRect(hdc, &ftrRc, g_brCard);
    {
        HPEN oldP = (HPEN)SelectObject(hdc, g_penBorder);
        MoveToEx(hdc, 0, h - footH, NULL);
        LineTo(hdc, w, h - footH);
        SelectObject(hdc, oldP);
    }
    RECT fr = { padX, h - footH, w - padX, h };
    DrawTextCell(hdc, g_fontSub,
                 L"\u2191\u2193\u2190\u2192 navigate  \u00B7  Enter / Click focus  \u00B7  Del close  \u00B7  Swipe scroll  \u00B7  Esc hide",
                 &fr, COL_MUTED2, DT_CENTER);

    BitBlt(hdcOut, 0, 0, w, h, hdc, 0, 0, SRCCOPY);
}

static LRESULT CALLBACK ExposeProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CREATE:
            g_hwndExpFilter = CreateWindowExW(
                WS_EX_CLIENTEDGE, L"EDIT", L"",
                WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                Px(16), Px(38), Px(300), Px(28),
                hwnd, (HMENU)(INT_PTR)ID_EXPOSE_FILTER, g_hInst, NULL);
            SendMessageW(g_hwndExpFilter, WM_SETFONT, (WPARAM)g_fontFilter, TRUE);
            g_origFilterProc = (WNDPROC)SetWindowLongPtrW(g_hwndExpFilter, GWLP_WNDPROC, (LONG_PTR)ExposeFilterProc);

            g_hwndExpList = CreateWindowExW(
                0, L"LISTBOX", L"",
                WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_OWNERDRAWFIXED | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT,
                Px(16), Px(74), Px(300), Px(300),
                hwnd, (HMENU)(INT_PTR)ID_EXPOSE_LIST, g_hInst, NULL);
            SendMessageW(g_hwndExpList, LB_SETITEMHEIGHT, 0, Px(42));
            g_origListProc = (WNDPROC)SetWindowLongPtrW(g_hwndExpList, GWLP_WNDPROC, (LONG_PTR)ExposeListProc);
            return 0;

        case WM_APP_WINDOWS_UPDATED:
            if (g_expVisible) LoadExposeWindowsFromCache();
            return 0;

        case WM_COMMAND:
            if (LOWORD(wp) == ID_EXPOSE_FILTER && HIWORD(wp) == EN_CHANGE) {
                ApplyExposeFilter();
                return 0;
            }
            break;

        case WM_CTLCOLOREDIT: {
            HDC hdc = (HDC)wp;
            SetTextColor(hdc, COL_FG);
            SetBkColor(hdc, COL_CARD);
            return (LRESULT)g_brCard;
        }

        case WM_CTLCOLORLISTBOX:
            return (LRESULT)g_brCard;

        case WM_DRAWITEM: {
            LPDRAWITEMSTRUCT dis = (LPDRAWITEMSTRUCT)lp;
            if (dis->CtlID != ID_EXPOSE_LIST) break;
            if ((int)dis->itemID < 0 || (int)dis->itemID >= g_filtWinCount) return TRUE;

            WinItem* it = &g_filtWins[dis->itemID];
            CompactRowMeta* meta = &g_filtMeta[dis->itemID];
            int sel = (dis->itemState & ODS_SELECTED) != 0;

            if (meta->rowType == 1) {
                // Collapsed/expanded group header row
                FillRect(dis->hDC, &dis->rcItem, sel ? g_brSel : g_brBg);
                int iconSz = Px(24);
                int ix = dis->rcItem.left + Px(10);
                int iy = dis->rcItem.top + (dis->rcItem.bottom - dis->rcItem.top - iconSz) / 2;
                if (it->hIcon) {
                    DrawIconEx(dis->hDC, ix, iy, it->hIcon, iconSz, iconSz, 0, NULL, DI_NORMAL);
                }
                int badgeW = Px(26);
                int badgeH = Px(18);
                int bx = dis->rcItem.right - badgeW - Px(10);
                int by = dis->rcItem.top + (dis->rcItem.bottom - dis->rcItem.top - badgeH) / 2;
                RECT brc = { bx, by, bx + badgeW, by + badgeH };
                FillRect(dis->hDC, &brc, g_brHover);
                wchar_t cntTxt[16];
                wsprintfW(cntTxt, L"%d", meta->groupCount);
                DrawTextCell(dis->hDC, g_fontSub, cntTxt, &brc, COL_CYAN, DT_CENTER);

                int tx = ix + iconSz + Px(10);
                RECT tr1 = { tx, dis->rcItem.top + Px(4), bx - Px(8), dis->rcItem.top + Px(23) };
                RECT tr2 = { tx, dis->rcItem.top + Px(22), bx - Px(8), dis->rcItem.top + Px(38) };
                DrawTextCell(dis->hDC, g_fontRowBold, it->procName, &tr1, sel ? RGB(255,255,255) : COL_FG, DT_LEFT | DT_END_ELLIPSIS);
                DrawTextCell(dis->hDC, g_fontSub, meta->isExpanded ? L"\u25BE click to collapse" : L"\u25B8 click to expand", &tr2, COL_ACCENT, DT_LEFT);
                return TRUE;
            }

            if (it->wsName[0]) {
                int isScratch = (_wcsicmp(it->wsName, L"scratch") == 0);
                COLORREF wsCol = GetWorkspaceColor(it->wsName);
                COLORREF tileCol = isScratch
                    ? (sel ? RGB(22, 28, 48) : RGB(12, 16, 30))
                    : BlendColor(sel ? COL_SEL : COL_CARD, wsCol, sel ? 0.18 : 0.10);
                HBRUSH tileBr = CreateSolidBrush(tileCol);
                FillRect(dis->hDC, &dis->rcItem, tileBr);
                DeleteObject(tileBr);
            } else {
                FillRect(dis->hDC, &dis->rcItem, sel ? g_brSel : g_brCard);
            }
            int indent = (meta->rowType == 2) ? Px(20) : 0;
            if (meta->rowType == 2) {
                RECT bar = { dis->rcItem.left + Px(10), dis->rcItem.top, dis->rcItem.left + Px(12), dis->rcItem.bottom };
                FillRect(dis->hDC, &bar, g_brSel);
            }

            int iconSz = (meta->rowType == 2) ? Px(18) : Px(24);
            int ix = dis->rcItem.left + Px(10) + indent;
            int iy = dis->rcItem.top + (dis->rcItem.bottom - dis->rcItem.top - iconSz) / 2;
            if (it->hIcon) {
                DrawIconEx(dis->hDC, ix, iy, it->hIcon, iconSz, iconSz, 0, NULL, DI_NORMAL);
            } else {
                HBRUSH oldBr = (HBRUSH)SelectObject(dis->hDC, g_brHover);
                Ellipse(dis->hDC, ix + Px(4), iy + Px(4), ix + iconSz - Px(4), iy + iconSz - Px(4));
                SelectObject(dis->hDC, oldBr);
            }

            int tx = ix + iconSz + Px(10);
            int right = dis->rcItem.right - Px(10);
            RECT tr1 = { tx, dis->rcItem.top + Px(4), right, dis->rcItem.top + Px(23) };
            RECT tr2 = { tx, dis->rcItem.top + Px(22), right, dis->rcItem.top + Px(38) };
            DrawTextCell(dis->hDC, g_fontRowBold, it->title, &tr1, sel ? RGB(255,255,255) : COL_FG, DT_LEFT | DT_END_ELLIPSIS);
            wchar_t sub[96];
            if (meta->rowType == 2) {
                if (it->wsName[0]) wsprintfW(sub, L"WS %s", it->wsName);
                else sub[0] = L'\0';
            } else {
                if (it->wsName[0]) wsprintfW(sub, L"%s \u00B7 WS %s", it->procName, it->wsName);
                else lstrcpynW(sub, it->procName, 96);
            }
            DrawTextCell(dis->hDC, g_fontSub, sub, &tr2, sel ? COL_CYAN : COL_MUTED2, DT_LEFT | DT_END_ELLIPSIS);
            return TRUE;
        }

        case WM_MOUSEMOVE:
            if (g_expMode == 1) {
                POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
                int hitWs = -1, hitWin = -1;
                for (int g = 0; g < g_filtGroupCount; g++) {
                    for (int i = 0; i < g_filtGroups[g].winCount; i++) {
                        if (PtInRect(&g_filtGroups[g].wins[i].hitRect, pt)) {
                            hitWs = g;
                            hitWin = i;
                            break;
                        }
                    }
                    if (hitWs >= 0) break;
                }
                if (hitWs >= 0 && (hitWs != g_expSelWs || hitWin != g_expSelWin)) {
                    g_expSelWs = hitWs;
                    g_expSelWin = hitWin;
                    InvalidateRect(hwnd, NULL, FALSE);
                }
                SetCursor(LoadCursorW(NULL, hitWs >= 0 ? IDC_HAND : IDC_ARROW));
                return 0;
            } else {
                POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
                int onChk = PtInRect(&g_rcCompactAllChk, pt) || PtInRect(&g_rcCompactGroupChk, pt);
                SetCursor(LoadCursorW(NULL, onChk ? IDC_HAND : IDC_ARROW));
                return 0;
            }
            break;

        case WM_LBUTTONDOWN:
            if (g_expMode == 1) {
                POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
                for (int g = 0; g < g_filtGroupCount; g++) {
                    for (int i = 0; i < g_filtGroups[g].winCount; i++) {
                        if (PtInRect(&g_filtGroups[g].wins[i].hitRect, pt)) {
                            g_expSelWs = g;
                            g_expSelWin = i;
                            FocusSelectedExpose();
                            return 0;
                        }
                    }
                    // Clicking workspace card header switches to that workspace
                    if (PtInRect(&g_filtGroups[g].cardRect, pt)) {
                        g_expSelWs = g;
                        g_expSelWin = 0;
                        if (g_filtGroups[g].winCount == 0) FocusSelectedExpose();
                        else {
                            char wsUtf8[64], cmd[128];
                            WideCharToMultiByte(CP_UTF8, 0, g_filtGroups[g].name, -1, wsUtf8, sizeof(wsUtf8), NULL, NULL);
                            HideExpose();
                            snprintf(cmd, sizeof(cmd), "command focus --workspace %s", wsUtf8);
                            WsSendText(cmd);
                        }
                        return 0;
                    }
                }
                // Click outside cards (below header, above footer) dismisses
                RECT rc; GetClientRect(hwnd, &rc);
                if (pt.y > Px(58) && pt.y < rc.bottom - Px(34)) {
                    HideExpose();
                }
                return 0;
            } else {
                POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
                if (PtInRect(&g_rcCompactAllChk, pt)) {
                    g_expCompactAll = !g_expCompactAll;
                    SaveShellState();
                    LoadExposeWindowsFromCache();
                    InvalidateRect(hwnd, NULL, FALSE);
                    return 0;
                }
                if (PtInRect(&g_rcCompactGroupChk, pt)) {
                    g_expCompactGroup = !g_expCompactGroup;
                    SaveShellState();
                    ApplyExposeFilter();
                    InvalidateRect(hwnd, NULL, FALSE);
                    return 0;
                }
            }
            break;

        case WM_KEYDOWN:
            if (wp == VK_ESCAPE) { HideExpose(); return 0; }
            if (wp == VK_RETURN) { FocusSelectedExpose(); return 0; }
            if (wp == VK_DOWN)   { StepExposeSel(1); return 0; }
            if (wp == VK_UP)     { StepExposeSel(-1); return 0; }
            if (wp == VK_RIGHT && g_expMode == 1) { StepExposeWs(1); return 0; }
            if (wp == VK_LEFT  && g_expMode == 1) { StepExposeWs(-1); return 0; }
            if (wp == VK_DELETE) { CloseSelectedExpose(); return 0; }
            break;

        case WM_CHAR:
            if (wp >= 32 && wp != 127 && g_hwndExpFilter && IsWindowVisible(g_hwndExpFilter)) {
                SetFocus(g_hwndExpFilter);
                SendMessageW(g_hwndExpFilter, WM_CHAR, wp, lp);
                return 0;
            }
            break;

        case WM_MOUSEHWHEEL: {
            short delta = GET_WHEEL_DELTA_WPARAM(wp);
            if (g_expMode == 1 && g_expMaxScrollX > 0) ScrollExposeX(delta > 0 ? Px(120) : -Px(120));
            else if (delta > 0) StepExposeSel(1);
            else if (delta < 0) StepExposeSel(-1);
            return 0;
        }

        case WM_MOUSEWHEEL: {
            short delta = GET_WHEEL_DELTA_WPARAM(wp);
            if (g_expMode == 1) StepExposeSel(delta > 0 ? -1 : 1);
            return 0;
        }

        case WM_XBUTTONDOWN: {
            WORD btn = GET_XBUTTON_WPARAM(wp);
            if (btn == XBUTTON1) HideExpose();
            else if (btn == XBUTTON2) FocusSelectedExpose();
            return 0;
        }

        case WM_ERASEBKGND:
            return 1;

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            if (g_expMode == 1) {
                PaintExposeFullscreen(hwnd, hdc);
            } else {
                RECT rc; GetClientRect(hwnd, &rc);
                FillRect(hdc, &rc, g_brBg);

                // Clickable "All desktops" & "Group" checkboxes on right side of header
                int boxSz = Px(14);
                int chkTop = Px(12);
                int chkBot = Px(32);
                int by = chkTop + (chkBot - chkTop - boxSz) / 2;

                // Rightmost: "All desktops"
                const wchar_t* chkLbl = L"All desktops";
                int chkLblW = MeasureTextW(hdc, g_fontSub, chkLbl);
                int chkRight = rc.right - Px(16);
                int chkLeft = chkRight - (boxSz + Px(6) + chkLblW);
                g_rcCompactAllChk.left = chkLeft - Px(4);
                g_rcCompactAllChk.top = chkTop - Px(2);
                g_rcCompactAllChk.right = chkRight + Px(4);
                g_rcCompactAllChk.bottom = chkBot + Px(2);

                // Left of it: "Group"
                const wchar_t* grpLbl = L"Group";
                int grpLblW = MeasureTextW(hdc, g_fontSub, grpLbl);
                int grpRight = chkLeft - Px(14);
                int grpLeft = grpRight - (boxSz + Px(6) + grpLblW);
                g_rcCompactGroupChk.left = grpLeft - Px(4);
                g_rcCompactGroupChk.top = chkTop - Px(2);
                g_rcCompactGroupChk.right = grpRight + Px(4);
                g_rcCompactGroupChk.bottom = chkBot + Px(2);

                RECT hr = { Px(16), Px(12), grpLeft - Px(10), Px(32) };
                DrawTextCell(hdc, g_fontHead, g_expCompactAll ? L"ALL WINDOWS" : L"THIS DESKTOP", &hr, COL_ACCENT, DT_LEFT);

                // Draw "Group" checkbox
                RECT gbx = { grpLeft, by, grpLeft + boxSz, by + boxSz };
                FillRect(hdc, &gbx, g_expCompactGroup ? g_brSel : g_brCard);
                {
                    HPEN oldP = (HPEN)SelectObject(hdc, g_expCompactGroup ? g_penAccent : g_penBorder);
                    HBRUSH oldBr = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
                    Rectangle(hdc, gbx.left, gbx.top, gbx.right, gbx.bottom);
                    SelectObject(hdc, oldBr);
                    SelectObject(hdc, oldP);
                }
                if (g_expCompactGroup) DrawTextCell(hdc, g_fontSub, L"\u2713", &gbx, COL_CYAN, DT_CENTER);
                RECT glr = { grpLeft + boxSz + Px(6), chkTop, grpRight, chkBot };
                DrawTextCell(hdc, g_fontSub, grpLbl, &glr, g_expCompactGroup ? COL_FG : COL_MUTED2, DT_LEFT);

                // Draw "All desktops" checkbox
                RECT bx = { chkLeft, by, chkLeft + boxSz, by + boxSz };
                FillRect(hdc, &bx, g_expCompactAll ? g_brSel : g_brCard);
                {
                    HPEN oldP = (HPEN)SelectObject(hdc, g_expCompactAll ? g_penAccent : g_penBorder);
                    HBRUSH oldBr = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
                    Rectangle(hdc, bx.left, bx.top, bx.right, bx.bottom);
                    SelectObject(hdc, oldBr);
                    SelectObject(hdc, oldP);
                }
                if (g_expCompactAll) DrawTextCell(hdc, g_fontSub, L"\u2713", &bx, COL_CYAN, DT_CENTER);
                RECT lr = { chkLeft + boxSz + Px(6), chkTop, chkRight, chkBot };
                DrawTextCell(hdc, g_fontSub, chkLbl, &lr, g_expCompactAll ? COL_FG : COL_MUTED2, DT_LEFT);

                RECT fr = { Px(16), rc.bottom - Px(28), rc.right - Px(16), rc.bottom - Px(8) };
                DrawTextCell(hdc, g_fontSub, L"Enter / Click focus  \u00B7  Del close  \u00B7  Esc hide", &fr, COL_MUTED2, DT_LEFT);

                HBRUSH oldBr = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
                HPEN oldP = (HPEN)SelectObject(hdc, g_penBorder);
                Rectangle(hdc, 0, 0, rc.right, rc.bottom);
                SelectObject(hdc, oldP);
                SelectObject(hdc, oldBr);
            }
            EndPaint(hwnd, &ps);
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// ---------------- Instant Terminal Switcher ----------------
typedef struct {
    const wchar_t* key;
    const wchar_t* label;
    const wchar_t* hint;
    const wchar_t* profile;
} TermItem;

static const TermItem g_termItems[7] = {
    { L"1", L"PowerShell (User)",  L"fast", L"ps" },
    { L"2", L"PowerShell (Admin)", L"UAC",  L"ps-admin" },
    { L"3", L"WSL (User)",         L"arch", L"wsl" },
    { L"4", L"WSL (Root)",         L"root", L"wsl-root" },
    { L"5", L"CMD (User)",         L"84ms", L"cmd" },
    { L"6", L"CMD (Admin)",        L"UAC",  L"cmd-admin" },
    { L"7", L"Windows Terminal",   L"tabs", L"wt" }
};
static const int g_termCount = 7;

static void LaunchTermProfile(const wchar_t* profile) {
    const wchar_t* alac = L"D:\\Work\\alacritty\\target\\release\\tabacritty.exe";
    if (_wcsicmp(profile, L"ps") == 0) {
        LaunchHidden(alac, L"");
    } else if (_wcsicmp(profile, L"ps-admin") == 0) {
        ShellExecuteW(NULL, L"runas", alac, L"", NULL, SW_SHOWNORMAL);
    } else if (_wcsicmp(profile, L"wsl") == 0) {
        LaunchHidden(alac, L"-e wsl.exe --cd ~");
    } else if (_wcsicmp(profile, L"wsl-root") == 0) {
        LaunchHidden(alac, L"-e wsl.exe -u root --cd ~");
    } else if (_wcsicmp(profile, L"cmd") == 0) {
        LaunchHidden(alac, L"-e cmd.exe /K");
    } else if (_wcsicmp(profile, L"cmd-admin") == 0) {
        ShellExecuteW(NULL, L"runas", alac, L"-e cmd.exe /K", NULL, SW_SHOWNORMAL);
    } else if (_wcsicmp(profile, L"wt") == 0) {
        ShellOpen(L"wt.exe", NULL, NULL);
    }
}

static void PositionTermSwitcher(void) {
    int w = Px(340);
    int h = g_termCount * Px(32) + Px(68);
    RECT wa;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    int x = wa.left + ((wa.right - wa.left) - w) / 2;
    int y = wa.top + ((wa.bottom - wa.top) - h) / 2;
    SetWindowPos(g_hwndTerm, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE);
    InvalidateRect(g_hwndTerm, NULL, FALSE);
}

static void ShowTermSwitcher(void) {
    g_termSel = 0;
    g_termVisible = 1;
    PositionTermSwitcher();
    ShowWindow(g_hwndTerm, SW_SHOW);
    SetForegroundWindow(g_hwndTerm);
    SetFocus(g_hwndTerm);
}

static void HideTermSwitcher(void) {
    if (!g_termVisible) return;
    g_termVisible = 0;
    ShowWindow(g_hwndTerm, SW_HIDE);
    BackBufFree(&g_bbTerm);
    TrimWorkingSet();
}

static void ToggleTermSwitcher(void) {
    if (g_termVisible) HideTermSwitcher();
    else ShowTermSwitcher();
}

static LRESULT CALLBACK TermProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_ACTIVATE:
            if (LOWORD(wp) == WA_INACTIVE && g_termVisible) HideTermSwitcher();
            return 0;

        case WM_KEYDOWN: {
            if (wp == VK_ESCAPE) { HideTermSwitcher(); return 0; }
            if (wp == VK_DOWN) {
                g_termSel = (g_termSel + 1) % g_termCount;
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (wp == VK_UP) {
                g_termSel = (g_termSel - 1 + g_termCount) % g_termCount;
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (wp == VK_RETURN) {
                const wchar_t* prof = g_termItems[g_termSel].profile;
                HideTermSwitcher();
                LaunchTermProfile(prof);
                return 0;
            }
            int digit = 0;
            if (wp >= '1' && wp <= '7') digit = (int)(wp - '0');
            else if (wp >= VK_NUMPAD1 && wp <= VK_NUMPAD7) digit = (int)(wp - VK_NUMPAD0);
            if (digit > 0 && digit <= g_termCount) {
                const wchar_t* prof = g_termItems[digit - 1].profile;
                HideTermSwitcher();
                LaunchTermProfile(prof);
                return 0;
            }
            return 0;
        }

        case WM_MOUSEMOVE: {
            int y = (short)HIWORD(lp);
            int idx = (y - Px(36)) / Px(32);
            if (idx >= 0 && idx < g_termCount && idx != g_termSel) {
                g_termSel = idx;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            SetCursor(LoadCursorW(NULL, (idx >= 0 && idx < g_termCount) ? IDC_HAND : IDC_ARROW));
            return 0;
        }

        case WM_LBUTTONDOWN: {
            int y = (short)HIWORD(lp);
            int idx = (y - Px(36)) / Px(32);
            if (idx >= 0 && idx < g_termCount) {
                const wchar_t* prof = g_termItems[idx].profile;
                HideTermSwitcher();
                LaunchTermProfile(prof);
            }
            return 0;
        }

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdcOut = BeginPaint(hwnd, &ps);
            RECT rc; GetClientRect(hwnd, &rc);
            int w = rc.right, h = rc.bottom;
            HDC hdc = BackBufEnsure(&g_bbTerm, hdcOut, w, h);
            if (!hdc) { EndPaint(hwnd, &ps); return 0; }

            FillRect(hdc, &rc, g_brBg);

            RECT hr = { Px(14), Px(10), w - Px(14), Px(32) };
            DrawTextCell(hdc, g_fontHead, L"Terminal Switcher", &hr, COL_CYAN, DT_LEFT);

            int y = Px(36);
            int rowH = Px(30);
            int stepY = Px(32);
            int padL = Px(12), keyW = Px(20), padR = Px(12), hintW = Px(64);

            for (int i = 0; i < g_termCount; i++) {
                RECT rr = { Px(10), y, w - Px(10), y + rowH };
                FillRect(hdc, &rr, (i == g_termSel) ? g_brHover : g_brCard);

                RECT kr = { rr.left + padL, y, rr.left + padL + keyW, y + rowH };
                DrawTextCell(hdc, g_fontRow, g_termItems[i].key, &kr, COL_ACCENT, DT_LEFT);

                int lx = kr.right + Px(6);
                RECT lr = { lx, y, rr.right - hintW - padR, y + rowH };
                DrawTextCell(hdc, g_fontRow, g_termItems[i].label, &lr, COL_FG, DT_LEFT | DT_END_ELLIPSIS);

                RECT hnr = { rr.right - hintW - padR, y, rr.right - padR, y + rowH };
                DrawTextCell(hdc, g_fontSub, g_termItems[i].hint, &hnr, COL_MUTED, DT_RIGHT);

                y += stepY;
            }

            RECT fr = { Px(14), y + Px(6), w - Px(14), y + Px(24) };
            DrawTextCell(hdc, g_fontSub, L"1-7 pick \u00B7 \u2191\u2193 Enter \u00B7 Esc hide", &fr, COL_MUTED, DT_LEFT);

            HBRUSH oldBr = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
            HPEN oldP = (HPEN)SelectObject(hdc, g_penBorder);
            Rectangle(hdc, 0, 0, w, h);
            SelectObject(hdc, oldP);
            SelectObject(hdc, oldBr);

            BitBlt(hdcOut, 0, 0, w, h, hdc, 0, 0, SRCCOPY);
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_ERASEBKGND:
            return 1;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// ---------------- On-Demand Process Monitor Popup (CPU / RAM) ----------------
// Single-syscall NtQuerySystemInformation(SystemProcessInformation = 5)
// Eliminates CreateToolhelp32Snapshot + 250x OpenProcess/GetProcessTimes/K32GetProcessMemoryInfo/CloseHandle!
typedef LONG (NTAPI *PFN_NtQuerySystemInformation)(ULONG, PVOID, ULONG, PULONG);
typedef struct _MY_UNICODE_STRING {
    USHORT Length;
    USHORT MaximumLength;
    PWSTR  Buffer;
} MY_UNICODE_STRING;
typedef struct _MY_SYSTEM_PROCESS_INFORMATION {
    ULONG NextEntryOffset;
    ULONG NumberOfThreads;
    LARGE_INTEGER WorkingSetPrivateSize;
    ULONG HardFaultCount;
    ULONG NumberOfThreadsHighWatermark;
    ULONGLONG CycleTime;
    LARGE_INTEGER CreateTime;
    LARGE_INTEGER UserTime;
    LARGE_INTEGER KernelTime;
    MY_UNICODE_STRING ImageName;
    LONG BasePriority;
    HANDLE UniqueProcessId;
    HANDLE InheritedFromUniqueProcessId;
    ULONG HandleCount;
    ULONG SessionId;
    ULONG_PTR UniqueProcessKey;
    SIZE_T PeakVirtualSize;
    SIZE_T VirtualSize;
    ULONG PageFaultCount;
    SIZE_T PeakWorkingSetSize;
    SIZE_T WorkingSetSize;
} MY_SYSTEM_PROCESS_INFORMATION;

static PFN_NtQuerySystemInformation g_pfnNtQSI = NULL;
static BYTE* g_pmSysBuf = NULL;
static ULONG g_pmSysBufCap = 0;

// Open-addressed hash table for O(1) PID -> prev CPU time lookup
#define PM_HASH_CAP 1024
typedef struct {
    DWORD pid;
    ULONGLONG cpuTime;
    int gen;
} PmHashSlot;
static PmHashSlot* g_pmHash = NULL;
static int g_pmHashGen = 0;

static __inline void PmHashPut(PmHashSlot* tbl, int gen, DWORD pid, ULONGLONG cpuTime) {
    unsigned int idx = (pid * 2654435761u) & (PM_HASH_CAP - 1);
    for (int p = 0; p < 32; p++) {
        PmHashSlot* s = &tbl[idx];
        if (s->gen != gen || s->pid == pid) {
            s->pid = pid;
            s->cpuTime = cpuTime;
            s->gen = gen;
            return;
        }
        idx = (idx + 1) & (PM_HASH_CAP - 1);
    }
}

static __inline ULONGLONG PmHashGet(const PmHashSlot* tbl, int gen, DWORD pid) {
    if (!tbl || gen <= 0) return 0;
    unsigned int idx = (pid * 2654435761u) & (PM_HASH_CAP - 1);
    for (int p = 0; p < 32; p++) {
        const PmHashSlot* s = &tbl[idx];
        if (s->gen != gen) return 0;
        if (s->pid == pid) return s->cpuTime;
        idx = (idx + 1) & (PM_HASH_CAP - 1);
    }
    return 0;
}

static int IsProtectedProcess(DWORD pid, const wchar_t* name) {
    if (pid == 0 || pid == 4 || pid == GetCurrentProcessId()) return 1;
    wchar_t c = name[0];
    if (c >= L'A' && c <= L'Z') c = (wchar_t)(c + 32);
    switch (c) {
        case L'c': return _wcsicmp(name, L"csrss.exe") == 0;
        case L'd': return _wcsicmp(name, L"dwm.exe") == 0;
        case L'l': return _wcsicmp(name, L"lsass.exe") == 0;
        case L'o': return _wcsicmp(name, L"omarchy-shell.exe") == 0;
        case L'r': return _wcsicmp(name, L"Registry") == 0;
        case L's':
            return _wcsicmp(name, L"smss.exe") == 0 ||
                   _wcsicmp(name, L"services.exe") == 0 ||
                   _wcsicmp(name, L"System") == 0 ||
                   _wcsicmp(name, L"System Idle Process") == 0;
        case L'w':
            return _wcsicmp(name, L"wininit.exe") == 0 ||
                   _wcsicmp(name, L"winlogon.exe") == 0;
    }
    return 0;
}

static void SampleProcMon(void) {
    if (!g_pmVisible || !g_pmRows) return;

    if (!g_pfnNtQSI) {
        HMODULE hNt = GetModuleHandleW(L"ntdll.dll");
        if (hNt) g_pfnNtQSI = (PFN_NtQuerySystemInformation)GetProcAddress(hNt, "NtQuerySystemInformation");
    }
    if (!g_pfnNtQSI) return;

    if (!g_pmSysBuf) {
        g_pmSysBufCap = 262144; // 256 KB initial
        g_pmSysBuf = (BYTE*)malloc(g_pmSysBufCap);
        if (!g_pmSysBuf) { g_pmSysBufCap = 0; return; }
    }

    ULONG retLen = 0;
    LONG status;
    for (int tries = 0; tries < 4; tries++) {
        status = g_pfnNtQSI(5 /* SystemProcessInformation */, g_pmSysBuf, g_pmSysBufCap, &retLen);
        if (status >= 0) break;
        if ((ULONG)status == 0xC0000004UL /* STATUS_INFO_LENGTH_MISMATCH */) {
            ULONG newCap = (retLen > g_pmSysBufCap ? retLen : g_pmSysBufCap) + 65536;
            BYTE* nb = (BYTE*)realloc(g_pmSysBuf, newCap);
            if (!nb) return;
            g_pmSysBuf = nb;
            g_pmSysBufCap = newCap;
        } else {
            return;
        }
    }
    if (status < 0) return;

    // System time delta for CPU %
    ULONGLONG sysTotalNow = 0;
    ULONGLONG sysDelta = 0;
    if (g_pmMode == 0) {
        FILETIME ftIdle, ftKern, ftUser;
        if (GetSystemTimes(&ftIdle, &ftKern, &ftUser)) {
            ULARGE_INTEGER k, u;
            k.LowPart = ftKern.dwLowDateTime; k.HighPart = ftKern.dwHighDateTime;
            u.LowPart = ftUser.dwLowDateTime; u.HighPart = ftUser.dwHighDateTime;
            sysTotalNow = k.QuadPart + u.QuadPart;
            if (g_pmPrevSysTotal > 0 && sysTotalNow > g_pmPrevSysTotal) {
                sysDelta = sysTotalNow - g_pmPrevSysTotal;
            }
        }
        if (!g_pmHash) {
            g_pmHash = (PmHashSlot*)calloc(PM_HASH_CAP * 2, sizeof(PmHashSlot));
            g_pmHashGen = 0;
        }
    }

    // Two alternating hash tables for CPU delta (zero alloc/free per tick!)
    int prevGen = g_pmHashGen;
    int nextGen = prevGen + 1;
    PmHashSlot* prevTbl = g_pmHash ? (g_pmHash + ((prevGen & 1) * PM_HASH_CAP)) : NULL;
    PmHashSlot* nextTbl = g_pmHash ? (g_pmHash + ((nextGen & 1) * PM_HASH_CAP)) : NULL;

    // Direct O(10 * N) top-10 selection (zero qsort, zero full array alloc!)
    PmRow top[PM_MAX_ROWS];
    int topCount = 0;
    double minTopVal = 0.0;

    BYTE* ptr = g_pmSysBuf;
    for (;;) {
        MY_SYSTEM_PROCESS_INFORMATION* spi = (MY_SYSTEM_PROCESS_INFORMATION*)ptr;
        DWORD pid = (DWORD)(ULONG_PTR)spi->UniqueProcessId;
        if (pid != 0 && pid != 4) {
            double val = 0.0;
            if (g_pmMode == 1) {
                val = (double)spi->WorkingSetSize / (1024.0 * 1024.0);
            } else {
                ULONGLONG tot = (ULONGLONG)spi->KernelTime.QuadPart + (ULONGLONG)spi->UserTime.QuadPart;
                if (nextTbl) PmHashPut(nextTbl, nextGen, pid, tot);
                if (sysDelta > 0) {
                    ULONGLONG prev = PmHashGet(prevTbl, prevGen, pid);
                    if (prev > 0 && tot >= prev) {
                        val = (double)(tot - prev) * 100.0 / (double)sysDelta;
                        if (val > 100.0) val = 100.0;
                    }
                } else {
                    val = (double)tot / 10000000.0;
                }
            }

            if (val > 0.0 && (topCount < PM_MAX_ROWS || val > minTopVal)) {
                wchar_t rawName[64];
                if (spi->ImageName.Buffer && spi->ImageName.Length > 0) {
                    int nChars = spi->ImageName.Length / sizeof(wchar_t);
                    if (nChars > 63) nChars = 63;
                    memcpy(rawName, spi->ImageName.Buffer, (size_t)nChars * sizeof(wchar_t));
                    rawName[nChars] = L'\0';
                } else {
                    rawName[0] = L'\0';
                }

                // Insert into sorted top[]
                int pos = (topCount < PM_MAX_ROWS) ? topCount++ : PM_MAX_ROWS - 1;
                while (pos > 0 && val > top[pos - 1].value) {
                    top[pos] = top[pos - 1];
                    pos--;
                }
                PmRow* r = &top[pos];
                r->pid = pid;
                lstrcpynW(r->name, rawName, 64);
                wchar_t* dot = wcsrchr(r->name, L'.');
                if (dot && _wcsicmp(dot, L".exe") == 0) *dot = L'\0';
                r->value = val;
                r->isProtected = IsProtectedProcess(pid, rawName);
                ZeroMemory(&r->killRect, sizeof(RECT));
                minTopVal = top[topCount - 1].value;
            }
        }
        if (spi->NextEntryOffset == 0) break;
        ptr += spi->NextEntryOffset;
    }

    g_pmRowCount = topCount;
    for (int i = 0; i < topCount; i++) g_pmRows[i] = top[i];

    if (g_pmMode == 0) {
        g_pmHashGen = nextGen;
        g_pmHasDelta = (sysDelta > 0) ? 1 : 0;
        g_pmPrevSysTotal = sysTotalNow;
    }

    if (g_hwndProcMon) InvalidateRect(g_hwndProcMon, NULL, FALSE);
}

static void PositionProcMon(void) {
    int w = Px(340);
    int h = Px(44) + PM_MAX_ROWS * Px(30) + Px(26);
    RECT wa;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    int x = wa.right - w - Px(12);
    int y = wa.top + Px(6);
    SetWindowPos(g_hwndProcMon, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE);
}

static void ShowProcMon(int mode) {
    // Switching mode while already open resets CPU baseline cleanly
    if (g_pmVisible && g_pmMode == mode) {
        HideProcMon();
        return;
    }
    if (g_pmPrev) { free(g_pmPrev); g_pmPrev = NULL; }
    g_pmPrevCount = 0;
    g_pmPrevSysTotal = 0;
    g_pmHasDelta = 0;
    g_pmHoverRow = -1;
    g_pmHoverKill = -1;
    g_pmMode = mode;
    g_pmRowCount = 0;
    if (!g_pmRows) g_pmRows = (PmRow*)calloc(PM_MAX_ROWS, sizeof(PmRow));
    g_pmVisible = 1;

    PositionProcMon();
    SampleProcMon();
    // Run timer ONLY while popup is visible!
    SetTimer(g_hwndProcMon, TIMER_PROCMON, 1500, NULL);
    ShowWindow(g_hwndProcMon, SW_SHOW);
    SetForegroundWindow(g_hwndProcMon);
    SetFocus(g_hwndProcMon);
    InvalidateTopBar();
}

static void HideProcMon(void) {
    if (!g_pmVisible) return;
    g_pmVisible = 0;
    KillTimer(g_hwndProcMon, TIMER_PROCMON);
    ShowWindow(g_hwndProcMon, SW_HIDE);
    // Free all snapshot buffers immediately: 0% CPU and 0 extra bytes when closed!
    if (g_pmPrev) { free(g_pmPrev); g_pmPrev = NULL; }
    if (g_pmRows) { free(g_pmRows); g_pmRows = NULL; }
    if (g_pmSysBuf) { free(g_pmSysBuf); g_pmSysBuf = NULL; g_pmSysBufCap = 0; }
    if (g_pmHash) { free(g_pmHash); g_pmHash = NULL; g_pmHashGen = 0; }
    BackBufFree(&g_bbPm);
    g_pmPrevCount = 0;
    g_pmRowCount = 0;
    g_pmPrevSysTotal = 0;
    g_pmHasDelta = 0;
    g_pmHoverRow = -1;
    g_pmHoverKill = -1;
    InvalidateTopBar();
    TrimWorkingSet();
}

static void ToggleProcMon(int mode) {
    if (g_pmVisible && g_pmMode == mode) HideProcMon();
    else ShowProcMon(mode);
}

static LRESULT CALLBACK ProcMonProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_TIMER:
            if (wp == TIMER_PROCMON && g_pmVisible) {
                SampleProcMon();
            }
            return 0;

        case WM_ACTIVATE:
            if (LOWORD(wp) == WA_INACTIVE && g_pmVisible) HideProcMon();
            return 0;

        case WM_KEYDOWN:
            if (wp == VK_ESCAPE) { HideProcMon(); return 0; }
            if (wp == VK_TAB) { ShowProcMon(g_pmMode == 0 ? 1 : 0); return 0; }
            return 0;

        case WM_MOUSEMOVE: {
            POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
            int hovRow = -1, hovKill = -1;
            int onTab = PtInRect(&g_pmRcTabCpu, pt) || PtInRect(&g_pmRcTabMem, pt);
            if (g_pmRows) {
                for (int i = 0; i < g_pmRowCount; i++) {
                    if (!g_pmRows[i].isProtected && PtInRect(&g_pmRows[i].killRect, pt)) {
                        hovKill = i;
                        hovRow = i;
                        break;
                    }
                }
            }
            if (hovKill < 0) {
                int idx = (pt.y - Px(42)) / Px(30);
                if (idx >= 0 && idx < g_pmRowCount) hovRow = idx;
            }
            if (hovRow != g_pmHoverRow || hovKill != g_pmHoverKill) {
                g_pmHoverRow = hovRow;
                g_pmHoverKill = hovKill;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            SetCursor(LoadCursorW(NULL, (onTab || hovKill >= 0) ? IDC_HAND : IDC_ARROW));
            return 0;
        }

        case WM_LBUTTONDOWN: {
            POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
            if (PtInRect(&g_pmRcTabCpu, pt)) { ShowProcMon(0); return 0; }
            if (PtInRect(&g_pmRcTabMem, pt)) { ShowProcMon(1); return 0; }
            if (g_pmRows) {
                for (int i = 0; i < g_pmRowCount; i++) {
                    if (!g_pmRows[i].isProtected && PtInRect(&g_pmRows[i].killRect, pt)) {
                        DWORD pid = g_pmRows[i].pid;
                        HANDLE hp = OpenProcess(PROCESS_TERMINATE, FALSE, pid);
                        if (hp) {
                            TerminateProcess(hp, 1);
                            CloseHandle(hp);
                        }
                        Sleep(60);
                        SampleProcMon();
                        return 0;
                    }
                }
            }
            return 0;
        }

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdcOut = BeginPaint(hwnd, &ps);
            RECT rc; GetClientRect(hwnd, &rc);
            int w = rc.right, h = rc.bottom;
            HDC hdc = BackBufEnsure(&g_bbPm, hdcOut, w, h);
            if (!hdc) { EndPaint(hwnd, &ps); return 0; }

            FillRect(hdc, &rc, g_brBg);

            // Header title
            const wchar_t* title = (g_pmMode == 1) ? L"TOP MEMORY" : (g_pmHasDelta ? L"TOP CPU" : L"TOP CPU (sampling...)");
            RECT hr = { Px(12), Px(8), w - Px(112), Px(34) };
            DrawTextCell(hdc, g_fontHead, title, &hr, COL_ACCENT, DT_LEFT);

            // Compact tab toggles [RAM] [CPU]
            int tabW = Px(44), tabH = Px(22), tabY = Px(10);
            g_pmRcTabCpu.right = w - Px(10); g_pmRcTabCpu.left = g_pmRcTabCpu.right - tabW;
            g_pmRcTabCpu.top = tabY; g_pmRcTabCpu.bottom = tabY + tabH;
            g_pmRcTabMem.right = g_pmRcTabCpu.left - Px(4); g_pmRcTabMem.left = g_pmRcTabMem.right - tabW;
            g_pmRcTabMem.top = tabY; g_pmRcTabMem.bottom = tabY + tabH;

            FillRect(hdc, &g_pmRcTabMem, g_pmMode == 1 ? g_brSel : g_brCard);
            DrawTextCell(hdc, g_fontSub, L"RAM", &g_pmRcTabMem, g_pmMode == 1 ? COL_CYAN : COL_MUTED2, DT_CENTER);
            FillRect(hdc, &g_pmRcTabCpu, g_pmMode == 0 ? g_brSel : g_brCard);
            DrawTextCell(hdc, g_fontSub, L"CPU", &g_pmRcTabCpu, g_pmMode == 0 ? COL_CYAN : COL_MUTED2, DT_CENTER);

            // Rows
            int y = Px(42);
            int rowH = Px(28);
            int stepY = Px(30);
            int killW = Px(24);
            int valW = Px(74);

            for (int i = 0; i < g_pmRowCount && g_pmRows; i++) {
                PmRow* r = &g_pmRows[i];
                RECT rr = { Px(10), y, w - Px(10), y + rowH };
                FillRect(hdc, &rr, (i == g_pmHoverRow) ? g_brHover : g_brCard);

                // Kill '×' hit rect on right
                RECT kr = { rr.right - killW - Px(2), y, rr.right - Px(2), y + rowH };
                r->killRect = kr;
                if (!r->isProtected) {
                    DrawTextCell(hdc, g_fontRowBold, L"\u00D7", &kr, (i == g_pmHoverKill) ? COL_CRIT : COL_MUTED, DT_CENTER);
                }

                // Rank number
                wchar_t rk[8];
                wsprintfW(rk, L"%d", i + 1);
                RECT rkr = { rr.left + Px(8), y, rr.left + Px(26), y + rowH };
                DrawTextCell(hdc, g_fontSub, rk, &rkr, COL_MUTED, DT_LEFT);

                // Value (MB or %)
                wchar_t vt[32];
                if (g_pmMode == 1) swprintf(vt, 32, L"%.0f MB", r->value);
                else if (g_pmHasDelta) swprintf(vt, 32, L"%.1f%%", r->value);
                else swprintf(vt, 32, L"%.0fs", r->value);
                RECT vr = { kr.left - valW - Px(4), y, kr.left - Px(4), y + rowH };
                DrawTextCell(hdc, g_fontBar, vt, &vr, (g_pmMode == 0 && g_pmHasDelta && r->value >= 25.0) ? COL_CRIT : COL_CYAN, DT_RIGHT);

                // Process name
                RECT nr = { rkr.right + Px(4), y, vr.left - Px(6), y + rowH };
                DrawTextCell(hdc, g_fontRow, r->name, &nr, COL_FG, DT_LEFT | DT_END_ELLIPSIS);

                y += stepY;
            }

            // Footer
            RECT fr = { Px(12), h - Px(22), w - Px(12), h - Px(4) };
            DrawTextCell(hdc, g_fontSub, L"\u00D7 end task \u00B7 Tab switch \u00B7 Esc close", &fr, COL_MUTED, DT_LEFT);

            HBRUSH oldBr = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
            HPEN oldP = (HPEN)SelectObject(hdc, g_penBorder);
            Rectangle(hdc, 0, 0, w, h);
            SelectObject(hdc, oldP);
            SelectObject(hdc, oldBr);

            BitBlt(hdcOut, 0, 0, w, h, hdc, 0, 0, SRCCOPY);
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_ERASEBKGND:
            return 1;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}
// ---------------- Quick Flyout (Audio / Media / Network & WARP) ----------------
// Zero background timer when closed; backbuffer freed + working set trimmed on hide.
enum {
    QHOV_NONE = 0, QHOV_SLIDER, QHOV_MUTE, QHOV_PREV, QHOV_PLAY, QHOV_NEXT, QHOV_WARP, QHOV_NETSET
};

static void PositionQuickFlyout(void) {
    int w = Px(288);
    int h = Px(236);
    RECT wa;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    int x = wa.right - w - Px(12);
    if (g_rcTopVol.right > g_rcTopVol.left) {
        x = g_rcTopVol.right - w;
        if (x < wa.left + Px(8)) x = wa.left + Px(8);
        if (x + w > wa.right - Px(8)) x = wa.right - w - Px(8);
    }
    int y = wa.top + Px(6);
    SetWindowPos(g_hwndQuick, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE);
}

static void ShowQuickFlyout(void) {
    if (g_quickVisible) {
        HideQuickFlyout();
        return;
    }
    AudioRefreshState();
    RefreshNetAndWarpAsync();
    g_quickHover = QHOV_NONE;
    g_quickDragVol = 0;
    g_quickVisible = 1;
    PositionQuickFlyout();
    ShowWindow(g_hwndQuick, SW_SHOW);
    SetForegroundWindow(g_hwndQuick);
    SetFocus(g_hwndQuick);
    InvalidateRect(g_hwndQuick, NULL, FALSE);
    InvalidateTopBar();
}

static void HideQuickFlyout(void) {
    if (!g_quickVisible) return;
    g_quickVisible = 0;
    g_quickDragVol = 0;
    g_quickHover = QHOV_NONE;
    if (GetCapture() == g_hwndQuick) ReleaseCapture();
    ShowWindow(g_hwndQuick, SW_HIDE);
    BackBufFree(&g_bbQuick);
    BackBufFree(&g_bbMedia);
    InvalidateTopBar();
    TrimWorkingSet();
}

static void ToggleQuickFlyout(void) {
    if (g_quickVisible) HideQuickFlyout();
    else ShowQuickFlyout();
}

static int QuickHitTest(int x, int y) {
    POINT pt = { x, y };
    if (PtInRect(&g_qRcSlider, pt)) return QHOV_SLIDER;
    if (PtInRect(&g_qRcMute, pt)) return QHOV_MUTE;
    if (PtInRect(&g_qRcPrev, pt)) return QHOV_PREV;
    if (PtInRect(&g_qRcPlay, pt)) return QHOV_PLAY;
    if (PtInRect(&g_qRcNext, pt)) return QHOV_NEXT;
    if (PtInRect(&g_qRcWarp, pt)) return QHOV_WARP;
    if (PtInRect(&g_qRcNetSet, pt)) return QHOV_NETSET;
    return QHOV_NONE;
}

static void QuickApplySliderX(int x) {
    int pad = Px(4);
    int left = g_qRcSlider.left + pad;
    int right = g_qRcSlider.right - pad;
    if (right <= left) return;
    int pct = (x - left) * 100 / (right - left);
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    AudioSetVolumePct(pct);
}

static void PaintQuickFlyout(HWND hwnd, HDC hdcOut) {
    RECT rc;
    GetClientRect(hwnd, &rc);
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) return;

    HDC hdc = BackBufEnsure(&g_bbQuick, hdcOut, w, h);
    if (!hdc) return;

    FillRect(hdc, &rc, g_brBg);
    SetBkMode(hdc, TRANSPARENT);
    {
        HPEN oldP = (HPEN)SelectObject(hdc, g_penBorder);
        HBRUSH oldBr = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
        Rectangle(hdc, 0, 0, w, h);
        SelectObject(hdc, oldBr);
        SelectObject(hdc, oldP);
    }

    int padX = Px(14);
    int curY = Px(12);
    int innerW = w - padX * 2;

    // Copy network snapshot
    int netKind = 0, warpInst = 0, warpState = 0;
    wchar_t netName[64];
    int warpBusy = InterlockedCompareExchange(&g_warpBusy, 0, 0) ? 1 : 0;
    EnterCriticalSection(&g_netLock);
    netKind = g_netKind;
    warpInst = g_warpInstalled;
    warpState = g_warpState;
    lstrcpynW(netName, g_netName, 64);
    LeaveCriticalSection(&g_netLock);

    HBRUSH dcBr = (HBRUSH)GetStockObject(DC_BRUSH);
    HPEN nullPen = (HPEN)GetStockObject(NULL_PEN);

    // Header
    RECT hdrR = { padX, curY, padX + Px(140), curY + Px(20) };
    DrawTextCell(hdc, g_fontHead, L"Quick Controls", &hdrR, COL_FG, DT_LEFT);

    wchar_t subTxt[80];
    if (netKind == 1) wsprintfW(subTxt, L"Wi-Fi \u00B7 %s", netName);
    else if (netKind == 2) wsprintfW(subTxt, L"Ethernet \u00B7 %s", netName);
    else lstrcpyW(subTxt, L"Offline");
    RECT subR = { padX + Px(110), curY, w - padX, curY + Px(20) };
    DrawTextCell(hdc, g_fontSub, subTxt, &subR, (netKind > 0) ? COL_CYAN : COL_CRIT, DT_RIGHT | DT_END_ELLIPSIS);
    curY += Px(28);

    // Separator
    {
        HPEN oldP = (HPEN)SelectObject(hdc, g_penBorder);
        MoveToEx(hdc, padX, curY, NULL);
        LineTo(hdc, w - padX, curY);
        SelectObject(hdc, oldP);
    }
    curY += Px(10);

    // Section 1: Audio / Volume slider + Mute
    {
        RECT lblR = { padX, curY, padX + Px(100), curY + Px(16) };
        DrawTextCell(hdc, g_fontSub, L"VOLUME", &lblR, COL_MUTED2, DT_LEFT);
        wchar_t pctBuf[16];
        if (g_volPct < 0) lstrcpyW(pctBuf, L"--");
        else if (g_volMuted) wsprintfW(pctBuf, L"Muted (%d%%)", g_volPct);
        else wsprintfW(pctBuf, L"%d%%", g_volPct);
        RECT valR = { w - padX - Px(100), curY, w - padX, curY + Px(16) };
        DrawTextCell(hdc, g_fontSub, pctBuf, &valR, g_volMuted ? COL_CRIT : COL_CYAN, DT_RIGHT);
        curY += Px(20);

        int muteW = Px(56);
        int gap = Px(8);
        int sliderW = innerW - muteW - gap;
        int rowH = Px(28);
        RECT sHit = { padX, curY, padX + sliderW, curY + rowH };
        g_qRcSlider = sHit;

        // Track
        int trackH = Px(6);
        int trackY = curY + (rowH - trackH) / 2;
        RECT trk = { padX + Px(4), trackY, padX + sliderW - Px(4), trackY + trackH };
        FillRect(hdc, &trk, g_brCard);
        int trkW = trk.right - trk.left;
        int showPct = (g_volPct < 0) ? 0 : g_volPct;
        int fillW = trkW * showPct / 100;

        HBRUSH oldBr = (HBRUSH)SelectObject(hdc, dcBr);
        HPEN oldP = (HPEN)SelectObject(hdc, nullPen);
        if (fillW > 0) {
            SetDCBrushColor(hdc, g_volMuted ? COL_MUTED : ((g_quickHover == QHOV_SLIDER || g_quickDragVol) ? COL_CYAN : COL_ACCENT));
            Rectangle(hdc, trk.left, trk.top, trk.left + fillW, trk.bottom);
        }
        // Thumb knob
        int knobX = trk.left + fillW;
        int knobR = Px(6);
        int cy = curY + rowH / 2;
        SetDCBrushColor(hdc, g_volMuted ? COL_MUTED2 : COL_FG);
        Ellipse(hdc, knobX - knobR, cy - knobR, knobX + knobR, cy + knobR);
        SelectObject(hdc, oldP);
        SelectObject(hdc, oldBr);

        // Mute button
        RECT mBtn = { padX + sliderW + gap, curY + Px(2), w - padX, curY + rowH - Px(2) };
        g_qRcMute = mBtn;
        FillRect(hdc, &mBtn, (g_quickHover == QHOV_MUTE) ? g_brHover : (g_volMuted ? g_brSel : g_brCard));
        oldP = (HPEN)SelectObject(hdc, (g_quickHover == QHOV_MUTE) ? g_penAccent : g_penBorder);
        oldBr = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
        Rectangle(hdc, mBtn.left, mBtn.top, mBtn.right, mBtn.bottom);
        SelectObject(hdc, oldBr);
        SelectObject(hdc, oldP);
        DrawTextCell(hdc, g_fontSub, g_volMuted ? L"Unmute" : L"Mute", &mBtn,
                     g_volMuted ? COL_CRIT : ((g_quickHover == QHOV_MUTE) ? COL_CYAN : COL_FG), DT_CENTER);

        curY += rowH + Px(12);
    }

    // Section 2: Media Controls
    {
        RECT lblR = { padX, curY, padX + Px(120), curY + Px(16) };
        DrawTextCell(hdc, g_fontSub, L"MEDIA", &lblR, COL_MUTED2, DT_LEFT);
        curY += Px(20);

        int gap = Px(8);
        int btnW = (innerW - gap * 2) / 3;
        int btnH = Px(30);
        RECT bPrev = { padX, curY, padX + btnW, curY + btnH };
        RECT bPlay = { bPrev.right + gap, curY, bPrev.right + gap + btnW, curY + btnH };
        RECT bNext = { bPlay.right + gap, curY, w - padX, curY + btnH };
        g_qRcPrev = bPrev;
        g_qRcPlay = bPlay;
        g_qRcNext = bNext;

        RECT* btns[3] = { &bPrev, &bPlay, &bNext };
        int hids[3] = { QHOV_PREV, QHOV_PLAY, QHOV_NEXT };
        const wchar_t* lbls[3] = { L"|< Prev", L"Play / Pause", L"Next >|" };
        for (int i = 0; i < 3; i++) {
            int hov = (g_quickHover == hids[i]);
            FillRect(hdc, btns[i], hov ? g_brHover : g_brCard);
            HPEN oldP = (HPEN)SelectObject(hdc, hov ? g_penAccent : g_penBorder);
            HBRUSH oldBr = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
            Rectangle(hdc, btns[i]->left, btns[i]->top, btns[i]->right, btns[i]->bottom);
            SelectObject(hdc, oldBr);
            SelectObject(hdc, oldP);
            DrawTextCell(hdc, g_fontSub, lbls[i], btns[i],
                         hov ? COL_CYAN : (i == 1 ? COL_ACCENT : COL_FG), DT_CENTER);
        }
        curY += btnH + Px(14);
    }

    // Section 3: Cloudflare WARP & Network Settings
    {
        RECT lblR = { padX, curY, padX + Px(160), curY + Px(16) };
        DrawTextCell(hdc, g_fontSub, L"NETWORK & WARP", &lblR, COL_MUTED2, DT_LEFT);
        curY += Px(20);

        int rowH = Px(32);
        RECT wBtn = { padX, curY, w - padX, curY + rowH };
        g_qRcWarp = wBtn;
        int wHov = (g_quickHover == QHOV_WARP);
        int wOn = (warpInst && warpState == 2);
        FillRect(hdc, &wBtn, wHov ? g_brHover : (wOn ? g_brSel : g_brCard));
        {
            HPEN oldP = (HPEN)SelectObject(hdc, (wHov || wOn) ? g_penAccent : g_penBorder);
            HBRUSH oldBr = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
            Rectangle(hdc, wBtn.left, wBtn.top, wBtn.right, wBtn.bottom);
            SelectObject(hdc, oldBr);
            SelectObject(hdc, oldP);
        }
        int dotSz = Px(8);
        int dx = wBtn.left + Px(10);
        int dy = wBtn.top + (rowH - dotSz) / 2;
        COLORREF dotCol = warpBusy ? COL_ACCENT : (wOn ? COL_CYAN : COL_MUTED);
        HBRUSH oldBr = (HBRUSH)SelectObject(hdc, dcBr);
        HPEN oldP = (HPEN)SelectObject(hdc, nullPen);
        SetDCBrushColor(hdc, dotCol);
        Ellipse(hdc, dx, dy, dx + dotSz, dy + dotSz);
        SelectObject(hdc, oldP);
        SelectObject(hdc, oldBr);

        RECT wtL = { dx + dotSz + Px(8), wBtn.top, wBtn.left + Px(150), wBtn.bottom };
        DrawTextCell(hdc, g_fontRowBold, L"Cloudflare WARP", &wtL, wOn ? COL_CYAN : COL_FG, DT_LEFT);

        const wchar_t* stTxt = warpBusy ? L"Switching..." : (!warpInst ? L"Not installed" : (wOn ? L"Connected" : L"Disconnected"));
        RECT wtR = { wBtn.left + Px(140), wBtn.top, wBtn.right - Px(10), wBtn.bottom };
        DrawTextCell(hdc, g_fontSub, stTxt, &wtR, warpBusy ? COL_ACCENT : (wOn ? COL_CYAN : COL_MUTED2), DT_RIGHT);
        curY += rowH + Px(8);

        // Network settings button
        int setH = Px(26);
        RECT nsBtn = { padX, curY, w - padX, curY + setH };
        g_qRcNetSet = nsBtn;
        int nsHov = (g_quickHover == QHOV_NETSET);
        FillRect(hdc, &nsBtn, nsHov ? g_brHover : g_brCard);
        {
            HPEN oldP2 = (HPEN)SelectObject(hdc, nsHov ? g_penAccent : g_penBorder);
            HBRUSH oldBr2 = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
            Rectangle(hdc, nsBtn.left, nsBtn.top, nsBtn.right, nsBtn.bottom);
            SelectObject(hdc, oldBr2);
            SelectObject(hdc, oldP2);
        }
        DrawTextCell(hdc, g_fontSub, L"Open Network / Wi-Fi Settings", &nsBtn, nsHov ? COL_CYAN : COL_TITLE, DT_CENTER);
    }

    BitBlt(hdcOut, 0, 0, w, h, hdc, 0, 0, SRCCOPY);
}

static LRESULT CALLBACK QuickProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_ACTIVATE:
            if (LOWORD(wp) == WA_INACTIVE && g_quickVisible) HideQuickFlyout();
            return 0;

        case WM_KEYDOWN:
            if (wp == VK_ESCAPE) HideQuickFlyout();
            else if (wp == VK_LEFT) AudioStepVolume(-4);
            else if (wp == VK_RIGHT) AudioStepVolume(4);
            else if (wp == 'M') AudioToggleMute();
            else if (wp == VK_SPACE) SendMediaKey(VK_MEDIA_PLAY_PAUSE);
            return 0;

        case WM_MOUSEWHEEL: {
            int delta = GET_WHEEL_DELTA_WPARAM(wp);
            AudioStepVolume(delta > 0 ? 4 : -4);
            return 0;
        }

        case WM_MOUSEMOVE: {
            int x = (short)LOWORD(lp), y = (short)HIWORD(lp);
            if (g_quickDragVol) {
                QuickApplySliderX(x);
                return 0;
            }
            int hov = QuickHitTest(x, y);
            if (hov != g_quickHover) {
                g_quickHover = hov;
                InvalidateRect(hwnd, NULL, FALSE);
                TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
                TrackMouseEvent(&tme);
            }
            SetCursor(LoadCursorW(NULL, hov ? IDC_HAND : IDC_ARROW));
            return 0;
        }

        case WM_MOUSELEAVE:
            if (g_quickHover != QHOV_NONE) {
                g_quickHover = QHOV_NONE;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;

        case WM_LBUTTONDOWN: {
            int x = (short)LOWORD(lp), y = (short)HIWORD(lp);
            int hov = QuickHitTest(x, y);
            if (hov == QHOV_SLIDER) {
                g_quickDragVol = 1;
                SetCapture(hwnd);
                QuickApplySliderX(x);
            } else if (hov == QHOV_MUTE) {
                AudioToggleMute();
            } else if (hov == QHOV_PREV) {
                SendMediaKey(VK_MEDIA_PREV_TRACK);
            } else if (hov == QHOV_PLAY) {
                SendMediaKey(VK_MEDIA_PLAY_PAUSE);
            } else if (hov == QHOV_NEXT) {
                SendMediaKey(VK_MEDIA_NEXT_TRACK);
            } else if (hov == QHOV_WARP) {
                ToggleWarpAsync();
            } else if (hov == QHOV_NETSET) {
                HideQuickFlyout();
                ShellExecuteW(NULL, L"open", L"ms-settings:network-wifi", NULL, NULL, SW_SHOWNORMAL);
            }
            return 0;
        }

        case WM_LBUTTONUP:
            if (g_quickDragVol) {
                g_quickDragVol = 0;
                ReleaseCapture();
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;

        case WM_ERASEBKGND:
            return 1;

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            PaintQuickFlyout(hwnd, hdc);
            EndPaint(hwnd, &ps);
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// ---------------- Omarchy-style Media Player Popup (Lazy, 0 timers when closed) ----------------
enum { MHOV_NONE = 0, MHOV_PREV, MHOV_PLAY, MHOV_NEXT };

static void PositionMediaPopup(void) {
    if (!g_hwndMedia) return;
    int w = Px(296);
    int h = Px(148);
    RECT wa;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    int x = wa.right - w - Px(12);
    if (g_rcTopMedia.right > g_rcTopMedia.left) {
        x = g_rcTopMedia.right - w;
        if (x < wa.left + Px(8)) x = wa.left + Px(8);
        if (x + w > wa.right - Px(8)) x = wa.right - w - Px(8);
    }
    int y = wa.top + Px(6);
    SetWindowPos(g_hwndMedia, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE);
}

static HWND EnsureMediaWindow(void) {
    if (!g_hwndMedia) {
        g_hwndMedia = CreateWindowExW(
            WS_EX_TOOLWINDOW | WS_EX_TOPMOST,
            L"OmarchyMediaWnd", L"Media Player",
            WS_POPUP,
            0, 0, Px(296), Px(148),
            NULL, NULL, g_hInst, NULL);
    }
    return g_hwndMedia;
}

static void HideMediaPopup(void) {
    if (!g_mediaVisible) return;
    g_mediaVisible = 0;
    g_mediaHover = MHOV_NONE;
    if (g_hwndMedia) ShowWindow(g_hwndMedia, SW_HIDE);
    BackBufFree(&g_bbMedia);
    InvalidateTopBar();
    TrimWorkingSet();
}

static void ShowMediaPopup(void) {
    if (g_mediaVisible) { HideMediaPopup(); return; }
    if (!EnsureMediaWindow()) return;
    RefreshMediaAsync();
    g_mediaHover = MHOV_NONE;
    g_mediaVisible = 1;
    PositionMediaPopup();
    ShowWindow(g_hwndMedia, SW_SHOW);
    ForceForegroundWindow(g_hwndMedia);
    SetFocus(g_hwndMedia);
    InvalidateRect(g_hwndMedia, NULL, FALSE);
    InvalidateTopBar();
}

static void ToggleMediaPopup(void) {
    if (g_mediaVisible) HideMediaPopup();
    else ShowMediaPopup();
}

static int MediaHitTest(int x, int y) {
    POINT pt = { x, y };
    if (PtInRect(&g_mRcPrev, pt)) return MHOV_PREV;
    if (PtInRect(&g_mRcPlay, pt)) return MHOV_PLAY;
    if (PtInRect(&g_mRcNext, pt)) return MHOV_NEXT;
    return MHOV_NONE;
}

static void PaintMediaPopup(HWND hwnd, HDC hdcOut) {
    RECT rc;
    GetClientRect(hwnd, &rc);
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) return;

    HDC hdc = BackBufEnsure(&g_bbMedia, hdcOut, w, h);
    if (!hdc) return;

    FillRect(hdc, &rc, g_brBg);
    SetBkMode(hdc, TRANSPARENT);
    {
        HPEN oldP = (HPEN)SelectObject(hdc, g_penBorder);
        HBRUSH oldBr = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
        Rectangle(hdc, 0, 0, w, h);
        SelectObject(hdc, oldBr);
        SelectObject(hdc, oldP);
    }

    int mHas = 0, mPlaying = 0;
    wchar_t title[160], artist[128], app[64];
    EnterCriticalSection(&g_mediaLock);
    mHas = g_mediaHasSession;
    mPlaying = g_mediaPlaying;
    lstrcpynW(title, g_mediaTitle, 160);
    lstrcpynW(artist, g_mediaArtist, 128);
    lstrcpynW(app, g_mediaApp, 64);
    LeaveCriticalSection(&g_mediaLock);

    HBRUSH dcBr = (HBRUSH)GetStockObject(DC_BRUSH);
    HPEN nullPen = (HPEN)GetStockObject(NULL_PEN);

    int padX = Px(16);
    int curY = Px(13);

    // Header row: status dot + NOW PLAYING / PAUSED / MEDIA CONTROLS  |  Source App
    int dotSz = Px(7);
    int dy = curY + (Px(14) - dotSz) / 2;
    COLORREF dotCol = mPlaying ? COL_CYAN : (mHas ? COL_ACCENT : COL_MUTED);
    HBRUSH oldBrD = (HBRUSH)SelectObject(hdc, dcBr);
    HPEN oldPD = (HPEN)SelectObject(hdc, nullPen);
    SetDCBrushColor(hdc, dotCol);
    Ellipse(hdc, padX, dy, padX + dotSz, dy + dotSz);
    SelectObject(hdc, oldPD);
    SelectObject(hdc, oldBrD);

    const wchar_t* stateLbl = mPlaying ? L"NOW PLAYING" : (mHas ? L"PAUSED" : L"MEDIA CONTROLS");
    RECT stR = { padX + dotSz + Px(7), curY, w / 2 + Px(20), curY + Px(14) };
    DrawTextCell(hdc, g_fontSub, stateLbl, &stR, mPlaying ? COL_CYAN : COL_MUTED2, DT_LEFT);

    if (mHas && app[0]) {
        RECT appR = { w / 2, curY, w - padX, curY + Px(14) };
        DrawTextCell(hdc, g_fontSub, app, &appR, COL_MUTED2, DT_RIGHT | DT_END_ELLIPSIS);
    }
    curY += Px(24);

    // Full Track Title
    const wchar_t* dispTitle = (mHas && title[0]) ? title : L"No active media session";
    RECT titleR = { padX, curY, w - padX, curY + Px(22) };
    DrawTextCell(hdc, g_fontHead, dispTitle, &titleR, mHas ? COL_FG : COL_MUTED2, DT_LEFT | DT_END_ELLIPSIS);
    curY += Px(24);

    // Artist
    const wchar_t* dispArtist = (mHas && artist[0]) ? artist : (mHas ? L"Unknown artist" : L"Use controls below to send media keys");
    RECT artR = { padX, curY, w - padX, curY + Px(18) };
    DrawTextCell(hdc, g_fontRow, dispArtist, &artR, (mHas && mPlaying) ? COL_CYAN : COL_MUTED2, DT_LEFT | DT_END_ELLIPSIS);
    curY += Px(28);

    // Separator
    {
        HPEN oldP = (HPEN)SelectObject(hdc, g_penBorder);
        MoveToEx(hdc, padX, curY, NULL);
        LineTo(hdc, w - padX, curY);
        SelectObject(hdc, oldP);
    }
    curY += Px(13);

    // Crisp vector transport buttons: Prev | Play/Pause | Next
    int btnGap = Px(10);
    int btnH = Px(34);
    int playW = Px(92);
    int sideW = (w - padX * 2 - playW - btnGap * 2) / 2;

    g_mRcPrev = (RECT){ padX, curY, padX + sideW, curY + btnH };
    g_mRcPlay = (RECT){ g_mRcPrev.right + btnGap, curY, g_mRcPrev.right + btnGap + playW, curY + btnH };
    g_mRcNext = (RECT){ g_mRcPlay.right + btnGap, curY, g_mRcPlay.right + btnGap + sideW, curY + btnH };

    RECT* btns[3] = { &g_mRcPrev, &g_mRcPlay, &g_mRcNext };
    int hovIds[3] = { MHOV_PREV, MHOV_PLAY, MHOV_NEXT };
    for (int i = 0; i < 3; i++) {
        int hov = (g_mediaHover == hovIds[i]);
        int isPlay = (i == 1);
        FillRect(hdc, btns[i], hov ? g_brHover : (isPlay ? g_brSel : g_brCard));
        HPEN oldP = (HPEN)SelectObject(hdc, (hov || isPlay) ? g_penAccent : g_penBorder);
        HBRUSH oldBr = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
        Rectangle(hdc, btns[i]->left, btns[i]->top, btns[i]->right, btns[i]->bottom);
        SelectObject(hdc, oldBr);
        SelectObject(hdc, oldP);
    }

    int cyMid = curY + btnH / 2;
    int iconH = Px(6);
    oldBrD = (HBRUSH)SelectObject(hdc, dcBr);
    oldPD = (HPEN)SelectObject(hdc, nullPen);

    // Prev icon: |<
    {
        int cx = (g_mRcPrev.left + g_mRcPrev.right) / 2;
        SetDCBrushColor(hdc, (g_mediaHover == MHOV_PREV) ? COL_CYAN : COL_TITLE);
        Rectangle(hdc, cx - Px(5), cyMid - iconH, cx - Px(2), cyMid + iconH + 1);
        POINT tri[3] = { { cx - Px(2), cyMid }, { cx + Px(5), cyMid - iconH }, { cx + Px(5), cyMid + iconH } };
        Polygon(hdc, tri, 3);
    }
    // Play/Pause icon (reflects live SMTC playback state!)
    {
        int cx = (g_mRcPlay.left + g_mRcPlay.right) / 2;
        SetDCBrushColor(hdc, (g_mediaHover == MHOV_PLAY) ? COL_CYAN : COL_ACCENT);
        if (mPlaying) {
            Rectangle(hdc, cx - Px(5), cyMid - iconH, cx - Px(1), cyMid + iconH + 1);
            Rectangle(hdc, cx + Px(2), cyMid - iconH, cx + Px(6), cyMid + iconH + 1);
        } else {
            POINT tri[3] = { { cx - Px(4), cyMid - iconH }, { cx + Px(6), cyMid }, { cx - Px(4), cyMid + iconH } };
            Polygon(hdc, tri, 3);
        }
    }
    // Next icon: >|
    {
        int cx = (g_mRcNext.left + g_mRcNext.right) / 2;
        SetDCBrushColor(hdc, (g_mediaHover == MHOV_NEXT) ? COL_CYAN : COL_TITLE);
        POINT tri[3] = { { cx - Px(5), cyMid - iconH }, { cx + Px(2), cyMid }, { cx - Px(5), cyMid + iconH } };
        Polygon(hdc, tri, 3);
        Rectangle(hdc, cx + Px(2), cyMid - iconH, cx + Px(5), cyMid + iconH + 1);
    }
    SelectObject(hdc, oldPD);
    SelectObject(hdc, oldBrD);

    BitBlt(hdcOut, 0, 0, w, h, hdc, 0, 0, SRCCOPY);
}

static LRESULT CALLBACK MediaProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_ACTIVATE:
            if (LOWORD(wp) == WA_INACTIVE && g_mediaVisible) HideMediaPopup();
            return 0;

        case WM_KEYDOWN:
            if (wp == VK_ESCAPE) HideMediaPopup();
            else if (wp == VK_SPACE) { SendMediaKey(VK_MEDIA_PLAY_PAUSE); RefreshMediaDelayedAsync(280); }
            else if (wp == VK_LEFT)  { SendMediaKey(VK_MEDIA_PREV_TRACK); RefreshMediaDelayedAsync(280); }
            else if (wp == VK_RIGHT) { SendMediaKey(VK_MEDIA_NEXT_TRACK); RefreshMediaDelayedAsync(280); }
            return 0;

        case WM_MOUSEMOVE: {
            int hov = MediaHitTest((short)LOWORD(lp), (short)HIWORD(lp));
            if (hov != g_mediaHover) {
                g_mediaHover = hov;
                InvalidateRect(hwnd, NULL, FALSE);
                TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
                TrackMouseEvent(&tme);
            }
            SetCursor(LoadCursorW(NULL, hov ? IDC_HAND : IDC_ARROW));
            return 0;
        }

        case WM_MOUSELEAVE:
            if (g_mediaHover != MHOV_NONE) {
                g_mediaHover = MHOV_NONE;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;

        case WM_LBUTTONDOWN: {
            int hov = MediaHitTest((short)LOWORD(lp), (short)HIWORD(lp));
            if (hov == MHOV_PREV) {
                SendMediaKey(VK_MEDIA_PREV_TRACK);
                RefreshMediaDelayedAsync(280);
            } else if (hov == MHOV_PLAY) {
                SendMediaKey(VK_MEDIA_PLAY_PAUSE);
                RefreshMediaDelayedAsync(280);
            } else if (hov == MHOV_NEXT) {
                SendMediaKey(VK_MEDIA_NEXT_TRACK);
                RefreshMediaDelayedAsync(280);
            }
            return 0;
        }

        case WM_ERASEBKGND:
            return 1;

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            PaintMediaPopup(hwnd, hdc);
            EndPaint(hwnd, &ps);
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// ---------------- Elevation & Focus Helpers ----------------
static int g_isElevatedCached = -1;

static int IsProcessElevated(void) {
    if (g_isElevatedCached >= 0) return g_isElevatedCached;
    g_isElevatedCached = 0;
    HANDLE hTok = NULL;
    if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &hTok)) {
        TOKEN_ELEVATION elev;
        DWORD sz = sizeof(elev);
        if (GetTokenInformation(hTok, TokenElevation, &elev, sz, &sz)) {
            g_isElevatedCached = elev.TokenIsElevated ? 1 : 0;
        }
        CloseHandle(hTok);
    }
    return g_isElevatedCached;
}

static void ForceForegroundWindow(HWND hwnd) {
    if (!hwnd) return;
    HWND fg = GetForegroundWindow();
    if (fg == hwnd) return;
    DWORD curTid = GetCurrentThreadId();
    DWORD fgTid = fg ? GetWindowThreadProcessId(fg, NULL) : 0;
    if (fgTid && fgTid != curTid) {
        AttachThreadInput(curTid, fgTid, TRUE);
        SetForegroundWindow(hwnd);
        BringWindowToTop(hwnd);
        AttachThreadInput(curTid, fgTid, FALSE);
    } else {
        SetForegroundWindow(hwnd);
    }
}

static void RestartAsAdmin(void) {
    if (IsProcessElevated()) {
        ShowNativeToast(L"T480s Control", L"Already running as Administrator.", COL_GREEN, 2000);
        return;
    }
    wchar_t exe[MAX_PATH];
    GetModuleFileNameW(NULL, exe, MAX_PATH);
    HINSTANCE res = ShellExecuteW(NULL, L"runas", exe, L"--restart-wait", NULL, SW_SHOWNORMAL);
    if ((INT_PTR)res > 32) {
        PostMessageW(g_hwndBar, WM_APP_QUIT, 0, 0);
    }
}

static void SendCtrlV(void) {
    INPUT in[4];
    ZeroMemory(in, sizeof(in));
    in[0].type = INPUT_KEYBOARD; in[0].ki.wVk = VK_CONTROL;
    in[1].type = INPUT_KEYBOARD; in[1].ki.wVk = 'V';
    in[2].type = INPUT_KEYBOARD; in[2].ki.wVk = 'V';        in[2].ki.dwFlags = KEYEVENTF_KEYUP;
    in[3].type = INPUT_KEYBOARD; in[3].ki.wVk = VK_CONTROL; in[3].ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput(4, in, sizeof(INPUT));
}

static void SendWinPeriod(void) {
    INPUT in[4];
    ZeroMemory(in, sizeof(in));
    in[0].type = INPUT_KEYBOARD; in[0].ki.wVk = VK_LWIN;
    in[1].type = INPUT_KEYBOARD; in[1].ki.wVk = VK_OEM_PERIOD;
    in[2].type = INPUT_KEYBOARD; in[2].ki.wVk = VK_OEM_PERIOD; in[2].ki.dwFlags = KEYEVENTF_KEYUP;
    in[3].type = INPUT_KEYBOARD; in[3].ki.wVk = VK_LWIN;       in[3].ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput(4, in, sizeof(INPUT));
}

static int CopyTextToClipboard(const wchar_t* text) {
    if (!text) return 0;
    size_t len = wcslen(text);
    size_t bytes = (len + 1) * sizeof(wchar_t);
    for (int i = 0; i < 5; i++) {
        if (OpenClipboard(g_hwndBar)) {
            EmptyClipboard();
            HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, bytes);
            if (hMem) {
                void* p = GlobalLock(hMem);
                if (p) {
                    memcpy(p, text, bytes);
                    GlobalUnlock(hMem);
                    SetClipboardData(CF_UNICODETEXT, hMem);
                } else {
                    GlobalFree(hMem);
                }
            }
            CloseClipboard();
            return 1;
        }
        Sleep(15);
    }
    return 0;
}

static int FuzzyScoreW(const wchar_t* hay, const wchar_t* needle) {
    if (!needle || !needle[0]) return 1;
    if (!hay || !hay[0]) return -1;
    const wchar_t* found = wcsstr(hay, needle);
    if (found) {
        int idx = (int)(found - hay);
        int bonus = (idx == 0) ? 200 : 100;
        return bonus - (idx > 60 ? 60 : idx);
    }
    int ni = 0, score = 0, streak = 0;
    for (int hi = 0; hay[hi] && needle[ni]; hi++) {
        if (hay[hi] == needle[ni]) {
            streak++;
            score += 1 + streak * 2;
            if (hi == 0 || hay[hi - 1] == L' ' || hay[hi - 1] == L'_' || hay[hi - 1] == L'-' || hay[hi - 1] == L'/')
                score += 6;
            ni++;
        } else {
            streak = 0;
        }
    }
    return needle[ni] ? -1 : score;
}

static void ToLowerCopyW(const wchar_t* src, wchar_t* dst, int cap) {
    int i = 0;
    for (; src && src[i] && i < cap - 1; i++) {
        dst[i] = towlower(src[i]);
    }
    dst[i] = L'\0';
}

// ---------------- Native Tokyo Night Toast ----------------
static wchar_t g_toastTitle[96] = L"";
static wchar_t g_toastMsg[256] = L"";
static COLORREF g_toastTone = COL_ACCENT;
static int g_toastVisible = 0;

static void HideNativeToast(void) {
    if (!g_hwndToast) return;
    KillTimer(g_hwndToast, TIMER_TOAST);
    g_toastVisible = 0;
    ShowWindow(g_hwndToast, SW_HIDE);
    BackBufFree(&g_bbToast);
}

static HWND EnsureToastWindow(void) {
    if (!g_hwndToast) {
        g_hwndToast = CreateWindowExW(
            WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE,
            L"OmarchyToastWnd", L"Toast",
            WS_POPUP,
            0, 0, Px(320), Px(70),
            NULL, NULL, g_hInst, NULL);
    }
    return g_hwndToast;
}

static void ShowNativeToast(const wchar_t* title, const wchar_t* msg, COLORREF tone, int durationMs) {
    if (!EnsureToastWindow()) return;
    lstrcpynW(g_toastTitle, title ? title : L"", 96);
    lstrcpynW(g_toastMsg, msg ? msg : L"", 256);
    g_toastTone = tone;
    RECT wa;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    int w = Px(320), h = Px(70);
    SetWindowPos(g_hwndToast, HWND_TOPMOST, wa.right - w - Px(16), wa.bottom - h - Px(16), w, h, SWP_NOACTIVATE);
    g_toastVisible = 1;
    ShowWindow(g_hwndToast, SW_SHOWNOACTIVATE);
    InvalidateRect(g_hwndToast, NULL, FALSE);
    KillTimer(g_hwndToast, TIMER_TOAST);
    SetTimer(g_hwndToast, TIMER_TOAST, durationMs > 400 ? durationMs : 1200, NULL);
}

static LRESULT CALLBACK ToastProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_TIMER:
            if (wp == TIMER_TOAST) HideNativeToast();
            return 0;
        case WM_LBUTTONDOWN:
            HideNativeToast();
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdcOut = BeginPaint(hwnd, &ps);
            RECT rc; GetClientRect(hwnd, &rc);
            int w = rc.right - rc.left, h = rc.bottom - rc.top;
            HDC hdc = BackBufEnsure(&g_bbToast, hdcOut, w, h);
            if (hdc) {
                FillRect(hdc, &rc, g_brBg);
                SetBkMode(hdc, TRANSPARENT);
                HBRUSH dcBr = (HBRUSH)GetStockObject(DC_BRUSH);
                SetDCBrushColor(hdc, g_toastTone);
                RECT bar = { 0, 0, Px(4), h };
                FillRect(hdc, &bar, dcBr);
                HPEN oldP = (HPEN)SelectObject(hdc, GetStockObject(DC_PEN));
                SetDCPenColor(hdc, g_toastTone);
                HBRUSH oldBr = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
                Rectangle(hdc, 0, 0, w, h);
                SelectObject(hdc, oldBr);
                SelectObject(hdc, oldP);
                static int s_tCyBold = 0, s_tCySub = 0;
                if (!s_tCyBold) {
                    TEXTMETRICW tm;
                    SelectObject(hdc, g_fontRowBold); GetTextMetricsW(hdc, &tm); s_tCyBold = tm.tmHeight;
                    SelectObject(hdc, g_fontSub); GetTextMetricsW(hdc, &tm); s_tCySub = tm.tmHeight;
                }
                RECT tr = { Px(14), Px(10), w - Px(12), Px(30) };
                SelectObject(hdc, g_fontRowBold);
                SetTextColor(hdc, g_toastTone);
                ExtTextOutW(hdc, tr.left, tr.top + ((tr.bottom - tr.top) - s_tCyBold) / 2, ETO_CLIPPED, &tr, g_toastTitle, lstrlenW(g_toastTitle), NULL);
                RECT mr = { Px(14), Px(32), w - Px(12), h - Px(10) };
                SelectObject(hdc, g_fontSub);
                SetTextColor(hdc, COL_FG);
                ExtTextOutW(hdc, mr.left, mr.top + ((mr.bottom - mr.top) - s_tCySub) / 2, ETO_CLIPPED, &mr, g_toastMsg, lstrlenW(g_toastMsg), NULL);
                BitBlt(hdcOut, 0, 0, w, h, hdc, 0, 0, SRCCOPY);
            }
            EndPaint(hwnd, &ps);
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// ---------------- Native Battery / Wattage / T480s Fan / DND Flyout ----------------
typedef struct {
    int present;
    int percent;
    int acOnline;
    int charging;
    int discharging;
    LONG chargeRateMw;
    LONG dischargeRateMw;
    ULONG remainingMwh;
    ULONG fullMwh;
    ULONG designMwh;
    ULONG voltageMv;
    double healthPct;
    int hasHealth;
    int etaMinutes;
    int hasEta;
    // TPFanCtrl2
    int tpIniFound;
    int tpRunning;
    int tpActiveCode;
    int tpManLevel;
    int tpManExit;
    char tvicState[24];
    int tvicActive;
    // Power plan & DND
    int powerScheme; // 0=Saver, 1=Balanced, 2=High Perf, -1=Other
    wchar_t powerName[48];
    int dnd;
} BatTelemetry;

static BatTelemetry g_batData;
static int g_batVisible = 0;
static int g_batHover = 0;
static RECT g_bRcClose, g_bRcOpenTp, g_bRcSaver, g_bRcBal, g_bRcPerf, g_bRcDnd, g_bRcNoTurbo, g_bRcBright;
static RECT g_bRcFanMode[5]; // BIOS, Smart, Quiet, Cool, Max
static RECT g_bRcFanLvl[8];  // 0..7

enum {
    BHOV_NONE = 0, BHOV_CLOSE, BHOV_TPFAN, BHOV_SAVER, BHOV_BAL, BHOV_PERF, BHOV_DND,
    BHOV_NOTURBO, BHOV_BRIGHT,
    BHOV_FM0, BHOV_FM1, BHOV_FM2, BHOV_FM3, BHOV_FM4,
    BHOV_FL0, BHOV_FL1, BHOV_FL2, BHOV_FL3, BHOV_FL4, BHOV_FL5, BHOV_FL6, BHOV_FL7
};

static int GetDndStateNative(void) {
    DWORD val = 1, sz = sizeof(val);
    LONG r = RegGetValueW(
        HKEY_CURRENT_USER,
        L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Notifications\\Settings",
        L"NOC_GLOBAL_SETTING_TOASTS_ENABLED",
        RRF_RT_REG_DWORD, NULL, &val, &sz);
    if (r == ERROR_SUCCESS && val == 0) return 1;
    return 0;
}

static void SetDndStateNative(int enabled) {
    DWORD val = enabled ? 0 : 1;
    RegSetKeyValueW(
        HKEY_CURRENT_USER,
        L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Notifications\\Settings",
        L"NOC_GLOBAL_SETTING_TOASTS_ENABLED",
        REG_DWORD, &val, sizeof(val));
}

static HANDLE g_tpCachedProc = NULL;
static DWORD g_tpLastSnapTick = 0;
static int g_tpLastSnapFound = 0;

static int IsTPFanRunningFast(void) {
    // 1. Check cached process handle (~0.001 ms)
    if (g_tpCachedProc) {
        DWORD ec = 0;
        if (GetExitCodeProcess(g_tpCachedProc, &ec) && ec == STILL_ACTIVE) return 1;
        CloseHandle(g_tpCachedProc);
        g_tpCachedProc = NULL;
    }
    // 2. Check window directly (~0.01 ms)
    HWND hw = FindTPFanWindow();
    if (hw) {
        DWORD pid = 0;
        GetWindowThreadProcessId(hw, &pid);
        if (pid) g_tpCachedProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        g_tpLastSnapFound = 1;
        return 1;
    }
    // 3. Throttled Toolhelp fallback (max once per 15s when not running)
    DWORD now = GetTickCount();
    if (g_tpLastSnapTick && (now - g_tpLastSnapTick < 15000)) return g_tpLastSnapFound;
    g_tpLastSnapTick = now;
    int found = 0;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap != INVALID_HANDLE_VALUE) {
        PROCESSENTRY32W pe;
        pe.dwSize = sizeof(pe);
        if (Process32FirstW(snap, &pe)) {
            do {
                if (_wcsicmp(pe.szExeFile, L"TPFanControl.exe") == 0) {
                    found = 1;
                    g_tpCachedProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pe.th32ProcessID);
                    break;
                }
            } while (Process32NextW(snap, &pe));
        }
        CloseHandle(snap);
    }
    g_tpLastSnapFound = found;
    return found;
}

static SC_HANDLE g_scmHandle = NULL;
static SC_HANDLE g_svcTvicHandle = NULL;

static void QueryTVicPortService(char* stateOut, int cap, int* activeOut) {
    lstrcpynA(stateOut, "NOT_FOUND", cap);
    *activeOut = 0;
    if (!g_scmHandle) g_scmHandle = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT);
    if (!g_scmHandle) return;
    if (!g_svcTvicHandle) g_svcTvicHandle = OpenServiceW(g_scmHandle, L"TVicPort64", SERVICE_QUERY_STATUS);
    if (g_svcTvicHandle) {
        SERVICE_STATUS ss;
        if (QueryServiceStatus(g_svcTvicHandle, &ss)) {
            switch (ss.dwCurrentState) {
                case SERVICE_RUNNING: lstrcpynA(stateOut, "RUNNING", cap); *activeOut = 1; break;
                case SERVICE_STOPPED: lstrcpynA(stateOut, "STOPPED", cap); break;
                case SERVICE_START_PENDING: lstrcpynA(stateOut, "STARTING", cap); break;
                case SERVICE_STOP_PENDING: lstrcpynA(stateOut, "STOPPING", cap); break;
                default: lstrcpynA(stateOut, "UNKNOWN", cap); break;
            }
        } else {
            CloseServiceHandle(g_svcTvicHandle);
            g_svcTvicHandle = NULL;
        }
    }
}

#define MAX_BAT_HANDLES 4
static HANDLE g_batHandles[MAX_BAT_HANDLES] = { NULL, NULL, NULL, NULL };
static int g_batHandleCount = 0;
static int g_batHandlesInit = 0;

static void CloseBatteryHandles(void) {
    for (int i = 0; i < g_batHandleCount; i++) {
        if (g_batHandles[i] && g_batHandles[i] != INVALID_HANDLE_VALUE) CloseHandle(g_batHandles[i]);
        g_batHandles[i] = NULL;
    }
    g_batHandleCount = 0;
    g_batHandlesInit = 0;
}

static void EnsureBatteryHandles(void) {
    if (g_batHandlesInit) return;
    g_batHandlesInit = 1;
    g_batHandleCount = 0;
    HDEVINFO hdev = SetupDiGetClassDevsW(&K_GUID_DEVCLASS_BATTERY, NULL, NULL, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if (hdev == INVALID_HANDLE_VALUE) return;
    SP_DEVICE_INTERFACE_DATA did;
    did.cbSize = sizeof(did);
    for (DWORD idx = 0; idx < MAX_BAT_HANDLES && SetupDiEnumDeviceInterfaces(hdev, NULL, &K_GUID_DEVCLASS_BATTERY, idx, &did); idx++) {
        DWORD needed = 0;
        SetupDiGetDeviceInterfaceDetailW(hdev, &did, NULL, 0, &needed, NULL);
        if (needed == 0 || needed > 4096) continue;
        BYTE detailBuf[4096];
        SP_DEVICE_INTERFACE_DETAIL_DATA_W* detail = (SP_DEVICE_INTERFACE_DETAIL_DATA_W*)detailBuf;
        detail->cbSize = sizeof(*detail);
        if (!SetupDiGetDeviceInterfaceDetailW(hdev, &did, detail, needed, NULL, NULL)) continue;
        HANDLE hb = CreateFileW(detail->DevicePath, GENERIC_READ | GENERIC_WRITE,
                                FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        if (hb != INVALID_HANDLE_VALUE) g_batHandles[g_batHandleCount++] = hb;
    }
    SetupDiDestroyDeviceInfoList(hdev);
}

static void CollectBatteryTelemetry(BatTelemetry* out) {
    ZeroMemory(out, sizeof(*out));
    out->percent = -1;
    out->tpActiveCode = -1;
    out->tpManLevel = -1;
    out->tpManExit = -1;
    out->powerScheme = -1;
    lstrcpyW(out->powerName, L"Unknown");
    lstrcpyA(out->tvicState, "NOT_FOUND");

    SYSTEM_POWER_STATUS sps;
    if (GetSystemPowerStatus(&sps)) {
        out->acOnline = (sps.ACLineStatus == 1);
        out->charging = ((sps.BatteryFlag & 8) != 0);
        out->present = ((sps.BatteryFlag & 128) == 0);
        if (sps.BatteryLifePercent <= 100) out->percent = (int)sps.BatteryLifePercent;
        if (sps.BatteryLifeTime != (DWORD)-1 && sps.BatteryLifeTime > 0 && sps.BatteryLifeTime < 86400 * 3) {
            out->etaMinutes = (int)(sps.BatteryLifeTime / 60);
            out->hasEta = 1;
        }
    }

    // Native IOCTL battery query using cached device handles (0 SetupDi churn, 0 WMI, <0.05 ms!)
    EnsureBatteryHandles();
    int hadFail = 0;
    for (int i = 0; i < g_batHandleCount; i++) {
        HANDLE hb = g_batHandles[i];
        ULONG wait = 0, tag = 0, ret = 0;
        if (!DeviceIoControl(hb, IOCTL_BATTERY_QUERY_TAG, &wait, sizeof(wait), &tag, sizeof(tag), &ret, NULL) || tag == 0) {
            hadFail = 1;
            continue;
        }
        BATTERY_QUERY_INFORMATION bqi;
        ZeroMemory(&bqi, sizeof(bqi));
        bqi.BatteryTag = tag;
        bqi.InformationLevel = BatteryInformation;
        BATTERY_INFORMATION bi;
        ZeroMemory(&bi, sizeof(bi));
        if (DeviceIoControl(hb, IOCTL_BATTERY_QUERY_INFORMATION, &bqi, sizeof(bqi), &bi, sizeof(bi), &ret, NULL)) {
            if (bi.FullChargedCapacity > 0 && bi.FullChargedCapacity < 500000) out->fullMwh += bi.FullChargedCapacity;
            if (bi.DesignedCapacity > 0 && bi.DesignedCapacity < 500000) out->designMwh += bi.DesignedCapacity;
        }
        BATTERY_WAIT_STATUS bws;
        ZeroMemory(&bws, sizeof(bws));
        bws.BatteryTag = tag;
        BATTERY_STATUS bs;
        ZeroMemory(&bs, sizeof(bs));
        if (DeviceIoControl(hb, IOCTL_BATTERY_QUERY_STATUS, &bws, sizeof(bws), &bs, sizeof(bs), &ret, NULL)) {
            out->present = 1;
            if (bs.PowerState & BATTERY_POWER_ON_LINE) out->acOnline = 1;
            if (bs.PowerState & BATTERY_CHARGING) out->charging = 1;
            if (bs.PowerState & BATTERY_DISCHARGING) out->discharging = 1;
            if (bs.Capacity != BATTERY_UNKNOWN_CAPACITY && bs.Capacity < 500000)
                out->remainingMwh += bs.Capacity;
            if (bs.Voltage != BATTERY_UNKNOWN_VOLTAGE && bs.Voltage > out->voltageMv)
                out->voltageMv = bs.Voltage;
            if (bs.Rate != BATTERY_UNKNOWN_RATE) {
                if (bs.Rate > 0) out->chargeRateMw += bs.Rate;
                else if (bs.Rate < 0) out->dischargeRateMw += -bs.Rate;
            }
        }
    }
    if (hadFail && g_batHandleCount > 0) CloseBatteryHandles();

    if (out->percent < 0 && out->fullMwh > 0 && out->remainingMwh > 0) {
        out->percent = (int)((out->remainingMwh * 100ULL + out->fullMwh / 2) / out->fullMwh);
        if (out->percent > 100) out->percent = 100;
    }
    if (out->fullMwh > 0 && out->designMwh > 0) {
        out->healthPct = ((double)out->fullMwh / (double)out->designMwh) * 100.0;
        out->hasHealth = 1;
    }
    if (out->discharging && out->dischargeRateMw > 0 && out->remainingMwh > 0) {
        out->etaMinutes = (int)(((double)out->remainingMwh / (double)out->dischargeRateMw) * 60.0 + 0.5);
        out->hasEta = 1;
    } else if (out->charging && out->chargeRateMw > 0 && out->fullMwh > out->remainingMwh) {
        out->etaMinutes = (int)(((double)(out->fullMwh - out->remainingMwh) / (double)out->chargeRateMw) * 60.0 + 0.5);
        out->hasEta = 1;
    }

    // TPFanControl.ini (timestamp-cached to avoid repeated CreateFile/ReadFile/malloc)
    static FILETIME s_batIniLw = {0, 0};
    static int s_batIniFound = 0, s_batIniAct = -1, s_batIniMan = -1, s_batIniExit = -1;
    wchar_t exe[MAX_PATH];
    if (FindTPFanControl(exe, MAX_PATH)) {
        wchar_t ini[MAX_PATH];
        lstrcpynW(ini, exe, MAX_PATH);
        wchar_t* sl = wcsrchr(ini, L'\\');
        if (sl) lstrcpynW(sl + 1, L"TPFanControl.ini", MAX_PATH - (int)(sl + 1 - ini));
        WIN32_FILE_ATTRIBUTE_DATA fad;
        if (GetFileAttributesExW(ini, GetFileExInfoStandard, &fad)) {
            if (s_batIniFound &&
                fad.ftLastWriteTime.dwLowDateTime == s_batIniLw.dwLowDateTime &&
                fad.ftLastWriteTime.dwHighDateTime == s_batIniLw.dwHighDateTime) {
                out->tpIniFound = 1;
                out->tpActiveCode = s_batIniAct;
                out->tpManLevel = s_batIniMan;
                out->tpManExit = s_batIniExit;
            } else {
                HANDLE hf = CreateFileW(ini, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
                if (hf != INVALID_HANDLE_VALUE) {
                    s_batIniFound = 1;
                    s_batIniAct = -1; s_batIniMan = -1; s_batIniExit = -1;
                    DWORD sz = fad.nFileSizeLow;
                    if (fad.nFileSizeHigh == 0 && sz > 0 && sz < 131072) {
                        char stackBuf[8192];
                        char* buf = (sz < sizeof(stackBuf)) ? stackBuf : (char*)malloc(sz + 1);
                        if (buf) {
                            DWORD rd = 0;
                            ReadFile(hf, buf, sz, &rd, NULL);
                            buf[rd] = '\0';
                            char* line = buf;
                            while (*line) {
                                while (*line == ' ' || *line == '\t') line++;
                                if (strncmp(line, "Active=", 7) == 0) s_batIniAct = atoi(line + 7);
                                else if (strncmp(line, "ManFanSpeed=", 12) == 0) s_batIniMan = atoi(line + 12);
                                else if (strncmp(line, "ManModeExit=", 12) == 0) s_batIniExit = atoi(line + 12);
                                char* nl = strchr(line, '\n');
                                if (!nl) break;
                                line = nl + 1;
                            }
                            if (buf != stackBuf) free(buf);
                        }
                    }
                    CloseHandle(hf);
                    s_batIniLw = fad.ftLastWriteTime;
                    out->tpIniFound = 1;
                    out->tpActiveCode = s_batIniAct;
                    out->tpManLevel = s_batIniMan;
                    out->tpManExit = s_batIniExit;
                }
            }
        }
    }
    out->tpRunning = IsTPFanRunningFast();
    QueryTVicPortService(out->tvicState, sizeof(out->tvicState), &out->tvicActive);

    // Active Power Plan
    GUID* pAct = NULL;
    if (PowerGetActiveScheme(NULL, &pAct) == ERROR_SUCCESS && pAct) {
        if (IsEqualGUID(pAct, &GUID_SAVER)) { out->powerScheme = 0; lstrcpyW(out->powerName, L"Power Saver"); }
        else if (IsEqualGUID(pAct, &GUID_BALANCED)) { out->powerScheme = 1; lstrcpyW(out->powerName, L"Balanced"); }
        else if (IsEqualGUID(pAct, &GUID_HIGH_PERF)) { out->powerScheme = 2; lstrcpyW(out->powerName, L"High Performance"); }
        else { out->powerScheme = -1; lstrcpyW(out->powerName, L"Custom"); }
        LocalFree(pAct);
    }

    out->dnd = GetDndStateNative();
}

static void PrintBatteryJsonToStdout(void) {
    BatTelemetry t;
    CollectBatteryTelemetry(&t);
    const wchar_t* state = L"AC";
    if (!t.present) state = L"No Battery";
    else if (t.charging) state = L"Charging";
    else if (t.discharging) state = L"Discharging";
    else if (t.acOnline && t.percent >= 99) state = L"Full";
    double watts = (t.chargeRateMw > 0) ? (t.chargeRateMw / 1000.0) : (t.dischargeRateMw > 0 ? -(t.dischargeRateMw / 1000.0) : 0.0);
    const char* tpMode = "Unknown";
    if (t.tpActiveCode == 0) tpMode = "Read-Only";
    else if (t.tpActiveCode == 1) tpMode = "Active";
    else if (t.tpActiveCode == 2) tpMode = "Smart";
    else if (t.tpActiveCode == 3) tpMode = "Manual";
    char json[1024];
    int n = snprintf(json, sizeof(json),
        "{\"battery\":{\"present\":%s,\"percent\":%d,\"state\":\"%ls\",\"ac_online\":%s,\"charging\":%s,\"discharging\":%s,"
        "\"watts\":%.1f,\"voltage_v\":%.2f,\"remaining_mwh\":%lu,\"full_capacity_mwh\":%lu,\"design_capacity_mwh\":%lu,"
        "\"health_pct\":%.1f,\"eta_minutes\":%d},"
        "\"tpfan\":{\"ini_found\":%s,\"mode_code\":%d,\"mode\":\"%s\",\"manual_level\":%d,\"man_mode_exit\":%d,"
        "\"running\":%s,\"tvicport64\":\"%s\",\"tvic_active\":%s},"
        "\"power_plan\":{\"name\":\"%ls\"},\"dnd\":%s}\n",
        t.present ? "true" : "false", t.percent, state,
        t.acOnline ? "true" : "false", t.charging ? "true" : "false", t.discharging ? "true" : "false",
        watts, t.voltageMv / 1000.0, t.remainingMwh, t.fullMwh, t.designMwh,
        t.hasHealth ? t.healthPct : 0.0, t.hasEta ? t.etaMinutes : -1,
        t.tpIniFound ? "true" : "false", t.tpActiveCode, tpMode, t.tpManLevel, t.tpManExit,
        t.tpRunning ? "true" : "false", t.tvicState, t.tvicActive ? "true" : "false",
        t.powerName, t.dnd ? "true" : "false");
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    if (hOut && hOut != INVALID_HANDLE_VALUE && n > 0) {
        DWORD wr = 0;
        WriteFile(hOut, json, (DWORD)n, &wr, NULL);
    }
}

static void PositionBatteryFlyout(void) {
    int w = Px(356);
    int h = Px(518);
    RECT wa;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    int x = wa.right - w - Px(12);
    if (g_rcTopBat.right > g_rcTopBat.left) {
        x = g_rcTopBat.right - w;
        if (x < wa.left + Px(8)) x = wa.left + Px(8);
        if (x + w > wa.right - Px(8)) x = wa.right - w - Px(8);
    }
    int y = wa.top + Px(6);
    SetWindowPos(g_hwndBat, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE);
}

static HWND EnsureBatteryWindow(void) {
    if (!g_hwndBat) {
        g_hwndBat = CreateWindowExW(
            WS_EX_TOOLWINDOW | WS_EX_TOPMOST,
            L"OmarchyBatteryWnd", L"Battery & ThinkPad Health",
            WS_POPUP,
            0, 0, Px(356), Px(518),
            NULL, NULL, g_hInst, NULL);
    }
    return g_hwndBat;
}

static void ShowBatteryFlyout(void) {
    if (g_batVisible) { HideBatteryFlyout(); return; }
    if (!EnsureBatteryWindow()) return;
    CollectBatteryTelemetry(&g_batData);
    g_toolNoTurboAc = ReadNoTurboAcState();
    g_batHover = BHOV_NONE;
    g_batVisible = 1;
    PositionBatteryFlyout();
    ShowWindow(g_hwndBat, SW_SHOW);
    ForceForegroundWindow(g_hwndBat);
    SetFocus(g_hwndBat);
    SetTimer(g_hwndBat, TIMER_BAT_FLYOUT, 3000, NULL);
    InvalidateRect(g_hwndBat, NULL, FALSE);
}

static void HideBatteryFlyout(void) {
    if (!g_batVisible) return;
    KillTimer(g_hwndBat, TIMER_BAT_FLYOUT);
    g_batVisible = 0;
    g_batHover = BHOV_NONE;
    ShowWindow(g_hwndBat, SW_HIDE);
    BackBufFree(&g_bbBat);
    TrimWorkingSet();
}

static void ToggleBatteryFlyout(void) {
    if (g_batVisible) HideBatteryFlyout();
    else ShowBatteryFlyout();
}

static int BatHitTest(int x, int y) {
    POINT pt = { x, y };
    if (PtInRect(&g_bRcClose, pt)) return BHOV_CLOSE;
    if (PtInRect(&g_bRcOpenTp, pt)) return BHOV_TPFAN;
    if (PtInRect(&g_bRcSaver, pt)) return BHOV_SAVER;
    if (PtInRect(&g_bRcBal, pt)) return BHOV_BAL;
    if (PtInRect(&g_bRcPerf, pt)) return BHOV_PERF;
    if (PtInRect(&g_bRcDnd, pt)) return BHOV_DND;
    if (PtInRect(&g_bRcNoTurbo, pt)) return BHOV_NOTURBO;
    if (PtInRect(&g_bRcBright, pt)) return BHOV_BRIGHT;
    for (int i = 0; i < 5; i++) if (PtInRect(&g_bRcFanMode[i], pt)) return BHOV_FM0 + i;
    for (int i = 0; i < 8; i++) if (PtInRect(&g_bRcFanLvl[i], pt)) return BHOV_FL0 + i;
    return BHOV_NONE;
}

static void PaintBatteryFlyout(HWND hwnd, HDC hdcOut) {
    RECT rc; GetClientRect(hwnd, &rc);
    int w = rc.right - rc.left, h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) return;
    HDC hdc = BackBufEnsure(&g_bbBat, hdcOut, w, h);
    if (!hdc) return;

    FillRect(hdc, &rc, g_brBg);
    SetBkMode(hdc, TRANSPARENT);
    {
        HPEN oldP = (HPEN)SelectObject(hdc, g_penBorder);
        HBRUSH oldBr = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
        Rectangle(hdc, 0, 0, w, h);
        SelectObject(hdc, oldBr);
        SelectObject(hdc, oldP);
    }

    const BatTelemetry* t = &g_batData;
    int padX = Px(14);
    int cardW = w - padX * 2;
    int curY = Px(12);
    HBRUSH dcBr = (HBRUSH)GetStockObject(DC_BRUSH);

    // Header
    RECT hdrR = { padX, curY, w - Px(42), curY + Px(20) };
    DrawTextCell(hdc, g_fontRowBold, L"BATTERY & THINKPAD HEALTH", &hdrR, COL_ACCENT, DT_LEFT);
    RECT clsR = { w - padX - Px(22), curY - Px(1), w - padX, curY + Px(21) };
    g_bRcClose = clsR;
    DrawTextCell(hdc, g_fontRowBold, L"\u00D7", &clsR, g_batHover == BHOV_CLOSE ? COL_CRIT : COL_MUTED2, DT_CENTER);
    curY += Px(28);

    // --- Card 1: Battery & Live Wattage ---
    RECT c1 = { padX, curY, padX + cardW, curY + Px(126) };
    FillRoundBox(hdc, &c1, Px(8), COL_CARD, COL_BORDER, Px(1));
    {
        wchar_t pctBuf[24];
        int showPct = (t->present && t->percent >= 0) ? t->percent : 100;
        if (t->present && t->percent >= 0) wsprintfW(pctBuf, L"%d%%", t->percent);
        else lstrcpyW(pctBuf, L"AC");

        COLORREF tone = COL_ACCENT;
        if (t->charging) tone = COL_GREEN;
        else if (t->present && t->percent <= 20) tone = COL_CRIT;
        else if (t->present && t->percent <= 45 && t->discharging) tone = COL_AMBER;

        const wchar_t* state = L"AC";
        if (!t->present) state = L"No Battery";
        else if (t->charging) state = L"Charging";
        else if (t->discharging) state = L"Discharging";
        else if (t->acOnline && t->percent >= 99) state = L"Full";

        wchar_t etaBuf[48] = L"--";
        if (t->hasEta && t->etaMinutes >= 0) {
            int hrs = t->etaMinutes / 60, mins = t->etaMinutes % 60;
            if (hrs > 0) wsprintfW(etaBuf, t->charging ? L"%dh %02dm to full" : L"%dh %02dm", hrs, mins);
            else wsprintfW(etaBuf, t->charging ? L"%dm to full" : L"%dm", mins);
        } else if (t->acOnline && !t->charging) {
            lstrcpyW(etaBuf, L"On AC");
        }

        wchar_t wattBuf[32];
        if (t->chargeRateMw > 0) swprintf(wattBuf, 32, L"+%.1f W", t->chargeRateMw / 1000.0);
        else if (t->dischargeRateMw > 0) swprintf(wattBuf, 32, L"-%.1f W", t->dischargeRateMw / 1000.0);
        else lstrcpyW(wattBuf, L"0.0 W");

        RECT rPct = { c1.left + Px(14), c1.top + Px(10), c1.left + Px(104), c1.top + Px(48) };
        DrawTextCell(hdc, g_fontHead, pctBuf, &rPct, COL_FG, DT_LEFT);
        RECT rSt = { c1.left + Px(92), c1.top + Px(12), c1.left + Px(204), c1.top + Px(30) };
        DrawTextCell(hdc, g_fontRowBold, state, &rSt, tone, DT_LEFT);
        RECT rEta = { c1.left + Px(92), c1.top + Px(30), c1.left + Px(224), c1.top + Px(48) };
        DrawTextCell(hdc, g_fontSub, etaBuf, &rEta, COL_MUTED2, DT_LEFT);
        RECT rW = { c1.right - Px(110), c1.top + Px(12), c1.right - Px(14), c1.top + Px(44) };
        DrawTextCell(hdc, g_fontHead, wattBuf, &rW, tone, DT_RIGHT);

        // Progress bar
        RECT barBg = { c1.left + Px(14), c1.top + Px(56), c1.right - Px(14), c1.top + Px(66) };
        FillRect(hdc, &barBg, g_brBg);
        int bw = (barBg.right - barBg.left) * (showPct < 0 ? 0 : (showPct > 100 ? 100 : showPct)) / 100;
        if (bw > 0) {
            RECT barFg = { barBg.left, barBg.top, barBg.left + bw, barBg.bottom };
            SetDCBrushColor(hdc, tone);
            FillRect(hdc, &barFg, dcBr);
        }

        wchar_t healthBuf[80];
        COLORREF hCol = COL_MUTED2;
        if (t->hasHealth) {
            swprintf(healthBuf, 80, L"Health: %.1f%%", t->healthPct);
            hCol = (t->healthPct >= 80.0) ? COL_GREEN : (t->healthPct >= 65.0 ? COL_AMBER : COL_CRIT);
        } else if (t->fullMwh > 0) {
            lstrcpyW(healthBuf, L"Health: N/A (design data unavailable)");
        } else {
            lstrcpyW(healthBuf, L"Health: Unavailable");
        }
        RECT rH = { c1.left + Px(14), c1.top + Px(75), c1.right - Px(14), c1.top + Px(95) };
        DrawTextCell(hdc, g_fontRow, healthBuf, &rH, hCol, DT_LEFT);

        wchar_t capBuf[128];
        if (t->fullMwh > 0 && t->designMwh > 0 && t->voltageMv > 0)
            swprintf(capBuf, 128, L"Full %.1f Wh  |  Design %.1f Wh  |  %.2f V", t->fullMwh / 1000.0, t->designMwh / 1000.0, t->voltageMv / 1000.0);
        else if (t->fullMwh > 0 && t->voltageMv > 0)
            swprintf(capBuf, 128, L"Full %.1f Wh  |  %.2f V", t->fullMwh / 1000.0, t->voltageMv / 1000.0);
        else if (t->voltageMv > 0)
            swprintf(capBuf, 128, L"Voltage: %.2f V", t->voltageMv / 1000.0);
        else
            lstrcpyW(capBuf, L"Capacity: --");
        RECT rC = { c1.left + Px(14), c1.top + Px(97), c1.right - Px(14), c1.top + Px(117) };
        DrawTextCell(hdc, g_fontSub, capBuf, &rC, COL_MUTED2, DT_LEFT | DT_END_ELLIPSIS);
    }
    curY = c1.bottom + Px(10);

    // --- Card 2: ThinkPad T480s Fan / EC (Interactive) ---
    RECT c2 = { padX, curY, padX + cardW, curY + Px(166) };
    FillRoundBox(hdc, &c2, Px(8), COL_CARD, COL_BORDER, Px(1));
    {
        RECT rHdr = { c2.left + Px(14), c2.top + Px(8), c2.right - Px(100), c2.top + Px(26) };
        DrawTextCell(hdc, g_fontSub, L"THINKPAD T480s FAN / EC", &rHdr, COL_ACCENT, DT_LEFT);
        RECT rBdg = { c2.right - Px(100), c2.top + Px(8), c2.right - Px(14), c2.top + Px(26) };
        DrawTextCell(hdc, g_fontSub, t->tpRunning ? L"RUNNING" : L"STOPPED", &rBdg, t->tpRunning ? COL_GREEN : COL_AMBER, DT_RIGHT);

        wchar_t modeBuf[96];
        if (t->tpIniFound) {
            const wchar_t* mn = (t->tpActiveCode == 0) ? L"BIOS/RO" : (t->tpActiveCode == 1) ? L"Active" :
                                (t->tpActiveCode == 2) ? L"Smart" : (t->tpActiveCode == 3) ? L"Manual" : L"Unknown";
            if (t->tpManLevel >= 0 && t->tpManExit >= 0)
                wsprintfW(modeBuf, L"Mode: %s  |  Lv: %d/7  |  TVic: %S", mn, t->tpManLevel, t->tvicState);
            else
                wsprintfW(modeBuf, L"Mode: %s  |  TVic: %S", mn, t->tvicState);
        } else {
            wsprintfW(modeBuf, L"TPFanControl.ini not found  |  TVic: %S", t->tvicState);
        }
        RECT rM = { c2.left + Px(14), c2.top + Px(27), c2.right - Px(14), c2.top + Px(45) };
        DrawTextCell(hdc, g_fontSub, modeBuf, &rM, t->tvicActive ? COL_FG : COL_MUTED2, DT_LEFT | DT_END_ELLIPSIS);

        // Mode pills: BIOS | Smart | Quiet | Cool | Max
        const wchar_t* fmLabels[5] = { L"BIOS", L"Smart", L"Quiet", L"Cool", L"Max" };
        int activeFm = -1;
        if (t->tpActiveCode == 0) activeFm = 0;
        else if (t->tpActiveCode == 2) {
            if (t->tpManLevel == 1) activeFm = 2;
            else if (t->tpManLevel == 4) activeFm = 3;
            else activeFm = 1;
        } else if (t->tpActiveCode == 3 && t->tpManLevel >= 7) activeFm = 4;

        int fmGap = Px(5);
        int fmW = (cardW - Px(28) - fmGap * 4) / 5;
        int fmY = c2.top + Px(50), fmH = Px(24);
        int fx = c2.left + Px(14);
        for (int i = 0; i < 5; i++) {
            int cw = (i == 4) ? (c2.right - Px(14) - fx) : fmW;
            RECT br = { fx, fmY, fx + cw, fmY + fmH };
            g_bRcFanMode[i] = br;
            int act = (activeFm == i);
            int hov = (g_batHover == BHOV_FM0 + i);
            FillRoundBox(hdc, &br, Px(5), hov ? COL_HOVER : (act ? COL_SEL : COL_BG),
                         (act || hov) ? COL_ACCENT : COL_BORDER, Px(1));
            DrawTextCell(hdc, g_fontSub, fmLabels[i], &br, act ? COL_CYAN : COL_FG, DT_CENTER);
            fx += cw + fmGap;
        }

        // Manual level label + 0..7 buttons
        RECT rLvLbl = { c2.left + Px(14), c2.top + Px(82), c2.right - Px(14), c2.top + Px(98) };
        DrawTextCell(hdc, g_fontSub, L"MANUAL LEVEL (0 = off, 7 = max)", &rLvLbl, COL_MUTED2, DT_LEFT);

        int flGap = Px(4);
        int flW = (cardW - Px(28) - flGap * 7) / 8;
        int flY = c2.top + Px(100), flH = Px(24);
        int lx = c2.left + Px(14);
        for (int i = 0; i < 8; i++) {
            int cw = (i == 7) ? (c2.right - Px(14) - lx) : flW;
            RECT br = { lx, flY, lx + cw, flY + flH };
            g_bRcFanLvl[i] = br;
            int act = (t->tpActiveCode == 3 && t->tpManLevel == i);
            int hov = (g_batHover == BHOV_FL0 + i);
            FillRoundBox(hdc, &br, Px(4), hov ? COL_HOVER : (act ? COL_ACCENT : COL_BG),
                         (act || hov) ? COL_ACCENT : COL_BORDER, Px(1));
            wchar_t nb[4]; wsprintfW(nb, L"%d", i);
            DrawTextCell(hdc, act ? g_fontRowBold : g_fontSub, nb, &br, act ? COL_BG : COL_FG, DT_CENTER);
            lx += cw + flGap;
        }

        RECT btn = { c2.left + Px(14), c2.top + Px(132), c2.right - Px(14), c2.top + Px(156) };
        g_bRcOpenTp = btn;
        FillRoundBox(hdc, &btn, Px(5), g_batHover == BHOV_TPFAN ? COL_HOVER : COL_BG,
                     g_batHover == BHOV_TPFAN ? COL_ACCENT : COL_BORDER, Px(1));
        DrawTextCell(hdc, g_fontSub, L"Open TPFanCtrl2 (Admin)", &btn, g_batHover == BHOV_TPFAN ? COL_CYAN : COL_ACCENT, DT_CENTER);
    }
    curY = c2.bottom + Px(10);

    // --- Card 3: Power Plan ---
    RECT c3 = { padX, curY, padX + cardW, curY + Px(62) };
    FillRoundBox(hdc, &c3, Px(8), COL_CARD, COL_BORDER, Px(1));
    {
        RECT rHdr = { c3.left + Px(14), c3.top + Px(6), c3.left + Px(120), c3.top + Px(24) };
        DrawTextCell(hdc, g_fontSub, L"POWER PLAN", &rHdr, COL_ACCENT, DT_LEFT);
        wchar_t actBuf[64];
        wsprintfW(actBuf, L"Active: %s", t->powerName);
        RECT rAct = { c3.left + Px(120), c3.top + Px(6), c3.right - Px(14), c3.top + Px(24) };
        DrawTextCell(hdc, g_fontSub, actBuf, &rAct, COL_MUTED2, DT_RIGHT | DT_END_ELLIPSIS);

        int gap = Px(8);
        int bw = (cardW - Px(28) - gap * 2) / 3;
        RECT b0 = { c3.left + Px(14), c3.top + Px(28), c3.left + Px(14) + bw, c3.top + Px(54) };
        RECT b1 = { b0.right + gap, c3.top + Px(28), b0.right + gap + bw, c3.top + Px(54) };
        RECT b2 = { b1.right + gap, c3.top + Px(28), c3.right - Px(14), c3.top + Px(54) };
        g_bRcSaver = b0; g_bRcBal = b1; g_bRcPerf = b2;
        RECT* btns[3] = { &b0, &b1, &b2 };
        int hids[3] = { BHOV_SAVER, BHOV_BAL, BHOV_PERF };
        const wchar_t* lbls[3] = { L"Saver", L"Balanced", L"High Perf" };
        for (int i = 0; i < 3; i++) {
            int act = (t->powerScheme == i);
            int hov = (g_batHover == hids[i]);
            FillRoundBox(hdc, btns[i], Px(5), hov ? COL_HOVER : (act ? COL_SEL : COL_BG),
                         (act || hov) ? COL_ACCENT : COL_BORDER, Px(1));
            DrawTextCell(hdc, g_fontSub, lbls[i], btns[i], act ? COL_CYAN : COL_FG, DT_CENTER);
        }
    }
    curY = c3.bottom + Px(10);

    // --- Card 4: Do Not Disturb Toggle ---
    RECT c4 = { padX, curY, padX + cardW, curY + Px(40) };
    FillRoundBox(hdc, &c4, Px(8), COL_CARD, COL_BORDER, Px(1));
    {
        RECT rLbl = { c4.left + Px(14), c4.top, c4.right - Px(104), c4.bottom };
        DrawTextCell(hdc, g_fontRowBold, L"Do Not Disturb (Toasts)", &rLbl, COL_FG, DT_LEFT);
        RECT btn = { c4.right - Px(94), c4.top + Px(8), c4.right - Px(14), c4.bottom - Px(8) };
        g_bRcDnd = btn;
        int hov = (g_batHover == BHOV_DND);
        FillRoundBox(hdc, &btn, Px(5), t->dnd ? COL_ACCENT : (hov ? COL_HOVER : COL_BG),
                     (t->dnd || hov) ? COL_ACCENT : COL_BORDER, Px(1));
        DrawTextCell(hdc, g_fontRowBold, t->dnd ? L"ON" : L"OFF", &btn, t->dnd ? COL_BG : COL_FG, DT_CENTER);
    }
    curY = c4.bottom + Px(10);

    // --- Card 5: Disable Intel Turbo Boost (AC 99%) ---
    RECT c5 = { padX, curY, padX + cardW, curY + Px(40) };
    FillRoundBox(hdc, &c5, Px(8), COL_CARD, COL_BORDER, Px(1));
    {
        RECT rLbl = { c5.left + Px(14), c5.top, c5.right - Px(104), c5.bottom };
        DrawTextCell(hdc, g_fontRowBold, L"Disable Turbo (AC 99%)", &rLbl, COL_FG, DT_LEFT);
        RECT btn = { c5.right - Px(94), c5.top + Px(8), c5.right - Px(14), c5.bottom - Px(8) };
        g_bRcNoTurbo = btn;
        SetRectEmpty(&g_bRcBright);
        int hovT = (g_batHover == BHOV_NOTURBO);
        FillRoundBox(hdc, &btn, Px(5),
                     g_toolNoTurboAc ? COL_CYAN : (hovT ? COL_HOVER : COL_BG),
                     (g_toolNoTurboAc || hovT) ? COL_CYAN : COL_BORDER, Px(1));
        DrawTextCell(hdc, g_fontRowBold, g_toolNoTurboAc ? L"ON" : L"OFF",
                     &btn, g_toolNoTurboAc ? COL_BG : COL_FG, DT_CENTER);
    }

    BitBlt(hdcOut, 0, 0, w, h, hdc, 0, 0, SRCCOPY);
}

static LRESULT CALLBACK BatteryProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_ACTIVATE:
            if (LOWORD(wp) == WA_INACTIVE && g_batVisible) HideBatteryFlyout();
            return 0;
        case WM_TIMER:
            if (wp == TIMER_BAT_FLYOUT && g_batVisible) {
                CollectBatteryTelemetry(&g_batData);
                g_toolNoTurboAc = ReadNoTurboAcState();
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        case WM_KEYDOWN:
            if (wp == VK_ESCAPE) HideBatteryFlyout();
            return 0;
        case WM_MOUSEMOVE: {
            int hov = BatHitTest((short)LOWORD(lp), (short)HIWORD(lp));
            if (hov != g_batHover) {
                g_batHover = hov;
                InvalidateRect(hwnd, NULL, FALSE);
                TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
                TrackMouseEvent(&tme);
            }
            SetCursor(LoadCursorW(NULL, hov ? IDC_HAND : IDC_ARROW));
            return 0;
        }
        case WM_MOUSELEAVE:
            if (g_batHover != BHOV_NONE) { g_batHover = BHOV_NONE; InvalidateRect(hwnd, NULL, FALSE); }
            return 0;
        case WM_LBUTTONDOWN: {
            int hov = BatHitTest((short)LOWORD(lp), (short)HIWORD(lp));
            if (hov == BHOV_CLOSE) HideBatteryFlyout();
            else if (hov == BHOV_TPFAN) {
                wchar_t exe[MAX_PATH];
                HideBatteryFlyout();
                if (FindTPFanControl(exe, MAX_PATH)) ShellOpen(exe, L"runas", NULL);
                else ShowNativeToast(L"TPFanCtrl2", L"TPFanControl.exe not found.", COL_AMBER, 2200);
            } else if (hov == BHOV_SAVER) { SetPowerScheme(&GUID_SAVER); CollectBatteryTelemetry(&g_batData); InvalidateRect(hwnd, NULL, FALSE); }
            else if (hov == BHOV_BAL) { SetPowerScheme(&GUID_BALANCED); CollectBatteryTelemetry(&g_batData); InvalidateRect(hwnd, NULL, FALSE); }
            else if (hov == BHOV_PERF) { SetPowerScheme(&GUID_HIGH_PERF); CollectBatteryTelemetry(&g_batData); InvalidateRect(hwnd, NULL, FALSE); }
            else if (hov == BHOV_DND) {
                SetDndStateNative(!GetDndStateNative());
                CollectBatteryTelemetry(&g_batData);
                InvalidateRect(hwnd, NULL, FALSE);
            } else if (hov == BHOV_NOTURBO) {
                ApplyNoTurboAcState(!g_toolNoTurboAc);
                CollectBatteryTelemetry(&g_batData);
                InvalidateRect(hwnd, NULL, FALSE);
            } else if (hov == BHOV_BRIGHT) {
                ApplyGammaBrightBoost(!g_brightBoost);
                InvalidateRect(hwnd, NULL, FALSE);
            } else if (hov >= BHOV_FM0 && hov <= BHOV_FM4) {
                if (hov == BHOV_FM0) SetFanMode("bios");
                else if (hov == BHOV_FM1) SetFanMode("auto");
                else if (hov == BHOV_FM2) SetFanMode("quiet");
                else if (hov == BHOV_FM3) SetFanMode("cool");
                else if (hov == BHOV_FM4) SetFanLevel(7);
                CollectBatteryTelemetry(&g_batData);
                InvalidateRect(hwnd, NULL, FALSE);
            } else if (hov >= BHOV_FL0 && hov <= BHOV_FL7) {
                SetFanLevel(hov - BHOV_FL0);
                CollectBatteryTelemetry(&g_batData);
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            PaintBatteryFlyout(hwnd, hdc);
            EndPaint(hwnd, &ps);
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// ---------------- Native Clipboard History Picker ----------------
#define CLIP_MAX_ITEMS 50
typedef struct {
    wchar_t* text;
    wchar_t preview[160];
    wchar_t* lower;
    wchar_t meta[24];
} ClipEntry;

static ClipEntry g_clipHist[CLIP_MAX_ITEMS];
static int g_clipHistCount = 0;
static int g_clipFiltIdx[CLIP_MAX_ITEMS];
static int g_clipFiltCount = 0;
static int g_clipVisible = 0;
static HWND g_clipPrevHwnd = NULL;
static int g_clipInternalCopy = 0;

static void FreeClipEntry(ClipEntry* e) {
    if (e->text) { free(e->text); e->text = NULL; }
    if (e->lower) { free(e->lower); e->lower = NULL; }
}

static void ClipHistPush(const wchar_t* text) {
    if (!text || !text[0]) return;
    // Skip whitespace-only
    int nonWs = 0;
    for (const wchar_t* p = text; *p; p++) { if (*p != L' ' && *p != L'\t' && *p != L'\r' && *p != L'\n') { nonWs = 1; break; } }
    if (!nonWs) return;
    // Dedup: move existing match to front
    for (int i = 0; i < g_clipHistCount; i++) {
        if (g_clipHist[i].text && wcscmp(g_clipHist[i].text, text) == 0) {
            if (i == 0) return;
            ClipEntry tmp = g_clipHist[i];
            memmove(&g_clipHist[1], &g_clipHist[0], i * sizeof(ClipEntry));
            g_clipHist[0] = tmp;
            return;
        }
    }
    if (g_clipHistCount >= CLIP_MAX_ITEMS) {
        FreeClipEntry(&g_clipHist[CLIP_MAX_ITEMS - 1]);
        g_clipHistCount = CLIP_MAX_ITEMS - 1;
    }
    if (g_clipHistCount > 0) memmove(&g_clipHist[1], &g_clipHist[0], g_clipHistCount * sizeof(ClipEntry));
    ClipEntry* e = &g_clipHist[0];
    ZeroMemory(e, sizeof(*e));
    size_t len = wcslen(text);
    size_t capLen = len > 8192 ? 8192 : len;
    e->text = (wchar_t*)malloc((capLen + 1) * sizeof(wchar_t));
    if (!e->text) return;
    memcpy(e->text, text, capLen * sizeof(wchar_t));
    e->text[capLen] = L'\0';
    e->lower = (wchar_t*)malloc((capLen + 1) * sizeof(wchar_t));
    if (e->lower) ToLowerCopyW(e->text, e->lower, (int)capLen + 1);
    int lines = 1, pi = 0, lastSp = 0;
    for (size_t i = 0; i < capLen; i++) {
        wchar_t ch = e->text[i];
        if (ch == L'\n') { lines++; ch = L' '; if (pi < 156 && !lastSp) { e->preview[pi++] = L' '; e->preview[pi++] = 0x21B5; e->preview[pi++] = L' '; lastSp = 1; } continue; }
        if (ch == L'\r') continue;
        if (ch == L'\t' || ch == L' ') { if (!lastSp && pi > 0 && pi < 158) { e->preview[pi++] = L' '; lastSp = 1; } continue; }
        lastSp = 0;
        if (pi < 158) e->preview[pi++] = ch;
    }
    e->preview[pi] = L'\0';
    if (lines > 1) wsprintfW(e->meta, L"%d ln", lines);
    else wsprintfW(e->meta, L"%u ch", (unsigned)len);
    g_clipHistCount++;
}

static void ClipboardCaptureCurrent(void) {
    if (g_clipInternalCopy) return;
    if (!IsClipboardFormatAvailable(CF_UNICODETEXT)) return;
    if (!OpenClipboard(g_hwndBar)) return;
    HANDLE h = GetClipboardData(CF_UNICODETEXT);
    if (h) {
        const wchar_t* s = (const wchar_t*)GlobalLock(h);
        if (s) {
            ClipHistPush(s);
            GlobalUnlock(h);
        }
    }
    CloseClipboard();
}

static void ClipApplyFilter(void) {
    wchar_t qRaw[128] = L"", qLow[128] = L"";
    if (g_hwndClipSearch) GetWindowTextW(g_hwndClipSearch, qRaw, 128);
    ToLowerCopyW(qRaw, qLow, 128);
    int scores[CLIP_MAX_ITEMS];
    g_clipFiltCount = 0;
    for (int i = 0; i < g_clipHistCount; i++) {
        int sc = FuzzyScoreW(g_clipHist[i].lower, qLow);
        if (sc >= 0) {
            g_clipFiltIdx[g_clipFiltCount] = i;
            scores[g_clipFiltCount] = sc;
            g_clipFiltCount++;
        }
    }
    if (qLow[0]) {
        for (int i = 0; i < g_clipFiltCount - 1; i++) {
            for (int j = i + 1; j < g_clipFiltCount; j++) {
                if (scores[j] > scores[i]) {
                    int ts = scores[i]; scores[i] = scores[j]; scores[j] = ts;
                    int ti = g_clipFiltIdx[i]; g_clipFiltIdx[i] = g_clipFiltIdx[j]; g_clipFiltIdx[j] = ti;
                }
            }
        }
    }
    if (g_hwndClipList) {
        SendMessageW(g_hwndClipList, WM_SETREDRAW, FALSE, 0);
        SendMessageW(g_hwndClipList, LB_SETCOUNT, (WPARAM)g_clipFiltCount, 0);
        if (g_clipFiltCount > 0) SendMessageW(g_hwndClipList, LB_SETCURSEL, 0, 0);
        SendMessageW(g_hwndClipList, WM_SETREDRAW, TRUE, 0);
        InvalidateRect(g_hwndClipList, NULL, TRUE);
    }
    if (g_hwndClip) InvalidateRect(g_hwndClip, NULL, FALSE);
}

static void HideClipboardPicker(void) {
    if (!g_clipVisible) return;
    g_clipVisible = 0;
    ShowWindow(g_hwndClip, SW_HIDE);
    BackBufFree(&g_bbClip);
    TrimWorkingSet();
}

static void ClipCommitIndex(int filtPos) {
    if (filtPos < 0 || filtPos >= g_clipFiltCount) return;
    ClipEntry* e = &g_clipHist[g_clipFiltIdx[filtPos]];
    if (!e->text) return;
    g_clipInternalCopy = 1;
    CopyTextToClipboard(e->text);
    g_clipInternalCopy = 0;
    HWND prev = g_clipPrevHwnd;
    HideClipboardPicker();
    if (prev && IsWindow(prev)) {
        ForceForegroundWindow(prev);
        Sleep(40);
        SendCtrlV();
    }
}

static HWND EnsureClipWindow(void) {
    if (!g_hwndClip) {
        g_hwndClip = CreateWindowExW(
            WS_EX_TOOLWINDOW | WS_EX_TOPMOST,
            L"OmarchyClipWnd", L"Clipboard History",
            WS_POPUP | WS_CLIPCHILDREN,
            0, 0, Px(620), Px(430),
            NULL, NULL, g_hInst, NULL);
    }
    return g_hwndClip;
}

static void ShowClipboardPicker(void) {
    if (g_clipVisible) { HideClipboardPicker(); return; }
    if (!EnsureClipWindow()) return;
    ClipboardCaptureCurrent();
    g_clipPrevHwnd = GetForegroundWindow();
    int w = Px(620), h = Px(430);
    RECT wa; SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    int x = wa.left + ((wa.right - wa.left) - w) / 2;
    int y = wa.top + ((wa.bottom - wa.top) - h) / 2;
    SetWindowPos(g_hwndClip, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE);
    SetWindowTextW(g_hwndClipSearch, L"");
    ClipApplyFilter();
    g_clipVisible = 1;
    ShowWindow(g_hwndClip, SW_SHOW);
    ForceForegroundWindow(g_hwndClip);
    SetFocus(g_hwndClipSearch);
}

static void ToggleClipboardPicker(void) {
    if (g_clipVisible) HideClipboardPicker();
    else ShowClipboardPicker();
}

static LRESULT CALLBACK ClipSearchProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_KEYDOWN) {
        if (wp == VK_ESCAPE) { HideClipboardPicker(); return 0; }
        if (wp == VK_RETURN) {
            int sel = (int)SendMessageW(g_hwndClipList, LB_GETCURSEL, 0, 0);
            ClipCommitIndex(sel >= 0 ? sel : 0);
            return 0;
        }
        if (wp == VK_DOWN || (wp == 'N' && (GetKeyState(VK_CONTROL) & 0x8000))) {
            int cur = (int)SendMessageW(g_hwndClipList, LB_GETCURSEL, 0, 0);
            if (cur + 1 < g_clipFiltCount) SendMessageW(g_hwndClipList, LB_SETCURSEL, cur + 1, 0);
            return 0;
        }
        if (wp == VK_UP || (wp == 'P' && (GetKeyState(VK_CONTROL) & 0x8000))) {
            int cur = (int)SendMessageW(g_hwndClipList, LB_GETCURSEL, 0, 0);
            if (cur > 0) SendMessageW(g_hwndClipList, LB_SETCURSEL, cur - 1, 0);
            return 0;
        }
        if (wp >= '1' && wp <= '9' && GetWindowTextLengthW(hwnd) == 0) {
            int idx = (int)(wp - '1');
            if (idx < g_clipFiltCount) { ClipCommitIndex(idx); return 0; }
        }
    }
    return CallWindowProcW(g_origClipSearchProc, hwnd, msg, wp, lp);
}

static LRESULT CALLBACK ClipListProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_LBUTTONDBLCLK) {
        int sel = (int)SendMessageW(hwnd, LB_GETCURSEL, 0, 0);
        ClipCommitIndex(sel);
        return 0;
    } else if (msg == WM_KEYDOWN) {
        if (wp == VK_ESCAPE) { HideClipboardPicker(); return 0; }
        if (wp == VK_RETURN) { ClipCommitIndex((int)SendMessageW(hwnd, LB_GETCURSEL, 0, 0)); return 0; }
    } else if (msg == WM_CHAR && wp >= 32 && wp != 127) {
        SetFocus(g_hwndClipSearch);
        SendMessageW(g_hwndClipSearch, WM_CHAR, wp, lp);
        return 0;
    }
    return CallWindowProcW(g_origClipListProc, hwnd, msg, wp, lp);
}

static LRESULT CALLBACK ClipProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CREATE:
            g_hwndClipSearch = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                Px(34), Px(44), Px(562), Px(22), hwnd, (HMENU)(INT_PTR)ID_CLIP_SEARCH, g_hInst, NULL);
            SendMessageW(g_hwndClipSearch, WM_SETFONT, (WPARAM)g_fontFilter, TRUE);
            g_origClipSearchProc = (WNDPROC)SetWindowLongPtrW(g_hwndClipSearch, GWLP_WNDPROC, (LONG_PTR)ClipSearchProc);
            g_hwndClipList = CreateWindowExW(0, L"LISTBOX", L"",
                WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_OWNERDRAWFIXED | LBS_NODATA | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT,
                Px(12), Px(82), Px(596), Px(312), hwnd, (HMENU)(INT_PTR)ID_CLIP_LIST, g_hInst, NULL);
            SendMessageW(g_hwndClipList, LB_SETITEMHEIGHT, 0, Px(34));
            g_origClipListProc = (WNDPROC)SetWindowLongPtrW(g_hwndClipList, GWLP_WNDPROC, (LONG_PTR)ClipListProc);
            return 0;
        case WM_COMMAND:
            if (LOWORD(wp) == ID_CLIP_SEARCH && HIWORD(wp) == EN_CHANGE) ClipApplyFilter();
            else if (LOWORD(wp) == ID_CLIP_LIST && HIWORD(wp) == LBN_DBLCLK) ClipCommitIndex((int)SendMessageW(g_hwndClipList, LB_GETCURSEL, 0, 0));
            return 0;
        case WM_CTLCOLOREDIT:
            SetTextColor((HDC)wp, COL_FG); SetBkColor((HDC)wp, COL_CARD); return (LRESULT)g_brCard;
        case WM_CTLCOLORLISTBOX:
            return (LRESULT)g_brBg;
        case WM_DRAWITEM: {
            LPDRAWITEMSTRUCT dis = (LPDRAWITEMSTRUCT)lp;
            if (dis->CtlID != ID_CLIP_LIST) break;
            int idx = (int)dis->itemID;
            if (idx < 0 || idx >= g_clipFiltCount) return TRUE;
            ClipEntry* e = &g_clipHist[g_clipFiltIdx[idx]];
            int sel = (dis->itemState & ODS_SELECTED) != 0;
            HDC hdc = dis->hDC;
            RECT r = dis->rcItem;
            FillRect(hdc, &r, sel ? g_brSel : g_brBg);
            SetBkMode(hdc, TRANSPARENT);
            if (sel) {
                RECT bar = { r.left, r.top + Px(3), r.left + Px(3), r.bottom - Px(3) };
                SetDCBrushColor(hdc, COL_ACCENT);
                FillRect(hdc, &bar, (HBRUSH)GetStockObject(DC_BRUSH));
            }
            if (idx < 9) {
                RECT br = { r.left + Px(10), r.top + Px(7), r.left + Px(30), r.bottom - Px(7) };
                FillRect(hdc, &br, g_brCard);
                wchar_t num[4]; wsprintfW(num, L"%d", idx + 1);
                DrawTextCell(hdc, g_fontSub, num, &br, sel ? COL_ACCENT : COL_MUTED2, DT_CENTER);
            }
            RECT tr = { r.left + Px(38), r.top, r.right - Px(68), r.bottom };
            DrawTextCell(hdc, g_fontRow, e->preview, &tr, COL_FG, DT_LEFT | DT_END_ELLIPSIS);
            RECT mr = { r.right - Px(62), r.top, r.right - Px(8), r.bottom };
            DrawTextCell(hdc, g_fontSub, e->meta, &mr, sel ? COL_GREEN : COL_MUTED2, DT_RIGHT);
            return TRUE;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdcOut = BeginPaint(hwnd, &ps);
            RECT rc; GetClientRect(hwnd, &rc);
            int w = rc.right - rc.left, h = rc.bottom - rc.top;
            HDC hdc = BackBufEnsure(&g_bbClip, hdcOut, w, h);
            if (hdc) {
                FillRect(hdc, &rc, g_brBg);
                SetBkMode(hdc, TRANSPARENT);
                HPEN oldP = (HPEN)SelectObject(hdc, g_penAccent);
                HBRUSH oldBr = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
                Rectangle(hdc, 0, 0, w, h);
                SelectObject(hdc, oldBr); SelectObject(hdc, oldP);
                RECT tr = { Px(14), Px(9), Px(110), Px(30) };
                DrawTextCell(hdc, g_fontRowBold, L"CLIPBOARD", &tr, COL_ACCENT, DT_LEFT);
                wchar_t cntBuf[64];
                wsprintfW(cntBuf, L"%d / %d items", g_clipFiltCount, g_clipHistCount);
                RECT cr = { Px(112), Px(10), w - Px(60), Px(30) };
                DrawTextCell(hdc, g_fontSub, cntBuf, &cr, COL_MUTED2, DT_LEFT);
                RECT escR = { w - Px(54), Px(10), w - Px(12), Px(30) };
                DrawTextCell(hdc, g_fontSub, L"Esc", &escR, COL_MUTED2, DT_RIGHT);
                RECT sw = { Px(12), Px(36), w - Px(12), Px(72) };
                FillRoundBox(hdc, &sw, Px(4), COL_CARD, COL_BORDER, Px(1));
                RECT pr = { Px(18), Px(36), Px(34), Px(72) };
                DrawTextCell(hdc, g_fontRowBold, L">", &pr, COL_ACCENT, DT_CENTER);
                RECT fr = { Px(14), h - Px(26), w - Px(14), h - Px(6) };
                DrawTextCell(hdc, g_fontSub, L"Enter: Copy & Paste  |  1-9: Quick-pick  |  Up/Down: Navigate  |  Esc: Close", &fr, COL_MUTED2, DT_LEFT);
                BitBlt(hdcOut, 0, 0, w, h, hdc, 0, 0, SRCCOPY);
            }
            EndPaint(hwnd, &ps);
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// ---------------- Native Emoji / Nerd-Font / Kaomoji Picker ----------------
typedef struct {
    const wchar_t* glyph;
    const wchar_t* name;
    const wchar_t* cat;
    const wchar_t* kw;
} GlyphItem;

static const GlyphItem g_glyphs[] = {
    // Emoji
    { L"\U0001F600", L"grinning face",      L"emoji", L"smile happy grin" },
    { L"\U0001F602", L"joy tears",          L"emoji", L"laugh lol cry funny" },
    { L"\U0001F604", L"smile eyes",         L"emoji", L"happy grin" },
    { L"\U0001F609", L"wink",               L"emoji", L"flirt blink" },
    { L"\U0001F60E", L"sunglasses",         L"emoji", L"cool shades" },
    { L"\U0001F60D", L"heart eyes",         L"emoji", L"love adore" },
    { L"\U0001F914", L"thinking",           L"emoji", L"hmm wonder think" },
    { L"\U0001F92F", L"mind blown",         L"emoji", L"explode shock wow" },
    { L"\U0001F605", L"sweat smile",        L"emoji", L"nervous relief phew" },
    { L"\U0001F62D", L"loudly crying",      L"emoji", L"sad sob tears" },
    { L"\U0001F923", L"rofl",               L"emoji", L"laugh floor lol" },
    { L"\U0001F973", L"partying face",      L"emoji", L"party celebrate" },
    { L"\U0001F44D", L"thumbs up",          L"emoji", L"ok yes like good approve" },
    { L"\U0001F44E", L"thumbs down",        L"emoji", L"no bad dislike" },
    { L"\U0001F44F", L"clap",               L"emoji", L"applause bravo" },
    { L"\U0001F64F", L"pray folded hands",  L"emoji", L"thanks please" },
    { L"\U0001F44B", L"wave",               L"emoji", L"hi hello bye" },
    { L"\U0001F44C", L"ok hand",            L"emoji", L"perfect nice" },
    { L"\U0001F91D", L"handshake",          L"emoji", L"deal agree partner" },
    { L"\U0001F4AA", L"muscle flex",        L"emoji", L"strong power" },
    { L"\u2764\uFE0F", L"red heart",        L"emoji", L"love" },
    { L"\U0001F499", L"blue heart",         L"emoji", L"love tokyo" },
    { L"\U0001F49C", L"purple heart",       L"emoji", L"love" },
    { L"\U0001F525", L"fire",               L"emoji", L"lit hot flame" },
    { L"\u2728",     L"sparkles",           L"emoji", L"magic shine star clean" },
    { L"\U0001F389", L"tada party popper",  L"emoji", L"congrats celebrate ship" },
    { L"\U0001F4AF", L"hundred 100",        L"emoji", L"perfect score" },
    { L"\u2B50",     L"star",               L"emoji", L"fav favorite rate" },
    { L"\u2705",     L"check mark button",  L"emoji", L"done pass yes ok" },
    { L"\u274C",     L"cross mark",         L"emoji", L"fail no error wrong" },
    { L"\u26A0\uFE0F", L"warning",          L"emoji", L"caution alert" },
    { L"\U0001F680", L"rocket",             L"emoji", L"launch ship fast deploy" },
    { L"\U0001F41B", L"bug",                L"emoji", L"issue error debug" },
    { L"\U0001F527", L"wrench",             L"emoji", L"fix tool config" },
    { L"\U0001F528", L"hammer",             L"emoji", L"build make" },
    { L"\U0001F4DD", L"memo",               L"emoji", L"note docs write" },
    { L"\U0001F4CC", L"pushpin",            L"emoji", L"pin save" },
    { L"\U0001F517", L"link",               L"emoji", L"url chain" },
    { L"\U0001F512", L"lock",               L"emoji", L"secure private auth" },
    { L"\U0001F511", L"key",                L"emoji", L"password secret token" },
    { L"\u26A1",     L"zap lightning",      L"emoji", L"fast bolt power electric" },
    { L"\U0001F4A1", L"light bulb",         L"emoji", L"idea tip hint" },
    { L"\U0001F4E6", L"package",            L"emoji", L"box release dep" },
    { L"\U0001F50D", L"magnifying glass",   L"emoji", L"search find zoom" },
    { L"\U0001F4BB", L"laptop",             L"emoji", L"code computer dev" },
    { L"\u2615",     L"coffee",             L"emoji", L"break drink java" },
    { L"\U0001F3AF", L"target bullseye",    L"emoji", L"goal focus hit" },
    { L"\u2192",     L"right arrow",        L"emoji", L"arrow next to" },
    { L"\u2190",     L"left arrow",         L"emoji", L"arrow back prev" },
    { L"\u2191",     L"up arrow",           L"emoji", L"arrow" },
    { L"\u2193",     L"down arrow",         L"emoji", L"arrow" },
    { L"\u2022",     L"bullet dot",         L"emoji", L"list point" },
    { L"\u2014",     L"em dash",            L"emoji", L"dash punctuation" },
    { L"\u2026",     L"ellipsis",           L"emoji", L"dots" },
    // Nerd Font
    { L"\xF120", L"nf terminal",          L"nerd", L"shell cli console" },
    { L"\xF489", L"nf oct terminal",      L"nerd", L"shell prompt" },
    { L"\xE725", L"nf git branch",        L"nerd", L"dev git branch" },
    { L"\xE729", L"nf git commit",        L"nerd", L"dev git commit" },
    { L"\xE727", L"nf git merge",         L"nerd", L"dev git merge" },
    { L"\xF126", L"nf code fork",         L"nerd", L"git fork branch" },
    { L"\xF09B", L"nf github",            L"nerd", L"git repo" },
    { L"\xF07B", L"nf folder",            L"nerd", L"dir directory" },
    { L"\xF07C", L"nf folder open",       L"nerd", L"dir directory" },
    { L"\xF15B", L"nf file",              L"nerd", L"doc document" },
    { L"\xF121", L"nf code",              L"nerd", L"dev brackets" },
    { L"\xF013", L"nf cog gear",          L"nerd", L"settings config" },
    { L"\xF002", L"nf search",            L"nerd", L"find lens" },
    { L"\xF00C", L"nf check",             L"nerd", L"ok done pass" },
    { L"\xF00D", L"nf close times",       L"nerd", L"x cancel remove" },
    { L"\xF071", L"nf warning",           L"nerd", L"alert triangle" },
    { L"\xF023", L"nf lock",              L"nerd", L"security private" },
    { L"\xF084", L"nf key",               L"nerd", L"token auth" },
    { L"\xF0EA", L"nf clipboard",         L"nerd", L"paste copy" },
    { L"\xF017", L"nf clock",             L"nerd", L"time" },
    { L"\xF17A", L"nf windows",           L"nerd", L"os win" },
    { L"\xF17C", L"nf linux",             L"nerd", L"os tux" },
    { L"\xF179", L"nf apple",             L"nerd", L"os mac" },
    { L"\xF028", L"nf volume high",       L"nerd", L"audio sound" },
    { L"\xF1EB", L"nf wifi",              L"nerd", L"network wireless" },
    { L"\xF240", L"nf battery full",      L"nerd", L"power charge" },
    { L"\xF0E7", L"nf bolt lightning",    L"nerd", L"power fast" },
    { L"\xE718", L"nf nodejs",            L"nerd", L"js javascript" },
    { L"\xE73C", L"nf python",            L"nerd", L"py dev" },
    { L"\xE7A8", L"nf rust",              L"nerd", L"rs dev" },
    { L"\xE627", L"nf go",                L"nerd", L"golang dev" },
    { L"\xE62B", L"nf neovim",            L"nerd", L"nvim vim editor" },
    { L"\xF308", L"nf docker",            L"nerd", L"container devops" },
    // Kaomoji
    { L"\u00AF\\_(\u30C4)_/\u00AF",                    L"shrug",               L"kaomoji", L"idk whatever" },
    { L"(\u256F\u00B0\u25A1\u00B0)\u256F\uFE35 \u253B\u2501\u253B", L"table flip", L"kaomoji", L"rage angry flip" },
    { L"\u252C\u2500\u252C\u30CE( \u00BA _ \u00BA\u30CE)", L"unflip table",   L"kaomoji", L"calm fix" },
    { L"(\u0361\u00B0 \u035C\u0296 \u0361\u00B0)",     L"lenny face",          L"kaomoji", L"smirk funny" },
    { L"\u0CA0_\u0CA0",                                L"look of disapproval", L"kaomoji", L"stare serious" },
    { L"(^\u03C9^)",                                   L"happy cat",           L"kaomoji", L"smile cute" },
    { L"\u30FD(^\u25BD^)\u30CE",                       L"wave happy",          L"kaomoji", L"hi hello" },
    { L"(T_T)",                                        L"crying",              L"kaomoji", L"sad tears" },
    { L"(^_^)",                                        L"smile",               L"kaomoji", L"happy" },
    { L"(o_O)",                                        L"confused",            L"kaomoji", L"what huh" },
    { L"(*_*)",                                        L"amazed",              L"kaomoji", L"star eyes" },
    { L"(>\u03C9<)",                                   L"shy excited",         L"kaomoji", L"cute" },
    { L"o7",                                           L"salute",              L"kaomoji", L"respect aye" },
    { L"(\u00AC_\u00AC)",                              L"side eye",            L"kaomoji", L"sus doubt" }
};
static const int g_glyphCount = (int)(sizeof(g_glyphs) / sizeof(g_glyphs[0]));
static int g_emojiFiltIdx[160];
static int g_emojiFiltCount = 0;
static int g_emojiCat = 0; // 0=all, 1=emoji, 2=nerd, 3=kaomoji
static int g_emojiVisible = 0;
static HWND g_emojiPrevHwnd = NULL;
static RECT g_eRcTab[4], g_eRcWinEmoji;

static wchar_t g_glyphHay[160][128];
static int g_glyphHayReady = 0;

static void EnsureGlyphHaystacks(void) {
    if (g_glyphHayReady) return;
    g_glyphHayReady = 1;
    for (int i = 0; i < g_glyphCount && i < 160; i++) {
        wchar_t tmp[128];
        swprintf(tmp, 128, L"%s %s %s", g_glyphs[i].name, g_glyphs[i].cat, g_glyphs[i].kw);
        ToLowerCopyW(tmp, g_glyphHay[i], 128);
    }
}

static void EmojiApplyFilter(void) {
    EnsureGlyphHaystacks();
    wchar_t qRaw[128] = L"", qLow[128] = L"";
    if (g_hwndEmojiSearch) GetWindowTextW(g_hwndEmojiSearch, qRaw, 128);
    ToLowerCopyW(qRaw, qLow, 128);
    const wchar_t* catFilter = (g_emojiCat == 1) ? L"emoji" : (g_emojiCat == 2) ? L"nerd" : (g_emojiCat == 3) ? L"kaomoji" : NULL;
    int scores[160];
    g_emojiFiltCount = 0;
    for (int i = 0; i < g_glyphCount && g_emojiFiltCount < 160; i++) {
        if (catFilter && wcscmp(g_glyphs[i].cat, catFilter) != 0) continue;
        int sc = FuzzyScoreW(g_glyphHay[i], qLow);
        if (sc >= 0) {
            g_emojiFiltIdx[g_emojiFiltCount] = i;
            scores[g_emojiFiltCount] = sc;
            g_emojiFiltCount++;
        }
    }
    if (qLow[0]) {
        for (int i = 0; i < g_emojiFiltCount - 1; i++) {
            for (int j = i + 1; j < g_emojiFiltCount; j++) {
                if (scores[j] > scores[i]) {
                    int ts = scores[i]; scores[i] = scores[j]; scores[j] = ts;
                    int ti = g_emojiFiltIdx[i]; g_emojiFiltIdx[i] = g_emojiFiltIdx[j]; g_emojiFiltIdx[j] = ti;
                }
            }
        }
    }
    if (g_hwndEmojiList) {
        SendMessageW(g_hwndEmojiList, WM_SETREDRAW, FALSE, 0);
        SendMessageW(g_hwndEmojiList, LB_SETCOUNT, (WPARAM)g_emojiFiltCount, 0);
        if (g_emojiFiltCount > 0) SendMessageW(g_hwndEmojiList, LB_SETCURSEL, 0, 0);
        SendMessageW(g_hwndEmojiList, WM_SETREDRAW, TRUE, 0);
        InvalidateRect(g_hwndEmojiList, NULL, TRUE);
    }
    if (g_hwndEmoji) InvalidateRect(g_hwndEmoji, NULL, FALSE);
}

static void HideEmojiPicker(void) {
    if (!g_emojiVisible) return;
    g_emojiVisible = 0;
    ShowWindow(g_hwndEmoji, SW_HIDE);
    BackBufFree(&g_bbEmoji);
    TrimWorkingSet();
}

static void EmojiCommitIndex(int filtPos) {
    if (filtPos < 0 || filtPos >= g_emojiFiltCount) return;
    const GlyphItem* it = &g_glyphs[g_emojiFiltIdx[filtPos]];
    g_clipInternalCopy = 1;
    CopyTextToClipboard(it->glyph);
    g_clipInternalCopy = 0;
    HWND prev = g_emojiPrevHwnd;
    HideEmojiPicker();
    if (prev && IsWindow(prev)) {
        ForceForegroundWindow(prev);
        Sleep(40);
        SendCtrlV();
    }
}

static void OpenNativeWinEmojiPicker(void) {
    HWND prev = g_emojiPrevHwnd;
    HideEmojiPicker();
    if (prev && IsWindow(prev)) ForceForegroundWindow(prev);
    Sleep(35);
    SendWinPeriod();
}

static HWND EnsureEmojiWindow(void) {
    if (!g_hwndEmoji) {
        g_hwndEmoji = CreateWindowExW(
            WS_EX_TOOLWINDOW | WS_EX_TOPMOST,
            L"OmarchyEmojiWnd", L"Emoji & Glyphs",
            WS_POPUP | WS_CLIPCHILDREN,
            0, 0, Px(580), Px(440),
            NULL, NULL, g_hInst, NULL);
    }
    return g_hwndEmoji;
}

static void ShowEmojiPicker(void) {
    if (g_emojiVisible) { HideEmojiPicker(); return; }
    if (!EnsureEmojiWindow()) return;
    g_emojiPrevHwnd = GetForegroundWindow();
    int w = Px(580), h = Px(440);
    RECT wa; SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    int x = wa.left + ((wa.right - wa.left) - w) / 2;
    int y = wa.top + ((wa.bottom - wa.top) - h) / 2;
    SetWindowPos(g_hwndEmoji, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE);
    SetWindowTextW(g_hwndEmojiSearch, L"");
    EmojiApplyFilter();
    g_emojiVisible = 1;
    ShowWindow(g_hwndEmoji, SW_SHOW);
    ForceForegroundWindow(g_hwndEmoji);
    SetFocus(g_hwndEmojiSearch);
}

static void ToggleEmojiPicker(void) {
    if (g_emojiVisible) HideEmojiPicker();
    else ShowEmojiPicker();
}

static LRESULT CALLBACK EmojiSearchProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_KEYDOWN) {
        if (wp == VK_ESCAPE) { HideEmojiPicker(); return 0; }
        if (wp == VK_RETURN) {
            int sel = (int)SendMessageW(g_hwndEmojiList, LB_GETCURSEL, 0, 0);
            EmojiCommitIndex(sel >= 0 ? sel : 0);
            return 0;
        }
        if (wp == VK_TAB) { g_emojiCat = (g_emojiCat + 1) % 4; EmojiApplyFilter(); return 0; }
        if (wp == VK_DOWN || (wp == 'N' && (GetKeyState(VK_CONTROL) & 0x8000))) {
            int cur = (int)SendMessageW(g_hwndEmojiList, LB_GETCURSEL, 0, 0);
            if (cur + 1 < g_emojiFiltCount) SendMessageW(g_hwndEmojiList, LB_SETCURSEL, cur + 1, 0);
            return 0;
        }
        if (wp == VK_UP || (wp == 'P' && (GetKeyState(VK_CONTROL) & 0x8000))) {
            int cur = (int)SendMessageW(g_hwndEmojiList, LB_GETCURSEL, 0, 0);
            if (cur > 0) SendMessageW(g_hwndEmojiList, LB_SETCURSEL, cur - 1, 0);
            return 0;
        }
    }
    return CallWindowProcW(g_origEmojiSearchProc, hwnd, msg, wp, lp);
}

static LRESULT CALLBACK EmojiListProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_LBUTTONDBLCLK) { EmojiCommitIndex((int)SendMessageW(hwnd, LB_GETCURSEL, 0, 0)); return 0; }
    if (msg == WM_KEYDOWN) {
        if (wp == VK_ESCAPE) { HideEmojiPicker(); return 0; }
        if (wp == VK_RETURN) { EmojiCommitIndex((int)SendMessageW(hwnd, LB_GETCURSEL, 0, 0)); return 0; }
    } else if (msg == WM_CHAR && wp >= 32 && wp != 127) {
        SetFocus(g_hwndEmojiSearch);
        SendMessageW(g_hwndEmojiSearch, WM_CHAR, wp, lp);
        return 0;
    }
    return CallWindowProcW(g_origEmojiListProc, hwnd, msg, wp, lp);
}

static LRESULT CALLBACK EmojiProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CREATE:
            g_hwndEmojiSearch = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                Px(34), Px(44), Px(522), Px(22), hwnd, (HMENU)(INT_PTR)ID_EMOJI_SEARCH, g_hInst, NULL);
            SendMessageW(g_hwndEmojiSearch, WM_SETFONT, (WPARAM)g_fontFilter, TRUE);
            g_origEmojiSearchProc = (WNDPROC)SetWindowLongPtrW(g_hwndEmojiSearch, GWLP_WNDPROC, (LONG_PTR)EmojiSearchProc);
            g_hwndEmojiList = CreateWindowExW(0, L"LISTBOX", L"",
                WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_OWNERDRAWFIXED | LBS_NODATA | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT,
                Px(12), Px(82), Px(556), Px(322), hwnd, (HMENU)(INT_PTR)ID_EMOJI_LIST, g_hInst, NULL);
            SendMessageW(g_hwndEmojiList, LB_SETITEMHEIGHT, 0, Px(34));
            g_origEmojiListProc = (WNDPROC)SetWindowLongPtrW(g_hwndEmojiList, GWLP_WNDPROC, (LONG_PTR)EmojiListProc);
            return 0;
        case WM_COMMAND:
            if (LOWORD(wp) == ID_EMOJI_SEARCH && HIWORD(wp) == EN_CHANGE) EmojiApplyFilter();
            else if (LOWORD(wp) == ID_EMOJI_LIST && HIWORD(wp) == LBN_DBLCLK) EmojiCommitIndex((int)SendMessageW(g_hwndEmojiList, LB_GETCURSEL, 0, 0));
            return 0;
        case WM_LBUTTONDOWN: {
            POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
            for (int i = 0; i < 4; i++) {
                if (PtInRect(&g_eRcTab[i], pt)) { g_emojiCat = i; EmojiApplyFilter(); SetFocus(g_hwndEmojiSearch); return 0; }
            }
            if (PtInRect(&g_eRcWinEmoji, pt)) { OpenNativeWinEmojiPicker(); return 0; }
            return 0;
        }
        case WM_CTLCOLOREDIT:
            SetTextColor((HDC)wp, COL_FG); SetBkColor((HDC)wp, COL_CARD); return (LRESULT)g_brCard;
        case WM_CTLCOLORLISTBOX:
            return (LRESULT)g_brBg;
        case WM_DRAWITEM: {
            LPDRAWITEMSTRUCT dis = (LPDRAWITEMSTRUCT)lp;
            if (dis->CtlID != ID_EMOJI_LIST) break;
            int idx = (int)dis->itemID;
            if (idx < 0 || idx >= g_emojiFiltCount) return TRUE;
            const GlyphItem* it = &g_glyphs[g_emojiFiltIdx[idx]];
            int sel = (dis->itemState & ODS_SELECTED) != 0;
            HDC hdc = dis->hDC;
            RECT r = dis->rcItem;
            FillRect(hdc, &r, sel ? g_brSel : g_brBg);
            SetBkMode(hdc, TRANSPARENT);
            if (sel) {
                RECT bar = { r.left, r.top + Px(3), r.left + Px(3), r.bottom - Px(3) };
                SetDCBrushColor(hdc, COL_ACCENT);
                FillRect(hdc, &bar, (HBRUSH)GetStockObject(DC_BRUSH));
            }
            int isKao = (wcscmp(it->cat, L"kaomoji") == 0);
            int gW = isKao ? Px(140) : Px(44);
            RECT gr = { r.left + Px(10), r.top, r.left + Px(10) + gW, r.bottom };
            DrawTextCell(hdc, g_fontRow, it->glyph, &gr, COL_FG, DT_LEFT);
            RECT nr = { gr.right + Px(6), r.top, r.right - Px(74), r.bottom };
            DrawTextCell(hdc, g_fontRow, it->name, &nr, COL_FG, DT_LEFT | DT_END_ELLIPSIS);
            COLORREF cc = COL_MUTED2;
            if (sel) cc = (wcscmp(it->cat, L"emoji") == 0) ? COL_GREEN : (wcscmp(it->cat, L"nerd") == 0 ? COL_CYAN : COL_PURPLE);
            RECT cr = { r.right - Px(70), r.top, r.right - Px(10), r.bottom };
            DrawTextCell(hdc, g_fontSub, it->cat, &cr, cc, DT_RIGHT);
            return TRUE;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdcOut = BeginPaint(hwnd, &ps);
            RECT rc; GetClientRect(hwnd, &rc);
            int w = rc.right - rc.left, h = rc.bottom - rc.top;
            HDC hdc = BackBufEnsure(&g_bbEmoji, hdcOut, w, h);
            if (hdc) {
                FillRect(hdc, &rc, g_brBg);
                SetBkMode(hdc, TRANSPARENT);
                HPEN oldP = (HPEN)SelectObject(hdc, g_penAccent);
                HBRUSH oldBr = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
                Rectangle(hdc, 0, 0, w, h);
                SelectObject(hdc, oldBr); SelectObject(hdc, oldP);
                RECT tr = { Px(14), Px(9), Px(84), Px(30) };
                DrawTextCell(hdc, g_fontRowBold, L"GLYPHS", &tr, COL_ACCENT, DT_LEFT);
                const wchar_t* cats[4] = { L"ALL", L"EMOJI", L"NERD", L"KAOMOJI" };
                int tx = Px(88);
                for (int i = 0; i < 4; i++) {
                    RECT cr = { tx, Px(8), tx + Px(66), Px(28) };
                    g_eRcTab[i] = cr;
                    FillRoundBox(hdc, &cr, Px(4), g_emojiCat == i ? COL_CARD : COL_BG, g_emojiCat == i ? COL_ACCENT : COL_BG, Px(1));
                    DrawTextCell(hdc, g_fontSub, cats[i], &cr, g_emojiCat == i ? COL_ACCENT : COL_MUTED2, DT_CENTER);
                    tx += Px(70);
                }
                RECT wb = { w - Px(142), Px(8), w - Px(48), Px(28) };
                g_eRcWinEmoji = wb;
                FillRoundBox(hdc, &wb, Px(4), COL_CARD, COL_ACCENT, Px(1));
                DrawTextCell(hdc, g_fontSub, L"Win+. Emoji", &wb, COL_CYAN, DT_CENTER);
                RECT escR = { w - Px(42), Px(10), w - Px(12), Px(28) };
                DrawTextCell(hdc, g_fontSub, L"Esc", &escR, COL_MUTED2, DT_RIGHT);
                RECT sw = { Px(12), Px(36), w - Px(12), Px(72) };
                FillRoundBox(hdc, &sw, Px(4), COL_CARD, COL_BORDER, Px(1));
                RECT pr = { Px(18), Px(36), Px(34), Px(72) };
                DrawTextCell(hdc, g_fontRowBold, L">", &pr, COL_ACCENT, DT_CENTER);
                RECT fr = { Px(14), h - Px(26), w - Px(14), h - Px(6) };
                DrawTextCell(hdc, g_fontSub, L"Enter: Copy & Paste  |  Tab: Category  |  Up/Down: Navigate  |  Esc: Close", &fr, COL_MUTED2, DT_LEFT);
                BitBlt(hdcOut, 0, 0, w, h, hdc, 0, 0, SRCCOPY);
            }
            EndPaint(hwnd, &ps);
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// ---------------- Native Pin-to-Screen & OCR Dispatch ----------------
static HBITMAP g_pinBmp = NULL;
static int g_pinOrigW = 0, g_pinOrigH = 0;
static double g_pinScale = 1.0;
static int g_pinVisible = 0;

static void ClosePinWindow(void) {
    if (!g_pinVisible) return;
    g_pinVisible = 0;
    ShowWindow(g_hwndPin, SW_HIDE);
    if (g_pinMemDc) {
        if (g_pinMemOldBmp) SelectObject(g_pinMemDc, g_pinMemOldBmp);
        DeleteDC(g_pinMemDc);
        g_pinMemDc = NULL;
        g_pinMemOldBmp = NULL;
    }
    if (g_pinBmp) { DeleteObject(g_pinBmp); g_pinBmp = NULL; }
    TrimWorkingSet();
}

static void SetPinScale(double newScale) {
    if (newScale < 0.15) newScale = 0.15;
    if (newScale > 5.0) newScale = 5.0;
    RECT r; GetWindowRect(g_hwndPin, &r);
    int cx = (r.left + r.right) / 2, cy = (r.top + r.bottom) / 2;
    int bw = Px(2) * 2;
    int nw = (int)(g_pinOrigW * newScale + 0.5) + bw;
    int nh = (int)(g_pinOrigH * newScale + 0.5) + bw;
    if (nw < 80) nw = 80;
    if (nh < 60) nh = 60;
    g_pinScale = newScale;
    SetWindowPos(g_hwndPin, HWND_TOPMOST, cx - nw / 2, cy - nh / 2, nw, nh, SWP_NOACTIVATE);
    InvalidateRect(g_hwndPin, NULL, FALSE);
}

static HWND EnsurePinWindow(void) {
    if (!g_hwndPin) {
        g_hwndPin = CreateWindowExW(
            WS_EX_TOOLWINDOW | WS_EX_TOPMOST,
            L"OmarchyPinWnd", L"Pinned Image",
            WS_POPUP,
            0, 0, Px(200), Px(160),
            NULL, NULL, g_hInst, NULL);
    }
    return g_hwndPin;
}

static void PinClipboardImage(void) {
    if (!EnsurePinWindow()) return;
    HBITMAP hCopy = NULL;
    int bw = 0, bh = 0;
    if (OpenClipboard(g_hwndBar)) {
        HBITMAP hSrc = (HBITMAP)GetClipboardData(CF_BITMAP);
        if (hSrc) {
            BITMAP bm;
            if (GetObjectW(hSrc, sizeof(bm), &bm) && bm.bmWidth > 0 && bm.bmHeight > 0) {
                hCopy = (HBITMAP)CopyImage(hSrc, IMAGE_BITMAP, bm.bmWidth, bm.bmHeight, LR_CREATEDIBSECTION);
                bw = bm.bmWidth; bh = bm.bmHeight;
            }
        }
        CloseClipboard();
    }
    if (!hCopy) {
        ShowNativeToast(L"Pin", L"No image in clipboard.", COL_AMBER, 2000);
        return;
    }
    if (g_pinMemDc) {
        if (g_pinMemOldBmp) SelectObject(g_pinMemDc, g_pinMemOldBmp);
        DeleteDC(g_pinMemDc);
        g_pinMemDc = NULL;
        g_pinMemOldBmp = NULL;
    }
    if (g_pinBmp) DeleteObject(g_pinBmp);
    g_pinBmp = hCopy;
    g_pinOrigW = bw; g_pinOrigH = bh;
    RECT wa; SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    double maxW = (wa.right - wa.left) * 0.8, maxH = (wa.bottom - wa.top) * 0.8;
    double sc = 1.0;
    if (bw > maxW) sc = maxW / bw;
    if (bh * sc > maxH) sc = maxH / bh;
    g_pinScale = sc;
    int bpx = Px(2) * 2;
    int ww = (int)(bw * sc + 0.5) + bpx, wh = (int)(bh * sc + 0.5) + bpx;
    if (ww < 80) ww = 80;
    if (wh < 60) wh = 60;
    int x = wa.left + ((wa.right - wa.left) - ww) / 2;
    int y = wa.top + ((wa.bottom - wa.top) - wh) / 2;
    SetWindowPos(g_hwndPin, HWND_TOPMOST, x, y, ww, wh, SWP_NOACTIVATE);
    g_pinVisible = 1;
    ShowWindow(g_hwndPin, SW_SHOW);
    ForceForegroundWindow(g_hwndPin);
    InvalidateRect(g_hwndPin, NULL, FALSE);
}

static void OcrClipboardImage(void) {
    if (!IsClipboardFormatAvailable(CF_BITMAP) && !IsClipboardFormatAvailable(CF_DIB)) {
        ShowNativeToast(L"OCR", L"No image in clipboard.", COL_AMBER, 2000);
        return;
    }
    RunPsHidden(L"ocr-pin.ps1", L"ocr");
}

static LRESULT CALLBACK PinProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_LBUTTONDOWN:
            ReleaseCapture();
            SendMessageW(hwnd, WM_NCLBUTTONDOWN, HTCAPTION, 0);
            return 0;
        case WM_LBUTTONDBLCLK:
            ClosePinWindow();
            return 0;
        case WM_MOUSEWHEEL: {
            short d = GET_WHEEL_DELTA_WPARAM(wp);
            SetPinScale(g_pinScale * (d > 0 ? 1.12 : (1.0 / 1.12)));
            return 0;
        }
        case WM_KEYDOWN:
            if (wp == VK_ESCAPE || wp == 'Q') ClosePinWindow();
            else if (wp == 'R') SetPinScale(1.0);
            else if (wp == VK_OEM_PLUS || wp == VK_ADD) SetPinScale(g_pinScale * 1.15);
            else if (wp == VK_OEM_MINUS || wp == VK_SUBTRACT) SetPinScale(g_pinScale / 1.15);
            else if (wp == 'C' && (GetKeyState(VK_CONTROL) & 0x8000) && g_pinBmp) {
                if (OpenClipboard(hwnd)) {
                    EmptyClipboard();
                    HBITMAP dup = (HBITMAP)CopyImage(g_pinBmp, IMAGE_BITMAP, g_pinOrigW, g_pinOrigH, 0);
                    if (dup) SetClipboardData(CF_BITMAP, dup);
                    CloseClipboard();
                }
            }
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc; GetClientRect(hwnd, &rc);
            int b = Px(2);
            HBRUSH dcBr = (HBRUSH)GetStockObject(DC_BRUSH);
            SetDCBrushColor(hdc, COL_ACCENT);
            FillRect(hdc, &rc, dcBr);
            if (g_pinBmp) {
                if (!g_pinMemDc) {
                    g_pinMemDc = CreateCompatibleDC(hdc);
                    if (g_pinMemDc) g_pinMemOldBmp = (HBITMAP)SelectObject(g_pinMemDc, g_pinBmp);
                }
                if (g_pinMemDc) {
                    SetStretchBltMode(hdc, HALFTONE);
                    StretchBlt(hdc, b, b, rc.right - b * 2, rc.bottom - b * 2, g_pinMemDc, 0, 0, g_pinOrigW, g_pinOrigH, SRCCOPY);
                }
            }
            EndPaint(hwnd, &ps);
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// ---------------- Native Calendar Popup (Clock Click) ----------------
static int g_calVisible = 0;
static int g_calYear = 2026;
static int g_calMonth = 1; // 1..12
static int g_calHover = 0; // 0=none, 1=prev, 2=next, 3=title
static RECT g_cRcPrev, g_cRcNext, g_cRcTitle;

static int CalDaysInMonth(int y, int m) {
    static const int d[12] = { 31,28,31,30,31,30,31,31,30,31,30,31 };
    if (m == 2 && ((y % 4 == 0 && y % 100 != 0) || (y % 400 == 0))) return 29;
    return d[(m - 1) % 12];
}

// 0=Mon .. 6=Sun (Sakamoto's algorithm converted to Monday-start)
static int CalFirstWeekdayMon(int y, int m) {
    static const int t[] = { 0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4 };
    int yy = y - (m < 3);
    int sun = (yy + yy / 4 - yy / 100 + yy / 400 + t[m - 1] + 1) % 7;
    return (sun + 6) % 7;
}

static void CalStepMonth(int delta) {
    g_calMonth += delta;
    while (g_calMonth < 1) { g_calMonth += 12; g_calYear--; }
    while (g_calMonth > 12) { g_calMonth -= 12; g_calYear++; }
    if (g_hwndCal) InvalidateRect(g_hwndCal, NULL, FALSE);
}

static void HideCalendarPopup(void) {
    if (!g_calVisible) return;
    g_calVisible = 0;
    g_calHover = 0;
    ShowWindow(g_hwndCal, SW_HIDE);
    BackBufFree(&g_bbCal);
    TrimWorkingSet();
}

static HWND EnsureCalWindow(void) {
    if (!g_hwndCal) {
        g_hwndCal = CreateWindowExW(
            WS_EX_TOOLWINDOW | WS_EX_TOPMOST,
            L"OmarchyCalWnd", L"Calendar",
            WS_POPUP,
            0, 0, Px(256), Px(248),
            NULL, NULL, g_hInst, NULL);
    }
    return g_hwndCal;
}

static void ShowCalendarPopup(void) {
    if (g_calVisible) { HideCalendarPopup(); return; }
    if (!EnsureCalWindow()) return;
    SYSTEMTIME st; GetLocalTime(&st);
    g_calYear = st.wYear;
    g_calMonth = st.wMonth;
    g_calHover = 0;
    int w = Px(256), h = Px(248);
    RECT wa; SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    int x = wa.right - w - Px(12);
    if (g_rcTopClock.right > g_rcTopClock.left) {
        x = (g_rcTopClock.left + g_rcTopClock.right) / 2 - w / 2;
        if (x < wa.left + Px(8)) x = wa.left + Px(8);
        if (x + w > wa.right - Px(8)) x = wa.right - w - Px(8);
    }
    int y = wa.top + Px(6);
    SetWindowPos(g_hwndCal, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE);
    g_calVisible = 1;
    ShowWindow(g_hwndCal, SW_SHOW);
    ForceForegroundWindow(g_hwndCal);
    SetFocus(g_hwndCal);
    InvalidateRect(g_hwndCal, NULL, FALSE);
}

static void ToggleCalendarPopup(void) {
    if (g_calVisible) HideCalendarPopup();
    else ShowCalendarPopup();
}

static LRESULT CALLBACK CalendarProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    static const wchar_t* MONTHS[12] = {
        L"January", L"February", L"March", L"April", L"May", L"June",
        L"July", L"August", L"September", L"October", L"November", L"December"
    };
    static const wchar_t* WDAYS[7] = { L"Mo", L"Tu", L"We", L"Th", L"Fr", L"Sa", L"Su" };
    switch (msg) {
        case WM_ACTIVATE:
            if (LOWORD(wp) == WA_INACTIVE && g_calVisible) HideCalendarPopup();
            return 0;
        case WM_KEYDOWN:
            if (wp == VK_ESCAPE) HideCalendarPopup();
            else if (wp == VK_LEFT) CalStepMonth(-1);
            else if (wp == VK_RIGHT) CalStepMonth(1);
            else if (wp == VK_HOME || wp == 'T') {
                SYSTEMTIME st; GetLocalTime(&st);
                g_calYear = st.wYear; g_calMonth = st.wMonth;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        case WM_MOUSEMOVE: {
            POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
            int hov = PtInRect(&g_cRcPrev, pt) ? 1 : PtInRect(&g_cRcNext, pt) ? 2 : PtInRect(&g_cRcTitle, pt) ? 3 : 0;
            if (hov != g_calHover) {
                g_calHover = hov;
                InvalidateRect(hwnd, NULL, FALSE);
                TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
                TrackMouseEvent(&tme);
            }
            SetCursor(LoadCursorW(NULL, hov ? IDC_HAND : IDC_ARROW));
            return 0;
        }
        case WM_MOUSELEAVE:
            if (g_calHover) { g_calHover = 0; InvalidateRect(hwnd, NULL, FALSE); }
            return 0;
        case WM_LBUTTONDOWN: {
            POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
            if (PtInRect(&g_cRcPrev, pt)) CalStepMonth(-1);
            else if (PtInRect(&g_cRcNext, pt)) CalStepMonth(1);
            else if (PtInRect(&g_cRcTitle, pt)) {
                SYSTEMTIME st; GetLocalTime(&st);
                g_calYear = st.wYear; g_calMonth = st.wMonth;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdcOut = BeginPaint(hwnd, &ps);
            RECT rc; GetClientRect(hwnd, &rc);
            int w = rc.right - rc.left, h = rc.bottom - rc.top;
            HDC hdc = BackBufEnsure(&g_bbCal, hdcOut, w, h);
            if (hdc) {
                FillRect(hdc, &rc, g_brBg);
                SetBkMode(hdc, TRANSPARENT);
                HPEN oldP = (HPEN)SelectObject(hdc, g_penBorder);
                HBRUSH oldBr = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
                Rectangle(hdc, 0, 0, w, h);
                SelectObject(hdc, oldBr); SelectObject(hdc, oldP);

                int padX = Px(12);
                int hdrY = Px(10), hdrH = Px(28);
                RECT bPrev = { padX, hdrY, padX + Px(28), hdrY + hdrH };
                RECT bNext = { w - padX - Px(28), hdrY, w - padX, hdrY + hdrH };
                RECT bTitle = { bPrev.right + Px(4), hdrY, bNext.left - Px(4), hdrY + hdrH };
                g_cRcPrev = bPrev; g_cRcNext = bNext; g_cRcTitle = bTitle;
                FillRoundBox(hdc, &bPrev, Px(5), g_calHover == 1 ? COL_HOVER : COL_CARD, g_calHover == 1 ? COL_ACCENT : COL_BORDER, Px(1));
                DrawTextCell(hdc, g_fontRowBold, L"\u2039", &bPrev, g_calHover == 1 ? COL_CYAN : COL_FG, DT_CENTER);
                FillRoundBox(hdc, &bNext, Px(5), g_calHover == 2 ? COL_HOVER : COL_CARD, g_calHover == 2 ? COL_ACCENT : COL_BORDER, Px(1));
                DrawTextCell(hdc, g_fontRowBold, L"\u203A", &bNext, g_calHover == 2 ? COL_CYAN : COL_FG, DT_CENTER);
                wchar_t title[48];
                wsprintfW(title, L"%s %d", MONTHS[(g_calMonth - 1) % 12], g_calYear);
                DrawTextCell(hdc, g_fontRowBold, title, &bTitle, g_calHover == 3 ? COL_CYAN : COL_ACCENT, DT_CENTER);

                int gridX = padX;
                int cellW = (w - padX * 2) / 7;
                int wdY = hdrY + hdrH + Px(10);
                for (int c = 0; c < 7; c++) {
                    RECT wr = { gridX + c * cellW, wdY, gridX + (c + 1) * cellW, wdY + Px(20) };
                    DrawTextCell(hdc, g_fontSub, WDAYS[c], &wr, c >= 5 ? COL_MUTED : COL_MUTED2, DT_CENTER);
                }

                SYSTEMTIME st; GetLocalTime(&st);
                int days = CalDaysInMonth(g_calYear, g_calMonth);
                int first = CalFirstWeekdayMon(g_calYear, g_calMonth);
                int gy = wdY + Px(24);
                int cellH = Px(26);
                for (int d = 1; d <= days; d++) {
                    int slot = first + d - 1;
                    int r = slot / 7, c = slot % 7;
                    RECT cr = { gridX + c * cellW + Px(2), gy + r * cellH + Px(1),
                                gridX + (c + 1) * cellW - Px(2), gy + (r + 1) * cellH - Px(1) };
                    int isToday = (g_calYear == st.wYear && g_calMonth == st.wMonth && d == st.wDay);
                    if (isToday) {
                        FillRoundBox(hdc, &cr, Px(6), COL_ACCENT, COL_ACCENT, 0);
                    }
                    wchar_t num[8]; wsprintfW(num, L"%d", d);
                    DrawTextCell(hdc, isToday ? g_fontRowBold : g_fontSub, num, &cr,
                                 isToday ? COL_BG : (c >= 5 ? COL_MUTED2 : COL_FG), DT_CENTER);
                }

                RECT fr = { padX, h - Px(22), w - padX, h - Px(6) };
                DrawTextCell(hdc, g_fontSub, L"\u2190/\u2192 months  \u00B7  click title: today", &fr, COL_MUTED, DT_CENTER);
                BitBlt(hdcOut, 0, 0, w, h, hdc, 0, 0, SRCCOPY);
            }
            EndPaint(hwnd, &ps);
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static DWORD WINAPI EventThreadProc(LPVOID param) {
    (void)param;
    HANDLE handles[16] = {
        g_evCtrlToggle, g_evExposeToggle, g_evTermToggle, g_evStop,
        g_evCtrlPage[0], g_evCtrlPage[1], g_evCtrlPage[2],
        g_evCtrlPage[3], g_evCtrlPage[4], g_evCtrlPage[5], g_evCtrlPage[6],
        g_evBatToggle, g_evClipToggle, g_evEmojiToggle, g_evPinClip, g_evOcrClip
    };
    while (InterlockedCompareExchange(&g_running, 0, 0)) {
        DWORD res = WaitForMultipleObjects(16, handles, FALSE, INFINITE);
        if (res == WAIT_OBJECT_0) {
            if (g_hwndBar) PostMessageW(g_hwndBar, WM_APP_TOGGLE_CTRL, 0, 0);
        } else if (res == WAIT_OBJECT_0 + 1) {
            if (g_hwndBar) PostMessageW(g_hwndBar, WM_APP_TOGGLE_EXPOSE, 0, 0);
        } else if (res == WAIT_OBJECT_0 + 2) {
            if (g_hwndBar) PostMessageW(g_hwndBar, WM_APP_TOGGLE_TERM, 0, 0);
        } else if (res == WAIT_OBJECT_0 + 3) {
            if (g_hwndBar) PostMessageW(g_hwndBar, WM_APP_QUIT, 0, 0);
            break;
        } else if (res >= WAIT_OBJECT_0 + 4 && res <= WAIT_OBJECT_0 + 10) {
            int pg = (int)(res - (WAIT_OBJECT_0 + 4));
            if (g_hwndBar) PostMessageW(g_hwndBar, WM_APP_OPEN_CTRL_PAGE, (WPARAM)pg, 0);
        } else if (res == WAIT_OBJECT_0 + 11) {
            if (g_hwndBar) PostMessageW(g_hwndBar, WM_APP_TOGGLE_BAT, 0, 0);
        } else if (res == WAIT_OBJECT_0 + 12) {
            if (g_hwndBar) PostMessageW(g_hwndBar, WM_APP_TOGGLE_CLIP, 0, 0);
        } else if (res == WAIT_OBJECT_0 + 13) {
            if (g_hwndBar) PostMessageW(g_hwndBar, WM_APP_TOGGLE_EMOJI, 0, 0);
        } else if (res == WAIT_OBJECT_0 + 14) {
            if (g_hwndBar) PostMessageW(g_hwndBar, WM_APP_PIN_CLIP, 0, 0);
        } else if (res == WAIT_OBJECT_0 + 15) {
            if (g_hwndBar) PostMessageW(g_hwndBar, WM_APP_OCR_CLIP, 0, 0);
        } else {
            break;
        }
    }
    return 0;
}

static void QuitAll(void) {
    if (!InterlockedExchange(&g_running, 0)) return;
    if (g_hwndBar) {
        RemoveTrayIcon(g_hwndBar);
        UnregisterAppBar(g_hwndBar);
    }
    for (int i = 0; i < g_secBarCount; i++) {
        if (g_secBars[i].hwnd) {
            UnregisterSecAppBar(g_secBars[i].hwnd);
            DestroyWindow(g_secBars[i].hwnd);
        }
        if (g_secBars[i].fontBar) DeleteObject(g_secBars[i].fontBar);
        ZeroMemory(&g_secBars[i], sizeof(g_secBars[i]));
    }
    g_secBarCount = 0;
    HideDisplayPopup();
    EnterCriticalSection(&g_wsSockLock);
    if (g_wsSock != INVALID_SOCKET) {
        closesocket(g_wsSock);
        g_wsSock = INVALID_SOCKET;
    }
    LeaveCriticalSection(&g_wsSockLock);
    if (g_evStop) SetEvent(g_evStop);
    if (g_evExtRefresh) SetEvent(g_evExtRefresh);
    if (g_hwndCtrl) DestroyWindow(g_hwndCtrl);
    if (g_hwndExpose) DestroyWindow(g_hwndExpose);
    if (g_hwndTerm) DestroyWindow(g_hwndTerm);
    if (g_hwndProcMon) DestroyWindow(g_hwndProcMon);
    if (g_hwndQuick) DestroyWindow(g_hwndQuick);
    if (g_hwndMedia) DestroyWindow(g_hwndMedia);
    if (g_hwndBat) DestroyWindow(g_hwndBat);
    if (g_hwndClip) DestroyWindow(g_hwndClip);
    if (g_hwndEmoji) DestroyWindow(g_hwndEmoji);
    if (g_hwndPin) DestroyWindow(g_hwndPin);
    if (g_hwndToast) DestroyWindow(g_hwndToast);
    if (g_hwndCal) DestroyWindow(g_hwndCal);
    if (g_pinBmp) { DeleteObject(g_pinBmp); g_pinBmp = NULL; }
    for (int i = 0; i < g_clipHistCount; i++) FreeClipEntry(&g_clipHist[i]);
    g_clipHistCount = 0;
    if (g_hwndBar) DestroyWindow(g_hwndBar);
    AudioFreeEndpoint();
    if (g_pmPrev) { free(g_pmPrev); g_pmPrev = NULL; }
    if (g_pmRows) { free(g_pmRows); g_pmRows = NULL; }
    if (g_pmSysBuf) { free(g_pmSysBuf); g_pmSysBuf = NULL; g_pmSysBufCap = 0; }
    if (g_pmHash) { free(g_pmHash); g_pmHash = NULL; g_pmHashGen = 0; }
    FreeExposeBuffers();
}

static void InitGdiResources(void) {
    HDC hdc = GetDC(NULL);
    int dpiX = GetDeviceCaps(hdc, LOGPIXELSX);
    g_dpiScale = (dpiX > 96) ? ((double)dpiX / 96.0) : 1.0;
    ReleaseDC(NULL, hdc);

    g_barHeight = Px(24);

    g_fontBar     = CreateFontW(-MulDiv(9,  dpiX, 72), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Consolas");
    g_fontIcon    = CreateFontW(-MulDiv(9,  dpiX, 72), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI Symbol");
    g_fontHead    = CreateFontW(-MulDiv(10, dpiX, 72), 0, 0, 0, FW_BOLD,   FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g_fontRow     = CreateFontW(-MulDiv(9,  dpiX, 72), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g_fontRowBold = CreateFontW(-MulDiv(9,  dpiX, 72), 0, 0, 0, FW_BOLD,   FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g_fontSub     = CreateFontW(-MulDiv(8,  dpiX, 72), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g_fontFilter  = CreateFontW(-MulDiv(10, dpiX, 72), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");

    g_brBg    = CreateSolidBrush(COL_BG);
    g_brCard  = CreateSolidBrush(COL_CARD);
    g_brHover = CreateSolidBrush(COL_HOVER);
    g_brSel   = CreateSolidBrush(COL_SEL);
    g_penBorder = CreatePen(PS_SOLID, 1, COL_BORDER);
    g_penAccent = CreatePen(PS_SOLID, Px(2), COL_ACCENT);

    // Pre-measure static TopBar glyphs once
    HDC hdcM = GetDC(NULL);
    if (hdcM) {
        HFONT oldF = (HFONT)SelectObject(hdcM, g_fontIcon);
        GetTextExtentPoint32W(hdcM, L"\u2630", 1, &g_szMenu);
    GetTextExtentPoint32W(hdcM, L"\u229E", 1, &g_szTools);
        GetTextExtentPoint32W(hdcM, L"\u2699", 1, &g_szCtrl);
        GetTextExtentPoint32W(hdcM, L"\U0001F512", lstrlenW(L"\U0001F512"), &g_szLock);
        GetTextExtentPoint32W(hdcM, L"\U0001F513", lstrlenW(L"\U0001F513"), &g_szUnlock);
        SelectObject(hdcM, g_fontBar);
        GetTextExtentPoint32W(hdcM, L"Apps", 4, &g_szApps);
        g_fontBarCy = g_szApps.cy;
        SelectObject(hdcM, oldF);
        ReleaseDC(NULL, hdcM);
    }
}

static void FreeGdiResources(void) {
    BackBufFree(&g_bbBar);
    BackBufFree(&g_bbCtrl);
    BackBufFree(&g_bbExp);
    BackBufFree(&g_bbTerm);
    BackBufFree(&g_bbPm);
    BackBufFree(&g_bbQuick);
    BackBufFree(&g_bbMedia);
    BackBufFree(&g_bbBat);
    BackBufFree(&g_bbClip);
    BackBufFree(&g_bbEmoji);
    BackBufFree(&g_bbToast);
    BackBufFree(&g_bbCal);
    BackBufFree(&g_bbTools);
    if (g_pinMemDc) {
        if (g_pinMemOldBmp) SelectObject(g_pinMemDc, g_pinMemOldBmp);
        DeleteDC(g_pinMemDc);
        g_pinMemDc = NULL;
        g_pinMemOldBmp = NULL;
    }
    CloseBatteryHandles();
    if (g_tpCachedProc) { CloseHandle(g_tpCachedProc); g_tpCachedProc = NULL; }
    if (g_svcTvicHandle) { CloseServiceHandle(g_svcTvicHandle); g_svcTvicHandle = NULL; }
    if (g_scmHandle) { CloseServiceHandle(g_scmHandle); g_scmHandle = NULL; }
    if (g_netNotifyHandle && g_pfnCancelMibNotify) {
        g_pfnCancelMibNotify(g_netNotifyHandle);
        g_netNotifyHandle = NULL;
    }
    if (g_hNightLightKey) { RegCloseKey(g_hNightLightKey); g_hNightLightKey = NULL; }
    if (g_fontBar) DeleteObject(g_fontBar);
    if (g_fontIcon) DeleteObject(g_fontIcon);
    if (g_fontHead) DeleteObject(g_fontHead);
    if (g_fontRow) DeleteObject(g_fontRow);
    if (g_fontRowBold) DeleteObject(g_fontRowBold);
    if (g_fontSub) DeleteObject(g_fontSub);
    if (g_fontFilter) DeleteObject(g_fontFilter);
    if (g_brBg) DeleteObject(g_brBg);
    if (g_brCard) DeleteObject(g_brCard);
    if (g_brHover) DeleteObject(g_brHover);
    if (g_brSel) DeleteObject(g_brSel);
    if (g_penBorder) DeleteObject(g_penBorder);
    if (g_penAccent) DeleteObject(g_penAccent);
    for (int i = 0; i < g_iconCacheCount; i++) {
        if (g_iconCache[i].hIcon) DestroyIcon(g_iconCache[i].hIcon);
    }
}

static HANDLE CreateCrossIlEventW(const wchar_t* name) {
    SECURITY_ATTRIBUTES sa;
    PSECURITY_DESCRIPTOR pSD = NULL;
    LPSECURITY_ATTRIBUTES pSa = NULL;
    // Allow Medium-IL standard user processes (e.g. GlazeWM) to signal events when daemon runs elevated
    if (ConvertStringSecurityDescriptorToSecurityDescriptorW(
            L"D:(A;;GA;;;AU)S:(ML;;NW;;;ME)", SDDL_REVISION_1, &pSD, NULL)) {
        sa.nLength = sizeof(sa);
        sa.lpSecurityDescriptor = pSD;
        sa.bInheritHandle = FALSE;
        pSa = &sa;
    }
    HANDLE h = CreateEventW(pSa, FALSE, FALSE, name);
    if (pSD) LocalFree(pSD);
    return h;
}

static HANDLE CreateCrossIlMutexW(const wchar_t* name) {
    SECURITY_ATTRIBUTES sa;
    PSECURITY_DESCRIPTOR pSD = NULL;
    LPSECURITY_ATTRIBUTES pSa = NULL;
    if (ConvertStringSecurityDescriptorToSecurityDescriptorW(
            L"D:(A;;GA;;;AU)S:(ML;;NW;;;ME)", SDDL_REVISION_1, &pSD, NULL)) {
        sa.nLength = sizeof(sa);
        sa.lpSecurityDescriptor = pSD;
        sa.bInheritHandle = FALSE;
        pSa = &sa;
    }
    HANDLE h = CreateMutexW(pSa, TRUE, name);
    if (pSD) LocalFree(pSD);
    return h;
}

static int SignalNamedEvent(const wchar_t* name) {
    HANDLE ev = OpenEventW(EVENT_MODIFY_STATE, FALSE, name);
    if (ev) { SetEvent(ev); CloseHandle(ev); return 1; }
    return 0;
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE hPrev, LPWSTR lpCmd, int nShow) {
    (void)hPrev; (void)lpCmd; (void)nShow;
    g_hInst = hInst;

    GetModuleFileNameW(NULL, g_configDir, MAX_PATH);
    wchar_t* slash = wcsrchr(g_configDir, L'\\');
    if (slash) *slash = L'\0';

    int argc = 0;
    wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    int optToggleCtrl = 0, optToggleExp = 0, optToggleTerm = 0, optStop = 0, optStatus = 0;
    int optToggleBat = 0, optToggleClip = 0, optToggleEmoji = 0, optPinClip = 0, optOcrClip = 0;
    int optRestartWait = 0;
    int optOpenCtrlPage = -1;
    if (argv) {
        for (int i = 1; i < argc; i++) {
            if (_wcsicmp(argv[i], L"--toggle-control") == 0 || _wcsicmp(argv[i], L"--toggle") == 0) optToggleCtrl = 1;
            else if (_wcsicmp(argv[i], L"--toggle-expose") == 0) optToggleExp = 1;
            else if (_wcsicmp(argv[i], L"--toggle-term") == 0) optToggleTerm = 1;
            else if (_wcsicmp(argv[i], L"--toggle-battery") == 0) optToggleBat = 1;
            else if (_wcsicmp(argv[i], L"--toggle-clipboard") == 0) optToggleClip = 1;
            else if (_wcsicmp(argv[i], L"--toggle-emoji") == 0) optToggleEmoji = 1;
            else if (_wcsicmp(argv[i], L"--pin-clipboard") == 0) optPinClip = 1;
            else if (_wcsicmp(argv[i], L"--ocr-clipboard") == 0) optOcrClip = 1;
            else if (_wcsicmp(argv[i], L"--restart-wait") == 0) optRestartWait = 1;
            else if (_wcsicmp(argv[i], L"--battery-json") == 0) {
                PrintBatteryJsonToStdout();
                LocalFree(argv);
                return 0;
            }
            else if (_wcsicmp(argv[i], L"--open-control") == 0 && i + 1 < argc) {
                optOpenCtrlPage = _wtoi(argv[i + 1]);
                if (optOpenCtrlPage < 0 || optOpenCtrlPage > 6) optOpenCtrlPage = 0;
                i++;
            }
            else if (_wcsicmp(argv[i], L"--toggle-transparency") == 0) {
                int pct = 92;
                if (i + 1 < argc) { int p = _wtoi(argv[i + 1]); if (p >= 40 && p <= 100) pct = p; }
                ToggleActiveWindowTransparency(pct);
                LocalFree(argv);
                return 0;
            }
            else if (_wcsicmp(argv[i], L"--toggle-taskbar") == 0) {
                ToggleTaskbarVisibility();
                LocalFree(argv);
                return 0;
            }
            else if (_wcsicmp(argv[i], L"--unstick-keys") == 0) {
                UnstickModifierKeys(0);
                LocalFree(argv);
                return 0;
            }
            else if (_wcsicmp(argv[i], L"--launch-term") == 0 && i + 1 < argc) {
                LaunchTermProfile(argv[i + 1]);
                LocalFree(argv);
                return 0;
            }
            else if (_wcsicmp(argv[i], L"--stop") == 0) optStop = 1;
            else if (_wcsicmp(argv[i], L"--status") == 0) optStatus = 1;
            else if (_wcsicmp(argv[i], L"--run-hidden") == 0 && i + 1 < argc) {
                wchar_t sp[MAX_PATH];
                if (argv[i + 1][0] == L'\\' || (argv[i + 1][0] && argv[i + 1][1] == L':'))
                    lstrcpynW(sp, argv[i + 1], MAX_PATH);
                else
                    wsprintfW(sp, L"%s\\%s", g_configDir, argv[i + 1]);
                wchar_t psArgs[1024];
                wsprintfW(psArgs, L"-NoProfile -ExecutionPolicy Bypass -File \"%s\"", sp);
                for (int j = i + 2; j < argc; j++) {
                    int cur = lstrlenW(psArgs);
                    if (cur + lstrlenW(argv[j]) + 8 < 1024)
                        wsprintfW(psArgs + cur, L" \"%s\"", argv[j]);
                }
                LaunchHidden(L"powershell.exe", psArgs);
                LocalFree(argv);
                return 0;
            }
        }
        LocalFree(argv);
    }

    if (optStatus) {
        HANDLE ev = OpenEventW(SYNCHRONIZE, FALSE, EV_CTRL_TOGGLE);
        if (ev) { CloseHandle(ev); return 0; }
        return 1;
    }
    if (optStop) {
        SignalNamedEvent(EV_CTRL_STOP);
        return 0;
    }
    if (optToggleCtrl && SignalNamedEvent(EV_CTRL_TOGGLE)) return 0;
    if (optOpenCtrlPage >= 0 && SignalNamedEvent(g_evCtrlPageNames[optOpenCtrlPage])) return 0;
    if (optToggleExp && SignalNamedEvent(EV_EXPOSE_TOGGLE)) return 0;
    if (optToggleTerm && SignalNamedEvent(EV_TERM_TOGGLE)) return 0;
    if (optToggleBat && SignalNamedEvent(EV_BAT_TOGGLE)) return 0;
    if (optToggleClip && SignalNamedEvent(EV_CLIP_TOGGLE)) return 0;
    if (optToggleEmoji && SignalNamedEvent(EV_EMOJI_TOGGLE)) return 0;
    if (optPinClip && SignalNamedEvent(EV_PIN_CLIP)) return 0;
    if (optOcrClip && SignalNamedEvent(EV_OCR_CLIP)) return 0;

    HANDLE hMutex = CreateCrossIlMutexW(MUTEX_NAME);
    if (optRestartWait && hMutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        for (int w = 0; w < 20; w++) {
            CloseHandle(hMutex);
            Sleep(100);
            hMutex = CreateCrossIlMutexW(MUTEX_NAME);
            if (hMutex && GetLastError() != ERROR_ALREADY_EXISTS) break;
        }
    }
    if (!hMutex || GetLastError() == ERROR_ALREADY_EXISTS) {
        if (optToggleExp) SignalNamedEvent(EV_EXPOSE_TOGGLE);
        else if (optToggleTerm) SignalNamedEvent(EV_TERM_TOGGLE);
        else if (optToggleBat) SignalNamedEvent(EV_BAT_TOGGLE);
        else if (optToggleClip) SignalNamedEvent(EV_CLIP_TOGGLE);
        else if (optToggleEmoji) SignalNamedEvent(EV_EMOJI_TOGGLE);
        else if (optPinClip) SignalNamedEvent(EV_PIN_CLIP);
        else if (optOcrClip) SignalNamedEvent(EV_OCR_CLIP);
        else if (optOpenCtrlPage >= 0) SignalNamedEvent(g_evCtrlPageNames[optOpenCtrlPage]);
        else if (optToggleCtrl) SignalNamedEvent(EV_CTRL_TOGGLE);
        if (hMutex) CloseHandle(hMutex);
        return 0;
    }

    {
        HMODULE hU32 = GetModuleHandleW(L"user32.dll");
        typedef BOOL (WINAPI *FnSetDpiCtx)(HANDLE);
        FnSetDpiCtx pSetDpi = hU32 ? (FnSetDpiCtx)GetProcAddress(hU32, "SetProcessDpiAwarenessContext") : NULL;
        if (!pSetDpi || !pSetDpi((HANDLE)(INT_PTR)-4)) {
            SetProcessDPIAware();
        }
    }
    {
        HMODULE hUx = LoadLibraryW(L"uxtheme.dll");
        if (hUx) {
            typedef int (WINAPI *FnSetPreferredAppMode)(int);
            typedef void (WINAPI *FnFlushMenuThemes)(void);
            FnSetPreferredAppMode pSet = (FnSetPreferredAppMode)GetProcAddress(hUx, MAKEINTRESOURCEA(135));
            FnFlushMenuThemes pFlush = (FnFlushMenuThemes)GetProcAddress(hUx, MAKEINTRESOURCEA(136));
            if (pSet) pSet(2); // ForceDark
            if (pFlush) pFlush();
        }
    }
    InitializeCriticalSection(&g_stateLock);
    InitializeCriticalSection(&g_wsSockLock);
    InitializeCriticalSection(&g_expLock);
    InitializeCriticalSection(&g_extLock);
    InitializeCriticalSection(&g_netLock);
    InitializeCriticalSection(&g_mediaLock);

    InitGdiResources();
    UpdateSystemStats();
    LoadShellState();
    LoadBarExtensions();
    RestoreSavedExternalBrightness();

    g_msgTaskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    g_evCtrlToggle   = CreateCrossIlEventW(EV_CTRL_TOGGLE);
    g_evExposeToggle = CreateCrossIlEventW(EV_EXPOSE_TOGGLE);
    g_evTermToggle   = CreateCrossIlEventW(EV_TERM_TOGGLE);
    g_evBatToggle    = CreateCrossIlEventW(EV_BAT_TOGGLE);
    g_evClipToggle   = CreateCrossIlEventW(EV_CLIP_TOGGLE);
    g_evEmojiToggle  = CreateCrossIlEventW(EV_EMOJI_TOGGLE);
    g_evPinClip      = CreateCrossIlEventW(EV_PIN_CLIP);
    g_evOcrClip      = CreateCrossIlEventW(EV_OCR_CLIP);
    g_evStop         = CreateCrossIlEventW(EV_CTRL_STOP);
    g_evExtRefresh   = CreateEventW(NULL, FALSE, FALSE, NULL);
    for (int i = 0; i < 7; i++) {
        g_evCtrlPage[i] = CreateCrossIlEventW(g_evCtrlPageNames[i]);
    }

    // Register window classes
    WNDCLASSEXW wc;
    ZeroMemory(&wc, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);

    wc.lpfnWndProc = TopBarProc;
    wc.lpszClassName = L"OmarchyTopBarWnd";
    wc.hbrBackground = NULL;
    RegisterClassExW(&wc);

    wc.lpfnWndProc = ControlProc;
    wc.lpszClassName = L"OmarchyControlWnd";
    RegisterClassExW(&wc);

    wc.lpfnWndProc = ExposeProc;
    wc.lpszClassName = L"OmarchyExposeWnd";
    RegisterClassExW(&wc);

    wc.lpfnWndProc = TermProc;
    wc.lpszClassName = L"OmarchyTermWnd";
    RegisterClassExW(&wc);

    wc.lpfnWndProc = ProcMonProc;
    wc.lpszClassName = L"OmarchyProcMonWnd";
    RegisterClassExW(&wc);

    wc.lpfnWndProc = QuickProc;
    wc.lpszClassName = L"OmarchyQuickWnd";
    RegisterClassExW(&wc);

    wc.lpfnWndProc = MediaProc;
    wc.lpszClassName = L"OmarchyMediaWnd";
    RegisterClassExW(&wc);

    wc.lpfnWndProc = BatteryProc;
    wc.lpszClassName = L"OmarchyBatteryWnd";
    RegisterClassExW(&wc);

    wc.lpfnWndProc = ClipProc;
    wc.lpszClassName = L"OmarchyClipWnd";
    RegisterClassExW(&wc);

    wc.lpfnWndProc = EmojiProc;
    wc.lpszClassName = L"OmarchyEmojiWnd";
    RegisterClassExW(&wc);

    wc.lpfnWndProc = PinProc;
    wc.lpszClassName = L"OmarchyPinWnd";
    wc.style = CS_DBLCLKS;
    RegisterClassExW(&wc);
    wc.style = 0;

    wc.lpfnWndProc = ToastProc;
    wc.lpszClassName = L"OmarchyToastWnd";
    RegisterClassExW(&wc);

    wc.lpfnWndProc = CalendarProc;
    wc.lpszClassName = L"OmarchyCalWnd";
    RegisterClassExW(&wc);

    // Create TopBar (WS_EX_TOPMOST so it stays on top of windows)
    int sw = GetSystemMetrics(SM_CXSCREEN);
    g_hwndBar = CreateWindowExW(
        WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TOPMOST,
        L"OmarchyTopBarWnd", L"TopBar",
        WS_POPUP | WS_VISIBLE,
        0, 0, sw, g_barHeight,
        NULL, NULL, hInst, NULL);

    // Create Control popup (hidden)
    g_hwndCtrl = CreateWindowExW(
        WS_EX_TOOLWINDOW | WS_EX_TOPMOST,
        L"OmarchyControlWnd", L"T480s Control",
        WS_POPUP,
        0, 0, Px(340), Px(340),
        NULL, NULL, hInst, NULL);

    // Create Expose overlay (hidden)
    g_hwndExpose = CreateWindowExW(
        WS_EX_TOOLWINDOW | WS_EX_TOPMOST,
        L"OmarchyExposeWnd", L"Expose",
        WS_POPUP | WS_CLIPCHILDREN,
        0, 0, Px(460), Px(500),
        NULL, NULL, hInst, NULL);

    // Create Terminal Switcher popup (hidden)
    g_hwndTerm = CreateWindowExW(
        WS_EX_TOOLWINDOW | WS_EX_TOPMOST,
        L"OmarchyTermWnd", L"Terminal Switcher",
        WS_POPUP,
        0, 0, Px(340), Px(300),
        NULL, NULL, hInst, NULL);

    // Create Process Monitor popup (hidden, 0 overhead when closed)
    g_hwndProcMon = CreateWindowExW(
        WS_EX_TOOLWINDOW | WS_EX_TOPMOST,
        L"OmarchyProcMonWnd", L"Process Monitor",
        WS_POPUP,
        0, 0, Px(340), Px(370),
        NULL, NULL, hInst, NULL);

    // Create Quick Flyout popup (Audio / Media / Net & WARP — hidden, 0 timer when closed)
    g_hwndQuick = CreateWindowExW(
        WS_EX_TOOLWINDOW | WS_EX_TOPMOST,
        L"OmarchyQuickWnd", L"Quick Controls",
        WS_POPUP,
        0, 0, Px(288), Px(236),
        NULL, NULL, hInst, NULL);

    // Battery, Clipboard, Emoji, Pin, Toast, and Calendar windows are lazy-created
    // on first use so startup avoids loading MSCTF / textinputframework / extra handles.

    AddTrayIcon(g_hwndBar);
    g_kbHook = SetWindowsHookExW(WH_KEYBOARD_LL, LowLevelKeyboardProc, hInst, 0);

    // One-shot initial Network / WARP status fetch (exits immediately, 0 idle thread)
    RefreshNetAndWarpAsync();
    // One-shot initial SMTC media status fetch (exits immediately, 0 idle thread)
    RefreshMediaAsync();

    g_evThread = CreateThread(NULL, 128 * 1024, EventThreadProc, NULL, STACK_SIZE_PARAM_IS_A_RESERVATION, NULL);
    g_wsThread = CreateThread(NULL, 128 * 1024, WsThreadProc, NULL, STACK_SIZE_PARAM_IS_A_RESERVATION, NULL);
    if (g_extCount > 0) {
        g_extThread = CreateThread(NULL, 128 * 1024, ExtThreadProc, NULL, STACK_SIZE_PARAM_IS_A_RESERVATION, NULL);
    }

    if (optToggleCtrl) ShowControl();
    else if (optToggleExp) ShowExpose(0);
    else if (optToggleTerm) ShowTermSwitcher();
    else if (optToggleBat) ShowBatteryFlyout();
    else if (optToggleClip) ShowClipboardPicker();
    else if (optToggleEmoji) ShowEmojiPicker();
    else if (optPinClip) PinClipboardImage();
    else if (optOcrClip) OcrClipboardImage();

    TrimWorkingSet();

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (g_kbHook) { UnhookWindowsHookEx(g_kbHook); g_kbHook = NULL; }
    InterlockedExchange(&g_running, 0);
    if (g_evStop) SetEvent(g_evStop);
    if (g_evExtRefresh) SetEvent(g_evExtRefresh);
    if (g_evThread) { WaitForSingleObject(g_evThread, 500); CloseHandle(g_evThread); }
    if (g_wsThread) { WaitForSingleObject(g_wsThread, 500); CloseHandle(g_wsThread); }
    if (g_extThread) { WaitForSingleObject(g_extThread, 500); CloseHandle(g_extThread); }

    if (g_evCtrlToggle) CloseHandle(g_evCtrlToggle);
    if (g_evExposeToggle) CloseHandle(g_evExposeToggle);
    if (g_evTermToggle) CloseHandle(g_evTermToggle);
    if (g_evBatToggle) CloseHandle(g_evBatToggle);
    if (g_evClipToggle) CloseHandle(g_evClipToggle);
    if (g_evEmojiToggle) CloseHandle(g_evEmojiToggle);
    if (g_evPinClip) CloseHandle(g_evPinClip);
    if (g_evOcrClip) CloseHandle(g_evOcrClip);
    if (g_evStop) CloseHandle(g_evStop);
    if (g_evExtRefresh) CloseHandle(g_evExtRefresh);
    for (int i = 0; i < 7; i++) {
        if (g_evCtrlPage[i]) CloseHandle(g_evCtrlPage[i]);
    }

    FreeGdiResources();
    DeleteCriticalSection(&g_stateLock);
    DeleteCriticalSection(&g_wsSockLock);
    DeleteCriticalSection(&g_expLock);
    DeleteCriticalSection(&g_extLock);
    DeleteCriticalSection(&g_netLock);
    DeleteCriticalSection(&g_mediaLock);
    if (g_comInited) CoUninitialize();
    CloseHandle(hMutex);
    return 0;
}
