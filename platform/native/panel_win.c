// Windows: takes away the backdrop Windows paints behind the panel, which fills its rounded corners.
// Blood's ui asks for that backdrop on every window.
#include <stdint.h>
#include <windows.h>
#include <dwmapi.h>

static BOOL CALLBACK clear_backdrop(HWND hwnd, LPARAM count) {
    wchar_t name[64];
    if (!GetClassNameW(hwnd, name, 64) || lstrcmpW(name, L"BloodUiWindowClass") != 0) return TRUE;
    if (!(GetWindowLongPtrW(hwnd, GWL_EXSTYLE) & WS_EX_TOPMOST)) return TRUE;
    int none = 1; // DWMSBT_NONE
    if (SUCCEEDED(DwmSetWindowAttribute(hwnd, 38 /* DWMWA_SYSTEMBACKDROP_TYPE */, &none, sizeof none))) (*(uint32_t *)count)++;
    return TRUE;
}

uint32_t waffle_prepare_panel(void) {
    uint32_t count = 0;
    EnumThreadWindows(GetCurrentThreadId(), clear_backdrop, (LPARAM)&count);
    return count;
}

// Showing the panel already gives it the keyboard here.
uint32_t waffle_focus_panel(void) { return 1; }
