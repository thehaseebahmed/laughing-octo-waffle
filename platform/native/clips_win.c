// Windows: says when something was copied. A window that nobody sees gets a message about it, on a thread of its own.
#include "clips.h"
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>

uint64_t orlok_app_name(uint64_t target, uint8_t *out, uint64_t room);
enum { OFF = WM_APP + 1, LOOK_LATER = 1 };

static HWND listener;
static UINT hidden, history, png;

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

// A copied picture as PNG, which browsers and most apps add, or else as the system's own bitmap made into a BMP file.
static void look_at_picture(void) {
    HANDLE data = IsClipboardFormatAvailable(png) ? GetClipboardData(png) : NULL;
    int kind = COPY_PNG;
    if (!data && IsClipboardFormatAvailable(CF_DIBV5)) { data = GetClipboardData(CF_DIBV5); kind = COPY_BMP; }
    const uint8_t *bytes = data ? GlobalLock(data) : NULL;
    if (!bytes) return;
    size_t length = GlobalSize(data);
    uint8_t app[256] = { 0 };
    orlok_app_name((uint64_t)(uintptr_t)GetForegroundWindow(), app, sizeof app - 1);
    if (kind == COPY_PNG) { orlok_clip_push_picture((char *)app, bytes, length, COPY_PNG); GlobalUnlock(data); return; }
    // A BMP file is the same bitmap behind a header that says where its pixels start.
    const BITMAPINFOHEADER *info = (const BITMAPINFOHEADER *)bytes;
    if (length < sizeof *info || info->biSize > length) { GlobalUnlock(data); return; }
    size_t masks = info->biSize == sizeof(BITMAPINFOHEADER) && info->biCompression == BI_BITFIELDS ? 12 : 0;
    size_t colours = info->biClrUsed ? info->biClrUsed : info->biBitCount <= 8 ? (size_t)1 << info->biBitCount : 0;
    size_t start = sizeof(BITMAPFILEHEADER) + info->biSize + masks + colours * 4;
    uint8_t *file = length + sizeof(BITMAPFILEHEADER) <= PICTURE_MOST ? malloc(length + sizeof(BITMAPFILEHEADER)) : NULL;
    if (file) {
        BITMAPFILEHEADER head = { .bfType = 0x4D42, .bfSize = (DWORD)(length + sizeof head), .bfOffBits = (DWORD)start };
        memcpy(file, &head, sizeof head);
        memcpy(file + sizeof head, bytes, length);
    }
    GlobalUnlock(data);
    if (file) orlok_clip_push_picture((char *)app, file, length + sizeof(BITMAPFILEHEADER), COPY_BMP);
    free(file);
}

// A file in a temporary folder is not worth keeping as a file when the app gave words or a picture beside it.
static bool temporary(const WCHAR *path) {
    WCHAR temp[MAX_PATH + 1];
    DWORD n = GetTempPathW(MAX_PATH + 1, temp);
    return n > 0 && n <= MAX_PATH && CompareStringOrdinal(path, (int)n, temp, (int)n, TRUE) == CSTR_EQUAL;
}

// Copied files, by their paths, one a line. Files come first: Explorer also puts their names beside them as text.
static bool look_at_files(void) {
    HANDLE data = IsClipboardFormatAvailable(CF_HDROP) ? GetClipboardData(CF_HDROP) : NULL;
    HDROP drop = data ? GlobalLock(data) : NULL;
    if (!drop) return false;
    bool others = IsClipboardFormatAvailable(CF_UNICODETEXT) || IsClipboardFormatAvailable(png) || IsClipboardFormatAvailable(CF_DIBV5);
    UINT count = DragQueryFileW(drop, 0xFFFFFFFF, NULL, 0);
    char *paths = malloc(CLIP_MOST);
    size_t used = 0;
    for (UINT i = 0; paths && i < count && i < 64; i++) {
        WCHAR wide[32768];
        UINT letters = DragQueryFileW(drop, i, wide, 32768);
        if (!letters || letters >= 32768 || (others && temporary(wide))) continue;
        int length = WideCharToMultiByte(CP_UTF8, 0, wide, (int)letters, NULL, 0, NULL, NULL);
        if (length <= 0 || used + (size_t)length + 1 > CLIP_MOST) continue;
        if (used) paths[used++] = '\n';
        WideCharToMultiByte(CP_UTF8, 0, wide, (int)letters, paths + used, length, NULL, NULL);
        used += (size_t)length;
    }
    GlobalUnlock(data);
    if (used) {
        uint8_t app[256] = { 0 };
        orlok_app_name((uint64_t)(uintptr_t)GetForegroundWindow(), app, sizeof app - 1);
        orlok_clip_push_files((char *)app, paths, used);
    }
    free(paths);
    return used > 0;
}

static void look(HWND own) {
    bool open = false;
    // Another program can have it open for a moment.
    for (int i = 0; i < 10 && !(open = OpenClipboard(own)); i++) Sleep(20);
    if (!open) return;
    bool secret = is_secret();
    if (!secret && look_at_files()) { CloseClipboard(); return; }
    char *text = NULL;
    int length = 0;
    HANDLE data = secret ? NULL : GetClipboardData(CF_UNICODETEXT);
    const WCHAR *wide = data ? GlobalLock(data) : NULL;
    if (wide) {
        int letters = (int)wcsnlen(wide, GlobalSize(data) / sizeof(WCHAR));
        length = letters ? WideCharToMultiByte(CP_UTF8, 0, wide, letters, NULL, 0, NULL, NULL) : 0;
        if (length > 0 && length <= CLIP_MOST && (text = malloc((size_t)length))) WideCharToMultiByte(CP_UTF8, 0, wide, letters, text, length, NULL, NULL);
        GlobalUnlock(data);
    }
    // Text first: an app that copies a picture with words beside it means the words for pasting.
    if (!text && !secret && !IsClipboardFormatAvailable(CF_UNICODETEXT)) look_at_picture();
    CloseClipboard();
    if (!text) return;
    uint8_t app[256] = { 0 };
    orlok_app_name((uint64_t)(uintptr_t)GetForegroundWindow(), app, sizeof app - 1);
    orlok_clip_push((char *)app, text, (size_t)length);
    free(text);
}

static HGLOBAL global_copy(const void *bytes, size_t length) {
    HGLOBAL out = GlobalAlloc(GMEM_MOVEABLE, length);
    void *to = out ? GlobalLock(out) : NULL;
    if (!to) { if (out) GlobalFree(out); return NULL; }
    memcpy(to, bytes, length);
    GlobalUnlock(out);
    return out;
}

// Puts a picture on the clipboard as PNG, and as a bitmap with alpha for the apps that read only that.
uint32_t orlok_clip_put_picture(const uint8_t *bytes, uint64_t length, const uint8_t *pixels, uint64_t room, uint32_t w, uint32_t h) {
    if (!png) png = RegisterClipboardFormatW(L"PNG");
    if (!length || (uint64_t)w * h * 4 != room) return 0;
    size_t size = sizeof(BITMAPV5HEADER) + room;
    uint8_t *dib = malloc(size);
    if (!dib) return 0;
    BITMAPV5HEADER head = {
        .bV5Size = sizeof head, .bV5Width = (LONG)w, .bV5Height = (LONG)h, .bV5Planes = 1, .bV5BitCount = 32, .bV5Compression = BI_BITFIELDS,
        .bV5SizeImage = (DWORD)room, .bV5RedMask = 0x00FF0000, .bV5GreenMask = 0x0000FF00, .bV5BlueMask = 0x000000FF, .bV5AlphaMask = 0xFF000000,
        .bV5CSType = 0x73524742 /* LCS_sRGB, spelled as the number it is */, .bV5Intent = LCS_GM_IMAGES,
    };
    memcpy(dib, &head, sizeof head);
    // From the top down in RGBA, to the bottom up in BGRA.
    for (uint32_t y = 0; y < h; y++) {
        const uint8_t *from = pixels + (size_t)y * w * 4;
        uint8_t *to = dib + sizeof head + (size_t)(h - 1 - y) * w * 4;
        for (uint32_t x = 0; x < w; x++) { to[4 * x] = from[4 * x + 2]; to[4 * x + 1] = from[4 * x + 1]; to[4 * x + 2] = from[4 * x]; to[4 * x + 3] = from[4 * x + 3]; }
    }
    HGLOBAL as_png = global_copy(bytes, length), as_dib = global_copy(dib, size);
    free(dib);
    bool open = false;
    for (int i = 0; i < 10 && !(open = OpenClipboard(listener)); i++) Sleep(20);
    bool done = open && EmptyClipboard() && as_png && SetClipboardData(png, as_png);
    if (done) as_png = NULL;
    if (done && as_dib && SetClipboardData(CF_DIBV5, as_dib)) as_dib = NULL;
    if (open) CloseClipboard();
    if (as_png) GlobalFree(as_png);
    if (as_dib) GlobalFree(as_dib);
    return done;
}

static LRESULT CALLBACK on(HWND hwnd, UINT message, WPARAM w, LPARAM l) {
    // A moment later, and once for a burst: an app that renders what it copied only when asked, as .NET and Office
    // do, may still be putting it there, and opening the clipboard now would make it wait for us and us for it.
    if (message == WM_CLIPBOARDUPDATE) { SetTimer(hwnd, LOOK_LATER, 120, NULL); return 0; }
    if (message == WM_TIMER && w == LOOK_LATER) { KillTimer(hwnd, LOOK_LATER); look(hwnd); return 0; }
    if (message == OFF) { RemoveClipboardFormatListener(hwnd); DestroyWindow(hwnd); PostQuitMessage(0); return 0; }
    return DefWindowProcW(hwnd, message, w, l);
}

static DWORD WINAPI run(void *ready) {
    WNDCLASSW kind = { .lpfnWndProc = on, .hInstance = GetModuleHandleW(NULL), .lpszClassName = L"OrlokClipboard" };
    RegisterClassW(&kind);
    hidden = RegisterClipboardFormatW(L"ExcludeClipboardContentFromMonitorProcessing");
    history = RegisterClipboardFormatW(L"CanIncludeInClipboardHistory");
    png = RegisterClipboardFormatW(L"PNG");
    HWND own = CreateWindowExW(0, kind.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, kind.hInstance, NULL);
    if (own && !AddClipboardFormatListener(own)) { DestroyWindow(own); own = NULL; }
    listener = own;
    SetEvent((HANDLE)ready);
    MSG message;
    while (own && GetMessageW(&message, NULL, 0, 0) > 0) DispatchMessageW(&message);
    return 0;
}

// Puts a file on the clipboard as Explorer does: a list of one, to be copied and not moved.
uint32_t orlok_clip_put_file(const uint8_t *path, uint64_t length) {
    int letters = length ? MultiByteToWideChar(CP_UTF8, 0, (const char *)path, (int)length, NULL, 0) : 0;
    if (letters <= 0) return 0;
    size_t size = sizeof(DROPFILES) + ((size_t)letters + 2) * sizeof(WCHAR);
    HGLOBAL list = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, size), effect = GlobalAlloc(GMEM_MOVEABLE, sizeof(DWORD));
    uint8_t *to = list ? GlobalLock(list) : NULL;
    DWORD *copy = effect ? GlobalLock(effect) : NULL;
    if (!to || !copy) { if (to) GlobalUnlock(list); if (copy) GlobalUnlock(effect); if (list) GlobalFree(list); if (effect) GlobalFree(effect); return 0; }
    DROPFILES head = { .pFiles = sizeof(DROPFILES), .fWide = TRUE };
    memcpy(to, &head, sizeof head);
    MultiByteToWideChar(CP_UTF8, 0, (const char *)path, (int)length, (WCHAR *)(to + sizeof head), letters);
    *copy = DROPEFFECT_COPY;
    GlobalUnlock(list);
    GlobalUnlock(effect);
    bool open = false;
    for (int i = 0; i < 10 && !(open = OpenClipboard(listener)); i++) Sleep(20);
    bool done = open && EmptyClipboard() && SetClipboardData(CF_HDROP, list);
    if (done) list = NULL;
    if (done && SetClipboardData(RegisterClipboardFormatW(L"Preferred DropEffect"), effect)) effect = NULL;
    if (open) CloseClipboard();
    if (list) GlobalFree(list);
    if (effect) GlobalFree(effect);
    return done;
}

uint32_t orlok_clip_watch(uint32_t start) {
    if (listener) { PostMessageW(listener, OFF, 0, 0); listener = NULL; }
    if (!start) return 1;
    HANDLE ready = CreateEventW(NULL, TRUE, FALSE, NULL), thread = ready ? CreateThread(NULL, 0, run, ready, 0, NULL) : NULL;
    if (thread) { WaitForSingleObject(ready, 2000); CloseHandle(thread); }
    if (ready) CloseHandle(ready);
    return listener != NULL;
}
