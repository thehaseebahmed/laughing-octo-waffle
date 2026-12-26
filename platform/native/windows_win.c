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
