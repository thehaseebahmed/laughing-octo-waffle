// Windows: a paired phone's notifications as the system's own. A desktop program reaches them through an icon in the
// taskbar's corner: Windows turns its balloon into a notification and keeps it in the notification list. The icon
// is Orlok's own, on a hidden window of its own, and goes again a minute after the last notification.
#include <stdint.h>
#include <windows.h>
#include <shellapi.h>

#define NOTES_GONE 1
#define NOTES_SHOW (WM_APP + 2)

static HWND window;
static HANDLE thread;
static CRITICAL_SECTION lock;
static INIT_ONCE once = INIT_ONCE_STATIC_INIT;
static NOTIFYICONDATAW icon = { .cbSize = sizeof icon, .uID = 7, .uFlags = NIF_ICON | NIF_TIP };
static NOTIFYICONDATAW next;
static BOOL shown;

static void put(WCHAR *to, int most, const uint8_t *p, size_t n) {
    int k = n ? MultiByteToWideChar(CP_UTF8, 0, (const char *)p, (int)n, to, most - 1) : 0;
    to[k < 0 ? 0 : k] = 0;
}

static LRESULT CALLBACK handle(HWND hwnd, UINT message, WPARAM w, LPARAM l) {
    if (message == NOTES_SHOW) {
        EnterCriticalSection(&lock);
        NOTIFYICONDATAW n = next;
        LeaveCriticalSection(&lock);
        if (!shown) shown = Shell_NotifyIconW(NIM_ADD, &icon);
        n.uFlags = NIF_INFO;
        Shell_NotifyIconW(NIM_MODIFY, &n);
        SetTimer(hwnd, NOTES_GONE, 60000, NULL);
        return 0;
    }
    if (message == WM_TIMER && w == NOTES_GONE) {
        KillTimer(hwnd, NOTES_GONE);
        if (shown) Shell_NotifyIconW(NIM_DELETE, &icon);
        shown = FALSE;
        return 0;
    }
    return DefWindowProcW(hwnd, message, w, l);
}

static DWORD WINAPI run(void *ready) {
    WNDCLASSW c = { .lpfnWndProc = handle, .hInstance = GetModuleHandleW(NULL), .lpszClassName = L"OrlokNotes" };
    RegisterClassW(&c);
    window = CreateWindowExW(WS_EX_TOOLWINDOW, c.lpszClassName, L"", WS_POPUP, 0, 0, 0, 0, NULL, NULL, c.hInstance, NULL);
    icon.hWnd = window;
    WCHAR exe[MAX_PATH];
    GetModuleFileNameW(NULL, exe, MAX_PATH);
    icon.hIcon = ExtractIconW(GetModuleHandleW(NULL), exe, 0);
    if (!icon.hIcon || icon.hIcon == (HICON)1) icon.hIcon = LoadIconW(NULL, MAKEINTRESOURCEW(32512));
    lstrcpynW(icon.szTip, L"Orlok", 64);
    SetEvent((HANDLE)ready);
    MSG m;
    while (window && GetMessageW(&m, NULL, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageW(&m); }
    return 0;
}

static BOOL CALLBACK start(PINIT_ONCE o, void *p, void **ctx) {
    (void)o; (void)p; (void)ctx;
    InitializeCriticalSection(&lock);
    HANDLE ready = CreateEventW(NULL, TRUE, FALSE, NULL);
    thread = CreateThread(NULL, 0, run, ready, 0, NULL);
    if (thread) WaitForSingleObject(ready, 5000);
    CloseHandle(ready);
    return TRUE;
}

void orlok_notes_ask(void) {}

uint32_t orlok_notes_show(const uint8_t *title, size_t title_len, const uint8_t *subtitle, size_t subtitle_len,
                          const uint8_t *body, size_t body_len, const uint8_t *key, size_t key_len) {
    (void)key; (void)key_len;
    InitOnceExecuteOnce(&once, start, NULL, NULL);
    if (!window) return 0;
    EnterCriticalSection(&lock);
    next = icon;
    put(next.szInfoTitle, 64, title, title_len);
    // The balloon has one text: the notification's, then where it came from.
    WCHAR text[256], from[128];
    put(text, 256, body, body_len);
    put(from, 128, subtitle, subtitle_len);
    if (from[0] && lstrlenW(text) + lstrlenW(from) + 2 < 256) {
        if (text[0]) lstrcatW(text, L"\n");
        lstrcatW(text, from);
    }
    lstrcpynW(next.szInfo, text[0] ? text : L" ", 256);
    next.dwInfoFlags = NIIF_NONE;
    LeaveCriticalSection(&lock);
    PostMessageW(window, NOTES_SHOW, 0, 0);
    return 1;
}
