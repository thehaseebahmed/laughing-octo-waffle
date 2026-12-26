// Windows: the icon in the corner of the taskbar. A click opens the launcher and a right click its menu.
// It has a hidden window on a thread of its own, so an open menu does not hold up the launcher.
#include <stdint.h>
#include <string.h>
#include <windows.h>
#include <shellapi.h>

#define FROM_ICON (WM_APP + 1)

uint32_t orlok_tell(uint32_t number);

static WCHAR pictures[MAX_PATH], name[64], rows[8][64];
static UINT numbers[8], row_count, taskbar_created;
static HWND window;
static HANDLE thread;
static NOTIFYICONDATAW icon = { .cbSize = sizeof icon, .uID = 1, .uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP, .uCallbackMessage = FROM_ICON };

// The mark that shows against the taskbar as it is now.
static void draw(void) {
    DWORD light = 0, size = sizeof light;
    RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"SystemUsesLightTheme",
        RRF_RT_REG_DWORD, NULL, &light, &size);
    WCHAR file[MAX_PATH + 48];
    lstrcpyW(file, pictures);
    lstrcatW(file, light ? L"\\orlok-tray-light-taskbar.ico" : L"\\orlok-tray-dark-taskbar.ico");
    HICON old = icon.hIcon;
    icon.hIcon = LoadImageW(NULL, file, IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_LOADFROMFILE);
    if (!Shell_NotifyIconW(NIM_MODIFY, &icon) && Shell_NotifyIconW(NIM_ADD, &icon)) {
        icon.uVersion = NOTIFYICON_VERSION_4;
        Shell_NotifyIconW(NIM_SETVERSION, &icon);
    }
    if (old) DestroyIcon(old);
}

static void open_menu(int x, int y) {
    HMENU menu = CreatePopupMenu();
    for (UINT i = 0; i < row_count; i++) {
        AppendMenuW(menu, numbers[i] ? MF_STRING : MF_SEPARATOR, numbers[i], rows[i]);
    }
    SetForegroundWindow(window); // or a click elsewhere would not close it
    UINT picked = (UINT)TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON, x, y, 0, window, NULL);
    PostMessageW(window, WM_NULL, 0, 0);
    DestroyMenu(menu);
    if (picked) orlok_tell(picked);
}

static LRESULT CALLBACK handle(HWND hwnd, UINT message, WPARAM w, LPARAM l) {
    if (message == FROM_ICON) {
        if (LOWORD(l) == NIN_SELECT || LOWORD(l) == NIN_KEYSELECT) orlok_tell(numbers[0]);
        if (LOWORD(l) == WM_CONTEXTMENU) open_menu((short)LOWORD(w), (short)HIWORD(w));
        return 0;
    }
    if (message == taskbar_created) { icon.hWnd = hwnd; draw(); return 0; } // Explorer started again
    if (message == WM_SETTINGCHANGE && l && lstrcmpW((const WCHAR *)l, L"ImmersiveColorSet") == 0) draw();
    if (message == WM_DPICHANGED) draw();
    if (message == WM_CLOSE) { Shell_NotifyIconW(NIM_DELETE, &icon); DestroyWindow(hwnd); return 0; }
    if (message == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcW(hwnd, message, w, l);
}

static DWORD WINAPI run(void *ready) {
    WNDCLASSW c = { .lpfnWndProc = handle, .hInstance = GetModuleHandleW(NULL), .lpszClassName = L"OrlokTray" };
    RegisterClassW(&c);
    taskbar_created = RegisterWindowMessageW(L"TaskbarCreated");
    window = CreateWindowExW(WS_EX_TOOLWINDOW, c.lpszClassName, L"", WS_POPUP, 0, 0, 0, 0, NULL, NULL, c.hInstance, NULL);
    icon.hWnd = window;
    if (window) draw();
    SetEvent((HANDLE)ready);
    MSG m;
    while (window && GetMessageW(&m, NULL, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageW(&m); }
    return 0;
}

uint32_t orlok_show_tray(const uint8_t *what, uint64_t len) {
    const char *at = (const char *)what, *end = at + len;
    for (int i = 0; at < end; i++, at += strlen(at) + 1) {
        if (i == 0) MultiByteToWideChar(CP_UTF8, 0, at, -1, pictures, MAX_PATH);
        else if (i == 1) MultiByteToWideChar(CP_UTF8, 0, at, -1, name, 64);
        else if (row_count < 8 && *at) {
            numbers[row_count] = (UINT)(*at - '0');
            MultiByteToWideChar(CP_UTF8, 0, at + 1, -1, rows[row_count++], 64);
        }
    }
    if (!row_count) return 0;
    lstrcpynW(icon.szTip, name, 64);
    HANDLE ready = CreateEventW(NULL, TRUE, FALSE, NULL);
    thread = CreateThread(NULL, 0, run, ready, 0, NULL);
    if (thread) WaitForSingleObject(ready, 5000);
    CloseHandle(ready);
    return window && icon.hIcon ? 1 : 0;
}

void orlok_hide_tray(void) {
    if (!window) return;
    PostMessageW(window, WM_CLOSE, 0, 0);
    WaitForSingleObject(thread, 1000); // an icon left behind stays until the mouse passes over it
    CloseHandle(thread);
    thread = NULL;
    window = NULL;
    row_count = 0;
}

// The workspace in view, for tiling (#65): the taskbar shows no text beside an icon, so it goes in the tooltip.
uint32_t orlok_tray_label(const uint8_t *what, uint64_t len) {
    char text[16];
    size_t n = len < sizeof text - 1 ? (size_t)len : sizeof text - 1;
    memcpy(text, what, n);
    text[n] = 0;
    WCHAR label[16], tip[64];
    MultiByteToWideChar(CP_UTF8, 0, text, -1, label, 16);
    lstrcpynW(tip, name, 32);
    if (n) { lstrcatW(tip, L", workspace "); lstrcatW(tip, label); }
    lstrcpynW(icon.szTip, tip, 64);
    if (!window) return 0;
    UINT flags = icon.uFlags;
    icon.uFlags = NIF_TIP | NIF_SHOWTIP;
    BOOL done = Shell_NotifyIconW(NIM_MODIFY, &icon);
    icon.uFlags = flags;
    return done ? 1 : 0;
}
