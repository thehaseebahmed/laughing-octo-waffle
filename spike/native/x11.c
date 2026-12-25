// The two things Blood's ui does not do on X11: a system-wide shortcut and a frameless panel.
// Both use our own connection, so neither touches ui's.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <xcb/xcb.h>

static xcb_connection_t *conn;
static xcb_window_t root;
static uint8_t code;

static bool ready(void) {
    if (conn) return true;
    conn = xcb_connect(NULL, NULL);
    if (xcb_connection_has_error(conn)) { xcb_disconnect(conn); conn = NULL; return false; }
    root = xcb_setup_roots_iterator(xcb_get_setup(conn)).data->root;
    return true;
}

static uint8_t keycode_for(uint32_t keysym) {
    const xcb_setup_t *setup = xcb_get_setup(conn);
    uint8_t lo = setup->min_keycode, hi = setup->max_keycode, found = 0;
    xcb_get_keyboard_mapping_reply_t *map = xcb_get_keyboard_mapping_reply(
        conn, xcb_get_keyboard_mapping(conn, lo, (uint8_t)(hi - lo + 1)), NULL);
    if (!map) return 0;
    const xcb_keysym_t *syms = xcb_get_keyboard_mapping_keysyms(map);
    for (int i = 0; i < hi - lo + 1 && !found; i++) {
        if (syms[i * map->keysyms_per_keycode] == keysym) found = (uint8_t)(lo + i);
    }
    free(map);
    return found;
}

// Grabs keysym + mods for every Caps Lock and Num Lock state. Returns a descriptor to wait on, or
// -1 when there is no X server, no such key, or another program already holds the shortcut.
int32_t spike_hotkey_open(uint32_t keysym, uint32_t mods) {
    static const uint16_t locks[4] = { 0, XCB_MOD_MASK_LOCK, XCB_MOD_MASK_2, XCB_MOD_MASK_LOCK | XCB_MOD_MASK_2 };
    if (!ready() || !(code = keycode_for(keysym))) return -1;
    for (int i = 0; i < 4; i++) {
        xcb_generic_error_t *err = xcb_request_check(conn, xcb_grab_key_checked(
            conn, 1, root, (uint16_t)(mods | locks[i]), code, XCB_GRAB_MODE_ASYNC, XCB_GRAB_MODE_ASYNC));
        if (err) { free(err); code = 0; return -1; }
    }
    return xcb_get_file_descriptor(conn);
}

// Presses of the shortcut since the last call.
uint32_t spike_hotkey_take(void) {
    uint32_t n = 0;
    xcb_generic_event_t *ev;
    while (conn && (ev = xcb_poll_for_event(conn)) != NULL) {
        if ((ev->response_type & 0x7f) == XCB_KEY_PRESS && ((xcb_key_press_event_t *)ev)->detail == code) n++;
        free(ev);
    }
    return n;
}

static xcb_atom_t atom(const char *name) {
    xcb_intern_atom_reply_t *r = xcb_intern_atom_reply(conn, xcb_intern_atom(conn, 0, (uint16_t)strlen(name), name), NULL);
    xcb_atom_t a = r ? r->atom : XCB_ATOM_NONE;
    free(r);
    return a;
}

// Asks the window manager for no frame on every top-level window of this process that it has not
// framed yet. Call it while the panel is still hidden. Returns how many windows it marked.
uint32_t spike_frameless(void) {
    if (!ready()) return 0;
    xcb_atom_t pid_atom = atom("_NET_WM_PID"), hints_atom = atom("_MOTIF_WM_HINTS");
    xcb_query_tree_reply_t *tree = xcb_query_tree_reply(conn, xcb_query_tree(conn, root), NULL);
    if (!tree) return 0;
    uint32_t marked = 0;
    const xcb_window_t *kids = xcb_query_tree_children(tree);
    for (int i = 0; i < xcb_query_tree_children_length(tree); i++) {
        xcb_get_property_reply_t *r = xcb_get_property_reply(
            conn, xcb_get_property(conn, 0, kids[i], pid_atom, XCB_ATOM_CARDINAL, 0, 1), NULL);
        if (r && xcb_get_property_value_length(r) == 4 && *(uint32_t *)xcb_get_property_value(r) == (uint32_t)getpid()) {
            const uint32_t hints[5] = { 2, 0, 0, 0, 0 }; // flags: decorations; decorations: none
            xcb_change_property(conn, XCB_PROP_MODE_REPLACE, kids[i], hints_atom, hints_atom, 32, 5, hints);
            marked++;
        }
        free(r);
    }
    free(tree);
    xcb_flush(conn);
    return marked;
}
