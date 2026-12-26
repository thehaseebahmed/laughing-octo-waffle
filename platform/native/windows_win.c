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

typedef struct { char *text; int n, room; const char *lead; } display_list;

static BOOL CALLBACK add_display(HMONITOR m, HDC dc, LPRECT unused, LPARAM data) {
    (void)dc; (void)unused;
    display_list *l = (display_list *)data;
    MONITORINFOEXW info = {.cbSize = sizeof info};
    if (!GetMonitorInfoW(m, (MONITORINFO *)&info) || l->n > l->room - 128) return TRUE;
    // A number from the display's device name, so that it is the same from one press to the next.
    uint32_t id = 2166136261u;
    for (const wchar_t *c = info.szDevice; *c; c++) id = (id ^ (uint32_t)*c) * 16777619u;
    RECT s = info.rcMonitor, v = info.rcWork;
    l->n += snprintf(l->text + l->n, (size_t)(l->room - l->n), "%s%u\t%ld\t%ld\t%ld\t%ld\t%ld\t%ld\t%ld\t%ld\n", l->lead ? l->lead : "", id ? id : 1, s.left, s.top, s.right - s.left, s.bottom - s.top, v.left, v.top, v.right - v.left, v.bottom - v.top);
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

// ---- Tiling (#65) ----
// Places are in real pixels, as for moving the window in front: the report and the moves both count per display.

uint32_t orlok_tell(uint32_t number);
enum { WINDOWS_CHANGED = 7, QUIET_MS = 30 };

// 0 normal, 1 dialog (it has an owner), 4 one whose size is fixed (no frame to resize it by).
static int kind_of(HWND w) {
    if (GetWindow(w, GW_OWNER)) return 1;
    if (!(GetWindowLongPtrW(w, GWL_STYLE) & WS_THICKFRAME)) return 4;
    return 0;
}

typedef struct { char *text; int n, room; DWORD own; } tiling_list;

static BOOL CALLBACK tiling_each(HWND w, LPARAM data) {
    tiling_list *l = (tiling_list *)data;
    if (!alt_tab_window(w) || l->n > l->room - 1024) return TRUE;
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    if (pid == l->own) return TRUE;
    char app[512];
    app_name(pid, app, sizeof app);
    RECT f = seen_rect(w);
    l->n += snprintf(l->text + l->n, (size_t)(l->room - l->n), "W\t%llu\t%lu\t%d\t%d\t%ld\t%ld\t%ld\t%ld\t%s\n", (unsigned long long)(uintptr_t)w, (unsigned long)pid, kind_of(w), IsIconic(w) ? 1 : 0, f.left, f.top, f.right - f.left, f.bottom - f.top, app);
    return TRUE;
}

// What tiling needs, as on Linux: the window manager's name, the window in front, every window Alt and Tab shows on
// this virtual desktop (those on others are cloaked), and the displays.
uint64_t orlok_tiling_report(uint8_t *out, uint64_t room) {
    DPI_AWARENESS_CONTEXT was = SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    static char text[1 << 16];
    tiling_list l = { text, 0, (int)sizeof text, GetCurrentProcessId() };
    l.n = snprintf(text, sizeof text, "M\tWindows\nA\t%llu\n", (unsigned long long)(uintptr_t)GetForegroundWindow());
    EnumWindows(tiling_each, (LPARAM)&l);
    display_list d = { text, l.n, (int)sizeof text, "S\t" };
    EnumDisplayMonitors(NULL, NULL, add_display, (LPARAM)&d);
    SetThreadDpiAwarenessContext(was);
    if ((uint64_t)d.n <= room) memcpy(out, text, (size_t)d.n);
    return (uint64_t)d.n;
}

static HANDLE watcher;
static DWORD watcher_id;
static volatile LONG watching;
static UINT_PTR quiet_timer;
static int changed;

static void CALLBACK heard(HWINEVENTHOOK hook, DWORD event, HWND w, LONG object, LONG child, DWORD thread, DWORD at) {
    (void)hook; (void)thread; (void)at;
    if (object != OBJID_WINDOW || child != CHILDID_SELF || !w || GetAncestor(w, GA_ROOT) != w) return;
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    // Orlok's own windows, its border among them, never start a round.
    if (pid == GetCurrentProcessId() && event != EVENT_SYSTEM_FOREGROUND) return;
    changed = 1;
    // One round for a burst of events, once it has been quiet for a moment.
    quiet_timer = SetTimer(NULL, quiet_timer, QUIET_MS, NULL);
}

// Sleeps in its own message loop until the system says that a window was shown, hidden, minimised, brought back,
// dragged to a new place, closed or brought to the front. No timer runs while nothing happens.
static DWORD WINAPI watch_windows(LPVOID unused) {
    (void)unused;
    MSG m;
    PeekMessageW(&m, NULL, WM_USER, WM_USER, PM_NOREMOVE);
    HWINEVENTHOOK hooks[5] = {
        SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, NULL, heard, 0, 0, WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS),
        SetWinEventHook(EVENT_SYSTEM_MOVESIZEEND, EVENT_SYSTEM_MOVESIZEEND, NULL, heard, 0, 0, WINEVENT_OUTOFCONTEXT),
        SetWinEventHook(EVENT_SYSTEM_MINIMIZESTART, EVENT_SYSTEM_MINIMIZEEND, NULL, heard, 0, 0, WINEVENT_OUTOFCONTEXT),
        SetWinEventHook(EVENT_OBJECT_DESTROY, EVENT_OBJECT_HIDE, NULL, heard, 0, 0, WINEVENT_OUTOFCONTEXT),
        SetWinEventHook(EVENT_OBJECT_CLOAKED, EVENT_OBJECT_UNCLOAKED, NULL, heard, 0, 0, WINEVENT_OUTOFCONTEXT),
    };
    while (watching && GetMessageW(&m, NULL, 0, 0) > 0) {
        if (m.message != WM_TIMER) { DispatchMessageW(&m); continue; }
        // While a mouse button is held the person is still dragging: what counts is where they let go.
        if (GetAsyncKeyState(VK_LBUTTON) & 0x8000 || GetAsyncKeyState(VK_RBUTTON) & 0x8000) continue;
        KillTimer(NULL, quiet_timer);
        quiet_timer = 0;
        if (changed) { changed = 0; orlok_tell(WINDOWS_CHANGED); }
    }
    for (int i = 0; i < 5; i++) if (hooks[i]) UnhookWinEvent(hooks[i]);
    if (quiet_timer) KillTimer(NULL, quiet_timer);
    quiet_timer = 0;
    return 0;
}

// Starts or stops the watch. Answers 1 while it runs.
uint32_t orlok_tiling_watch(uint32_t on) {
    if (on && !watching) {
        watching = 1;
        watcher = CreateThread(NULL, 0, watch_windows, NULL, 0, &watcher_id);
        if (!watcher) { watching = 0; return 0; }
    } else if (!on && watching) {
        watching = 0;
        PostThreadMessageW(watcher_id, WM_QUIT, 0, 0);
        WaitForSingleObject(watcher, 2000);
        CloseHandle(watcher);
        watcher = NULL;
    }
    return watching ? 1 : 0;
}

// The border: four thin windows of Orlok's red over the edges of the window in front. Clicks go through them
// (layered and transparent to the mouse), they never take the keyboard, and the taskbar does not show them.
static HWND borders[4];
static HBRUSH border_brush;
static COLORREF border_color = (COLORREF)-1;

static LRESULT CALLBACK border_proc(HWND w, UINT m, WPARAM a, LPARAM b) {
    if (m == WM_NCHITTEST) return HTTRANSPARENT;
    return DefWindowProcW(w, m, a, b);
}

uint32_t orlok_tiling_border(int64_t x, int64_t y, int64_t w, int64_t h, uint32_t width, uint32_t rgb) {
    if (width == 0 || w <= 2 * (int64_t)width || h <= 2 * (int64_t)width) {
        for (int i = 0; i < 4; i++) if (borders[i]) ShowWindow(borders[i], SW_HIDE);
        return 0;
    }
    COLORREF color = RGB((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF);
    static ATOM kind;
    if (!kind) {
        WNDCLASSEXW c = {.cbSize = sizeof c, .lpfnWndProc = border_proc, .hInstance = GetModuleHandleW(NULL), .lpszClassName = L"OrlokTilingBorder"};
        kind = RegisterClassExW(&c);
        if (!kind) return 0;
    }
    if (color != border_color) {
        if (border_brush) DeleteObject(border_brush);
        border_brush = CreateSolidBrush(color);
        border_color = color;
        for (int i = 0; i < 4; i++) if (borders[i]) { SetClassLongPtrW(borders[i], GCLP_HBRBACKGROUND, (LONG_PTR)border_brush); InvalidateRect(borders[i], NULL, TRUE); }
    }
    DPI_AWARENESS_CONTEXT was = SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    int64_t t = width;
    int64_t parts[4][4] = {{x, y, w, t}, {x, y + h - t, w, t}, {x, y + t, t, h - 2 * t}, {x + w - t, y + t, t, h - 2 * t}};
    for (int i = 0; i < 4; i++) {
        if (!borders[i]) {
            borders[i] = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TOPMOST, L"OrlokTilingBorder", L"", WS_POPUP, 0, 0, 1, 1, NULL, NULL, GetModuleHandleW(NULL), NULL);
            if (!borders[i]) { SetThreadDpiAwarenessContext(was); return 0; }
            SetClassLongPtrW(borders[i], GCLP_HBRBACKGROUND, (LONG_PTR)border_brush);
            SetLayeredWindowAttributes(borders[i], 0, 255, LWA_ALPHA);
        }
        SetWindowPos(borders[i], HWND_TOPMOST, (int)parts[i][0], (int)parts[i][1], (int)parts[i][2], (int)parts[i][3], SWP_NOACTIVATE | SWP_SHOWWINDOW);
    }
    SetThreadDpiAwarenessContext(was);
    return 1;
}

// Hyprland and Sway are Linux's alone.
uint32_t orlok_compositor(void) { return 0; }
uint64_t orlok_compositor_send(uint32_t kind, const uint8_t *command, uint64_t length, uint8_t *out, uint64_t room) {
    (void)kind; (void)command; (void)length; (void)out; (void)room;
    return 0;
}
