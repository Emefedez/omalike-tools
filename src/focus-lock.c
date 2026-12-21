// focus-lock.c — Native Win32 C multi-window Focus Lock (Tokyo Night, zero CLR, <5 ms open)
// Usage:
//   focus-lock.exe [prompt]   Open multi-window picker & duration selector
//   focus-lock.exe stop       Restore minimized windows and clear active lock
//
// Compile (MSVC):
//   cl /nologo /O2 /MD /W3 /D_CRT_SECURE_NO_WARNINGS /Fe:focus-lock.exe focus-lock.c /link /SUBSYSTEM:WINDOWS user32.lib gdi32.lib shell32.lib advapi32.lib

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>

#define MAX_LOCK_WINS 128
#define MAX_SAVED_HWNDS 128

// Tokyo Night palette
#define COL_BG      RGB(0x1a, 0x1b, 0x26)
#define COL_CARD    RGB(0x24, 0x28, 0x3b)
#define COL_HOVER   RGB(0x29, 0x2e, 0x42)
#define COL_SEL     RGB(0x2e, 0x3c, 0x64)
#define COL_BORDER  RGB(0x3b, 0x42, 0x61)
#define COL_ACCENT  RGB(0x7a, 0xa2, 0xf7)
#define COL_CYAN    RGB(0x7d, 0xcf, 0xff)
#define COL_FG      RGB(0xc0, 0xca, 0xf5)
#define COL_MUTED   RGB(0x56, 0x5f, 0x89)
#define COL_RED     RGB(0xf7, 0x76, 0x8e)

typedef struct {
    HWND hwnd;
    wchar_t title[128];
    wchar_t proc[48];
    int checked;
} WinEntry;

static WinEntry g_wins[MAX_LOCK_WINS];
static int g_winCount = 0;
static int g_selIdx = 0;
static int g_hoverIdx = -1;
static int g_durMins = 25;
static const int g_durs[4] = { 15, 25, 45, 60 };
static int g_dpi = 96;
static int g_scroll = 0;

static RECT g_rcDur[4];
static RECT g_rcLockBtn;
static RECT g_rcCancelBtn;
static RECT g_rcAllBtn;
static RECT g_rcNoneBtn;

static HFONT g_fontUi = NULL, g_fontTitle = NULL, g_fontSub = NULL;
static int g_cyUi = 14, g_cySub = 13, g_cyTitle = 17;
static HBRUSH g_brBg = NULL, g_brCard = NULL;
static HPEN g_penAccent = NULL;

// Persistent backbuffer (zero CreateCompatibleDC/Bitmap churn per paint)
static HDC g_bbDc = NULL;
static HBITMAP g_bbBmp = NULL;
static HBITMAP g_bbOldBmp = NULL;
static int g_bbW = 0, g_bbH = 0;

static HDC EnsureBackBuf(HDC hdcOut, int w, int h) {
    if (w <= 0 || h <= 0) return NULL;
    if (g_bbDc && g_bbBmp && g_bbW == w && g_bbH == h) return g_bbDc;
    if (g_bbDc) {
        if (g_bbOldBmp) SelectObject(g_bbDc, g_bbOldBmp);
        if (g_bbBmp) DeleteObject(g_bbBmp);
        g_bbBmp = NULL;
        g_bbOldBmp = NULL;
    } else {
        g_bbDc = CreateCompatibleDC(hdcOut);
        if (!g_bbDc) return NULL;
    }
    g_bbBmp = CreateCompatibleBitmap(hdcOut, w, h);
    if (!g_bbBmp) return NULL;
    g_bbOldBmp = (HBITMAP)SelectObject(g_bbDc, g_bbBmp);
    g_bbW = w;
    g_bbH = h;
    return g_bbDc;
}

static void FreeBackBuf(void) {
    if (g_bbDc) {
        if (g_bbOldBmp) SelectObject(g_bbDc, g_bbOldBmp);
        if (g_bbBmp) DeleteObject(g_bbBmp);
        DeleteDC(g_bbDc);
    }
    g_bbDc = NULL; g_bbBmp = NULL; g_bbOldBmp = NULL;
    g_bbW = 0; g_bbH = 0;
}

static int Px(int v) { return MulDiv(v, g_dpi, 96); }

static void GetStateDir(wchar_t* out, int cap) {
    const wchar_t* home = _wgetenv(L"USERPROFILE");
    if (!home) home = L".";
    wsprintfW(out, L"%s\\.local\\state\\omarchy-focus-lock", home);
    CreateDirectoryW(out, NULL);
}

static void GetStateFile(wchar_t* out, int cap, const wchar_t* name) {
    wchar_t dir[MAX_PATH];
    GetStateDir(dir, MAX_PATH);
    wsprintfW(out, L"%s\\%s", dir, name);
}

static int IsExcludedProc(const wchar_t* name) {
    static const wchar_t* skip[] = {
        L"omarchy-shell.exe", L"topbar.exe", L"control.exe", L"expose.exe",
        L"focus-lock.exe", L"explorer.exe", L"TextInputHost.exe",
        L"ShellExperienceHost.exe", L"StartMenuExperienceHost.exe",
        L"SearchHost.exe", L"ApplicationFrameHost.exe", L"TPFanControl.exe", NULL
    };
    for (int i = 0; skip[i]; i++) {
        if (_wcsicmp(name, skip[i]) == 0) return 1;
    }
    return 0;
}

static BOOL CALLBACK EnumWinsCb(HWND hwnd, LPARAM lp) {
    (void)lp;
    if (g_winCount >= MAX_LOCK_WINS) return FALSE;
    if (!IsWindowVisible(hwnd) || IsIconic(hwnd)) return TRUE;
    LONG ex = GetWindowLongW(hwnd, GWL_EXSTYLE);
    if (ex & WS_EX_TOOLWINDOW) return TRUE;
    if (GetWindow(hwnd, GW_OWNER) != NULL) return TRUE;

    wchar_t title[128] = {0};
    int tlen = GetWindowTextW(hwnd, title, 128);
    if (tlen <= 0) return TRUE;

    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    wchar_t procName[48] = L"app";
    if (pid > 4) {
        HANDLE hp = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (hp) {
            wchar_t path[MAX_PATH];
            DWORD sz = MAX_PATH;
            if (QueryFullProcessImageNameW(hp, 0, path, &sz)) {
                wchar_t* sl = wcsrchr(path, L'\\');
                lstrcpynW(procName, sl ? sl + 1 : path, 48);
            }
            CloseHandle(hp);
        }
    }
    if (IsExcludedProc(procName)) return TRUE;

    // Strip .exe suffix for cleaner display
    wchar_t* dot = wcsrchr(procName, L'.');
    if (dot && _wcsicmp(dot, L".exe") == 0) *dot = L'\0';

    WinEntry* e = &g_wins[g_winCount++];
    e->hwnd = hwnd;
    lstrcpynW(e->title, title, 128);
    lstrcpynW(e->proc, procName, 48);
    e->checked = 0;
    return TRUE;
}

static void StopFocusLock(void) {
    wchar_t savedPath[MAX_PATH], activePath[MAX_PATH];
    GetStateFile(savedPath, MAX_PATH, L"minimized.txt");
    GetStateFile(activePath, MAX_PATH, L"active");

    FILE* f = _wfopen(savedPath, L"r");
    if (f) {
        unsigned long long val = 0;
        while (fscanf(f, "%llu", &val) == 1) {
            HWND hw = (HWND)(ULONG_PTR)val;
            if (IsWindow(hw) && IsIconic(hw)) {
                ShowWindow(hw, SW_RESTORE);
            }
        }
        fclose(f);
    }
    DeleteFileW(savedPath);
    DeleteFileW(activePath);
}

static void ApplyFocusLock(void) {
    int checkedCount = 0;
    for (int i = 0; i < g_winCount; i++) {
        if (g_wins[i].checked) checkedCount++;
    }
    if (checkedCount == 0) return;

    wchar_t savedPath[MAX_PATH], activePath[MAX_PATH];
    GetStateFile(savedPath, MAX_PATH, L"minimized.txt");
    GetStateFile(activePath, MAX_PATH, L"active");

    FILE* fs = _wfopen(savedPath, L"w");
    HWND firstKeep = NULL;
    for (int i = 0; i < g_winCount; i++) {
        if (g_wins[i].checked) {
            if (!firstKeep) firstKeep = g_wins[i].hwnd;
        } else {
            if (IsWindow(g_wins[i].hwnd) && !IsIconic(g_wins[i].hwnd)) {
                if (fs) fprintf(fs, "%llu\n", (unsigned long long)(ULONG_PTR)g_wins[i].hwnd);
                ShowWindow(g_wins[i].hwnd, SW_MINIMIZE);
            }
        }
    }
    if (fs) fclose(fs);

    FILE* fa = _wfopen(activePath, L"w");
    if (fa) {
        fprintf(fa, "mins=%d\nkept=%d\n", g_durMins, checkedCount);
        fclose(fa);
    }
    if (firstKeep && IsWindow(firstKeep)) {
        SetForegroundWindow(firstKeep);
    }
}

static int RowTopY(void) { return Px(82); }
static int RowHeight(void) { return Px(32); }
static int VisibleRows(const RECT* rc) {
    int avail = rc->bottom - RowTopY() - Px(54);
    int rows = avail / RowHeight();
    return rows < 1 ? 1 : rows;
}

static void DrawRound(HDC hdc, const RECT* rc, int r, COLORREF fill, COLORREF border) {
    HBRUSH obr = (HBRUSH)SelectObject(hdc, GetStockObject(DC_BRUSH));
    HPEN op = (HPEN)SelectObject(hdc, GetStockObject(DC_PEN));
    SetDCBrushColor(hdc, fill);
    SetDCPenColor(hdc, border);
    RoundRect(hdc, rc->left, rc->top, rc->right, rc->bottom, r, r);
    SelectObject(hdc, op);
    SelectObject(hdc, obr);
}

static void FocusRowRect(int idx, const RECT* rc, RECT* out) {
    int visIdx = idx - g_scroll;
    int pad = Px(14);
    int ry = RowTopY();
    int rh = RowHeight();
    out->left = pad;
    out->top = ry + visIdx * rh;
    out->right = rc->right - pad;
    out->bottom = ry + (visIdx + 1) * rh - Px(2);
}

static void InvalidateFocusRow(HWND hwnd, int idx) {
    if (idx < g_scroll || idx >= g_winCount) return;
    RECT rc; GetClientRect(hwnd, &rc);
    if (idx >= g_scroll + VisibleRows(&rc)) return;
    RECT rr; FocusRowRect(idx, &rc, &rr);
    InvalidateRect(hwnd, &rr, FALSE);
}

static void InvalidateFocusFooterBtn(HWND hwnd) {
    if (g_rcLockBtn.right > g_rcLockBtn.left)
        InvalidateRect(hwnd, &g_rcLockBtn, FALSE);
}

static void PaintPicker(HWND hwnd, HDC hdcOut, const RECT* dirtyIn) {
    RECT rc;
    GetClientRect(hwnd, &rc);
    int w = rc.right, h = rc.bottom;
    RECT dirty = (dirtyIn && dirtyIn->right > dirtyIn->left && dirtyIn->bottom > dirtyIn->top) ? *dirtyIn : rc;
    int fullPaint = (dirty.left <= 0 && dirty.top <= 0 && dirty.right >= w && dirty.bottom >= h);
    HDC hdc = EnsureBackBuf(hdcOut, w, h);
    if (!hdc) return;

    FillRect(hdc, fullPaint ? &rc : &dirty, g_brBg);
    if (fullPaint) {
        HPEN op = (HPEN)SelectObject(hdc, g_penAccent);
        HBRUSH obr = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
        Rectangle(hdc, 0, 0, w, h);
        SelectObject(hdc, obr);
        SelectObject(hdc, op);
    }

    SetBkMode(hdc, TRANSPARENT);
    int pad = Px(14);
    int yBar = Px(42);
    int ry = RowTopY();
    int rh = RowHeight();
    int yFoot = h - Px(42);

    // Header
    if (dirty.top < Px(36)) {
        SelectObject(hdc, g_fontTitle);
        SetTextColor(hdc, COL_ACCENT);
        RECT rHdr = { pad, Px(10), w - pad, Px(34) };
        ExtTextOutW(hdc, rHdr.left, rHdr.top + ((rHdr.bottom - rHdr.top) - g_cyTitle) / 2, ETO_CLIPPED, &rHdr,
                    L"Focus Lock  (pick windows to keep)", 34, NULL);
    }

    // Duration pills + All / None
    if (dirty.top < yBar + Px(28) && dirty.bottom > yBar) {
        int x = pad;
        SelectObject(hdc, g_fontSub);
        for (int i = 0; i < 4; i++) {
            wchar_t lbl[16];
            wsprintfW(lbl, L"%dm", g_durs[i]);
            RECT br = { x, yBar, x + Px(48), yBar + Px(26) };
            g_rcDur[i] = br;
            int act = (g_durMins == g_durs[i]);
            DrawRound(hdc, &br, Px(6), act ? COL_ACCENT : COL_CARD, act ? COL_ACCENT : COL_BORDER);
            SetTextColor(hdc, act ? COL_BG : COL_FG);
            DrawTextW(hdc, lbl, -1, &br, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            x += Px(54);
        }
        g_rcNoneBtn = (RECT){ w - pad - Px(56), yBar, w - pad, yBar + Px(26) };
        g_rcAllBtn  = (RECT){ g_rcNoneBtn.left - Px(6) - Px(46), yBar, g_rcNoneBtn.left - Px(6), yBar + Px(26) };
        DrawRound(hdc, &g_rcAllBtn, Px(6), COL_CARD, COL_BORDER);
        SetTextColor(hdc, COL_CYAN);
        DrawTextW(hdc, L"All", -1, &g_rcAllBtn, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        DrawRound(hdc, &g_rcNoneBtn, Px(6), COL_CARD, COL_BORDER);
        SetTextColor(hdc, COL_MUTED);
        DrawTextW(hdc, L"None", -1, &g_rcNoneBtn, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    // Window list (only rows intersecting dirty rect!)
    int vis = VisibleRows(&rc);
    if (dirty.bottom > ry && dirty.top < ry + vis * rh) {
        for (int i = 0; i < vis && (g_scroll + i) < g_winCount; i++) {
            int idx = g_scroll + i;
            RECT rr = { pad, ry + i * rh, w - pad, ry + (i + 1) * rh - Px(2) };
            if (rr.bottom <= dirty.top || rr.top >= dirty.bottom) continue;
            WinEntry* e = &g_wins[idx];
            COLORREF bg = (idx == g_selIdx) ? COL_SEL : ((idx == g_hoverIdx) ? COL_HOVER : COL_CARD);
            DrawRound(hdc, &rr, Px(5), bg, e->checked ? COL_ACCENT : COL_BORDER);

            RECT cb = { rr.left + Px(8), rr.top + Px(6), rr.left + Px(24), rr.bottom - Px(6) };
            DrawRound(hdc, &cb, Px(4), e->checked ? COL_ACCENT : COL_BG, e->checked ? COL_ACCENT : COL_MUTED);
            if (e->checked) {
                SelectObject(hdc, g_fontSub);
                SetTextColor(hdc, COL_BG);
                ExtTextOutW(hdc, cb.left + Px(5), cb.top + ((cb.bottom - cb.top) - g_cySub) / 2, ETO_CLIPPED, &cb, L"x", 1, NULL);
            }

            SelectObject(hdc, g_fontSub);
            SetTextColor(hdc, COL_CYAN);
            RECT rp = { cb.right + Px(8), rr.top, cb.right + Px(108), rr.bottom };
            ExtTextOutW(hdc, rp.left, rp.top + ((rp.bottom - rp.top) - g_cySub) / 2, ETO_CLIPPED, &rp, e->proc, lstrlenW(e->proc), NULL);

            SelectObject(hdc, g_fontUi);
            SetTextColor(hdc, e->checked ? COL_FG : RGB(0xa9, 0xb1, 0xd6));
            RECT rt = { rp.right + Px(6), rr.top, rr.right - Px(8), rr.bottom };
            ExtTextOutW(hdc, rt.left, rt.top + ((rt.bottom - rt.top) - g_cyUi) / 2, ETO_CLIPPED, &rt, e->title, lstrlenW(e->title), NULL);
        }
    }

    // Bottom action bar
    if (dirty.bottom > yFoot) {
        int checkedCnt = 0;
        for (int i = 0; i < g_winCount; i++) if (g_wins[i].checked) checkedCnt++;
        g_rcLockBtn   = (RECT){ w - pad - Px(128), yFoot, w - pad, yFoot + Px(30) };
        g_rcCancelBtn = (RECT){ g_rcLockBtn.left - Px(8) - Px(76), yFoot, g_rcLockBtn.left - Px(8), yFoot + Px(30) };

        DrawRound(hdc, &g_rcCancelBtn, Px(6), COL_CARD, COL_BORDER);
        SelectObject(hdc, g_fontSub);
        SetTextColor(hdc, COL_MUTED);
        DrawTextW(hdc, L"Cancel", -1, &g_rcCancelBtn, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        DrawRound(hdc, &g_rcLockBtn, Px(6), checkedCnt > 0 ? COL_ACCENT : COL_CARD, checkedCnt > 0 ? COL_ACCENT : COL_BORDER);
        SetTextColor(hdc, checkedCnt > 0 ? COL_BG : COL_MUTED);
        wchar_t lockLbl[32];
        wsprintfW(lockLbl, L"Lock %d (%dm)", checkedCnt, g_durMins);
        DrawTextW(hdc, lockLbl, -1, &g_rcLockBtn, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        RECT rHint = { pad, yFoot, g_rcCancelBtn.left - Px(8), yFoot + Px(30) };
        SetTextColor(hdc, COL_MUTED);
        ExtTextOutW(hdc, rHint.left, rHint.top + ((rHint.bottom - rHint.top) - g_cySub) / 2, ETO_CLIPPED, &rHint,
                    L"Space/Click toggle  Enter lock  Esc cancel", 42, NULL);
    }

    BitBlt(hdcOut, dirty.left, dirty.top, dirty.right - dirty.left, dirty.bottom - dirty.top,
           hdc, dirty.left, dirty.top, SRCCOPY);
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            PaintPicker(hwnd, hdc, &ps.rcPaint);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_MOUSEMOVE: {
            POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
            RECT rc; GetClientRect(hwnd, &rc);
            int nh = -1;
            if (pt.y >= RowTopY() && pt.y < RowTopY() + VisibleRows(&rc) * RowHeight()) {
                int idx = g_scroll + (pt.y - RowTopY()) / RowHeight();
                if (idx >= 0 && idx < g_winCount) nh = idx;
            }
            if (nh != g_hoverIdx) {
                int old = g_hoverIdx;
                g_hoverIdx = nh;
                InvalidateFocusRow(hwnd, old);
                InvalidateFocusRow(hwnd, nh);
            }
            return 0;
        }
        case WM_MOUSEWHEEL: {
            RECT rc; GetClientRect(hwnd, &rc);
            int vis = VisibleRows(&rc);
            int d = GET_WHEEL_DELTA_WPARAM(wp);
            g_scroll += (d > 0) ? -1 : 1;
            if (g_scroll < 0) g_scroll = 0;
            if (g_scroll > g_winCount - vis) g_scroll = g_winCount - vis;
            if (g_scroll < 0) g_scroll = 0;
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        case WM_LBUTTONDOWN: {
            POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
            for (int i = 0; i < 4; i++) {
                if (PtInRect(&g_rcDur[i], pt)) { g_durMins = g_durs[i]; InvalidateRect(hwnd, NULL, FALSE); return 0; }
            }
            if (PtInRect(&g_rcAllBtn, pt)) {
                for (int i = 0; i < g_winCount; i++) g_wins[i].checked = 1;
                InvalidateRect(hwnd, NULL, FALSE); return 0;
            }
            if (PtInRect(&g_rcNoneBtn, pt)) {
                for (int i = 0; i < g_winCount; i++) g_wins[i].checked = 0;
                InvalidateRect(hwnd, NULL, FALSE); return 0;
            }
            if (PtInRect(&g_rcCancelBtn, pt)) { DestroyWindow(hwnd); return 0; }
            if (PtInRect(&g_rcLockBtn, pt)) { ApplyFocusLock(); DestroyWindow(hwnd); return 0; }
            RECT rc; GetClientRect(hwnd, &rc);
            if (pt.y >= RowTopY() && pt.y < RowTopY() + VisibleRows(&rc) * RowHeight()) {
                int idx = g_scroll + (pt.y - RowTopY()) / RowHeight();
                if (idx >= 0 && idx < g_winCount) {
                    int oldSel = g_selIdx;
                    g_selIdx = idx;
                    g_wins[idx].checked = !g_wins[idx].checked;
                    if (oldSel != idx) InvalidateFocusRow(hwnd, oldSel);
                    InvalidateFocusRow(hwnd, idx);
                    InvalidateFocusFooterBtn(hwnd);
                }
            }
            return 0;
        }
        case WM_KEYDOWN: {
            RECT rc; GetClientRect(hwnd, &rc);
            int vis = VisibleRows(&rc);
            if (wp == VK_ESCAPE) { DestroyWindow(hwnd); return 0; }
            if (wp == VK_RETURN) { ApplyFocusLock(); DestroyWindow(hwnd); return 0; }
            if (wp == VK_SPACE && g_selIdx >= 0 && g_selIdx < g_winCount) {
                g_wins[g_selIdx].checked = !g_wins[g_selIdx].checked;
                InvalidateFocusRow(hwnd, g_selIdx);
                InvalidateFocusFooterBtn(hwnd);
                return 0;
            }
            if (wp == VK_UP && g_winCount > 0) {
                int oldSel = g_selIdx, oldScroll = g_scroll;
                g_selIdx = (g_selIdx > 0) ? g_selIdx - 1 : g_winCount - 1;
                if (g_selIdx < g_scroll) g_scroll = g_selIdx;
                if (g_selIdx >= g_scroll + vis) g_scroll = g_selIdx - vis + 1;
                if (g_scroll != oldScroll) InvalidateRect(hwnd, NULL, FALSE);
                else { InvalidateFocusRow(hwnd, oldSel); InvalidateFocusRow(hwnd, g_selIdx); }
                return 0;
            }
            if (wp == VK_DOWN && g_winCount > 0) {
                int oldSel = g_selIdx, oldScroll = g_scroll;
                g_selIdx = (g_selIdx + 1) % g_winCount;
                if (g_selIdx < g_scroll) g_scroll = g_selIdx;
                if (g_selIdx >= g_scroll + vis) g_scroll = g_selIdx - vis + 1;
                if (g_scroll != oldScroll) InvalidateRect(hwnd, NULL, FALSE);
                else { InvalidateFocusRow(hwnd, oldSel); InvalidateFocusRow(hwnd, g_selIdx); }
                return 0;
            }
            if (wp == 'A') {
                for (int i = 0; i < g_winCount; i++) g_wins[i].checked = 1;
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            return 0;
        }
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE hPrev, LPWSTR lpCmd, int nShow) {
    (void)hPrev; (void)nShow;
    if (lpCmd && _wcsicmp(lpCmd, L"stop") == 0) {
        StopFocusLock();
        return 0;
    }

    SetProcessDPIAware();
    HDC sdc = GetDC(NULL);
    g_dpi = GetDeviceCaps(sdc, LOGPIXELSX);
    ReleaseDC(NULL, sdc);

    EnumWindows(EnumWinsCb, 0);

    g_fontTitle = CreateFontW(-Px(15), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g_fontUi    = CreateFontW(-Px(12), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g_fontSub   = CreateFontW(-Px(11), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    {
        HDC mdc = GetDC(NULL);
        TEXTMETRICW tm;
        HFONT of = (HFONT)SelectObject(mdc, g_fontTitle);
        GetTextMetricsW(mdc, &tm); g_cyTitle = tm.tmHeight;
        SelectObject(mdc, g_fontUi);
        GetTextMetricsW(mdc, &tm); g_cyUi = tm.tmHeight;
        SelectObject(mdc, g_fontSub);
        GetTextMetricsW(mdc, &tm); g_cySub = tm.tmHeight;
        SelectObject(mdc, of);
        ReleaseDC(NULL, mdc);
    }
    g_brBg      = CreateSolidBrush(COL_BG);
    g_brCard    = CreateSolidBrush(COL_CARD);
    g_penAccent = CreatePen(PS_SOLID, 1, COL_ACCENT);

    WNDCLASSEXW wc = { sizeof(wc) };
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.lpszClassName = L"OmalikeFocusLockWnd";
    RegisterClassExW(&wc);

    int w = Px(520);
    int rows = g_winCount > 0 ? g_winCount : 3;
    if (rows > 10) rows = 10;
    int h = RowTopY() + rows * RowHeight() + Px(54);
    RECT wa;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    int x = (wa.left + wa.right - w) / 2;
    int y = (wa.top + wa.bottom - h) / 2;

    HWND hwnd = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
        L"OmalikeFocusLockWnd", L"Focus Lock",
        WS_POPUP | WS_VISIBLE,
        x, y, w, h, NULL, NULL, hInst, NULL);
    SetForegroundWindow(hwnd);
    SetFocus(hwnd);

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    FreeBackBuf();
    DeleteObject(g_fontTitle); DeleteObject(g_fontUi); DeleteObject(g_fontSub);
    DeleteObject(g_brBg); DeleteObject(g_brCard);
    DeleteObject(g_penAccent);
    return 0;
}
