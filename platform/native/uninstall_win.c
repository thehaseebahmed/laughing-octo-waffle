// Windows: an app is uninstalled by the uninstaller it registered, under the Uninstall key of CurrentVersion in both
// hives, 64 and 32 bits. Orlok finds it and starts it as it is written, after a question that shows
// it. It never removes a file itself, so the facts of a path are not needed here.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <wctype.h>

uint32_t orlok_path_facts(const uint8_t *path, uint64_t n) { (void)path; (void)n; return 0; }
uint64_t orlok_list_folder(const uint8_t *path, uint64_t n, uint8_t *out, uint64_t room) { (void)path; (void)n; (void)out; (void)room; return 0; }
uint64_t orlok_link_target(const uint8_t *path, uint64_t n, uint8_t *out, uint64_t room) { (void)path; (void)n; (void)out; (void)room; return 0; }
uint64_t orlok_tree_size(const uint8_t *path, uint64_t n, uint64_t most) { (void)path; (void)n; (void)most; return 0; }
uint32_t orlok_full_disk_access(void) { return 0; }
uint64_t orlok_bundle_info(const uint8_t *path, uint64_t n, uint8_t *out, uint64_t room) { (void)path; (void)n; (void)out; (void)room; return 0; }
uint64_t orlok_own_bundle(uint8_t *out, uint64_t room) { (void)out; (void)room; return 0; }

static wchar_t *wide(const uint8_t *s, uint64_t n) {
    int len = MultiByteToWideChar(CP_UTF8, 0, (const char *)s, (int)n, NULL, 0);
    wchar_t *w = calloc((size_t)len + 1, sizeof *w);
    if (w) MultiByteToWideChar(CP_UTF8, 0, (const char *)s, (int)n, w, len);
    return w;
}

static void lower(wchar_t *s) { for (; *s; s++) *s = towlower(*s); }

static int value(HKEY key, const wchar_t *name, wchar_t *out, DWORD room) {
    DWORD type = 0, size = room * sizeof(wchar_t);
    if (RegQueryValueExW(key, name, NULL, &type, (BYTE *)out, &size) != ERROR_SUCCESS || (type != REG_SZ && type != REG_EXPAND_SZ)) return 0;
    out[room - 1] = 0;
    return out[0] != 0;
}

// A program's folder, from a path that may be quoted and may end in ",0".
static void folder_of(wchar_t *path) {
    wchar_t *s = path;
    if (*s == L'"') { memmove(s, s + 1, (wcslen(s)) * sizeof *s); wchar_t *q = wcschr(s, L'"'); if (q) *q = 0; }
    wchar_t *comma = wcsrchr(s, L','); if (comma && comma > wcsrchr(s, L'\\')) *comma = 0;
    wchar_t *slash = wcsrchr(s, L'\\'); if (slash) *slash = 0;
}

static int starts(const wchar_t *s, const wchar_t *with) { size_t n = wcslen(with); return n > 3 && wcsncmp(s, with, n) == 0 && (s[n] == 0 || s[n] == L'\\'); }

// The entry whose name is the app's, or whose folder holds the program. Writes its command as UTF-8.
uint64_t orlok_uninstaller(const uint8_t *place, uint64_t pn, const uint8_t *title, uint64_t tn, uint8_t *out, uint64_t room) {
    wchar_t *program = wide(place, pn), *name = wide(title, tn);
    if (!program || !name) { free(program); free(name); return 0; }
    lower(program); lower(name);
    const wchar_t *path = L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall";
    struct { HKEY hive; REGSAM view; } hives[] = { {HKEY_CURRENT_USER, 0}, {HKEY_LOCAL_MACHINE, KEY_WOW64_64KEY}, {HKEY_LOCAL_MACHINE, KEY_WOW64_32KEY} };
    wchar_t found[4096] = L"";
    for (int h = 0; h < 3 && !found[0]; h++) {
        HKEY all;
        if (RegOpenKeyExW(hives[h].hive, path, 0, KEY_READ | hives[h].view, &all) != ERROR_SUCCESS) continue;
        wchar_t sub[256];
        for (DWORD i = 0; !found[0]; i++) {
            DWORD len = 256;
            if (RegEnumKeyExW(all, i, sub, &len, NULL, NULL, NULL, NULL) != ERROR_SUCCESS) break;
            HKEY one;
            if (RegOpenKeyExW(all, sub, 0, KEY_READ | hives[h].view, &one) != ERROR_SUCCESS) continue;
            wchar_t command[4096], shown[512], where[2048], icon[2048];
            if (value(one, L"UninstallString", command, 4096)) {
                int fits = 0;
                if (value(one, L"DisplayName", shown, 512)) { lower(shown); fits = wcscmp(shown, name) == 0; }
                if (!fits && value(one, L"InstallLocation", where, 2048)) { lower(where); folder_of(where); fits = starts(program, where); }
                if (!fits && value(one, L"DisplayIcon", icon, 2048)) { lower(icon); folder_of(icon); fits = starts(program, icon); }
                if (fits) wcscpy(found, command);
            }
            RegCloseKey(one);
        }
        RegCloseKey(all);
    }
    free(program); free(name);
    if (!found[0]) return 0;
    int need = WideCharToMultiByte(CP_UTF8, 0, found, -1, NULL, 0, NULL, NULL) - 1;
    if (need > 0 && (uint64_t)need <= room) WideCharToMultiByte(CP_UTF8, 0, found, -1, (char *)out, need, NULL, NULL);
    return need > 0 ? (uint64_t)need : 0;
}

// As it is written: the command line goes to the system unchanged, with environment variables in it expanded, as
// Programs and Features does.
uint32_t orlok_start_uninstaller(const uint8_t *command, uint64_t n) {
    wchar_t *raw = wide(command, n);
    if (!raw) return 0;
    wchar_t line[8192];
    DWORD got = ExpandEnvironmentStringsW(raw, line, 8192);
    free(raw);
    if (got == 0 || got > 8192) return 0;
    STARTUPINFOW si = {0}; si.cb = sizeof si;
    PROCESS_INFORMATION pi;
    if (!CreateProcessW(NULL, line, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) return 0;
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    return 1;
}
