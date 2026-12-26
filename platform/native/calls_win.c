// Windows: one running copy per signed-in person, found by a named mutex. A call is posted to its panel as a
// press of the shortcut with that number, so it arrives where real presses do.
#include <stdint.h>
#include <windows.h>

static HANDLE running;

// Started from Explorer, a program gets a console window of its own, and closing that would end us. So give it up.
// In somebody's terminal there are more programs on the console, and it stays.
static void leave_own_console(void) {
    DWORD on_it[2];
    if (GetConsoleProcessList(on_it, 2) != 1) return;
    FreeConsole();
    HANDLE nowhere = CreateFileW(L"NUL", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    SetStdHandle(STD_INPUT_HANDLE, nowhere);
    SetStdHandle(STD_OUTPUT_HANDLE, nowhere);
    SetStdHandle(STD_ERROR_HANDLE, nowhere);
}

uint32_t orlok_claim(void) {
    leave_own_console();
    running = CreateMutexW(NULL, FALSE, L"Local\\OrlokIsRunning");
    if (!running) return 2;
    if (GetLastError() != ERROR_ALREADY_EXISTS) return 1;
    CloseHandle(running);
    running = NULL;
    return 0;
}

static BOOL CALLBACK find_panel(HWND hwnd, LPARAM found) {
    WCHAR text[32];
    if (!GetClassNameW(hwnd, text, 32) || lstrcmpW(text, L"BloodUiWindowClass") != 0) return TRUE;
    if (!GetWindowTextW(hwnd, text, 32) || lstrcmpW(text, L"Orlok") != 0) return TRUE;
    *(HWND *)found = hwnd;
    return FALSE;
}

uint32_t orlok_tell(uint32_t number) {
    // The running copy may not have its window yet, so try for two seconds.
    for (int i = 0; i < 100; i++) {
        HWND panel = NULL;
        EnumWindows(find_panel, (LPARAM)&panel);
        if (panel) {
            DWORD process = 0;
            GetWindowThreadProcessId(panel, &process);
            AllowSetForegroundWindow(process); // or Windows would not let it take the keyboard
            return PostMessageW(panel, WM_HOTKEY, number, 0) != 0;
        }
        Sleep(20);
    }
    return 0;
}

int32_t orlok_arrivals(void) { return -1; }
uint32_t orlok_next_call(void) { return 0; }

int32_t orlok_grab_keys(uint32_t keysym, uint32_t mods) { (void)keysym; (void)mods; return -2; }
uint32_t orlok_keys_way(uint8_t *out, uint64_t room) { (void)out; (void)room; return 0; }
uint32_t orlok_bare_windows(void) { return 0; }
uint32_t orlok_stage_panel(float from_top, float from_bottom) { (void)from_top; (void)from_bottom; return 1; }
void orlok_release_keys(void) { }
uint32_t orlok_key_presses(void) { return 0; }
int32_t orlok_grab_row(uint32_t slot, uint32_t keysym, uint32_t mods) { (void)slot; (void)keysym; (void)mods; return -2; }
void orlok_release_rows(void) { }
uint64_t orlok_row_presses(void) { return 0; }
int32_t orlok_keys_fd(void) { return -1; }

// Windows starts `orlok.exe open LINK` for a link, from the registry.
uint32_t orlok_listen_links(void) { return 0; }
