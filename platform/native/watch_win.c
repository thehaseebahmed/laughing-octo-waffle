// Windows: says when the settings file changes, however an editor saves it. Sleeps on a thread of its own until then.
#include <stdint.h>
#include <string.h>
#include <windows.h>

uint32_t orlok_tell(uint32_t number);
enum { RELOAD = 4, QUIET_MS = 150 };

static WCHAR folder[MAX_PATH], name[64];

static DWORD WINAPI run(void *unused) {
    (void)unused;
    HANDLE in = CreateFileW(folder, FILE_LIST_DIRECTORY, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
    if (in == INVALID_HANDLE_VALUE) return 0;
    alignas(DWORD) char events[4096];
    DWORD got;
    while (ReadDirectoryChangesW(in, events, sizeof events, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_LAST_WRITE, &got, NULL, NULL)) {
        bool ours = got == 0; // too many at once to list
        for (const char *at = events; got;) {
            const FILE_NOTIFY_INFORMATION *e = (const void *)at;
            int length = (int)(e->FileNameLength / sizeof(WCHAR));
            ours |= CompareStringOrdinal(e->FileName, length, name, -1, TRUE) == CSTR_EQUAL;
            if (!e->NextEntryOffset) break;
            at += e->NextEntryOffset;
        }
        if (!ours) continue;
        // An editor writes, renames and removes in one go. Windows keeps count while this waits.
        Sleep(QUIET_MS);
        orlok_tell(RELOAD);
    }
    CloseHandle(in);
    return 0;
}

uint32_t orlok_watch(const uint8_t *what, uint64_t len) {
    const char *in = (const char *)what, *file = in + strnlen(in, len) + 1;
    if (len < 4 || what[len - 1] != 0 || file >= in + len) return 0;
    if (!MultiByteToWideChar(CP_UTF8, 0, in, -1, folder, MAX_PATH) || !MultiByteToWideChar(CP_UTF8, 0, file, -1, name, 64)) return 0;
    HANDLE thread = CreateThread(NULL, 0, run, NULL, 0, NULL);
    if (!thread) return 0;
    CloseHandle(thread);
    return 1;
}
