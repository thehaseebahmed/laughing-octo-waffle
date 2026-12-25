// X11: gives the keyboard back to a window and presses Control V there, or Control Shift V in a terminal.
#include "wayland.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <xcb/xcb.h>
#include <xcb/xtest.h>

static xcb_connection_t *conn;
static xcb_window_t root;

static bool connected(void) {
    if (!conn) conn = xcb_connect(NULL, NULL);
    if (xcb_connection_has_error(conn)) { xcb_disconnect(conn); conn = NULL; return false; }
    root = xcb_setup_roots_iterator(xcb_get_setup(conn)).data->root;
    return true;
}

static xcb_atom_t atom(const char *name) {
    xcb_intern_atom_reply_t *r = xcb_intern_atom_reply(conn, xcb_intern_atom(conn, 0, (uint16_t)strlen(name), name), NULL);
    xcb_atom_t a = r ? r->atom : XCB_ATOM_NONE;
    free(r);
    return a;
}

static uint32_t number_of(xcb_window_t w, const char *name, xcb_atom_t type) {
    xcb_get_property_reply_t *r = xcb_get_property_reply(conn, xcb_get_property(conn, 0, w, atom(name), type, 0, 1), NULL);
    uint32_t found = r && xcb_get_property_value_length(r) == 4 ? *(uint32_t *)xcb_get_property_value(r) : 0;
    free(r);
    return found;
}

uint64_t orlok_front(void) {
    if (orlok_on_wayland()) return orlok_wayland_front();
    if (!connected()) return 0;
    xcb_window_t w = number_of(root, "_NET_ACTIVE_WINDOW", XCB_ATOM_WINDOW);
    return w && number_of(w, "_NET_WM_PID", XCB_ATOM_CARDINAL) != (uint32_t)getpid() ? w : 0;
}

uint32_t orlok_paste_permit(uint64_t target) {
    if (orlok_on_wayland()) return orlok_wayland_can_paste(target);
    if (!connected()) return 0;
    const xcb_query_extension_reply_t *test = xcb_get_extension_data(conn, &xcb_test_id);
    return test && test->present ? 1 : 0;
}

void orlok_paste_ask(void) { }

void orlok_bring(uint64_t target) {
    if (orlok_on_wayland()) { orlok_wayland_bring(target); return; }
    if (!connected() || orlok_front() == target) return;
    xcb_client_message_event_t ev = { .response_type = XCB_CLIENT_MESSAGE, .format = 32, .window = (xcb_window_t)target, .type = atom("_NET_ACTIVE_WINDOW") };
    ev.data.data32[0] = 2; // the person asked for it
    xcb_send_event(conn, 0, root, XCB_EVENT_MASK_SUBSTRUCTURE_REDIRECT | XCB_EVENT_MASK_SUBSTRUCTURE_NOTIFY, (const char *)&ev);
    xcb_flush(conn);
}

bool orlok_is_terminal(const char *name) {
    static const char *const known[] = { "terminal", "xterm", "konsole", "kitty", "alacritty", "wezterm", "ghostty", "terminator", "tilix", "urxvt", "foot", "st-256color", "guake", "yakuake", "ptyxis", "kgx", "console" };
    for (size_t i = 0; i < sizeof known / sizeof *known; i++) if (strstr(name, known[i])) return true;
    return false;
}

// In a terminal Control V means something else. This knows them by the class of their window.
static bool is_terminal(xcb_window_t w) {
    xcb_get_property_reply_t *r = xcb_get_property_reply(conn, xcb_get_property(conn, 0, w, XCB_ATOM_WM_CLASS, XCB_ATOM_STRING, 0, 64), NULL);
    char class[257] = { 0 };
    int length = r ? xcb_get_property_value_length(r) : 0;
    if (length > 0) memcpy(class, xcb_get_property_value(r), (size_t)length);
    free(r);
    for (int i = 0; i < length; i++) {
        if (!class[i]) class[i] = ' ';
        if (class[i] >= 'A' && class[i] <= 'Z') class[i] = (char)(class[i] + 32);
    }
    return orlok_is_terminal(class);
}

static xcb_get_keyboard_mapping_reply_t *map;
static int first;

// The key that has this sign, or 0.
static xcb_keycode_t code_of(xcb_keysym_t sign) {
    for (int i = 0; map && i < xcb_get_keyboard_mapping_keysyms_length(map) / map->keysyms_per_keycode; i++) {
        for (int g = 0; g < map->keysyms_per_keycode && g < 4; g += 2) { // with no Shift, in either layout
            if (xcb_get_keyboard_mapping_keysyms(map)[i * map->keysyms_per_keycode + g] == sign) return (xcb_keycode_t)(first + i);
        }
    }
    return 0;
}

static void key(xcb_keycode_t code, bool down) { xcb_test_fake_input(conn, down ? XCB_KEY_PRESS : XCB_KEY_RELEASE, code, XCB_CURRENT_TIME, XCB_NONE, 0, 0, 0); }

uint32_t orlok_press_paste(uint64_t target) {
    if (orlok_on_wayland()) return orlok_wayland_press_paste(target);
    if (!connected() || orlok_front() != target) return 0;
    const xcb_setup_t *setup = xcb_get_setup(conn);
    first = setup->min_keycode;
    map = xcb_get_keyboard_mapping_reply(conn, xcb_get_keyboard_mapping(conn, (xcb_keycode_t)first, (uint8_t)(setup->max_keycode - first + 1)), NULL);
    xcb_keycode_t control = code_of(0xffe3), shift = code_of(0xffe1), v = code_of('v');
    if (!v) v = 55; // a layout with no Latin letters: apps go by the key's place then
    bool terminal = is_terminal((xcb_window_t)target), able = control && shift;
    xcb_query_keymap_reply_t *held = xcb_query_keymap_reply(conn, xcb_query_keymap(conn), NULL);
    xcb_get_modifier_mapping_reply_t *mods = xcb_get_modifier_mapping_reply(conn, xcb_get_modifier_mapping(conn), NULL);
    // Keys that are still down from the shortcut would change what the paste keys mean. Caps Lock and Num Lock stay.
    for (int m = 0; able && held && mods && m < 8; m++) {
        if (m == 1 || m == 4) continue;
        for (int i = 0; i < mods->keycodes_per_modifier; i++) {
            xcb_keycode_t code = xcb_get_modifier_mapping_keycodes(mods)[m * mods->keycodes_per_modifier + i];
            if (code && held->keys[code / 8] >> (code % 8) & 1) key(code, false);
        }
    }
    if (able) {
        key(control, true);
        if (terminal) key(shift, true);
        key(v, true);
        key(v, false);
        if (terminal) key(shift, false);
        key(control, false);
    }
    free(held);
    free(mods);
    free(map);
    map = NULL;
    xcb_flush(conn);
    return able;
}

// The second part of a window's class is what the app calls itself, such as "firefox".
size_t orlok_x11_app_name(xcb_connection_t *on, xcb_window_t w, char *out, size_t room) {
    xcb_get_property_reply_t *r = xcb_get_property_reply(on, xcb_get_property(on, 0, w, XCB_ATOM_WM_CLASS, XCB_ATOM_STRING, 0, 64), NULL);
    size_t length = r ? (size_t)xcb_get_property_value_length(r) : 0, used = 0;
    const char *both = length ? xcb_get_property_value(r) : NULL, *second = both ? memchr(both, 0, length) : NULL;
    if (second) {
        second++;
        used = strnlen(second, length - (size_t)(second - both));
        if (used >= room) used = room - 1;
        memcpy(out, second, used);
        out[used] = 0;
    }
    free(r);
    return used;
}

uint64_t orlok_app_name(uint64_t target, uint8_t *out, uint64_t room) {
    if (orlok_on_wayland()) return orlok_wayland_app_name(target, out, room);
    return target && connected() ? orlok_x11_app_name(conn, (xcb_window_t)target, (char *)out, room) : 0;
}
