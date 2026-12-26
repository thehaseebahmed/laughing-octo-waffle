// Windows: a window's classic menu, which older programs have, read with GetMenuItemInfoW and pressed with WM_COMMAND.
// Newer programs draw their own menus, and those say "has no menu that Orlok can read". Reading never opens a menu, so
// a submenu that is only filled in when it opens gives no rows.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

uint32_t orlok_menus_able(void) { return 1; }
uint32_t orlok_menus_allowed(void) { return 1; }
void orlok_menus_allow(void) {}

static HMENU menu_of(uint64_t target) {
    HWND w = (HWND)(uintptr_t)target;
    if (!w || !IsWindow(w)) return NULL;
    HMENU m = GetMenu(w);
    return m && IsMenu(m) && GetMenuItemCount(m) > 0 ? m : NULL;
}

uint32_t orlok_menu_bar(uint64_t target) { return menu_of(target) ? 1 : 0; }

typedef struct { uint8_t *out; uint64_t room; uint64_t used; ULONGLONG until; } Text;

static void put(Text *t, const char *s, size_t n) {
    if (t->used + n <= t->room) memcpy(t->out + t->used, s, n);
    t->used += n;
}

// The name without its access key's &, and what follows a tab, which is the shortcut's text.
static void name_of(const wchar_t *raw, char *name, size_t name_room, char *keys, size_t keys_room) {
    wchar_t plain[512], after[128];
    size_t n = 0, k = 0;
    int in_keys = 0;
    for (size_t i = 0; raw[i] && n + 1 < 512 && k + 1 < 128; i++) {
        wchar_t c = raw[i];
        if (!in_keys && c == L'\t') { in_keys = 1; continue; }
        if (!in_keys && c == L'&') { if (raw[i + 1] == L'&') { plain[n++] = L'&'; i++; } continue; }
        if (c == L'\n' || c == L'\r') c = L' ';
        if (in_keys) after[k++] = c; else plain[n++] = c;
    }
    plain[n] = 0;
    after[k] = 0;
    if (!WideCharToMultiByte(CP_UTF8, 0, plain, -1, name, (int)name_room, NULL, NULL)) name[0] = 0;
    if (!WideCharToMultiByte(CP_UTF8, 0, after, -1, keys, (int)keys_room, NULL, NULL)) keys[0] = 0;
}

static void walk(HMENU m, int depth, Text *t) {
    int count = GetMenuItemCount(m);
    for (int i = 0; i < count; i++) {
        if (GetTickCount64() >= t->until) return;
        wchar_t raw[512] = {0};
        MENUITEMINFOW info = { .cbSize = sizeof info, .fMask = MIIM_FTYPE | MIIM_STATE | MIIM_ID | MIIM_SUBMENU | MIIM_STRING, .dwTypeData = raw, .cch = 511 };
        if (!GetMenuItemInfoW(m, (UINT)i, TRUE, &info)) continue;
        char name[1600], keys[400], line[2200];
        name_of(raw, name, sizeof name, keys, sizeof keys);
        unsigned flags = 0;
        if (info.fState & (MFS_DISABLED | MFS_GRAYED)) flags |= 1;
        if (info.fType & MFT_SEPARATOR) flags |= 4;
        if (info.fType & (MFT_BITMAP | MFT_OWNERDRAW)) flags |= 8;
        if (info.hSubMenu && GetMenuItemCount(info.hSubMenu) <= 0) flags |= 16;
        // Windows has no Command key: bit 3 says so, and the shortcut's text stands as it is written.
        int n = snprintf(line, sizeof line, "%d\t%u\t%u\t%s\t%d\t%s\n", depth, flags, info.hSubMenu ? 0u : (unsigned)info.wID, keys, keys[0] ? 8 : 0, name);
        if (n > 0) put(t, line, (size_t)n < sizeof line ? (size_t)n : sizeof line - 1);
        if (info.hSubMenu && GetMenuItemCount(info.hSubMenu) > 0) walk(info.hSubMenu, depth + 1, t);
    }
}

uint64_t orlok_menu_read(uint64_t target, uint8_t *out, uint64_t room) {
    HMENU m = menu_of(target);
    if (!m) return 0;
    // The bar's items are its menus, as a Mac's are, so they stand one level up.
    Text t = { out, room, 0, GetTickCount64() + 1000 };
    walk(m, 0, &t);
    return t.used;
}

// The item at the path, read again as the walk read it, so that a row that was shown is found, or nothing is.
static int find(HMENU m, char parts[][1600], int count, int at, UINT *id) {
    int n = GetMenuItemCount(m);
    for (int i = 0; i < n; i++) {
        wchar_t raw[512] = {0};
        MENUITEMINFOW info = { .cbSize = sizeof info, .fMask = MIIM_FTYPE | MIIM_STATE | MIIM_ID | MIIM_SUBMENU | MIIM_STRING, .dwTypeData = raw, .cch = 511 };
        if (!GetMenuItemInfoW(m, (UINT)i, TRUE, &info)) continue;
        char name[1600], keys[400];
        name_of(raw, name, sizeof name, keys, sizeof keys);
        if (strcmp(name, parts[at]) != 0) continue;
        if (at + 1 == count) {
            if (info.hSubMenu || (info.fState & (MFS_DISABLED | MFS_GRAYED)) || (info.fType & MFT_SEPARATOR)) return 0;
            *id = info.wID;
            return 1;
        }
        if (info.hSubMenu && find(info.hSubMenu, parts, count, at + 1, id)) return 1;
    }
    return 0;
}

uint32_t orlok_menu_press(uint64_t target, const uint8_t *path, uint64_t path_len, uint64_t command) {
    HMENU m = menu_of(target);
    if (!m) return 0;
    static char parts[24][1600];
    int count = 0;
    size_t start = 0;
    for (size_t i = 0; i <= path_len && count < 24; i++) {
        if (i == path_len || path[i] == 0x1f) {
            size_t n = i - start < 1599 ? i - start : 1599;
            memcpy(parts[count], path + start, n);
            parts[count][n] = 0;
            count++;
            start = i + 1;
        }
    }
    UINT id = 0;
    if (count == 0 || !find(m, parts, count, 0, &id) || id != (UINT)command) return 0;
    HWND w = (HWND)(uintptr_t)target;
    SetForegroundWindow(w);
    return PostMessageW(w, WM_COMMAND, MAKEWPARAM(id, 0), 0) ? 1 : 0;
}
