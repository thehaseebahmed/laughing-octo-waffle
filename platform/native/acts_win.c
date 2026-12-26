// The system's own actions on Windows. None of them forces an app to close.
#define COBJMACROS
#include <windows.h>
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <powrprof.h>
#include <shellapi.h>
#include <shlobj.h>
#include <stdbool.h>
#include <stdint.h>

// The names of these are in no library that Windows programs link with.
static const GUID SOUND_DEVICES = {0xbcde0395, 0xe52f, 0x467c, {0x8e, 0x3d, 0xc4, 0x57, 0x92, 0x91, 0x69, 0x2e}};
static const GUID SOUND_DEVICES_CALLS = {0xa95664d2, 0x9614, 0x4f35, {0xa7, 0x46, 0xde, 0x8d, 0xb6, 0x36, 0x17, 0xe6}};
static const GUID VOLUME_CALLS = {0x5cdf2c82, 0x841e, 0x4546, {0x97, 0x22, 0x0c, 0xf7, 0x40, 0x78, 0x22, 0x9a}};

static bool leave(UINT how) {
    HANDLE token;
    TOKEN_PRIVILEGES want = {.PrivilegeCount = 1};
    want.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
    if (how != EWX_LOGOFF && OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &token)) {
        if (LookupPrivilegeValueW(NULL, L"SeShutdownPrivilege", &want.Privileges[0].Luid)) AdjustTokenPrivileges(token, FALSE, &want, 0, NULL, NULL);
        CloseHandle(token);
    }
    return ExitWindowsEx(how, SHTDN_REASON_MAJOR_OTHER | SHTDN_REASON_FLAG_PLANNED);
}

static bool tap(WORD hold, WORD key) {
    INPUT in[4] = {0};
    UINT n = 0;
    if (hold) in[n++] = (INPUT){.type = INPUT_KEYBOARD, .ki.wVk = hold};
    in[n++] = (INPUT){.type = INPUT_KEYBOARD, .ki.wVk = key};
    in[n++] = (INPUT){.type = INPUT_KEYBOARD, .ki = {.wVk = key, .dwFlags = KEYEVENTF_KEYUP}};
    if (hold) in[n++] = (INPUT){.type = INPUT_KEYBOARD, .ki = {.wVk = hold, .dwFlags = KEYEVENTF_KEYUP}};
    return SendInput(n, in, sizeof *in) == n;
}

// The microphone: muted or not now, 2 for muted and 3 for not, or 0 when it could not be changed.
static uint32_t microphone(void) {
    IMMDeviceEnumerator *all = NULL;
    IMMDevice *mic = NULL;
    IAudioEndpointVolume *volume = NULL;
    HRESULT com = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    uint32_t answer = 0;
    if (SUCCEEDED(CoCreateInstance(&SOUND_DEVICES, NULL, CLSCTX_ALL, &SOUND_DEVICES_CALLS, (void **)&all))
        && SUCCEEDED(IMMDeviceEnumerator_GetDefaultAudioEndpoint(all, eCapture, eCommunications, &mic))
        && SUCCEEDED(IMMDevice_Activate(mic, &VOLUME_CALLS, CLSCTX_ALL, NULL, (void **)&volume))) {
        BOOL quiet = FALSE;
        if (SUCCEEDED(IAudioEndpointVolume_GetMute(volume, &quiet)) && SUCCEEDED(IAudioEndpointVolume_SetMute(volume, !quiet, NULL))
            && SUCCEEDED(IAudioEndpointVolume_GetMute(volume, &quiet)))
            answer = quiet ? 2 : 3;
    }
    if (volume) IAudioEndpointVolume_Release(volume);
    if (mic) IMMDevice_Release(mic);
    if (all) IMMDeviceEnumerator_Release(all);
    if (SUCCEEDED(com)) CoUninitialize();
    return answer;
}

// Explorer's own switch for hidden files, and its windows told to look again. 2 when they show now, 3 when not.
static BOOL CALLBACK refresh_folder(HWND window, LPARAM unused) {
    (void)unused;
    WCHAR kind[64];
    if (GetClassNameW(window, kind, 64) && (!lstrcmpW(kind, L"CabinetWClass") || !lstrcmpW(kind, L"Progman") || !lstrcmpW(kind, L"WorkerW"))) {
        HWND view = FindWindowExW(window, NULL, L"SHELLDLL_DefView", NULL);
        // 41504 is the command behind Explorer's own Refresh.
        if (view) PostMessageW(view, WM_COMMAND, 41504, 0);
    }
    return TRUE;
}

static uint32_t hidden_files(void) {
    const WCHAR *where = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced";
    DWORD hidden = 2, size = sizeof hidden;
    RegGetValueW(HKEY_CURRENT_USER, where, L"Hidden", RRF_RT_REG_DWORD, NULL, &hidden, &size);
    // 1 shows them, and 2 does not.
    hidden = hidden == 1 ? 2 : 1;
    if (RegSetKeyValueW(HKEY_CURRENT_USER, where, L"Hidden", REG_DWORD, &hidden, sizeof hidden)) return 0;
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, NULL, NULL);
    EnumWindows(refresh_folder, 0);
    return hidden == 1 ? 2 : 3;
}

// step: 0 sets the volume to 'percent', 1 and -1 change it a little, 2 turns the sound off or on.
static bool sound(int step, uint32_t percent) {
    IMMDeviceEnumerator *all = NULL;
    IMMDevice *speaker = NULL;
    IAudioEndpointVolume *volume = NULL;
    HRESULT com = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED), done = E_FAIL;
    if (SUCCEEDED(CoCreateInstance(&SOUND_DEVICES, NULL, CLSCTX_ALL, &SOUND_DEVICES_CALLS, (void **)&all))
        && SUCCEEDED(IMMDeviceEnumerator_GetDefaultAudioEndpoint(all, eRender, eMultimedia, &speaker))
        && SUCCEEDED(IMMDevice_Activate(speaker, &VOLUME_CALLS, CLSCTX_ALL, NULL, (void **)&volume))) {
        float now = 0;
        BOOL quiet = FALSE;
        if (step == 2) {
            done = IAudioEndpointVolume_GetMute(volume, &quiet);
            if (SUCCEEDED(done)) done = IAudioEndpointVolume_SetMute(volume, !quiet, NULL);
        } else {
            IAudioEndpointVolume_GetMasterVolumeLevelScalar(volume, &now);
            float to = step ? now + 0.05f * (float)step : (float)percent / 100.0f;
            done = IAudioEndpointVolume_SetMasterVolumeLevelScalar(volume, to < 0 ? 0 : to > 1 ? 1 : to, NULL);
            if (SUCCEEDED(done) && to > 0) IAudioEndpointVolume_SetMute(volume, FALSE, NULL);
        }
    }
    if (volume) IAudioEndpointVolume_Release(volume);
    if (speaker) IMMDevice_Release(speaker);
    if (all) IMMDeviceEnumerator_Release(all);
    if (SUCCEEDED(com)) CoUninitialize();
    return SUCCEEDED(done);
}

static bool switch_look(void) {
    const WCHAR *where = L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize";
    DWORD light = 1, size = sizeof light;
    RegGetValueW(HKEY_CURRENT_USER, where, L"AppsUseLightTheme", RRF_RT_REG_DWORD, NULL, &light, &size);
    light = !light;
    if (RegSetKeyValueW(HKEY_CURRENT_USER, where, L"AppsUseLightTheme", REG_DWORD, &light, sizeof light)) return false;
    RegSetKeyValueW(HKEY_CURRENT_USER, where, L"SystemUsesLightTheme", REG_DWORD, &light, sizeof light);
    SendMessageTimeoutW(HWND_BROADCAST, WM_SETTINGCHANGE, 0, (LPARAM)L"ImmersiveColorSet", SMTO_ABORTIFHUNG, 200, NULL);
    return true;
}

uint32_t orlok_act(uint32_t number, uint32_t value) {
    switch (number) {
        case 1: return LockWorkStation() != 0;
        case 2: return SetSuspendState(FALSE, FALSE, FALSE) != 0;
        case 3: return PostMessageW(HWND_BROADCAST, WM_SYSCOMMAND, SC_MONITORPOWER, 2) != 0;
        case 4: return PostMessageW(GetDesktopWindow(), WM_SYSCOMMAND, SC_SCREENSAVE, 0) != 0;
        case 5: return leave(EWX_REBOOT);
        case 6: return leave(EWX_POWEROFF);
        case 7: return leave(EWX_LOGOFF);
        case 8: return tap(0, VK_MEDIA_PLAY_PAUSE);
        case 9: return tap(0, VK_MEDIA_NEXT_TRACK);
        case 10: return tap(0, VK_MEDIA_PREV_TRACK);
        case 11: return sound(2, 0);
        case 12: return sound(1, 0);
        case 13: return sound(-1, 0);
        case 14: return sound(0, value);
        case 15: return tap(VK_LWIN, 'D');
        case 16: return switch_look();
        case 17: return (INT_PTR)ShellExecuteW(NULL, NULL, L"shell:RecycleBinFolder", NULL, NULL, SW_SHOWNORMAL) > 32;
        case 18: {
            HRESULT how = SHEmptyRecycleBinW(NULL, NULL, SHERB_NOCONFIRMATION | SHERB_NOPROGRESSUI | SHERB_NOSOUND);
            // It says E_UNEXPECTED about a bin that is empty already.
            return SUCCEEDED(how) || how == E_UNEXPECTED;
        }
        case 19: return microphone();
        case 21: return hidden_files();
        default: return 0;
    }
}

// Core Audio's questions are a Mac's alone. A status of 1 says so.
uint64_t orlok_mic(uint32_t op, uint32_t device, uint32_t value) {
    (void)op;
    (void)device;
    (void)value;
    return (uint64_t)1 << 32;
}
