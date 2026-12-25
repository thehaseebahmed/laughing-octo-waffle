// Windows: says when something was copied. A window that nobody sees gets a message about it, on a thread of its own.
#include "clips.h"
#include <stdlib.h>
#include <windows.h>

uint64_t orlok_app_name(uint64_t target, uint8_t *out, uint64_t room);
enum { OFF = WM_APP + 1 };

static HWND listener;
static UINT hidden, history;

// Password managers mark what nobody should keep.
static bool is_secret(void) {
    if (IsClipboardFormatAvailable(hidden)) return true;
    if (!IsClipboardFormatAvailable(history)) return false;
    HANDLE data = GetClipboardData(history);
    const DWORD *may = data && GlobalSize(data) >= sizeof(DWORD) ? GlobalLock(data) : NULL;
    bool secret = may && *may == 0;
    if (may) GlobalUnlock(data);
    return secret;
}

static void look(HWND own) {
    bool open = false;
    // Another program can have it open for a moment.
    for (int i = 0; i < 10 && !(open = OpenClipboard(own)); i++) Sleep(20);
    if (!open) return;
    char *text = NULL;
    int length = 0;
    HANDLE data = is_secret() ? NULL : GetClipboardData(CF_UNICODETEXT);
    const WCHAR *wide = data ? GlobalLock(data) : NULL;
    if (wide) {
        int letters = (int)wcsnlen(wide, GlobalSize(data) / sizeof(WCHAR));
        length = letters ? WideCharToMultiByte(CP_UTF8, 0, wide, letters, NULL, 0, NULL, NULL) : 0;
        if (length > 0 && length <= CLIP_MOST && (text = malloc((size_t)length))) WideCharToMultiByte(CP_UTF8, 0, wide, letters, text, length, NULL, NULL);
        GlobalUnlock(data);
    }
    CloseClipboard();
    if (!text) return;
    uint8_t app[256] = { 0 };
    orlok_app_name((uint64_t)(uintptr_t)GetForegroundWindow(), app, sizeof app - 1);
    orlok_clip_push((char *)app, text, (size_t)length);
    free(text);
}

static LRESULT CALLBACK on(HWND hwnd, UINT message, WPARAM w, LPARAM l) {
    if (message == WM_CLIPBOARDUPDATE) { look(hwnd); return 0; }
    if (message == OFF) { RemoveClipboardFormatListener(hwnd); DestroyWindow(hwnd); PostQuitMessage(0); return 0; }
    return DefWindowProcW(hwnd, message, w, l);
}

static DWORD WINAPI run(void *ready) {
    WNDCLASSW kind = { .lpfnWndProc = on, .hInstance = GetModuleHandleW(NULL), .lpszClassName = L"OrlokClipboard" };
    RegisterClassW(&kind);
    hidden = RegisterClipboardFormatW(L"ExcludeClipboardContentFromMonitorProcessing");
    history = RegisterClipboardFormatW(L"CanIncludeInClipboardHistory");
    HWND own = CreateWindowExW(0, kind.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, kind.hInstance, NULL);
    if (own && !AddClipboardFormatListener(own)) { DestroyWindow(own); own = NULL; }
    listener = own;
    SetEvent((HANDLE)ready);
    MSG message;
    while (own && GetMessageW(&message, NULL, 0, 0) > 0) DispatchMessageW(&message);
    return 0;
}

uint32_t orlok_clip_watch(uint32_t start) {
    if (listener) { PostMessageW(listener, OFF, 0, 0); listener = NULL; }
    if (!start) return 1;
    HANDLE ready = CreateEventW(NULL, TRUE, FALSE, NULL), thread = ready ? CreateThread(NULL, 0, run, ready, 0, NULL) : NULL;
    if (thread) { WaitForSingleObject(ready, 2000); CloseHandle(thread); }
    if (ready) CloseHandle(ready);
    return listener != NULL;
}
