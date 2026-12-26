// X11: takes the shortcuts that work in every app: the launcher's, and those of single rows. On a connection of its
// own, so its events stay apart.
#include "wayland.h"
#include <stdint.h>
#include <stdlib.h>
#include <xcb/xcb.h>

static xcb_connection_t *conn;
static xcb_window_t root;
static uint32_t want_key, want_mods;
static xcb_keycode_t code;
static xcb_timestamp_t released;

// The shortcuts of single rows, by the place the app gave each.
#define ROWS 64
static uint32_t row_key[ROWS], row_mods[ROWS];
static xcb_keycode_t row_code[ROWS];
static uint64_t pressed_rows;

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

static void ungrab(xcb_keycode_t *at, uint32_t mods) {
    for (int i = 0; *at && i < 4; i++) xcb_ungrab_key(conn, *at, root, (uint16_t)(mods | locks[i]));
    *at = 0;
}

// Takes keys once for each way the locks can stand, or not at all.
static bool grab(xcb_keycode_t *at, uint32_t keysym, uint32_t mods) {
    *at = keysym ? code_of(keysym) : 0;
    bool ours = *at != 0;
    for (int i = 0; ours && i < 4; i++) {
        xcb_generic_error_t *e = xcb_request_check(conn, xcb_grab_key_checked(
            conn, 1, root, (uint16_t)(mods | locks[i]), *at, XCB_GRAB_MODE_ASYNC, XCB_GRAB_MODE_ASYNC));
        ours = !e;
        free(e);
    }
    if (!ours) ungrab(at, mods);
    xcb_flush(conn);
    return ours;
}

static void let_go(void) { ungrab(&code, want_mods); }
static bool take(void) { return grab(&code, want_key, want_mods); }

static bool connected(void) {
    if (!conn) conn = xcb_connect(NULL, NULL);
    if (xcb_connection_has_error(conn)) { xcb_disconnect(conn); conn = NULL; return false; }
    root = xcb_setup_roots_iterator(xcb_get_setup(conn)).data->root;
    return true;
}

// The connection stays for as long as the program runs, so what is watched for presses stays the same.
int32_t orlok_grab_keys(uint32_t keysym, uint32_t mods) {
    if (orlok_on_wayland()) { orlok_ask_desktop(keysym, mods); return -3; }
    if (!connected()) return -1;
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

// A row's keys, at its place. 1 when they are ours, 0 when another program has them, -3 on Wayland, where a program
// has one shortcut at most and that one opens the launcher.
int32_t orlok_grab_row(uint32_t slot, uint32_t keysym, uint32_t mods) {
    if (orlok_on_wayland()) return -3;
    if (slot >= ROWS || !connected()) return 0;
    ungrab(&row_code[slot], row_mods[slot]);
    row_key[slot] = keysym;
    row_mods[slot] = mods;
    return grab(&row_code[slot], keysym, mods) ? 1 : 0;
}

void orlok_release_rows(void) {
    if (!conn) return;
    for (int i = 0; i < ROWS; i++) { ungrab(&row_code[i], row_mods[i]); row_key[i] = 0; }
    xcb_flush(conn);
}

// What to watch for presses of any of them, or -1.
int32_t orlok_keys_fd(void) { return conn ? xcb_get_file_descriptor(conn) : -1; }

// The launcher's presses are counted. Those of rows are kept, one bit for each place, until they are asked for.
uint32_t orlok_key_presses(void) {
    uint32_t count = 0;
    xcb_generic_event_t *e;
    while (conn && (e = xcb_poll_for_event(conn)) != NULL) {
        switch (e->response_type & 0x7f) {
        case XCB_KEY_PRESS: { // a key held down lets go and presses again in the same instant
            xcb_key_press_event_t *k = (xcb_key_press_event_t *)e;
            if (k->time == released) break;
            uint32_t mods = k->state & ~(uint32_t)(XCB_MOD_MASK_LOCK | XCB_MOD_MASK_2) & 0xFF;
            bool row = false;
            for (int i = 0; i < ROWS; i++) {
                if (row_code[i] && k->detail == row_code[i] && mods == row_mods[i]) { pressed_rows |= (uint64_t)1 << i; row = true; }
            }
            if (!row && code) count++; // the launcher's, as it was before rows had keys of their own
            break;
        }
        case XCB_KEY_RELEASE: released = ((xcb_key_release_event_t *)e)->time; break;
        case XCB_MAPPING_NOTIFY: // another keyboard layout
            let_go(); take();
            for (int i = 0; i < ROWS; i++) if (row_key[i]) { ungrab(&row_code[i], row_mods[i]); grab(&row_code[i], row_key[i], row_mods[i]); }
            break;
        }
        free(e);
    }
    return count;
}

uint64_t orlok_row_presses(void) {
    uint64_t out = pressed_rows;
    pressed_rows = 0;
    return out;
}
