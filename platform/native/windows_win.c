// Windows: the open windows of every app, for the screen that switches to one, chosen as Alt and Tab chooses them.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <dwmapi.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

uint32_t orlok_windows_able(void) { return 1; }

// Writes `text` as UTF-8 into `out`, with tabs and line breaks made spaces.
static void utf8_of(const wchar_t *text, char *out, int room) {
    int n = WideCharToMultiByte(CP_UTF8, 0, text, -1, out, room, NULL, NULL);
    if (n <= 0) out[0] = 0;
    for (char *c = out; *c; c++) if (*c == '\t' || *c == '\n' || *c == '\r') *c = ' ';
}

// The app's name: the description in its program file, or the file's name without ".exe".
static void app_name(DWORD pid, char *out, int room) {
    out[0] = 0;
    HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!p) return;
    wchar_t path[MAX_PATH * 2];
    DWORD len = MAX_PATH * 2;
    if (QueryFullProcessImageNameW(p, 0, path, &len)) {
        wchar_t *name = wcsrchr(path, L'\\');
        name = name ? name + 1 : path;
        wchar_t *dot = wcsrchr(name, L'.');
        if (dot && !_wcsicmp(dot, L".exe")) *dot = 0;
        utf8_of(name, out, room);
    }
    CloseHandle(p);
}

// The rule of Alt and Tab: a window stands for itself only if it is the last active popup of its owner chain.
static BOOL alt_tab_window(HWND w) {
    if (!IsWindowVisible(w) || GetWindowTextLengthW(w) == 0) return FALSE;
    if (GetWindowLongPtrW(w, GWL_EXSTYLE) & WS_EX_TOOLWINDOW) return FALSE;
    DWORD cloaked = 0;
    if (SUCCEEDED(DwmGetWindowAttribute(w, DWMWA_CLOAKED, &cloaked, sizeof cloaked)) && cloaked) return FALSE;
    HWND walk = GetAncestor(w, GA_ROOTOWNER), seen = NULL;
    while (walk != seen) {
        seen = walk;
        HWND popup = GetLastActivePopup(walk);
        if (IsWindowVisible(popup)) break;
        walk = popup;
    }
    return walk == w;
}

typedef struct { uint8_t *out; uint64_t room, used, rank; DWORD own; } Listing;

static BOOL CALLBACK each(HWND w, LPARAM data) {
    Listing *l = (Listing *)data;
    if (!alt_tab_window(w)) return TRUE;
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    wchar_t wide[512];
    GetWindowTextW(w, wide, 512);
    char title[1024], app[512], line[1700];
    utf8_of(wide, title, sizeof title);
    // The launcher is not a window to switch to. Its settings are.
    if (pid == l->own && (!strcmp(title, "Orlok") || !strcmp(title, "Orlok Notice"))) return TRUE;
    app_name(pid, app, sizeof app);
    int len = snprintf(line, sizeof line, "%llu\t%lu\t%d\t%llu\t%s\t%s\n", (unsigned long long)(uintptr_t)w, (unsigned long)pid, IsIconic(w) ? 1 : 0, (unsigned long long)l->rank++, app, title);
    if (len < 0) return TRUE;
    if (l->used + (uint64_t)len <= l->room) memcpy(l->out + l->used, line, (size_t)len);
    l->used += (uint64_t)len;
    return TRUE;
}

// Every window that Alt and Tab shows, from the front back: one line each, its number, its process, 1 when
// minimised, its place from the front, the app's name and the title, apart by tabs. Answers how many bytes that is,
// and writes them only when they all fit.
uint64_t orlok_window_list(uint8_t *out, uint64_t room) {
    Listing l = { out, room, 0, 0, GetCurrentProcessId() };
    EnumWindows(each, (LPARAM)&l);
    return l.used;
}

// Brings it to the front, out of the taskbar too. Orlok is in front, so the system lets it give the front away.
uint32_t orlok_window_raise(uint64_t handle, uint64_t pid) {
    (void)pid;
    HWND w = (HWND)(uintptr_t)handle;
    if (!IsWindow(w)) return 0;
    if (IsIconic(w)) ShowWindow(w, SW_RESTORE);
    AllowSetForegroundWindow(ASFW_ANY);
    if (!SetForegroundWindow(w)) {
        // The keys of the thread in front are shared for a moment, which lets the window take the front.
        DWORD front = GetWindowThreadProcessId(GetForegroundWindow(), NULL), mine = GetCurrentThreadId();
        AttachThreadInput(mine, front, TRUE);
        BringWindowToTop(w);
        SetForegroundWindow(w);
        AttachThreadInput(mine, front, FALSE);
    }
    return 1;
}

uint32_t orlok_window_minimize(uint64_t handle) {
    HWND w = (HWND)(uintptr_t)handle;
    if (!IsWindow(w)) return 0;
    PostMessageW(w, WM_SYSCOMMAND, SC_MINIMIZE, 0);
    return 1;
}

// As its close button: the app may still ask about what is not saved.
uint32_t orlok_window_close(uint64_t handle) {
    HWND w = (HWND)(uintptr_t)handle;
    if (!IsWindow(w)) return 0;
    PostMessageW(w, WM_CLOSE, 0, 0);
    return 1;
}

uint32_t orlok_app_hide(uint64_t pid) { (void)pid; return 0; }
void orlok_windows_allow(void) { }

// The modifier keys held now: 1 Shift, 2 Control, 4 Alt, 8 the Windows key.
uint32_t orlok_mods_held(void) {
    uint32_t held = 0;
    if (GetAsyncKeyState(VK_SHIFT) & 0x8000) held |= 1;
    if (GetAsyncKeyState(VK_CONTROL) & 0x8000) held |= 2;
    if (GetAsyncKeyState(VK_MENU) & 0x8000) held |= 4;
    if ((GetAsyncKeyState(VK_LWIN) | GetAsyncKeyState(VK_RWIN)) & 0x8000) held |= 8;
    return held;
}

// ---- Moving the window in front ----
// Places are in pixels from the top left of the main display, the window's as it shows, without the borders that
// Windows keeps around it unseen for resizing. Each call counts in real pixels whatever the display's scale.

uint32_t orlok_window_moves_able(void) { return 1; }

static RECT seen_rect(HWND w) {
    RECT r = {0};
    if (FAILED(DwmGetWindowAttribute(w, DWMWA_EXTENDED_FRAME_BOUNDS, &r, sizeof r))) GetWindowRect(w, &r);
    return r;
}

typedef struct { char *text; int n, room; } display_list;

static BOOL CALLBACK add_display(HMONITOR m, HDC dc, LPRECT unused, LPARAM data) {
    (void)dc; (void)unused;
    display_list *l = (display_list *)data;
    MONITORINFOEXW info = {.cbSize = sizeof info};
    if (!GetMonitorInfoW(m, (MONITORINFO *)&info) || l->n > l->room - 128) return TRUE;
    // A number from the display's device name, so that it is the same from one press to the next.
    uint32_t id = 2166136261u;
    for (const wchar_t *c = info.szDevice; *c; c++) id = (id ^ (uint32_t)*c) * 16777619u;
    RECT s = info.rcMonitor, v = info.rcWork;
    l->n += snprintf(l->text + l->n, (size_t)(l->room - l->n), "%u\t%ld\t%ld\t%ld\t%ld\t%ld\t%ld\t%ld\t%ld\n", id ? id : 1, s.left, s.top, s.right - s.left, s.bottom - s.top, v.left, v.top, v.right - v.left, v.bottom - v.top);
    return TRUE;
}

// The window in front, then each display with the part of it the taskbar leaves free, as the Linux one answers.
uint64_t orlok_front_window(uint8_t *out, uint64_t room) {
    DPI_AWARENESS_CONTEXT was = SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    HWND w = GetForegroundWindow();
    DWORD pid = 0;
    if (w) GetWindowThreadProcessId(w, &pid);
    if (!w || pid == GetCurrentProcessId() || !IsWindowVisible(w) || w == GetShellWindow()) { SetThreadDpiAwarenessContext(was); return 0; }
    char text[4096];
    RECT f = seen_rect(w);
    display_list l = {text, 0, (int)sizeof text};
    l.n = snprintf(text, sizeof text, "%llu\t%ld\t%ld\t%ld\t%ld\t0\n", (unsigned long long)(uintptr_t)w, f.left, f.top, f.right - f.left, f.bottom - f.top);
    EnumDisplayMonitors(NULL, NULL, add_display, (LPARAM)&l);
    SetThreadDpiAwarenessContext(was);
    if ((uint64_t)l.n <= room) memcpy(out, text, (size_t)l.n);
    return (uint64_t)l.n;
}

// Takes a window out of maximized and puts what shows of it there.
uint32_t orlok_window_place(uint64_t handle, int64_t x, int64_t y, int64_t w, int64_t h) {
    HWND win = (HWND)(uintptr_t)handle;
    if (!IsWindow(win) || w <= 0 || h <= 0) return 0;
    DPI_AWARENESS_CONTEXT was = SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if (IsZoomed(win) || IsIconic(win)) ShowWindow(win, SW_RESTORE);
    // The borders are set again after each move: a move to a display of another scale changes them.
    for (int pass = 0; pass < 2; pass++) {
        RECT all, seen = seen_rect(win);
        GetWindowRect(win, &all);
        long left = seen.left - all.left, top = seen.top - all.top, right = all.right - seen.right, bottom = all.bottom - seen.bottom;
        SetWindowPos(win, NULL, (int)x - left, (int)y - top, (int)w + left + right, (int)h + top + bottom, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
        RECT now = seen_rect(win);
        if (now.left == x && now.top == y && now.right - now.left == w && now.bottom - now.top == h) break;
    }
    SetThreadDpiAwarenessContext(was);
    return 1;
}

// Windows has no full screen of its own that one app can ask of another's window: each app makes its own.
uint32_t orlok_window_full_able(void) { return 0; }
uint32_t orlok_window_fullscreen(uint64_t handle, uint32_t on) { (void)handle; (void)on; return 0; }

// Any window of the last list, as the measuring tool in spikes/ moves them.
uint32_t orlok_window_place_listed(uint64_t handle, uint64_t pid, int64_t x, int64_t y, int64_t w, int64_t h) { (void)pid; return orlok_window_place(handle, x, y, w, h); }

// Tiling (#65) comes to this system in a later pull request: nothing is reported or watched yet.
uint64_t orlok_tiling_report(uint8_t *out, uint64_t room) { (void)out; (void)room; return 0; }
uint32_t orlok_tiling_watch(uint32_t on) { (void)on; return 0; }
uint32_t orlok_tiling_border(int64_t x, int64_t y, int64_t w, int64_t h, uint32_t width, uint32_t rgb) { (void)x; (void)y; (void)w; (void)h; (void)width; (void)rgb; return 0; }
