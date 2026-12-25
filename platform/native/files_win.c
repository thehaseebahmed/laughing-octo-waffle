// Windows: shows a file in Explorer, and moves one to the Recycle Bin.
#define COBJMACROS
#include <stddef.h>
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

// Listens to the shell while it works, for one thing: a file that the bin cannot take must stay where it is. Without
// this, Windows deletes such a file for good. Calls that say nothing of interest are all answered by 'fine', which on
// 64 bits may ignore whatever else it is given.
static HRESULT STDMETHODCALLTYPE ask(IFileOperationProgressSink *me, REFIID what, void **out) {
    *out = IsEqualIID(what, &IID_IUnknown) || IsEqualIID(what, &IID_IFileOperationProgressSink) ? me : NULL;
    return *out ? S_OK : E_NOINTERFACE;
}
static ULONG STDMETHODCALLTYPE count(IFileOperationProgressSink *me) { (void)me; return 1; }
static HRESULT STDMETHODCALLTYPE fine(IFileOperationProgressSink *me) { (void)me; return S_OK; }
static HRESULT STDMETHODCALLTYPE before_delete(IFileOperationProgressSink *me, DWORD flags, IShellItem *item) {
    (void)me;
    (void)item;
    return flags & TSF_DELETE_RECYCLE_IF_POSSIBLE ? S_OK : E_ABORT;
}

// No window of the shell opens for this: its progress window brought the whole program down.
uint32_t orlok_trash_file(const uint8_t *path, uint64_t len) {
    WCHAR file[MAX_PATH + 2];
    if (!wide(path, len, file)) return 0;
    static IFileOperationProgressSinkVtbl calls;
    calls.QueryInterface = ask;
    calls.AddRef = calls.Release = count;
    void **rest = (void **)&calls.StartOperations;
    for (size_t i = 0; i < (sizeof calls - offsetof(IFileOperationProgressSinkVtbl, StartOperations)) / sizeof(void *); i++) rest[i] = (void *)fine;
    calls.PreDeleteItem = before_delete;
    IFileOperationProgressSink sink = { &calls };
    IFileOperation *work = NULL;
    IShellItem *item = NULL;
    BOOL stopped = TRUE;
    DWORD token = 0;
    HRESULT com = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    bool done = SUCCEEDED(CoCreateInstance(&CLSID_FileOperation, NULL, CLSCTX_ALL, &IID_IFileOperation, (void **)&work))
        && SUCCEEDED(SHCreateItemFromParsingName(file, NULL, &IID_IShellItem, (void **)&item))
        && SUCCEEDED(IFileOperation_SetOperationFlags(work, FOF_NO_UI | FOF_ALLOWUNDO | FOFX_EARLYFAILURE | FOFX_RECYCLEONDELETE))
        && SUCCEEDED(IFileOperation_Advise(work, &sink, &token))
        && SUCCEEDED(IFileOperation_DeleteItem(work, item, NULL))
        && SUCCEEDED(IFileOperation_PerformOperations(work))
        && SUCCEEDED(IFileOperation_GetAnyOperationsAborted(work, &stopped)) && !stopped;
    if (token) IFileOperation_Unadvise(work, token);
    if (item) IShellItem_Release(item);
    if (work) IFileOperation_Release(work);
    if (SUCCEEDED(com)) CoUninitialize();
    return done && GetFileAttributesW(file) == INVALID_FILE_ATTRIBUTES;
}
