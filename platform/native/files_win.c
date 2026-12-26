// Windows: shows a file in Explorer, and moves one to the Recycle Bin.
#define COBJMACROS
#include <stddef.h>
#include <stdint.h>
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>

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

// Explorer's own window to open a JSON file, or to save one as 'name', which asks before replacing a file.
uint64_t orlok_choose_file(uint32_t save, const uint8_t *name, uint64_t name_len, uint8_t *out, uint64_t room) {
    HRESULT com = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    IFileDialog *dialog = NULL;
    uint64_t used = 0;
    if (SUCCEEDED(CoCreateInstance(save ? &CLSID_FileSaveDialog : &CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER, &IID_IFileDialog, (void **)&dialog))) {
        COMDLG_FILTERSPEC kinds[] = { { L"Quicklinks", L"*.json" }, { L"All files", L"*.*" } };
        IFileDialog_SetFileTypes(dialog, 2, kinds);
        IFileDialog_SetDefaultExtension(dialog, L"json");
        DWORD how = 0;
        IFileDialog_GetOptions(dialog, &how);
        IFileDialog_SetOptions(dialog, how | FOS_FORCEFILESYSTEM | (save ? FOS_OVERWRITEPROMPT : FOS_FILEMUSTEXIST));
        WCHAR offered[MAX_PATH] = L"";
        if (save && name_len && name_len < 1024) {
            int n = MultiByteToWideChar(CP_UTF8, 0, (const char *)name, (int)name_len, offered, MAX_PATH - 1);
            offered[n > 0 ? n : 0] = 0;
            IFileDialog_SetFileName(dialog, offered);
        }
        IShellItem *picked = NULL;
        WCHAR *path = NULL;
        if (SUCCEEDED(IFileDialog_Show(dialog, NULL)) && SUCCEEDED(IFileDialog_GetResult(dialog, &picked)) &&
            SUCCEEDED(IShellItem_GetDisplayName(picked, SIGDN_FILESYSPATH, &path))) {
            int n = WideCharToMultiByte(CP_UTF8, 0, path, -1, NULL, 0, NULL, NULL);
            if (n > 1) {
                used = (uint64_t)(n - 1);
                // It writes the closing zero too, so it needs one byte more than it answers.
                if (used < room && WideCharToMultiByte(CP_UTF8, 0, path, -1, (char *)out, (int)room, NULL, NULL) == 0) used = 0;
                else if (used >= room) used = room + 1;
            }
        }
        CoTaskMemFree(path);
        if (picked) IShellItem_Release(picked);
        IFileDialog_Release(dialog);
    }
    if (SUCCEEDED(com)) CoUninitialize();
    return used;
}
