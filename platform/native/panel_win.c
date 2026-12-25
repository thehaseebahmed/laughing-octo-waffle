// Windows: takes away the backdrop Windows paints behind the panel, which fills its rounded corners.
// Blood's ui asks for that backdrop on every window.
#include <stdint.h>
#include <string.h>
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

uint32_t orlok_prepare_panel(void) {
    uint32_t count = 0;
    EnumThreadWindows(GetCurrentThreadId(), clear_backdrop, (LPARAM)&count);
    return count;
}

// The settings window is an ordinary one, and a notice never has the keyboard. Their titles say which they are.
static bool ends_in(HWND hwnd, const wchar_t *end) {
    wchar_t title[64];
    int length = GetWindowTextW(hwnd, title, 64), tail = lstrlenW(end);
    return length > tail && lstrcmpW(title + length - tail, end) == 0;
}

// Windows lets a program take the keyboard when the last input was meant for it, and now and then it forgets that
// the shortcut was. An empty mouse event, which moves nothing, counts as input.
static bool take_front(HWND hwnd) {
    if (GetForegroundWindow() == hwnd) return true;
    if (!SetForegroundWindow(hwnd)) {
        SendInput(1, &(INPUT){ .type = INPUT_MOUSE }, sizeof(INPUT));
        SetForegroundWindow(hwnd);
    }
    return GetForegroundWindow() == hwnd;
}

typedef struct { bool settings; uint32_t count; } Wanted;

static BOOL CALLBACK take_keyboard(HWND hwnd, LPARAM to) {
    Wanted *wanted = (Wanted *)to;
    wchar_t name[64];
    if (!GetClassNameW(hwnd, name, 64) || lstrcmpW(name, L"BloodUiWindowClass") != 0 || !IsWindowVisible(hwnd) || ends_in(hwnd, L" Settings") != wanted->settings || ends_in(hwnd, L" Notice")) return TRUE;
    if (take_front(hwnd)) wanted->count++;
    return TRUE;
}

static uint32_t focus(bool settings) {
    Wanted wanted = { .settings = settings };
    EnumThreadWindows(GetCurrentThreadId(), take_keyboard, (LPARAM)&wanted);
    return wanted.count;
}

// Windows gives a shown window the keyboard only while it thinks the person asked for that.
uint32_t orlok_focus_panel(void) { return focus(false); }
uint32_t orlok_focus_settings(void) { return focus(true); }

// Windows itself goes back to the app before when the panel hides.
int32_t orlok_app_in_front(void) { return 0; }

// Where the main display has room beside the taskbar, in pixels, and its scale in percent.
uint32_t orlok_main_display(int32_t out[5], uint64_t room) {
    MONITORINFO m = { .cbSize = sizeof m };
    if (room < 5 || !GetMonitorInfoW(MonitorFromPoint((POINT){ 0, 0 }, MONITOR_DEFAULTTOPRIMARY), &m)) return 0;
    int32_t at[5] = { m.rcWork.left, m.rcWork.top, m.rcWork.right - m.rcWork.left, m.rcWork.bottom - m.rcWork.top, MulDiv((int)GetDpiForSystem(), 100, 96) };
    memcpy(out, at, sizeof at);
    return 1;
}
