// X11: asks the window manager for no title bar on the panel, to keep it above other windows, and
// to give it the keyboard.
// Uses its own connection, so it never touches the one Blood's ui reads events from.
#include "wayland.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <xcb/randr.h>
#include <xcb/xcb.h>

static xcb_connection_t *conn;

static bool connected(void) {
    if (!conn) conn = xcb_connect(NULL, NULL);
    if (!xcb_connection_has_error(conn)) return true;
    xcb_disconnect(conn);
    conn = NULL;
    return false;
}

static xcb_atom_t atom(const char *name) {
    xcb_intern_atom_reply_t *r = xcb_intern_atom_reply(conn, xcb_intern_atom(conn, 0, (uint16_t)strlen(name), name), NULL);
    xcb_atom_t a = r ? r->atom : XCB_ATOM_NONE;
    free(r);
    return a;
}

static bool ours(xcb_window_t w, xcb_atom_t pid) {
    xcb_get_property_reply_t *r = xcb_get_property_reply(conn, xcb_get_property(conn, 0, w, pid, XCB_ATOM_CARDINAL, 0, 1), NULL);
    bool yes = r && xcb_get_property_value_length(r) == 4 && *(uint32_t *)xcb_get_property_value(r) == (uint32_t)getpid();
    free(r);
    return yes;
}

// The settings window is an ordinary one, with a frame and a place among the others. A notice never has the
// keyboard. Their titles say which they are.
static bool ends_in(xcb_window_t w, const char *end) {
    xcb_get_property_reply_t *r = xcb_get_property_reply(conn, xcb_get_property(conn, 0, w, XCB_ATOM_WM_NAME, XCB_GET_PROPERTY_TYPE_ANY, 0, 64), NULL);
    int length = r ? xcb_get_property_value_length(r) : 0, tail = (int)strlen(end);
    bool yes = length > tail && !memcmp((char *)xcb_get_property_value(r) + length - tail, end, (size_t)tail);
    free(r);
    return yes;
}

static bool is_settings(xcb_window_t w) { return ends_in(w, " Settings"); }
static bool is_panel(xcb_window_t w) { return !is_settings(w) && !ends_in(w, " Notice"); }

typedef bool (*Change)(xcb_window_t w, xcb_window_t root);

// Runs `change` on every top-level window of this process and answers how many it changed. The
// window manager may have put a window inside a frame of its own, so this looks one level deeper too.
static uint32_t on_our_windows(Change change) {
    if (!connected()) return 0;
    xcb_window_t root = xcb_setup_roots_iterator(xcb_get_setup(conn)).data->root;
    xcb_atom_t pid = atom("_NET_WM_PID");
    uint32_t count = 0;
    xcb_query_tree_reply_t *tree = xcb_query_tree_reply(conn, xcb_query_tree(conn, root), NULL);
    for (int i = 0; tree && i < xcb_query_tree_children_length(tree); i++) {
        xcb_window_t top = xcb_query_tree_children(tree)[i];
        if (ours(top, pid)) { count += change(top, root); continue; }
        xcb_query_tree_reply_t *inside = xcb_query_tree_reply(conn, xcb_query_tree(conn, top), NULL);
        for (int j = 0; inside && j < xcb_query_tree_children_length(inside); j++) {
            xcb_window_t w = xcb_query_tree_children(inside)[j];
            if (ours(w, pid)) count += change(w, root);
        }
        free(inside);
    }
    free(tree);
    // A round trip, so the change is in place before ui's own connection goes on.
    free(xcb_get_input_focus_reply(conn, xcb_get_input_focus(conn), NULL));
    return count;
}

static bool prepare(xcb_window_t w, xcb_window_t root) {
    (void)root;
    if (!is_panel(w)) return false;
    xcb_atom_t motif = atom("_MOTIF_WM_HINTS");
    const uint32_t frameless[5] = { 2, 0, 0, 0, 0 }; // flags: decorations; decorations: none
    const xcb_atom_t states[3] = { atom("_NET_WM_STATE_ABOVE"), atom("_NET_WM_STATE_SKIP_TASKBAR"), atom("_NET_WM_STATE_SKIP_PAGER") };
    xcb_change_property(conn, XCB_PROP_MODE_REPLACE, w, motif, motif, 32, 5, frameless);
    xcb_change_property(conn, XCB_PROP_MODE_REPLACE, w, atom("_NET_WM_STATE"), XCB_ATOM_ATOM, 32, 3, states);
    return true;
}

static bool focus_one(xcb_window_t w, xcb_window_t root) {
    xcb_get_window_attributes_reply_t *a = xcb_get_window_attributes_reply(conn, xcb_get_window_attributes(conn, w), NULL);
    bool shown = a && a->map_state == XCB_MAP_STATE_VIEWABLE;
    free(a);
    if (!shown) return false;
    xcb_client_message_event_t ev = { .response_type = XCB_CLIENT_MESSAGE, .format = 32, .window = w, .type = atom("_NET_ACTIVE_WINDOW") };
    ev.data.data32[0] = 2; // the person asked for it, so focus-stealing prevention does not apply
    xcb_send_event(conn, 0, root, XCB_EVENT_MASK_SUBSTRUCTURE_REDIRECT | XCB_EVENT_MASK_SUBSTRUCTURE_NOTIFY, (const char *)&ev);
    return true;
}

static bool focus(xcb_window_t w, xcb_window_t root) { return is_panel(w) && focus_one(w, root); }
static bool focus_settings(xcb_window_t w, xcb_window_t root) { return is_settings(w) && focus_one(w, root); }

// Window managers drop these hints when a window hides, so they are written again before each show.
uint32_t orlok_prepare_panel(void) { return on_our_windows(prepare); }

// No desktop here offers a blur that every one of them has.
uint32_t orlok_frost_panel(uint32_t on, uint32_t dark) { (void)on; (void)dark; return 0; }
// On Wayland the desktop gives the keyboard to what opens, and nobody can ask for it.
uint32_t orlok_focus_panel(void) { return orlok_on_wayland() ? 1 : on_our_windows(focus); }
uint32_t orlok_focus_settings(void) { return orlok_on_wayland() ? 1 : on_our_windows(focus_settings); }

// The main display in pixels, and nothing about the scale, which ui knows.
uint32_t orlok_main_display(int32_t out[5], uint64_t room) {
    if (room < 5 || !connected()) return 0;
    xcb_window_t root = xcb_setup_roots_iterator(xcb_get_setup(conn)).data->root;
    xcb_randr_get_monitors_reply_t *all = xcb_randr_get_monitors_reply(conn, xcb_randr_get_monitors(conn, root, 1), NULL);
    uint32_t found = 0;
    // The first one counts when nobody chose a main one.
    for (xcb_randr_monitor_info_iterator_t m = all ? xcb_randr_get_monitors_monitors_iterator(all) : (xcb_randr_monitor_info_iterator_t){0}; m.rem; xcb_randr_monitor_info_next(&m)) {
        if (found && !m.data->primary) continue;
        int32_t at[5] = { m.data->x, m.data->y, m.data->width, m.data->height, 0 };
        memcpy(out, at, sizeof at);
        found = 1;
        if (m.data->primary) break;
    }
    free(all);
    return found;
}
