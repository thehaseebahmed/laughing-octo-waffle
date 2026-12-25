// X11: takes a shortcut that works in every app. On a connection of its own, so its events stay apart.
#include "wayland.h"
#include <stdint.h>
#include <stdlib.h>
#include <xcb/xcb.h>

static xcb_connection_t *conn;
static xcb_window_t root;
static uint32_t want_key, want_mods;
static xcb_keycode_t code;
static xcb_timestamp_t released;

// Num Lock and Caps Lock count as modifiers, so the shortcut is taken once for each way they can stand.
static const uint16_t locks[4] = { 0, XCB_MOD_MASK_LOCK, XCB_MOD_MASK_2, XCB_MOD_MASK_LOCK | XCB_MOD_MASK_2 };

static xcb_keycode_t code_of(uint32_t keysym) {
    const xcb_setup_t *setup = xcb_get_setup(conn);
    int first = setup->min_keycode, count = setup->max_keycode - first + 1;
    xcb_get_keyboard_mapping_reply_t *map = xcb_get_keyboard_mapping_reply(
        conn, xcb_get_keyboard_mapping(conn, (xcb_keycode_t)first, (uint8_t)count), NULL);
    xcb_keycode_t found = 0;
    for (int i = 0; map && !found && i < count; i++) {
        if (xcb_get_keyboard_mapping_keysyms(map)[i * map->keysyms_per_keycode] == keysym) found = (xcb_keycode_t)(first + i);
    }
    free(map);
    return found;
}

static void let_go(void) {
    for (int i = 0; code && i < 4; i++) xcb_ungrab_key(conn, code, root, (uint16_t)(want_mods | locks[i]));
    code = 0;
}

static bool take(void) {
    code = want_key ? code_of(want_key) : 0;
    bool ours = code != 0;
    for (int i = 0; ours && i < 4; i++) {
        xcb_generic_error_t *e = xcb_request_check(conn, xcb_grab_key_checked(
            conn, 1, root, (uint16_t)(want_mods | locks[i]), code, XCB_GRAB_MODE_ASYNC, XCB_GRAB_MODE_ASYNC));
        ours = !e;
        free(e);
    }
    if (!ours) let_go();
    xcb_flush(conn);
    return ours;
}

// The connection stays for as long as the program runs, so what is watched for presses stays the same.
int32_t orlok_grab_keys(uint32_t keysym, uint32_t mods) {
    if (orlok_on_wayland()) { orlok_ask_desktop(keysym, mods); return -3; }
    if (!conn) conn = xcb_connect(NULL, NULL);
    if (xcb_connection_has_error(conn)) { xcb_disconnect(conn); conn = NULL; return -1; }
    root = xcb_setup_roots_iterator(xcb_get_setup(conn)).data->root;
    let_go();
    want_key = keysym;
    want_mods = mods;
    return take() ? xcb_get_file_descriptor(conn) : -1;
}

void orlok_release_keys(void) {
    if (!conn) return;
    let_go();
    want_key = 0; // so that another keyboard layout does not take it back
    xcb_flush(conn);
}

uint32_t orlok_key_presses(void) {
    uint32_t count = 0;
    xcb_generic_event_t *e;
    while (conn && (e = xcb_poll_for_event(conn)) != NULL) {
        switch (e->response_type & 0x7f) {
        case XCB_KEY_PRESS: // a key held down lets go and presses again in the same instant
            if (((xcb_key_press_event_t *)e)->time != released) count++;
            break;
        case XCB_KEY_RELEASE: released = ((xcb_key_release_event_t *)e)->time; break;
        case XCB_MAPPING_NOTIFY: let_go(); take(); break; // another keyboard layout
        }
        free(e);
    }
    return count;
}
