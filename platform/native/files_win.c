// Windows: shows a file in Explorer, and moves one to the Recycle Bin.
#define COBJMACROS
#include <stdint.h>
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>

// Ends in two zeros, as a list of one.
static bool wide(const uint8_t *path, uint64_t len, WCHAR out[MAX_PATH + 2]) {
    int n = len && len < 4096 ? MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (const char *)path, (int)len, out, MAX_PATH) : 0;
    if (n <= 0) return false;
    for (int i = 0; i < n; i++) if (out[i] == L'/') out[i] = L'\\';
    out[n] = out[n + 1] = 0;
    return GetFileAttributesW(out) != INVALID_FILE_ATTRIBUTES;
}

uint32_t orlok_show_file(const uint8_t *path, uint64_t len) {
    WCHAR file[MAX_PATH + 2];
    if (!wide(path, len, file)) return 0;
    HRESULT com = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    PIDLIST_ABSOLUTE item = ILCreateFromPathW(file);
    AllowSetForegroundWindow(ASFW_ANY);
    bool shown = item && SUCCEEDED(SHOpenFolderAndSelectItems(item, 0, NULL, 0));
    if (item) ILFree(item);
    if (SUCCEEDED(com)) CoUninitialize();
    return shown;
}

uint32_t orlok_trash_file(const uint8_t *path, uint64_t len) {
    WCHAR file[MAX_PATH + 2];
    if (!wide(path, len, file)) return 0;
    // With the warning on, Windows asks before it deletes for good what does not fit in the bin, instead of doing it.
    SHFILEOPSTRUCTW act = { .wFunc = FO_DELETE, .pFrom = file, .fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_WANTNUKEWARNING | FOF_NOERRORUI };
    return SHFileOperationW(&act) == 0 && !act.fAnyOperationsAborted;
}
