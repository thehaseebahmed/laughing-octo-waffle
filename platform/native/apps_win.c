// The apps Windows lists in its Start menu, from classic programs to Store apps, and opening one.
#define COBJMACROS
#include <initguid.h>
#include <windows.h>
#include <shlwapi.h>
#include <ole2.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlguid.h>
#include <shobjidl.h>
#include <tlhelp32.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// PKEY_Link_TargetParsingPath, by its own name, since not every SDK's headers define it.
static const PROPERTYKEY link_target = { { 0xB9B4B3FC, 0x2B51, 0x4A42, { 0xB5, 0xD8, 0x32, 0x41, 0x46, 0xAF, 0xCF, 0x25 } }, 2 };

typedef struct { uint8_t *out; uint64_t room, used; } Text;

static void put(Text *t, const WCHAR *words, char end) {
    char bytes[2048];
    int n = WideCharToMultiByte(CP_UTF8, 0, words, -1, bytes, sizeof bytes - 1, NULL, NULL);
    if (n <= 0) n = 1; // too long for any real name: leave it empty
    for (int i = 0; i < n - 1; i++) if ((unsigned char)bytes[i] < ' ') bytes[i] = ' ';
    bytes[n - 1] = end;
    if (t->used + n <= t->room) memcpy(t->out + t->used, bytes, n);
    t->used += n;
}

static uint64_t list(uint8_t *out, uint64_t room) {
    HRESULT com = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    Text t = { out, room, 0 };
    IShellItem *folder = NULL;
    IEnumShellItems *all = NULL;
    if (SUCCEEDED(SHGetKnownFolderItem(&FOLDERID_AppsFolder, KF_FLAG_DONT_VERIFY, NULL, &IID_IShellItem, (void **)&folder)) &&
        SUCCEEDED(IShellItem_BindToHandler(folder, NULL, &BHID_EnumItems, &IID_IEnumShellItems, (void **)&all))) {
        IShellItem *item;
        while (IEnumShellItems_Next(all, 1, &item, NULL) == S_OK) {
            WCHAR *id = NULL, *name = NULL;
            if (SUCCEEDED(IShellItem_GetDisplayName(item, SIGDN_PARENTRELATIVEPARSING, &id)) &&
                SUCCEEDED(IShellItem_GetDisplayName(item, SIGDN_NORMALDISPLAY, &name)) && *id && *name) {
                put(&t, id, '\t');
                put(&t, name, '\t');
                // A classic program says which file it starts. A Store app has none to show.
                IShellItem2 *more = NULL;
                WCHAR *target = NULL;
                if (SUCCEEDED(IShellItem_QueryInterface(item, &IID_IShellItem2, (void **)&more))) {
                    if (FAILED(IShellItem2_GetString(more, &link_target, &target))) target = NULL;
                    IShellItem2_Release(more);
                }
                put(&t, target ? target : L"", '\n');
                CoTaskMemFree(target);
            }
            CoTaskMemFree(id);
            CoTaskMemFree(name);
            IShellItem_Release(item);
        }
    }
    if (all) IEnumShellItems_Release(all);
    if (folder) IShellItem_Release(folder);
    if (SUCCEEDED(com)) CoUninitialize();
    return t.used;
}

// Writes the Windows build number from the registry. Answers how many bytes that is.
uint64_t orlok_settings_facts(uint8_t *out, uint64_t room) {
    WCHAR value[64] = { 0 };
    DWORD size = sizeof value;
    if (RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion",
            L"CurrentBuildNumber", RRF_RT_REG_SZ, NULL, value, &size) != ERROR_SUCCESS) return 0;
    char bytes[64];
    int n = WideCharToMultiByte(CP_UTF8, 0, value, -1, bytes, sizeof bytes, NULL, NULL);
    if (n <= 1) return 0;
    uint64_t len = (uint64_t)(n - 1);
    if (len <= room) memcpy(out, bytes, len);
    return len;
}

// What a thread of its own found. Windows can take seconds to answer, and nobody should have to wait for that to type.
static SRWLOCK found_lock = SRWLOCK_INIT;
static uint8_t *found;
static uint64_t found_length;
static bool looking;

static DWORD WINAPI look(void *unused) {
    (void)unused;
    uint8_t *bytes = NULL;
    uint64_t room = 1 << 16, length;
    for (;;) {
        bytes = malloc(room);
        length = bytes ? list(bytes, room) : 0;
        if (length <= room) break;
        free(bytes);
        room = length + 4096;
    }
    AcquireSRWLockExclusive(&found_lock);
    found = bytes; found_length = length; looking = false;
    ReleaseSRWLockExclusive(&found_lock);
    return 0;
}

void orlok_begin_apps(void) {
    AcquireSRWLockExclusive(&found_lock);
    if (!looking) {
        free(found);
        found = NULL;
        HANDLE thread = CreateThread(NULL, 0, look, NULL, 0, NULL);
        looking = thread != NULL;
        if (thread) CloseHandle(thread);
    }
    ReleaseSRWLockExclusive(&found_lock);
}

uint32_t orlok_apps_ready(void) {
    AcquireSRWLockExclusive(&found_lock);
    bool ready = !looking;
    ReleaseSRWLockExclusive(&found_lock);
    return ready;
}

// Writes one line per app: its id, a tab, and its name. Answers how many bytes that is, even when
// there is no room, so the caller can come back with more.
uint64_t orlok_app_facts(const uint8_t *of, uint64_t of_len, uint8_t *out, uint64_t room) {
    (void)of; (void)of_len;
    AcquireSRWLockExclusive(&found_lock);
    uint64_t length = found ? found_length : 0;
    if (length && length <= room) { memcpy(out, found, length); free(found); found = NULL; }
    ReleaseSRWLockExclusive(&found_lock);
    return length ? length : list(out, room);
}

// 'what' is an app's id from the list. Answers 1 once Windows has started it.
// A file goes to whatever is set to edit or open such files, and otherwise to Notepad.
static bool open_file(const char *path, int len) {
    WCHAR file[MAX_PATH + 2] = L"\"";
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, len, file + 1, MAX_PATH - 1);
    if (n <= 0) return false;
    AllowSetForegroundWindow(ASFW_ANY);
    WCHAR program[MAX_PATH];
    DWORD room = MAX_PATH;
    const WCHAR *kind = wcsrchr(file + 1, L'.');
    file[n + 1] = 0;
    DWORD what = GetFileAttributesW(file + 1);
    if (what != INVALID_FILE_ATTRIBUTES && what & FILE_ATTRIBUTE_DIRECTORY) return (INT_PTR)ShellExecuteW(NULL, NULL, file + 1, NULL, NULL, SW_SHOWNORMAL) > 32;
    // Asked to open a file that no program is set for, Windows would show a question first.
    if (kind && SUCCEEDED(AssocQueryStringW(ASSOCF_INIT_IGNOREUNKNOWN, ASSOCSTR_EXECUTABLE, kind, L"open", program, &room))
        && (INT_PTR)ShellExecuteW(NULL, NULL, file + 1, NULL, NULL, SW_SHOWNORMAL) > 32) return true;
    lstrcatW(file, L"\"");
    return (INT_PTR)ShellExecuteW(NULL, NULL, L"notepad.exe", file, NULL, SW_SHOWNORMAL) > 32;
}

uint32_t orlok_open_app(const uint8_t *what, uint64_t len) {
    if (len > 1 && !what[0]) return open_file((const char *)what + 1, (int)len - 1);
    if (len > 12 && memcmp(what, "ms-settings:", 12) == 0) {
        WCHAR uri[512];
        int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (const char *)what, (int)len, uri, 511);
        if (n <= 0) return 0;
        uri[n] = 0;
        HRESULT com = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
        AllowSetForegroundWindow(ASFW_ANY);
        INT_PTR got = (INT_PTR)ShellExecuteW(NULL, L"open", uri, NULL, NULL, SW_SHOWNORMAL);
        if (SUCCEEDED(com)) CoUninitialize();
        return got > 32;
    }
    if (len > 1 && what[0] == 1) {
        WCHAR address[4096];
        int size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (const char *)what + 1, (int)len - 1, address, 4095);
        if (size <= 0) return 0;
        address[size] = 0;
        AllowSetForegroundWindow(ASFW_ANY);
        return (INT_PTR)ShellExecuteW(NULL, L"open", address, NULL, NULL, SW_SHOWNORMAL) > 32;
    }
    WCHAR target[2048] = L"shell:AppsFolder\\";
    int start = (int)wcslen(target);
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (const char *)what, (int)len, target + start, 2047 - start);
    if (n <= 0) return 0;
    target[start + n] = 0;
    HRESULT com = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    // The app may take the front: Windows only allows that when the program in front says so.
    AllowSetForegroundWindow(ASFW_ANY);
    INT_PTR got = (INT_PTR)ShellExecuteW(NULL, NULL, target, NULL, NULL, SW_SHOWNORMAL);
    if (SUCCEEDED(com)) CoUninitialize();
    return got > 32;
}

// Draws the icon of the app with this id into side * side RGBA pixels.
static uint32_t draw(const uint8_t *of, uint64_t of_len, uint64_t side, uint8_t *out, uint64_t room) {
    if (side == 0 || side > 1024 || room < side * side * 4) return 0;
    WCHAR target[2048] = L"shell:AppsFolder\\";
    int start = (int)wcslen(target);
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (const char *)of, (int)of_len, target + start, 2047 - start);
    if (n <= 0) return 0;
    target[start + n] = 0;
    HRESULT com = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    IShellItemImageFactory *icon = NULL;
    HBITMAP picture = NULL;
    SIZE size = { (LONG)side, (LONG)side };
    uint32_t drawn = 0;
    if (SUCCEEDED(SHCreateItemFromParsingName(target, NULL, &IID_IShellItemImageFactory, (void **)&icon)) &&
        SUCCEEDED(IShellItemImageFactory_GetImage(icon, size, SIIGBF_ICONONLY | SIIGBF_SCALEUP, &picture))) {
        BITMAPINFO want = { .bmiHeader = { .biSize = sizeof(BITMAPINFOHEADER), .biWidth = size.cx, .biHeight = -size.cy, .biPlanes = 1, .biBitCount = 32, .biCompression = BI_RGB } };
        HDC screen = GetDC(NULL);
        drawn = GetDIBits(screen, picture, 0, (UINT)side, out, &want, DIB_RGB_COLORS) == (int)side;
        ReleaseDC(NULL, screen);
    }
    // Blue comes first here, and colours are multiplied by their alpha. Ours are neither.
    for (uint64_t i = 0; drawn && i < side * side * 4; i += 4) {
        uint32_t a = out[i + 3], b = out[i];
        out[i] = out[i + 2];
        out[i + 2] = (uint8_t)b;
        for (int c = 0; c < 3; c++) {
            uint32_t v = a ? (out[i + c] * 255 + a / 2) / a : 0;
            out[i + c] = v > 255 ? 255 : (uint8_t)v;
        }
    }
    if (picture) DeleteObject(picture);
    if (icon) IShellItemImageFactory_Release(icon);
    if (SUCCEEDED(com)) CoUninitialize();
    return drawn;
}

// One icon at a time is found on a thread of its own, for the same reason as the apps.
enum { NOTHING, ASKED, DRAWING, DRAWN, ID_MOST = 2048, KEPT_MS = 200 };
static SRWLOCK icon_lock = SRWLOCK_INIT;
static CONDITION_VARIABLE icon_asked = CONDITION_VARIABLE_INIT, icon_came = CONDITION_VARIABLE_INIT;
static struct { uint8_t id[ID_MOST]; uint64_t length, side; uint8_t *pixels; uint32_t drawn; int step; uint64_t at; } one;
static bool drawing_starts;

static DWORD WINAPI draw_icons(void *unused) {
    (void)unused;
    AcquireSRWLockExclusive(&icon_lock);
    for (;;) {
        while (one.step != ASKED) SleepConditionVariableSRW(&icon_asked, &icon_lock, INFINITE, 0);
        one.step = DRAWING;
        // Nobody else touches it until it is drawn.
        ReleaseSRWLockExclusive(&icon_lock);
        uint64_t room = one.side * one.side * 4;
        free(one.pixels);
        one.pixels = calloc(1, room);
        one.drawn = one.pixels ? draw(one.id, one.length, one.side, one.pixels, room) : 0;
        AcquireSRWLockExclusive(&icon_lock);
        one.step = DRAWN;
        one.at = GetTickCount64();
        WakeAllConditionVariable(&icon_came);
    }
}

static bool is_one(const uint8_t *of, uint64_t of_len, uint64_t side) { return one.length == of_len && one.side == side && !memcmp(one.id, of, of_len); }

uint32_t orlok_icon_ready(const uint8_t *of, uint64_t of_len, uint64_t side, uint32_t wait) {
    if (of_len > ID_MOST || side == 0 || side > 1024) return 1; // no icon, and `draw` says so at once
    uint64_t until = GetTickCount64() + wait;
    bool ready = false;
    AcquireSRWLockExclusive(&icon_lock);
    if (!drawing_starts) {
        HANDLE thread = CreateThread(NULL, 0, draw_icons, NULL, 0, NULL);
        if (!thread) { ReleaseSRWLockExclusive(&icon_lock); return 1; }
        CloseHandle(thread);
        drawing_starts = true;
    }
    for (;;) {
        ready = one.step == DRAWN && is_one(of, of_len, side);
        if (ready) break;
        uint64_t now = GetTickCount64();
        // Two windows may ask in turns. What one is waiting for stays for a moment, or both would wait for ever.
        if (one.step == NOTHING || (one.step == DRAWN && now - one.at > KEPT_MS)) {
            memcpy(one.id, of, of_len);
            one.length = of_len; one.side = side; one.step = ASKED;
            WakeConditionVariable(&icon_asked);
        }
        if (now >= until) break;
        SleepConditionVariableSRW(&icon_came, &icon_lock, (DWORD)(until - now), 0);
    }
    ReleaseSRWLockExclusive(&icon_lock);
    return ready;
}

uint32_t orlok_draw_icon(const uint8_t *of, uint64_t of_len, uint64_t side, uint8_t *out, uint64_t room) {
    AcquireSRWLockExclusive(&icon_lock);
    bool have = one.step == DRAWN && is_one(of, of_len, side) && room >= side * side * 4;
    uint32_t drawn = have ? one.drawn : 0;
    if (drawn) memcpy(out, one.pixels, side * side * 4);
    if (have) one.step = NOTHING;
    ReleaseSRWLockExclusive(&icon_lock);
    return have ? drawn : draw(of, of_len, side, out, room);
}

// The person's own programs that run: one line each, the process id, a tab, the path of its program, a
// tab, and the name of its program. Answers how many bytes that is, and writes them only when they all fit.
uint64_t orlok_running_list(uint8_t *out, uint64_t room) {
    Text t = { out, room, 0 };
    DWORD session = 0;
    ProcessIdToSessionId(GetCurrentProcessId(), &session);
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    PROCESSENTRY32W e = { .dwSize = sizeof e };
    for (BOOL more = Process32FirstW(snap, &e); more; more = Process32NextW(snap, &e)) {
        DWORD theirs = 0;
        if (!ProcessIdToSessionId(e.th32ProcessID, &theirs) || theirs != session) continue;
        HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, e.th32ProcessID);
        if (!p) continue;
        WCHAR path[MAX_PATH * 4];
        DWORD size = sizeof path / sizeof *path;
        BOOL named = QueryFullProcessImageNameW(p, 0, path, &size);
        CloseHandle(p);
        if (!named) continue;
        WCHAR pid[16];
        wsprintfW(pid, L"%lu", e.th32ProcessID);
        put(&t, pid, '\t');
        put(&t, path, '\t');
        put(&t, e.szExeFile, '\n');
    }
    CloseHandle(snap);
    return t.used;
}

typedef struct { DWORD pid; UINT closed; } Closing;

static BOOL CALLBACK close_one(HWND w, LPARAM data) {
    Closing *c = (Closing *)data;
    DWORD owner = 0;
    GetWindowThreadProcessId(w, &owner);
    if (owner == c->pid && IsWindowVisible(w) && !GetWindow(w, GW_OWNER)) { PostMessageW(w, WM_CLOSE, 0, 0); c->closed++; }
    return TRUE;
}

// Asks a program to end by closing its windows, as their close buttons would, or with 'force' ends it
// at once. Answers 1 when it was asked.
uint32_t orlok_running_end(uint64_t pid, uint32_t force) {
    if (pid == 0 || pid == GetCurrentProcessId() || pid > 0xFFFFFFFFu) return 0;
    if (force) {
        HANDLE p = OpenProcess(PROCESS_TERMINATE, FALSE, (DWORD)pid);
        if (!p) return 0;
        BOOL ended = TerminateProcess(p, 1);
        CloseHandle(p);
        return ended != 0;
    }
    Closing c = { (DWORD)pid, 0 };
    EnumWindows(close_one, (LPARAM)&c);
    return c.closed > 0;
}

// Whether a process with this id still runs.
uint32_t orlok_running_alive(uint64_t pid) {
    HANDLE p = OpenProcess(SYNCHRONIZE, FALSE, (DWORD)pid);
    if (!p) return 0;
    DWORD state = WaitForSingleObject(p, 0);
    CloseHandle(p);
    return state == WAIT_TIMEOUT;
}
