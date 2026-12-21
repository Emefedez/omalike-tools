#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>

// Tiny zero-overhead CLI shim preserving control.exe / expose.exe flags.
// Compile with:
//   zig cc -O2 -mwindows -DMODE_CONTROL shim.c -o control.exe -lshell32
//   zig cc -O2 -mwindows -DMODE_EXPOSE  shim.c -o expose.exe  -lshell32

#ifdef MODE_EXPOSE
#define DEFAULT_EVENT L"Global\\OmarchyExposeToggle"
#define DEFAULT_FLAG  L"--toggle-expose"
#else
#define DEFAULT_EVENT L"Global\\OmarchyControlToggle"
#define DEFAULT_FLAG  L"--toggle-control"
#endif

static void LaunchShell(const wchar_t* flag) {
    wchar_t dir[MAX_PATH];
    DWORD len = GetModuleFileNameW(NULL, dir, MAX_PATH);
    if (!len || len >= MAX_PATH) return;
    wchar_t* slash = wcsrchr(dir, L'\\');
    if (slash) *slash = L'\0';

    wchar_t cmd[MAX_PATH + 64];
    wsprintfW(cmd, L"\"%s\\omarchy-shell.exe\" %s", dir, flag);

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

static void RunHiddenPs(int argc, wchar_t** argv, int startIdx) {
    wchar_t dir[MAX_PATH];
    DWORD len = GetModuleFileNameW(NULL, dir, MAX_PATH);
    if (!len || len >= MAX_PATH) return;
    wchar_t* slash = wcsrchr(dir, L'\\');
    if (slash) *slash = L'\0';

    wchar_t scriptPath[MAX_PATH];
    if (argv[startIdx][0] == L'\\' || (argv[startIdx][0] && argv[startIdx][1] == L':'))
        lstrcpynW(scriptPath, argv[startIdx], MAX_PATH);
    else
        wsprintfW(scriptPath, L"%s\\%s", dir, argv[startIdx]);

    if (GetFileAttributesW(scriptPath) == INVALID_FILE_ATTRIBUTES) return;

    wchar_t cmd[2048];
    wsprintfW(cmd, L"powershell.exe -NoProfile -ExecutionPolicy Bypass -File \"%s\"", scriptPath);
    for (int i = startIdx + 1; i < argc; i++) {
        int cur = lstrlenW(cmd);
        if (cur + lstrlenW(argv[i]) + 8 < 2048) {
            wsprintfW(cmd + cur, L" \"%s\"", argv[i]);
        }
    }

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

static int SignalEvent(const wchar_t* name) {
    HANDLE ev = OpenEventW(EVENT_MODIFY_STATE, FALSE, name);
    if (ev) {
        SetEvent(ev);
        CloseHandle(ev);
        return 1;
    }
    return 0;
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE hPrev, LPWSTR lpCmd, int nShow) {
    (void)hInst; (void)hPrev; (void)lpCmd; (void)nShow;
    int argc = 0;
    wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv) return 1;

    int isStop = 0, isStatus = 0, isDaemon = 0, isToggle = 0;
    for (int i = 1; i < argc; i++) {
        if (lstrcmpiW(argv[i], L"--run-hidden") == 0 && i + 1 < argc) {
            RunHiddenPs(argc, argv, i + 1);
            LocalFree(argv);
            return 0;
        } else if (lstrcmpiW(argv[i], L"--stop") == 0) {
            isStop = 1;
        } else if (lstrcmpiW(argv[i], L"--status") == 0) {
            isStatus = 1;
        } else if (lstrcmpiW(argv[i], L"--daemon") == 0) {
            isDaemon = 1;
        } else if (lstrcmpiW(argv[i], L"--toggle") == 0) {
            isToggle = 1;
        }
    }
    LocalFree(argv);

    if (isStatus) {
        HANDLE ev = OpenEventW(SYNCHRONIZE, FALSE, DEFAULT_EVENT);
        if (ev) { CloseHandle(ev); return 0; }
        return 1;
    }
    if (isStop) {
        SignalEvent(L"Global\\OmarchyControlStop");
        return 0;
    }
    if (isDaemon) {
        // Check if unified shell daemon is already running; if not, launch it.
        HANDLE ev = OpenEventW(SYNCHRONIZE, FALSE, DEFAULT_EVENT);
        if (ev) { CloseHandle(ev); return 0; }
        LaunchShell(L"--daemon");
        return 0;
    }
    if (isToggle || argc == 1) {
        if (!SignalEvent(DEFAULT_EVENT)) {
            LaunchShell(DEFAULT_FLAG);
        }
        return 0;
    }
    return 0;
}
