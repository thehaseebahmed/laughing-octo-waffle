// Windows: gives the keyboard back to a window and presses Ctrl V there.
#include <stdint.h>
#include <windows.h>

uint64_t orlok_front(void) {
    HWND front = GetForegroundWindow();
    DWORD owner = 0;
    if (front) GetWindowThreadProcessId(front, &owner);
    return owner && owner != GetCurrentProcessId() ? (uint64_t)(uintptr_t)front : 0;
}

// How much a process may do. Windows drops keys that go to a program that may do more, and says nothing.
static bool level_of(HANDLE process, DWORD *level) {
    HANDLE token;
    if (!OpenProcessToken(process, TOKEN_QUERY, &token)) return false;
    union { TOKEN_MANDATORY_LABEL label; BYTE room[128]; } found;
    DWORD size;
    bool known = GetTokenInformation(token, TokenIntegrityLevel, &found, sizeof found, &size);
    if (known) *level = *GetSidSubAuthority(found.label.Label.Sid, (DWORD)(*GetSidSubAuthorityCount(found.label.Label.Sid) - 1));
    CloseHandle(token);
    return known;
}

uint32_t orlok_paste_permit(uint64_t target) {
    DWORD owner = 0, mine = 0, theirs = 0;
    GetWindowThreadProcessId((HWND)(uintptr_t)target, &owner);
    if (!owner) return 1; // gone, and whoever asked finds that out
    if (!level_of(GetCurrentProcess(), &mine)) return 1;
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, owner);
    bool known = process && level_of(process, &theirs);
    if (process) CloseHandle(process);
    // A process that does not even say what it is has more rights.
    return known && theirs <= mine ? 1 : 4;
}

void orlok_paste_ask(void) { }

void orlok_bring(uint64_t target) {
    HWND to = (HWND)(uintptr_t)target;
    if (IsWindow(to) && GetForegroundWindow() != to) SetForegroundWindow(to);
}

static void key(INPUT *into, WORD code, bool up) {
    *into = (INPUT){ .type = INPUT_KEYBOARD };
    into->ki.wVk = code;
    into->ki.wScan = (WORD)MapVirtualKeyW(code, MAPVK_VK_TO_VSC);
    into->ki.dwFlags = up ? KEYEVENTF_KEYUP : 0;
}

uint32_t orlok_press_paste(uint64_t target) {
    static const WORD holds[] = { VK_LCONTROL, VK_RCONTROL, VK_LSHIFT, VK_RSHIFT, VK_LMENU, VK_RMENU, VK_LWIN, VK_RWIN };
    INPUT all[12];
    UINT count = 0;
    if ((uint64_t)(uintptr_t)GetForegroundWindow() != target) return 0;
    for (int i = 0; i < 8; i++) if (GetAsyncKeyState(holds[i]) & 0x8000) key(&all[count++], holds[i], true);
    key(&all[count++], VK_CONTROL, false);
    key(&all[count++], 'V', false);
    key(&all[count++], 'V', true);
    key(&all[count++], VK_CONTROL, true);
    return SendInput(count, all, sizeof(INPUT)) == count;
}
