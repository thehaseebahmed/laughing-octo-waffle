// Linux: the open windows of every app, for the screen that switches to one. On X11 from what the window manager
// keeps on the root window, as pagers and docks read it. On Wayland from wlr-foreign-toplevel-management, in
// wayland.c, where the desktop offers it; GNOME and KDE without it offer nothing.
#include "wayland.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <xcb/xcb.h>

static xcb_connection_t *open_x(xcb_window_t *root) {
    if (!getenv("DISPLAY")) return NULL;
    xcb_connection_t *c = xcb_connect(NULL, NULL);
    if (xcb_connection_has_error(c)) { xcb_disconnect(c); return NULL; }
    *root = xcb_setup_roots_iterator(xcb_get_setup(c)).data->root;
    return c;
}

static xcb_atom_t atom_of(xcb_connection_t *c, const char *name) {
    xcb_intern_atom_reply_t *r = xcb_intern_atom_reply(c, xcb_intern_atom(c, 0, (uint16_t)strlen(name), name), NULL);
    xcb_atom_t a = r ? r->atom : XCB_ATOM_NONE;
    free(r);
    return a;
}

static xcb_get_property_reply_t *property(xcb_connection_t *c, xcb_window_t w, xcb_atom_t name, xcb_atom_t type, uint32_t longs) {
    xcb_get_property_reply_t *p = xcb_get_property_reply(c, xcb_get_property(c, 0, w, name, type, 0, longs), NULL);
    if (p && xcb_get_property_value_length(p) > 0) return p;
    free(p);
    return NULL;
}

// The text of a property into `out`, with tabs and line breaks made spaces.
static void text_of(xcb_connection_t *c, xcb_window_t w, xcb_atom_t name, xcb_atom_t type, char *out, size_t room) {
    out[0] = 0;
    xcb_get_property_reply_t *p = property(c, w, name, type, (uint32_t)(room / 4));
    if (!p) return;
    size_t n = (size_t)xcb_get_property_value_length(p);
    if (n >= room) n = room - 1;
    memcpy(out, xcb_get_property_value(p), n);
    out[n] = 0;
    free(p);
    for (char *ch = out; *ch; ch++) if (*ch == '\t' || *ch == '\n' || *ch == '\r') *ch = ' ';
}

static int has_atom(xcb_get_property_reply_t *p, xcb_atom_t a) {
    if (!p || p->format != 32) return 0;
    xcb_atom_t *all = xcb_get_property_value(p);
    for (int i = 0; i < xcb_get_property_value_length(p) / 4; i++) if (all[i] == a) return 1;
    return 0;
}

// Whether windows of other apps can be listed here at all.
uint32_t orlok_windows_able(void) {
    if (orlok_on_wayland()) return orlok_wayland_lists_windows();
    xcb_window_t root;
    xcb_connection_t *c = open_x(&root);
    if (!c) return 0;
    xcb_get_property_reply_t *p = property(c, root, atom_of(c, "_NET_CLIENT_LIST_STACKING"), XCB_ATOM_WINDOW, 1);
    uint32_t yes = p != NULL;
    free(p);
    xcb_disconnect(c);
    return yes;
}

// Every window that a taskbar would show: one line each, its number, its process, 1 when minimised, its place from
// the front, the app's name and the title, apart by tabs. Answers how many bytes that is, and writes them only when
// they all fit. The launcher itself is left out, the settings window is not.
uint64_t orlok_window_list(uint8_t *out, uint64_t room) {
    if (orlok_on_wayland()) return orlok_wayland_windows(out, room);
    xcb_window_t root;
    xcb_connection_t *c = open_x(&root);
    if (!c) return 0;
    xcb_atom_t stacking = atom_of(c, "_NET_CLIENT_LIST_STACKING"), pid_atom = atom_of(c, "_NET_WM_PID");
    xcb_atom_t name = atom_of(c, "_NET_WM_NAME"), utf8 = atom_of(c, "UTF8_STRING"), state = atom_of(c, "_NET_WM_STATE");
    xcb_atom_t hidden = atom_of(c, "_NET_WM_STATE_HIDDEN"), skip = atom_of(c, "_NET_WM_STATE_SKIP_TASKBAR");
    xcb_atom_t type = atom_of(c, "_NET_WM_WINDOW_TYPE"), normal = atom_of(c, "_NET_WM_WINDOW_TYPE_NORMAL"), dialog = atom_of(c, "_NET_WM_WINDOW_TYPE_DIALOG");
    uint64_t used = 0;
    long own = (long)getpid();
    xcb_get_property_reply_t *all = property(c, root, stacking, XCB_ATOM_WINDOW, 4096);
    if (all && all->format == 32) {
        xcb_window_t *w = xcb_get_property_value(all);
        int n = xcb_get_property_value_length(all) / 4;
        uint64_t rank = 0;
        // The list goes from the bottom up, so the front one is last.
        for (int i = n - 1; i >= 0; i--) {
            xcb_get_property_reply_t *kinds = property(c, w[i], type, XCB_ATOM_ATOM, 16);
            int plain = !kinds || has_atom(kinds, normal) || has_atom(kinds, dialog);
            free(kinds);
            xcb_get_property_reply_t *states = property(c, w[i], state, XCB_ATOM_ATOM, 32);
            int minimized = has_atom(states, hidden), skipped = has_atom(states, skip);
            free(states);
            if (!plain || skipped) continue;
            long pid = 0;
            xcb_get_property_reply_t *p = property(c, w[i], pid_atom, XCB_ATOM_CARDINAL, 1);
            if (p && p->format == 32) pid = (long)*(uint32_t *)xcb_get_property_value(p);
            free(p);
            char title[512], app[256], cls[256];
            text_of(c, w[i], name, utf8, title, sizeof title);
            if (!title[0]) text_of(c, w[i], XCB_ATOM_WM_NAME, XCB_ATOM_STRING, title, sizeof title);
            if (pid == own && (!strcmp(title, "Orlok") || !strcmp(title, "Orlok Notice"))) continue;
            // WM_CLASS is the instance and the class, one after the other. The class names the app.
            xcb_get_property_reply_t *k = property(c, w[i], XCB_ATOM_WM_CLASS, XCB_ATOM_STRING, 64);
            app[0] = 0;
            if (k) {
                int len = xcb_get_property_value_length(k);
                const char *v = xcb_get_property_value(k);
                int first = (int)strnlen(v, (size_t)len);
                const char *second = first + 1 < len ? v + first + 1 : v;
                snprintf(cls, sizeof cls, "%.*s", (int)strnlen(second, (size_t)(len - (second - v))), second);
                snprintf(app, sizeof app, "%s", cls);
                free(k);
            }
            for (char *ch = app; *ch; ch++) if (*ch == '\t' || *ch == '\n') *ch = ' ';
            char line[900];
            int len = snprintf(line, sizeof line, "%u\t%ld\t%d\t%llu\t%s\t%s\n", (unsigned)w[i], pid, minimized, (unsigned long long)rank++, app, title);
            if (len < 0) continue;
            if (used + (uint64_t)len <= room) memcpy(out + used, line, (size_t)len);
            used += (uint64_t)len;
        }
    }
    free(all);
    xcb_disconnect(c);
    return used;
}

// Whether the window is still one that the window manager keeps.
static int still_there(xcb_connection_t *c, xcb_window_t root, xcb_window_t w) {
    xcb_get_property_reply_t *all = property(c, root, atom_of(c, "_NET_CLIENT_LIST"), XCB_ATOM_WINDOW, 4096);
    int yes = 0;
    if (all && all->format == 32) {
        xcb_window_t *each = xcb_get_property_value(all);
        for (int i = 0; i < xcb_get_property_value_length(all) / 4; i++) yes |= each[i] == w;
    }
    free(all);
    return yes;
}

static void to_root(xcb_connection_t *c, xcb_window_t root, xcb_window_t w, xcb_atom_t type, uint32_t a, uint32_t b) {
    xcb_client_message_event_t m = { .response_type = XCB_CLIENT_MESSAGE, .format = 32, .window = w, .type = type };
    m.data.data32[0] = a;
    m.data.data32[1] = b;
    xcb_send_event(c, 0, root, XCB_EVENT_MASK_SUBSTRUCTURE_NOTIFY | XCB_EVENT_MASK_SUBSTRUCTURE_REDIRECT, (const char *)&m);
}

// 0 brings a window to the front, from another desktop or minimised too, 1 minimises it and 2 asks it to close, as its
// close button would. Answers 0 when it is gone.
static uint32_t window_do(uint64_t handle, uint32_t what) {
    if (orlok_on_wayland()) return orlok_wayland_window_do(handle, what);
    xcb_window_t root;
    xcb_connection_t *c = open_x(&root);
    if (!c) return 0;
    xcb_window_t w = (xcb_window_t)handle;
    uint32_t there = (uint32_t)still_there(c, root, w);
    if (there && what == 0) {
        // Source 2: asked by a pager, so that the window manager does not refuse it as a program stealing the front.
        to_root(c, root, w, atom_of(c, "_NET_ACTIVE_WINDOW"), 2, XCB_CURRENT_TIME);
    } else if (there && what == 1) {
        to_root(c, root, w, atom_of(c, "WM_CHANGE_STATE"), 3 /* IconicState */, 0);
    } else if (there && what == 2) {
        to_root(c, root, w, atom_of(c, "_NET_CLOSE_WINDOW"), XCB_CURRENT_TIME, 2);
    }
    // A round trip, so that the server has the request before the connection goes.
    free(xcb_get_input_focus_reply(c, xcb_get_input_focus(c), NULL));
    xcb_disconnect(c);
    return there;
}

uint32_t orlok_window_raise(uint64_t handle, uint64_t pid) { (void)pid; return window_do(handle, 0); }
uint32_t orlok_window_minimize(uint64_t handle) { return window_do(handle, 1); }
uint32_t orlok_window_close(uint64_t handle) { return window_do(handle, 2); }
// Hiding a whole app is a Mac's.
uint32_t orlok_app_hide(uint64_t pid) { (void)pid; return 0; }
// Nothing to allow here.
void orlok_windows_allow(void) { }

// The modifier keys held now: 1 Shift, 2 Control, 4 Alt, 8 the Super key. On Wayland no app may know, so none.
uint32_t orlok_mods_held(void) {
    if (orlok_on_wayland()) return 0;
    xcb_window_t root;
    xcb_connection_t *c = open_x(&root);
    if (!c) return 0;
    xcb_query_pointer_reply_t *r = xcb_query_pointer_reply(c, xcb_query_pointer(c, root), NULL);
    uint32_t held = 0;
    if (r) {
        if (r->mask & XCB_MOD_MASK_SHIFT) held |= 1;
        if (r->mask & XCB_MOD_MASK_CONTROL) held |= 2;
        if (r->mask & XCB_MOD_MASK_1) held |= 4;
        if (r->mask & XCB_MOD_MASK_4) held |= 8;
        free(r);
    }
    xcb_disconnect(c);
    return held;
}
