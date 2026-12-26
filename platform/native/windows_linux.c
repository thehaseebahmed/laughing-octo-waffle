// Linux: the open windows of every app, for the screen that switches to one. On X11 from what the window manager
// keeps on the root window, as pagers and docks read it. On Wayland from wlr-foreign-toplevel-management, in
// wayland.c, where the desktop offers it; GNOME and KDE without it offer nothing.
#include "wayland.h"
#include <poll.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <xcb/randr.h>
#include <xcb/xfixes.h>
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

// ---- Moving the window in front ----
// Places are in pixels from the top left of the whole desktop, the window's with its frame, as `core.tiles` takes
// them. Wayland lets no app move another's window, so there these answer nothing.

typedef struct { int32_t x, y, w, h; } box;

static box outer_of(xcb_connection_t *c, xcb_window_t root, xcb_window_t w, uint32_t ext[4]) {
    box b = {0, 0, 0, 0};
    ext[0] = ext[1] = ext[2] = ext[3] = 0;
    xcb_get_geometry_reply_t *g = xcb_get_geometry_reply(c, xcb_get_geometry(c, w), NULL);
    xcb_translate_coordinates_reply_t *t = xcb_translate_coordinates_reply(c, xcb_translate_coordinates(c, w, root, 0, 0), NULL);
    xcb_get_property_reply_t *e = property(c, w, atom_of(c, "_NET_FRAME_EXTENTS"), XCB_ATOM_CARDINAL, 4);
    if (e && e->format == 32 && xcb_get_property_value_length(e) >= 16) memcpy(ext, xcb_get_property_value(e), 16);
    if (g && t) b = (box){t->dst_x - (int32_t)ext[0], t->dst_y - (int32_t)ext[2], g->width + (int32_t)(ext[0] + ext[1]), g->height + (int32_t)(ext[2] + ext[3])};
    free(g); free(t); free(e);
    return b;
}

static xcb_window_t active_of(xcb_connection_t *c, xcb_window_t root) {
    xcb_get_property_reply_t *p = property(c, root, atom_of(c, "_NET_ACTIVE_WINDOW"), XCB_ATOM_WINDOW, 1);
    xcb_window_t w = p ? *(xcb_window_t *)xcb_get_property_value(p) : XCB_WINDOW_NONE;
    free(p);
    return w;
}

static box crossing(box a, box b) {
    int32_t x0 = a.x > b.x ? a.x : b.x, y0 = a.y > b.y ? a.y : b.y;
    int32_t x1 = a.x + a.w < b.x + b.w ? a.x + a.w : b.x + b.w, y1 = a.y + a.h < b.y + b.h ? a.y + a.h : b.y + b.h;
    return x1 > x0 && y1 > y0 ? (box){x0, y0, x1 - x0, y1 - y0} : a;
}

// Each display: a number for it, its place, and the part that panels leave free, with `lead` in front of each line.
static int display_lines(xcb_connection_t *c, xcb_window_t root, char *text, int n, int room, const char *lead) {
    // The free area is one box for the whole desktop, so each display gets what of it falls on that display.
    box free_area = {0, 0, 0, 0};
    xcb_get_property_reply_t *desk = property(c, root, atom_of(c, "_NET_CURRENT_DESKTOP"), XCB_ATOM_CARDINAL, 1);
    uint32_t at = desk ? *(uint32_t *)xcb_get_property_value(desk) : 0;
    free(desk);
    xcb_get_property_reply_t *wa = property(c, root, atom_of(c, "_NET_WORKAREA"), XCB_ATOM_CARDINAL, 4 * (at + 1));
    if (wa && (uint32_t)xcb_get_property_value_length(wa) >= 16 * (at + 1)) { uint32_t *v = (uint32_t *)xcb_get_property_value(wa) + 4 * at; free_area = (box){(int32_t)v[0], (int32_t)v[1], (int32_t)v[2], (int32_t)v[3]}; }
    free(wa);
    xcb_randr_get_monitors_reply_t *all = xcb_randr_get_monitors_reply(c, xcb_randr_get_monitors(c, root, 1), NULL);
    int count = 0;
    for (xcb_randr_monitor_info_iterator_t m = all ? xcb_randr_get_monitors_monitors_iterator(all) : (xcb_randr_monitor_info_iterator_t){0}; m.rem && n < room - 128; xcb_randr_monitor_info_next(&m)) {
        box s = {m.data->x, m.data->y, m.data->width, m.data->height};
        box v = free_area.w > 0 ? crossing(s, free_area) : s;
        n += snprintf(text + n, (size_t)(room - n), "%s%u\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\n", lead, m.data->name ? m.data->name : (uint32_t)count + 1, s.x, s.y, s.w, s.h, v.x, v.y, v.w, v.h);
        count++;
    }
    free(all);
    if (count == 0) {
        xcb_screen_t *scr = xcb_setup_roots_iterator(xcb_get_setup(c)).data;
        box s = {0, 0, scr->width_in_pixels, scr->height_in_pixels};
        box v = free_area.w > 0 ? crossing(s, free_area) : s;
        n += snprintf(text + n, (size_t)(room - n), "%s1\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\n", lead, s.x, s.y, s.w, s.h, v.x, v.y, v.w, v.h);
    }
    return n;
}

uint32_t orlok_window_moves_able(void) {
    if (orlok_on_wayland()) return 0;
    xcb_window_t root;
    xcb_connection_t *c = open_x(&root);
    if (!c) return 0;
    xcb_disconnect(c);
    return 1;
}

// The window in front on the first line: its number and its place with tabs between. Then each display: a number for
// it, its place, and the part of it that panels and docks leave free. Answers as orlok_window_list does; nothing
// when no window of another app is in front.
uint64_t orlok_front_window(uint8_t *out, uint64_t room) {
    if (orlok_on_wayland()) return 0;
    xcb_window_t root;
    xcb_connection_t *c = open_x(&root);
    if (!c) return 0;
    xcb_window_t w = active_of(c, root);
    xcb_get_property_reply_t *owner = w ? property(c, w, atom_of(c, "_NET_WM_PID"), XCB_ATOM_CARDINAL, 1) : NULL;
    int ours = owner && *(uint32_t *)xcb_get_property_value(owner) == (uint32_t)getpid();
    free(owner);
    if (!w || w == root || ours) { xcb_disconnect(c); return 0; }
    uint32_t ext[4];
    box f = outer_of(c, root, w, ext);
    char text[4096];
    xcb_get_property_reply_t *st = property(c, w, atom_of(c, "_NET_WM_STATE"), XCB_ATOM_ATOM, 32);
    int full = has_atom(st, atom_of(c, "_NET_WM_STATE_FULLSCREEN"));
    free(st);
    int n = snprintf(text, sizeof text, "%u\t%d\t%d\t%d\t%d\t%d\n", w, f.x, f.y, f.w, f.h, full);
    n = display_lines(c, root, text, n, (int)sizeof text, "");
    xcb_disconnect(c);
    if ((uint64_t)n <= room) memcpy(out, text, (size_t)n);
    return (uint64_t)n;
}

static void send_root(xcb_connection_t *c, xcb_window_t root, xcb_window_t w, xcb_atom_t type, uint32_t d0, uint32_t d1, uint32_t d2, uint32_t d3, uint32_t d4) {
    xcb_client_message_event_t e = {.response_type = XCB_CLIENT_MESSAGE, .format = 32, .window = w, .type = type};
    e.data.data32[0] = d0; e.data.data32[1] = d1; e.data.data32[2] = d2; e.data.data32[3] = d3; e.data.data32[4] = d4;
    xcb_send_event(c, 0, root, XCB_EVENT_MASK_SUBSTRUCTURE_REDIRECT | XCB_EVENT_MASK_SUBSTRUCTURE_NOTIFY, (const char *)&e);
}

// Takes a window out of its maximized state and puts it there, frame and all. Answers 1 once the window manager has
// moved it, or once it stopped changing: some keep a window to whole letters or away from panels.
uint32_t orlok_window_place(uint64_t handle, int64_t x, int64_t y, int64_t w, int64_t h) {
    if (orlok_on_wayland() || w <= 0 || h <= 0) return 0;
    xcb_window_t root;
    xcb_connection_t *c = open_x(&root);
    if (!c) return 0;
    xcb_window_t win = (xcb_window_t)handle;
    uint32_t ext[4];
    box was = outer_of(c, root, win, ext);
    if (was.w == 0) { xcb_disconnect(c); return 0; }
    send_root(c, root, win, atom_of(c, "_NET_WM_STATE"), 0, atom_of(c, "_NET_WM_STATE_MAXIMIZED_VERT"), atom_of(c, "_NET_WM_STATE_MAXIMIZED_HORZ"), 2, 0);
    int32_t cw = (int32_t)w - (int32_t)(ext[0] + ext[1]), ch = (int32_t)h - (int32_t)(ext[2] + ext[3]);
    if (cw < 1) cw = 1;
    if (ch < 1) ch = 1;
    // North west gravity: x and y are where the frame's corner goes. Source 2 says a pager asks, which window
    // managers obey without second thoughts.
    send_root(c, root, win, atom_of(c, "_NET_MOVERESIZE_WINDOW"), 1 | 0xF00 | (2 << 12), (uint32_t)x, (uint32_t)y, (uint32_t)cw, (uint32_t)ch);
    xcb_flush(c);
    box now = was, last = was;
    // A millisecond at a time: a window manager answers in well under one, and tiling waits on this. A terminal keeps to
    // whole letters and never lands exactly, so a window that moved and then stayed still for 5 ms has landed.
    int still = 0;
    for (int i = 0; i < 400; i++) {
        usleep(1000);
        now = outer_of(c, root, win, ext);
        if (now.x == x && now.y == y && now.w == w && now.h == h) break;
        still = memcmp(&now, &last, sizeof now) == 0 && memcmp(&now, &was, sizeof now) != 0 ? still + 1 : 0;
        if (still >= 5) break;
        last = now;
    }
    xcb_disconnect(c);
    return 1;
}

uint32_t orlok_window_full_able(void) { return orlok_window_moves_able(); }

static int is_full(xcb_connection_t *c, xcb_window_t w, xcb_atom_t state, xcb_atom_t full) {
    xcb_get_property_reply_t *p = property(c, w, state, XCB_ATOM_ATOM, 32);
    int yes = has_atom(p, full);
    free(p);
    return yes;
}

// Asks the window manager for full screen, or out of it, and waits up to two seconds for it to say so.
uint32_t orlok_window_fullscreen(uint64_t handle, uint32_t on) {
    if (orlok_on_wayland()) return 0;
    xcb_window_t root;
    xcb_connection_t *c = open_x(&root);
    if (!c) return 0;
    xcb_window_t win = (xcb_window_t)handle;
    xcb_atom_t state = atom_of(c, "_NET_WM_STATE"), full = atom_of(c, "_NET_WM_STATE_FULLSCREEN");
    send_root(c, root, win, state, on ? 1 : 0, full, 0, 2, 0);
    xcb_flush(c);
    int done = 0;
    for (int i = 0; i < 200 && !done; i++) { usleep(10000); done = is_full(c, win, state, full) == (on != 0); }
    // The frame follows the state a moment later.
    if (done) usleep(100000);
    xcb_disconnect(c);
    return (uint32_t)done;
}

// Any window of the last list, as the measuring tool in spikes/ moves them. The process number is not needed here.
uint32_t orlok_window_place_listed(uint64_t handle, uint64_t pid, int64_t x, int64_t y, int64_t w, int64_t h) { (void)pid; return orlok_window_place(handle, x, y, w, h); }

// ---- Tiling (#65) ----

uint32_t orlok_tell(uint32_t number);
enum { WINDOWS_CHANGED = 7, QUIET_MS = 30 };

// The window manager's own name, as it says it in _NET_SUPPORTING_WM_CHECK.
static void wm_name(xcb_connection_t *c, xcb_window_t root, char *out, size_t room) {
    out[0] = 0;
    xcb_get_property_reply_t *check = property(c, root, atom_of(c, "_NET_SUPPORTING_WM_CHECK"), XCB_ATOM_WINDOW, 1);
    if (!check) return;
    xcb_window_t w = *(xcb_window_t *)xcb_get_property_value(check);
    free(check);
    text_of(c, w, atom_of(c, "_NET_WM_NAME"), atom_of(c, "UTF8_STRING"), out, room);
}

// 0 normal, 1 dialog, 2 tool, 3 pop-up, 4 one whose size is fixed, 9 one to leave alone (a dock, the desktop).
static int kind_of(xcb_connection_t *c, xcb_window_t w) {
    xcb_get_property_reply_t *t = property(c, w, atom_of(c, "_NET_WM_WINDOW_TYPE"), XCB_ATOM_ATOM, 16);
    int kind = 0;
    if (t) {
        if (has_atom(t, atom_of(c, "_NET_WM_WINDOW_TYPE_DOCK")) || has_atom(t, atom_of(c, "_NET_WM_WINDOW_TYPE_DESKTOP"))) kind = 9;
        else if (has_atom(t, atom_of(c, "_NET_WM_WINDOW_TYPE_DIALOG"))) kind = 1;
        else if (has_atom(t, atom_of(c, "_NET_WM_WINDOW_TYPE_UTILITY")) || has_atom(t, atom_of(c, "_NET_WM_WINDOW_TYPE_TOOLBAR"))) kind = 2;
        else if (has_atom(t, atom_of(c, "_NET_WM_WINDOW_TYPE_SPLASH")) || has_atom(t, atom_of(c, "_NET_WM_WINDOW_TYPE_MENU")) || has_atom(t, atom_of(c, "_NET_WM_WINDOW_TYPE_POPUP_MENU"))) kind = 3;
        free(t);
    }
    if (kind == 0) {
        // WM_NORMAL_HINTS: a smallest size the same as the largest is a window that cannot be resized.
        xcb_get_property_reply_t *h = property(c, w, XCB_ATOM_WM_NORMAL_HINTS, XCB_ATOM_WM_SIZE_HINTS, 18);
        if (h && xcb_get_property_value_length(h) >= 36) {
            uint32_t *v = xcb_get_property_value(h);
            if ((v[0] & 16) && (v[0] & 32) && v[5] == v[7] && v[6] == v[8]) kind = 4;
        }
        free(h);
        // A window with someone it belongs to is a dialog of it.
        xcb_get_property_reply_t *f = property(c, w, XCB_ATOM_WM_TRANSIENT_FOR, XCB_ATOM_WINDOW, 1);
        if (kind == 0 && f) kind = 1;
        free(f);
    }
    return kind;
}

// Everything tiling needs in one go: the window manager's name, the window with the focus, each window of the current
// desktop that a taskbar would show, and the displays. Answers as orlok_window_list does.
uint64_t orlok_tiling_report(uint8_t *out, uint64_t room) {
    if (orlok_on_wayland()) return 0;
    xcb_window_t root;
    xcb_connection_t *c = open_x(&root);
    if (!c) return 0;
    static char text[1 << 16];
    char name[256];
    wm_name(c, root, name, sizeof name);
    int n = snprintf(text, sizeof text, "M\t%s\nA\t%u\n", name, active_of(c, root));
    xcb_get_property_reply_t *desk = property(c, root, atom_of(c, "_NET_CURRENT_DESKTOP"), XCB_ATOM_CARDINAL, 1);
    uint32_t current = desk ? *(uint32_t *)xcb_get_property_value(desk) : 0;
    free(desk);
    xcb_atom_t state = atom_of(c, "_NET_WM_STATE"), hidden = atom_of(c, "_NET_WM_STATE_HIDDEN"), skip = atom_of(c, "_NET_WM_STATE_SKIP_TASKBAR");
    xcb_atom_t on_desk = atom_of(c, "_NET_WM_DESKTOP"), pid_atom = atom_of(c, "_NET_WM_PID");
    xcb_get_property_reply_t *all = property(c, root, atom_of(c, "_NET_CLIENT_LIST"), XCB_ATOM_WINDOW, 4096);
    long own = (long)getpid();
    if (all) {
        xcb_window_t *ws = xcb_get_property_value(all);
        int count = xcb_get_property_value_length(all) / 4;
        for (int i = 0; i < count && n < (int)sizeof text - 1024; i++) {
            xcb_window_t w = ws[i];
            xcb_get_property_reply_t *p = property(c, w, pid_atom, XCB_ATOM_CARDINAL, 1);
            uint32_t pid = p ? *(uint32_t *)xcb_get_property_value(p) : 0;
            free(p);
            if ((long)pid == own) continue;
            xcb_get_property_reply_t *d = property(c, w, on_desk, XCB_ATOM_CARDINAL, 1);
            uint32_t where = d ? *(uint32_t *)xcb_get_property_value(d) : current;
            free(d);
            if (where != current && where != 0xFFFFFFFF) continue;
            xcb_get_property_reply_t *st = property(c, w, state, XCB_ATOM_ATOM, 32);
            int is_hidden = has_atom(st, hidden), skips = has_atom(st, skip);
            free(st);
            int kind = kind_of(c, w);
            if (skips || kind == 9) continue;
            char app[128];
            text_of(c, w, XCB_ATOM_WM_CLASS, XCB_ATOM_STRING, app, sizeof app);
            // WM_CLASS is the instance and the class, apart by a zero; the class is the app's name.
            const char *cls = app + strlen(app) + 1;
            if (cls >= app + sizeof app || !*cls) cls = app;
            uint32_t ext[4];
            box f = outer_of(c, root, w, ext);
            n += snprintf(text + n, sizeof text - (size_t)n, "W\t%u\t%u\t%d\t%d\t%d\t%d\t%d\t%d\t%s\n", w, pid, kind, is_hidden, f.x, f.y, f.w, f.h, cls);
        }
        free(all);
    }
    n = display_lines(c, root, text, n, (int)sizeof text, "S\t");
    xcb_disconnect(c);
    if ((uint64_t)n <= room) memcpy(out, text, (size_t)n);
    return (uint64_t)n;
}

// The border around the window with the focus: four thin windows of Orlok's red that no window manager frames, over
// the edges of that window. The watch leaves their own events out, so moving them never starts another round.
static xcb_connection_t *border_c;
static xcb_window_t border_root;
static atomic_uint border_ids[4];

static int is_border(xcb_window_t w) {
    for (int i = 0; i < 4; i++) if (w != 0 && atomic_load(&border_ids[i]) == w) return 1;
    return 0;
}

// Draws the border inside x y w h, `width` thick, or takes it away with a width of 0. Answers 1 when it is shown.
uint32_t orlok_tiling_border(int64_t x, int64_t y, int64_t w, int64_t h, uint32_t width, uint32_t rgb) {
    if (orlok_on_wayland()) return 0;
    if (!border_c) { border_c = open_x(&border_root); if (!border_c) return 0; }
    if (width == 0 || w <= 2 * (int64_t)width || h <= 2 * (int64_t)width) {
        for (int i = 0; i < 4; i++) { xcb_window_t b = atomic_load(&border_ids[i]); if (b) xcb_unmap_window(border_c, b); }
        xcb_flush(border_c);
        return 0;
    }
    xcb_screen_t *scr = xcb_setup_roots_iterator(xcb_get_setup(border_c)).data;
    int64_t t = width;
    int64_t parts[4][4] = {{x, y, w, t}, {x, y + h - t, w, t}, {x, y + t, t, h - 2 * t}, {x + w - t, y + t, t, h - 2 * t}};
    for (int i = 0; i < 4; i++) {
        xcb_window_t b = atomic_load(&border_ids[i]);
        if (!b) {
            b = xcb_generate_id(border_c);
            uint32_t values[2] = {rgb & 0xFFFFFF, 1};
            xcb_create_window(border_c, XCB_COPY_FROM_PARENT, b, border_root, (int16_t)parts[i][0], (int16_t)parts[i][1], (uint16_t)parts[i][2], (uint16_t)parts[i][3], 0, XCB_WINDOW_CLASS_INPUT_OUTPUT, scr->root_visual, XCB_CW_BACK_PIXEL | XCB_CW_OVERRIDE_REDIRECT, values);
            // Clicks go through it to the window's own edge: an empty input shape (XFixes, kind 2 is input).
            static int fixes_asked;
            if (!fixes_asked) { fixes_asked = 1; free(xcb_xfixes_query_version_reply(border_c, xcb_xfixes_query_version(border_c, 5, 0), NULL)); }
            xcb_xfixes_region_t none = xcb_generate_id(border_c);
            xcb_xfixes_create_region(border_c, none, 0, NULL);
            xcb_xfixes_set_window_shape_region(border_c, b, 2, 0, 0, none);
            xcb_xfixes_destroy_region(border_c, none);
            atomic_store(&border_ids[i], b);
        } else {
            uint32_t pixel = rgb & 0xFFFFFF;
            xcb_change_window_attributes(border_c, b, XCB_CW_BACK_PIXEL, &pixel);
        }
        uint32_t geo[5] = {(uint32_t)(int32_t)parts[i][0], (uint32_t)(int32_t)parts[i][1], (uint32_t)parts[i][2], (uint32_t)parts[i][3], XCB_STACK_MODE_ABOVE};
        xcb_configure_window(border_c, b, XCB_CONFIG_WINDOW_X | XCB_CONFIG_WINDOW_Y | XCB_CONFIG_WINDOW_WIDTH | XCB_CONFIG_WINDOW_HEIGHT | XCB_CONFIG_WINDOW_STACK_MODE, geo);
        xcb_map_window(border_c, b);
        xcb_clear_area(border_c, 0, b, 0, 0, 0, 0);
    }
    xcb_flush(border_c);
    return 1;
}

static atomic_int watching;
static pthread_t watcher;
static int wake[2] = {-1, -1};

// Sleeps on the X connection until the list of windows, the focus, or a window's place changes, waits until it has been
// quiet for a moment, and then says so once. No timer runs while nothing happens.
static void *watch_windows(void *unused) {
    (void)unused;
    xcb_window_t root;
    xcb_connection_t *c = open_x(&root);
    if (!c) return NULL;
    uint32_t mask = XCB_EVENT_MASK_PROPERTY_CHANGE | XCB_EVENT_MASK_SUBSTRUCTURE_NOTIFY;
    xcb_change_window_attributes(c, root, XCB_CW_EVENT_MASK, &mask);
    xcb_flush(c);
    xcb_atom_t list = atom_of(c, "_NET_CLIENT_LIST"), active = atom_of(c, "_NET_ACTIVE_WINDOW"), desk = atom_of(c, "_NET_CURRENT_DESKTOP"), area = atom_of(c, "_NET_WORKAREA");
    struct pollfd fds[2] = {{.fd = xcb_get_file_descriptor(c), .events = POLLIN}, {.fd = wake[0], .events = POLLIN}};
    while (atomic_load(&watching)) {
        if (poll(fds, 2, -1) < 0) break;
        if (fds[1].revents) break;
        int changed = 0;
        for (;;) {
            xcb_generic_event_t *e;
            while ((e = xcb_poll_for_event(c))) {
                uint8_t type = e->response_type & 0x7f;
                if (type == XCB_PROPERTY_NOTIFY) {
                    xcb_atom_t a = ((xcb_property_notify_event_t *)e)->atom;
                    changed |= a == list || a == active || a == desk || a == area;
                } else if (type == XCB_CONFIGURE_NOTIFY) changed |= !is_border(((xcb_configure_notify_event_t *)e)->window);
                else if (type == XCB_MAP_NOTIFY) changed |= !is_border(((xcb_map_notify_event_t *)e)->window);
                else if (type == XCB_UNMAP_NOTIFY) changed |= !is_border(((xcb_unmap_notify_event_t *)e)->window);
                else if (type == XCB_DESTROY_NOTIFY) changed |= !is_border(((xcb_destroy_notify_event_t *)e)->window);
                free(e);
            }
            if (xcb_connection_has_error(c)) { atomic_store(&watching, 0); break; }
            // A burst of events is one change.
            struct pollfd more = fds[0];
            if (poll(&more, 1, QUIET_MS) <= 0) break;
        }
        // While a button is held the person is still dragging: what counts is where they let go.
        for (int held = 1; changed && held && atomic_load(&watching);) {
            xcb_query_pointer_reply_t *p = xcb_query_pointer_reply(c, xcb_query_pointer(c, root), NULL);
            held = p && (p->mask & (XCB_BUTTON_MASK_1 | XCB_BUTTON_MASK_2 | XCB_BUTTON_MASK_3));
            free(p);
            if (held) poll(&fds[1], 1, 50);
            if (fds[1].revents) break;
        }
        if (changed) orlok_tell(WINDOWS_CHANGED);
    }
    xcb_disconnect(c);
    return NULL;
}

// Starts or stops the watch. Answers 1 while it runs.
uint32_t orlok_tiling_watch(uint32_t on) {
    if (orlok_on_wayland()) return 0;
    if (on && !atomic_load(&watching)) {
        if (wake[0] < 0 && pipe(wake) != 0) return 0;
        atomic_store(&watching, 1);
        if (pthread_create(&watcher, NULL, watch_windows, NULL) != 0) { atomic_store(&watching, 0); return 0; }
    } else if (!on && atomic_load(&watching)) {
        atomic_store(&watching, 0);
        if (write(wake[1], "x", 1) == 1) pthread_join(watcher, NULL);
        char drain[8];
        while (read(wake[0], drain, sizeof drain) == (ssize_t)sizeof drain) {}
    }
    return (uint32_t)atomic_load(&watching);
}
