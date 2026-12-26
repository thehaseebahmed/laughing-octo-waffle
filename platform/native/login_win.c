// The list of programs that Windows starts for this person at login.
#include <stdint.h>
#include <windows.h>

static const WCHAR *RUN = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", *NAME = L"Orlok";

static int wide(const uint8_t *text, uint64_t len, WCHAR out[1024]) {
    int n = len && len < 4096 ? MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (const char *)text, (int)len, out, 1023) : 0;
    out[n > 0 ? n : 0] = 0;
    return n;
}

uint32_t orlok_set_login(const uint8_t *command, uint64_t len) {
    WCHAR text[1024];
    if (!len) {
        LSTATUS gone = RegDeleteKeyValueW(HKEY_CURRENT_USER, RUN, NAME);
        return gone == ERROR_SUCCESS || gone == ERROR_FILE_NOT_FOUND;
    }
    int n = wide(command, len, text);
    return n > 0 && RegSetKeyValueW(HKEY_CURRENT_USER, RUN, NAME, REG_SZ, text, (DWORD)(n + 1) * sizeof *text) == ERROR_SUCCESS;
}

uint32_t orlok_is_login(const uint8_t *command, uint64_t len) {
    WCHAR text[1024], there[1024];
    DWORD size = sizeof there;
    if (wide(command, len, text) <= 0) return 0;
    return RegGetValueW(HKEY_CURRENT_USER, RUN, NAME, RRF_RT_REG_SZ, NULL, there, &size) == ERROR_SUCCESS && !lstrcmpW(text, there);
}

// orlok:// links: Windows asks the registry which program opens a scheme. Only this person's part of it is written.
static const WCHAR *SCHEME = L"Software\\Classes\\orlok", *SCHEME_COMMAND = L"Software\\Classes\\orlok\\shell\\open\\command";

uint32_t orlok_set_scheme(const uint8_t *command, uint64_t len) {
    WCHAR text[1024];
    if (!len) {
        LSTATUS gone = RegDeleteTreeW(HKEY_CURRENT_USER, SCHEME);
        return gone == ERROR_SUCCESS || gone == ERROR_FILE_NOT_FOUND;
    }
    int n = wide(command, len, text);
    static const WCHAR name[] = L"URL:Orlok";
    return n > 0
        && RegSetKeyValueW(HKEY_CURRENT_USER, SCHEME, NULL, REG_SZ, name, sizeof name) == ERROR_SUCCESS
        && RegSetKeyValueW(HKEY_CURRENT_USER, SCHEME, L"URL Protocol", REG_SZ, L"", sizeof(WCHAR)) == ERROR_SUCCESS
        && RegSetKeyValueW(HKEY_CURRENT_USER, SCHEME_COMMAND, NULL, REG_SZ, text, (DWORD)(n + 1) * sizeof *text) == ERROR_SUCCESS;
}

uint32_t orlok_has_scheme(const uint8_t *command, uint64_t len) {
    WCHAR text[1024], there[1024];
    DWORD size = sizeof there;
    if (wide(command, len, text) <= 0) return 0;
    return RegGetValueW(HKEY_CURRENT_USER, SCHEME_COMMAND, NULL, RRF_RT_REG_SZ, NULL, there, &size) == ERROR_SUCCESS && !lstrcmpW(text, there);
}
