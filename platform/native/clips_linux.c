// Linux with X11: says when something was copied. Sleeps on a thread and a connection of its own until then.
#include "clips.h"
#include "wayland.h"
#include <poll.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <xcb/xcb.h>
#include <xcb/xfixes.h>

size_t orlok_x11_app_name(xcb_connection_t *conn, xcb_window_t w, char *out, size_t room);

enum { PATIENCE_MS = 1000 };

static atomic_bool on;
static bool running;
static xcb_connection_t *conn;
static xcb_window_t own, root;
static xcb_atom_t CLIPBOARD, TARGETS, UTF8, INCR, HINT, PLACE, ACTIVE;
static uint8_t changed; // the number of the event that says so
static bool again;      // something else was copied meanwhile

static xcb_atom_t atom(const char *name) {
    xcb_intern_atom_reply_t *r = xcb_intern_atom_reply(conn, xcb_intern_atom(conn, 0, (uint16_t)strlen(name), name), NULL);
    xcb_atom_t a = r ? r->atom : XCB_ATOM_NONE;
    free(r);
    return a;
}

static int64_t now_ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

// Waits for an event of this kind. The app that copied may be busy, or gone.
static xcb_generic_event_t *wait_for(uint8_t kind) {
    int64_t until = now_ms() + PATIENCE_MS;
    for (;;) {
        xcb_generic_event_t *e;
        while ((e = xcb_poll_for_event(conn))) {
            uint8_t got = e->response_type & 0x7f;
            if (got == changed) again = true;
            if (got == kind) return e;
            free(e);
        }
        int64_t left = until - now_ms();
        struct pollfd more = { .fd = xcb_get_file_descriptor(conn), .events = POLLIN };
        if (left <= 0 || xcb_connection_has_error(conn) || poll(&more, 1, (int)left) <= 0) return NULL;
    }
}

typedef struct { char *bytes; size_t length; xcb_atom_t type; } Got;

// Reads what the app has put down for us and takes it away, which asks a long answer for its next part.
static Got take(void) {
    xcb_get_property_reply_t *r = xcb_get_property_reply(conn, xcb_get_property(conn, 1, own, PLACE, XCB_GET_PROPERTY_TYPE_ANY, 0, CLIP_MOST / 4 + 1), NULL);
    Got got = { 0 };
    if (r) {
        got.type = r->type;
        got.length = r->bytes_after ? CLIP_MOST + 1 : (size_t)xcb_get_property_value_length(r);
        if (got.length <= CLIP_MOST && (got.bytes = malloc(got.length + 1))) { memcpy(got.bytes, xcb_get_property_value(r), got.length); got.bytes[got.length] = 0; }
    }
    if (r && r->bytes_after) xcb_delete_property(conn, own, PLACE);
    free(r);
    xcb_flush(conn);
    return got;
}

// Asks the app that copied for one form of it.
static Got ask(xcb_atom_t form) {
    xcb_delete_property(conn, own, PLACE);
    xcb_convert_selection(conn, own, CLIPBOARD, form, PLACE, XCB_CURRENT_TIME);
    xcb_flush(conn);
    xcb_selection_notify_event_t *e = (xcb_selection_notify_event_t *)wait_for(XCB_SELECTION_NOTIFY);
    bool answered = e && e->property != XCB_ATOM_NONE && e->target == form;
    free(e);
    if (!answered) return (Got){ 0 };
    Got got = take();
    if (got.type != INCR) return got;
    // A long one comes in parts, and an empty part is the end.
    Got whole = { .type = form };
    free(got.bytes);
    for (;;) {
        xcb_property_notify_event_t *p = (xcb_property_notify_event_t *)wait_for(XCB_PROPERTY_NOTIFY);
        if (!p) { free(whole.bytes); return (Got){ 0 }; }
        bool arrived = p->atom == PLACE && p->state == XCB_PROPERTY_NEW_VALUE;
        free(p);
        if (!arrived) continue;
        got = take();
        if (!got.length) { free(got.bytes); return whole; }
        // Too long to keep, but the app still has to be let finish.
        if (whole.length + got.length <= CLIP_MOST && got.bytes) {
            char *more = realloc(whole.bytes, whole.length + got.length + 1);
            if (more) { whole.bytes = more; memcpy(more + whole.length, got.bytes, got.length); more[whole.length + got.length] = 0; }
        }
        whole.length += got.length;
        free(got.bytes);
    }
}

static bool offers(Got forms, xcb_atom_t form) {
    const xcb_atom_t *all = (const xcb_atom_t *)forms.bytes;
    for (size_t i = 0; all && i < forms.length / sizeof *all; i++) if (all[i] == form) return true;
    return false;
}

static void look(void) {
    Got forms = ask(TARGETS);
    bool secret = false, text = offers(forms, UTF8);
    if (offers(forms, HINT)) { // password managers mark what nobody should keep
        Got hint = ask(HINT);
        secret = !hint.bytes || !strncmp(hint.bytes, "secret", 6);
        free(hint.bytes);
    }
    free(forms.bytes);
    if (secret || !text || again) return;
    Got got = ask(UTF8);
    if (got.bytes && got.length <= CLIP_MOST && !again) {
        char app[256] = "";
        xcb_get_property_reply_t *r = xcb_get_property_reply(conn, xcb_get_property(conn, 0, root, ACTIVE, XCB_ATOM_WINDOW, 0, 1), NULL);
        if (r && xcb_get_property_value_length(r) == 4) orlok_x11_app_name(conn, *(xcb_window_t *)xcb_get_property_value(r), app, sizeof app);
        free(r);
        orlok_clip_push(app, got.bytes, got.length);
    }
    free(got.bytes);
}

static void *run(void *unused) {
    (void)unused;
    xcb_generic_event_t *e;
    while ((e = xcb_wait_for_event(conn))) {
        bool copied = (e->response_type & 0x7f) == changed;
        free(e);
        if (!copied) continue;
        do { again = false; if (atomic_load(&on)) look(); } while (again);
    }
    return NULL;
}

uint32_t orlok_clip_watch(uint32_t start) {
    // On Wayland an X server sees only what old programs copy.
    if (orlok_on_wayland()) return orlok_wayland_watch_copies(start);
    atomic_store(&on, start != 0);
    if (!start || running) return 1;
    conn = xcb_connect(NULL, NULL);
    const xcb_query_extension_reply_t *fixes = xcb_connection_has_error(conn) ? NULL : xcb_get_extension_data(conn, &xcb_xfixes_id);
    if (!fixes || !fixes->present) { xcb_disconnect(conn); return 0; }
    changed = (uint8_t)(fixes->first_event + XCB_XFIXES_SELECTION_NOTIFY);
    free(xcb_xfixes_query_version_reply(conn, xcb_xfixes_query_version(conn, 5, 0), NULL));
    CLIPBOARD = atom("CLIPBOARD"); TARGETS = atom("TARGETS"); UTF8 = atom("UTF8_STRING"); INCR = atom("INCR");
    HINT = atom("x-kde-passwordManagerHint"); PLACE = atom("ORLOK_CLIP"); ACTIVE = atom("_NET_ACTIVE_WINDOW");
    root = xcb_setup_roots_iterator(xcb_get_setup(conn)).data->root;
    own = xcb_generate_id(conn);
    const uint32_t events = XCB_EVENT_MASK_PROPERTY_CHANGE;
    xcb_create_window(conn, XCB_COPY_FROM_PARENT, own, root, 0, 0, 1, 1, 0, XCB_WINDOW_CLASS_INPUT_OUTPUT, XCB_COPY_FROM_PARENT, XCB_CW_EVENT_MASK, &events);
    xcb_xfixes_select_selection_input(conn, own, CLIPBOARD, XCB_XFIXES_SELECTION_EVENT_MASK_SET_SELECTION_OWNER);
    xcb_flush(conn);
    pthread_t thread;
    if (pthread_create(&thread, NULL, run, NULL) != 0) { xcb_disconnect(conn); return 0; }
    pthread_detach(thread);
    running = true;
    return 1;
}
