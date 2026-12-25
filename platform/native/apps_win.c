// The apps Windows lists in its Start menu, from classic programs to Store apps, and opening one.
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <initguid.h>
#include <windows.h>
#include <knownfolders.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <stdint.h>
#include <string.h>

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

// Writes one line per app: its id, a tab, and its name. Answers how many bytes that is, even when
// there is no room, so the caller can come back with more.
uint64_t waffle_app_facts(const uint8_t *of, uint64_t of_len, uint8_t *out, uint64_t room) {
    (void)of; (void)of_len;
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
                put(&t, name, '\n');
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

// 'what' is an app's id from the list. Answers 1 once Windows has started it.
uint32_t waffle_open_app(const uint8_t *what, uint64_t len) {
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
