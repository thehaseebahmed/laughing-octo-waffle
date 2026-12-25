// Windows: takes away the backdrop Windows paints behind the panel, which fills its rounded corners.
// Blood's ui asks for that backdrop on every window, and the panel has to be see-through.
#include <stdint.h>
#include <windows.h>
#include <dwmapi.h>

int32_t spike_hotkey_open(uint32_t keysym, uint32_t mods) { (void)keysym; (void)mods; return -1; }
uint32_t spike_hotkey_take(void) { return 0; }

static BOOL CALLBACK clear_backdrop(HWND hwnd, LPARAM count) {
    wchar_t name[64];
    if (!GetClassNameW(hwnd, name, 64) || lstrcmpW(name, L"BloodUiWindowClass") != 0) return TRUE;
    int none = 1; // DWMSBT_NONE
    if (SUCCEEDED(DwmSetWindowAttribute(hwnd, 38 /* DWMWA_SYSTEMBACKDROP_TYPE */, &none, sizeof none))) (*(uint32_t *)count)++;
    return TRUE;
}

uint32_t spike_frameless(void) {
    uint32_t count = 0;
    EnumThreadWindows(GetCurrentThreadId(), clear_backdrop, (LPARAM)&count);
    return count;
}
