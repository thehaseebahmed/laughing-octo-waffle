// Where this PC is and how it writes the time. See place.blood for the words this answers with.
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>

// Windows has its own names for zones. Its ICU library, there since Windows 10 1903, knows everyone else's.
static void zone_name(char *name, int room) {
    typedef int32_t (*Default)(uint16_t *, int32_t, int *);
    HMODULE icu = LoadLibraryExW(L"icu.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!icu) return;
    Default zone = (Default)(void *)GetProcAddress(icu, "ucal_getDefaultTimeZone");
    uint16_t wide[128] = {0};
    int problem = 0;
    int32_t used = zone ? zone(wide, 127, &problem) : 0;
    if (problem <= 0 && used > 0 && used < 127) WideCharToMultiByte(CP_UTF8, 0, (wchar_t *)wide, -1, name, room, NULL, NULL);
    FreeLibrary(icu);
}

static int setting(LCTYPE which) {
    wchar_t text[16];
    return GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, which, text, 16) ? text[0] - L'0' : 0;
}

// 1 for dark, 0 for light.
int32_t orlok_dark(void) {
    DWORD light = 1, size = sizeof light;
    RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"AppsUseLightTheme", RRF_RT_REG_DWORD, NULL, &light, &size);
    return light == 0;
}

uint64_t orlok_place(uint8_t *out, uint64_t room) {
    char zone[128] = "";
    zone_name(zone, sizeof zone);
    DYNAMIC_TIME_ZONE_INFORMATION here;
    DWORD season = GetDynamicTimeZoneInformation(&here);
    long west = here.Bias + (season == TIME_ZONE_ID_DAYLIGHT ? here.DaylightBias : season == TIME_ZONE_ID_STANDARD ? here.StandardBias : 0);
    wchar_t clock[80] = L"";
    GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_SSHORTTIME, clock, 80);
    int whole_day = wcschr(clock, L'H') != NULL;
    // 0 is Monday there.
    int first = (setting(LOCALE_IFIRSTDAYOFWEEK) + 1) % 7;
    // The week with 1 January, the first full week, or the first with four days.
    int rule = setting(LOCALE_IFIRSTWEEKOFYEAR);
    wchar_t money[9] = L"";
    GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_SINTLSYMBOL, money, 9);
    // "3;0" is threes, and "3;2;0" three and then twos. "0;0" is none.
    wchar_t point[4] = L".", between[4] = L",", sizes[10] = L"";
    GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_SDECIMAL, point, 4);
    GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_STHOUSAND, between, 4);
    GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_SGROUPING, sizes, 10);
    int last = sizes[0] - L'0', others = wcslen(sizes) >= 5 ? sizes[2] - L'0' : last;
    char marks[2][16] = {{0}};
    WideCharToMultiByte(CP_UTF8, 0, point, -1, marks[0], 16, NULL, NULL);
    if (last) WideCharToMultiByte(CP_UTF8, 0, between, -1, marks[1], 16, NULL, NULL);
    char text[256];
    int used = snprintf(text, sizeof text, "%s\t%ld\t%d\t%d\t%d\t%.3ls\t%s\t%s\t%d\t%d", zone, -west, whole_day, first, rule == 1 ? 7 : rule == 2 ? 4 : 1, money, marks[0], marks[1], last, others);
    if (used < 0 || (size_t)used >= sizeof text) return 0;
    if ((uint64_t)used <= room) memcpy(out, text, (size_t)used);
    return (uint64_t)used;
}
