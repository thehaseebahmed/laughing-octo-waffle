// Linux with X11: says when something was copied. Sleeps on a thread and a connection of its own until then. The same
// thread hands out a picture that the launcher put on the clipboard, since X11 asks the owner for it each time.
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
static xcb_atom_t CLIPBOARD, TARGETS, UTF8, INCR, HINT, PLACE, ACTIVE, PNG;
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
static Got take(size_t most) {
    xcb_get_property_reply_t *r = xcb_get_property_reply(conn, xcb_get_property(conn, 1, own, PLACE, XCB_GET_PROPERTY_TYPE_ANY, 0, (uint32_t)(most / 4 + 1)), NULL);
    Got got = { 0 };
    if (r) {
        got.type = r->type;
        got.length = r->bytes_after ? most + 1 : (size_t)xcb_get_property_value_length(r);
        if (got.length <= most && (got.bytes = malloc(got.length + 1))) { memcpy(got.bytes, xcb_get_property_value(r), got.length); got.bytes[got.length] = 0; }
    }
    if (r && r->bytes_after) xcb_delete_property(conn, own, PLACE);
    free(r);
    xcb_flush(conn);
    return got;
}

// Asks the app that copied for one form of it, of at most `most` bytes.
static Got ask_most(xcb_atom_t form, size_t most) {
    xcb_delete_property(conn, own, PLACE);
    xcb_convert_selection(conn, own, CLIPBOARD, form, PLACE, XCB_CURRENT_TIME);
    xcb_flush(conn);
    xcb_selection_notify_event_t *e = (xcb_selection_notify_event_t *)wait_for(XCB_SELECTION_NOTIFY);
    bool answered = e && e->property != XCB_ATOM_NONE && e->target == form;
    free(e);
    if (!answered) return (Got){ 0 };
    Got got = take(most);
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
        got = take(most);
        if (!got.length) { free(got.bytes); return whole; }
        // Too long to keep, but the app still has to be let finish.
        if (whole.length + got.length <= most && got.bytes) {
            char *more = realloc(whole.bytes, whole.length + got.length + 1);
            if (more) { whole.bytes = more; memcpy(more + whole.length, got.bytes, got.length); more[whole.length + got.length] = 0; }
        }
        whole.length += got.length;
        free(got.bytes);
    }
}

static Got ask(xcb_atom_t form) { return ask_most(form, CLIP_MOST); }

static bool offers(Got forms, xcb_atom_t form) {
    const xcb_atom_t *all = (const xcb_atom_t *)forms.bytes;
    for (size_t i = 0; all && i < forms.length / sizeof *all; i++) if (all[i] == form) return true;
    return false;
}

// The name of the app in front, which is most likely the one that copied.
static void front_app(char *app, size_t room) {
    xcb_get_property_reply_t *r = xcb_get_property_reply(conn, xcb_get_property(conn, 0, root, ACTIVE, XCB_ATOM_WINDOW, 0, 1), NULL);
    if (r && xcb_get_property_value_length(r) == 4) orlok_x11_app_name(conn, *(xcb_window_t *)xcb_get_property_value(r), app, room);
    free(r);
}

static void look(void) {
    Got forms = ask(TARGETS);
    bool secret = false, text = offers(forms, UTF8), picture = offers(forms, PNG);
    if (offers(forms, HINT)) { // password managers mark what nobody should keep
        Got hint = ask(HINT);
        secret = !hint.length || !strncmp(hint.bytes, "secret", 6);
        free(hint.bytes);
    }
    free(forms.bytes);
    if (again || (secret && !text)) return;
    char app[256] = "";
    // Text first: an app that copies a picture with words beside it means the words for pasting.
    if (!text && picture) {
        Got got = ask_most(PNG, PICTURE_MOST);
        if (got.bytes && got.length <= PICTURE_MOST && !again) { front_app(app, sizeof app); orlok_clip_push_picture(app, got.bytes, got.length, COPY_PNG); }
        free(got.bytes);
        return;
    }
    if (!text) return;
    Got got = ask(UTF8);
    if (secret) orlok_clip_secret(got.bytes, got.bytes && got.length <= CLIP_MOST ? got.length : 0);
    else if (got.bytes && got.length <= CLIP_MOST && !again) {
        front_app(app, sizeof app);
        orlok_clip_push(app, got.bytes, got.length);
    }
    free(got.bytes);
}

// The picture that the launcher put on the clipboard, and the one answer that comes in parts. Others are refused.
static uint8_t *served;
static size_t served_length;
static atomic_flag served_busy = ATOMIC_FLAG_INIT;
typedef struct { xcb_window_t to; xcb_atom_t property; uint8_t *bytes; size_t length, sent; } Sending;
static Sending sending;
enum { PART = 65536 };

static void lock_served(void) { while (atomic_flag_test_and_set_explicit(&served_busy, memory_order_acquire)) { } }
static void unlock_served(void) { atomic_flag_clear_explicit(&served_busy, memory_order_release); }

static void answer(xcb_selection_request_event_t *e) {
    xcb_atom_t property = e->property ? e->property : e->target;
    bool given = false;
    if (e->selection == CLIPBOARD && e->target == TARGETS) {
        xcb_atom_t forms[] = { TARGETS, PNG };
        xcb_change_property(conn, XCB_PROP_MODE_REPLACE, e->requestor, property, XCB_ATOM_ATOM, 32, 2, forms);
        given = true;
    } else if (e->selection == CLIPBOARD && e->target == PNG) {
        lock_served();
        if (served && served_length <= PART) {
            xcb_change_property(conn, XCB_PROP_MODE_REPLACE, e->requestor, property, PNG, 8, (uint32_t)served_length, served);
            given = true;
        } else if (served && !sending.bytes && (sending.bytes = malloc(served_length))) {
            // Too long for one answer: the other app deletes each part, and that asks for the next.
            memcpy(sending.bytes, served, served_length);
            sending = (Sending){ e->requestor, property, sending.bytes, served_length, 0 };
            const uint32_t events = XCB_EVENT_MASK_PROPERTY_CHANGE;
            xcb_change_window_attributes(conn, e->requestor, XCB_CW_EVENT_MASK, &events);
            uint32_t size = (uint32_t)served_length;
            xcb_change_property(conn, XCB_PROP_MODE_REPLACE, e->requestor, property, INCR, 32, 1, &size);
            given = true;
        }
        unlock_served();
    }
    xcb_selection_notify_event_t note = { .response_type = XCB_SELECTION_NOTIFY, .time = e->time, .requestor = e->requestor, .selection = e->selection, .target = e->target, .property = given ? property : XCB_ATOM_NONE };
    xcb_send_event(conn, 0, e->requestor, XCB_EVENT_MASK_NO_EVENT, (const char *)&note);
    xcb_flush(conn);
}

static void send_part(xcb_property_notify_event_t *p) {
    if (!sending.bytes || p->window != sending.to || p->atom != sending.property || p->state != XCB_PROPERTY_DELETE) return;
    size_t part = sending.length - sending.sent < PART ? sending.length - sending.sent : PART;
    xcb_change_property(conn, XCB_PROP_MODE_REPLACE, sending.to, sending.property, PNG, 8, (uint32_t)part, sending.bytes + sending.sent);
    sending.sent += part;
    // An empty part is the end.
    if (!part) { free(sending.bytes); sending = (Sending){ 0 }; }
    xcb_flush(conn);
}

uint32_t orlok_clip_put_picture(const uint8_t *png, uint64_t length, const uint8_t *pixels, uint64_t room, uint32_t w, uint32_t h) {
    (void)pixels; (void)room; (void)w; (void)h;
    if (!running || !length || length > PICTURE_MOST) return 0;
    uint8_t *copy = malloc(length);
    if (!copy) return 0;
    memcpy(copy, png, length);
    lock_served();
    free(served);
    served = copy;
    served_length = length;
    unlock_served();
    xcb_set_selection_owner(conn, own, CLIPBOARD, XCB_CURRENT_TIME);
    xcb_get_selection_owner_reply_t *r = xcb_get_selection_owner_reply(conn, xcb_get_selection_owner(conn, CLIPBOARD), NULL);
    bool ours = r && r->owner == own;
    free(r);
    return ours;
}

static void *run(void *unused) {
    (void)unused;
    xcb_generic_event_t *e;
    while ((e = xcb_wait_for_event(conn))) {
        uint8_t kind = e->response_type & 0x7f;
        // What the launcher put there itself is not a copy from somewhere else.
        bool copied = kind == changed && ((xcb_xfixes_selection_notify_event_t *)e)->owner != own;
        if (kind == XCB_SELECTION_REQUEST) answer((xcb_selection_request_event_t *)e);
        if (kind == XCB_PROPERTY_NOTIFY) send_part((xcb_property_notify_event_t *)e);
        if (kind == XCB_SELECTION_CLEAR) { lock_served(); free(served); served = NULL; served_length = 0; unlock_served(); }
        free(e);
        if (!copied) continue;
        do { again = false; if (atomic_load(&on)) look(); } while (again);
    }
    return NULL;
}

// Starts to listen. In GNOME this may have to wait for the bridge to X11 to start.
static bool listen(void) {
    conn = xcb_connect(NULL, NULL);
    const xcb_query_extension_reply_t *fixes = xcb_connection_has_error(conn) ? NULL : xcb_get_extension_data(conn, &xcb_xfixes_id);
    if (!fixes || !fixes->present) { xcb_disconnect(conn); return false; }
    changed = (uint8_t)(fixes->first_event + XCB_XFIXES_SELECTION_NOTIFY);
    free(xcb_xfixes_query_version_reply(conn, xcb_xfixes_query_version(conn, 5, 0), NULL));
    CLIPBOARD = atom("CLIPBOARD"); TARGETS = atom("TARGETS"); UTF8 = atom("UTF8_STRING"); INCR = atom("INCR");
    HINT = atom("x-kde-passwordManagerHint"); PLACE = atom("ORLOK_CLIP"); ACTIVE = atom("_NET_ACTIVE_WINDOW"); PNG = atom("image/png");
    root = xcb_setup_roots_iterator(xcb_get_setup(conn)).data->root;
    own = xcb_generate_id(conn);
    const uint32_t events = XCB_EVENT_MASK_PROPERTY_CHANGE;
    xcb_create_window(conn, XCB_COPY_FROM_PARENT, own, root, 0, 0, 1, 1, 0, XCB_WINDOW_CLASS_INPUT_OUTPUT, XCB_COPY_FROM_PARENT, XCB_CW_EVENT_MASK, &events);
    xcb_xfixes_select_selection_input(conn, own, CLIPBOARD, XCB_XFIXES_SELECTION_EVENT_MASK_SET_SELECTION_OWNER);
    xcb_flush(conn);
    return true;
}

static void *listen_and_run(void *unused) { return listen() ? run(unused) : NULL; }

uint32_t orlok_clip_watch(uint32_t start) {
    atomic_store(&on, start != 0);
    bool bridged = false;
    // GNOME shows copies to no Wayland app. It hands them all on to X11 for older apps, though, and there anybody may look.
    if (orlok_on_wayland()) {
        uint32_t seen = orlok_wayland_watch_copies(start);
        if (!start || seen || !getenv("DISPLAY")) return seen;
        bridged = true;
    }
    if (!start || running) return 1;
    if (!bridged && !listen()) return 0;
    pthread_t thread;
    if (pthread_create(&thread, NULL, bridged ? listen_and_run : run, NULL) != 0) { if (!bridged) xcb_disconnect(conn); return 0; }
    pthread_detach(thread);
    running = true;
    return 1;
}
