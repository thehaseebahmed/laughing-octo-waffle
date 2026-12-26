// Linux with X11: says when something was copied. Sleeps on a thread and a connection of its own until then. The same
// thread hands out a picture that the launcher put on the clipboard, since X11 asks the owner for it each time.
#include "clips.h"
#include "wayland.h"
#include <poll.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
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
static xcb_atom_t CLIPBOARD, TARGETS, UTF8, INCR, HINT, PLACE, ACTIVE, PNG, URIS, GNOME_FILES;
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

static int hex(char c) { return c >= '0' && c <= '9' ? c - '0' : (c | 0x20) >= 'a' && (c | 0x20) <= 'f' ? (c | 0x20) - 'a' + 10 : -1; }

// A file in a temporary folder is not worth keeping as a file when the app gave words or a picture beside it.
static bool temporary(const char *path) {
    const char *tmp = getenv("TMPDIR");
    size_t n = tmp ? strlen(tmp) : 0;
    while (n > 1 && tmp[n - 1] == '/') n--;
    return !strncmp(path, "/tmp/", 5) || !strncmp(path, "/var/tmp/", 9) || (n > 1 && !strncmp(path, tmp, n) && path[n] == '/');
}

// The local files of a text/uri-list, one path a line. Comments, other machines and other schemes are left out.
static size_t paths_of(const Got *list, bool other_forms, char *out, size_t room) {
    size_t used = 0;
    const char *at = list->bytes, *end = list->bytes + list->length;
    while (at && at < end) {
        const char *stop = memchr(at, '\n', (size_t)(end - at));
        const char *line_end = stop ? stop : end;
        size_t n = (size_t)(line_end - at);
        if (n && at[n - 1] == '\r') n--;
        if (n > 7 && !strncmp(at, "file://", 7)) {
            const char *p = at + 7, *last = at + n;
            if (p < last && *p != '/') { p = memchr(p, '/', (size_t)(last - p)); if (p && strncmp(at + 7, "localhost/", 10)) p = NULL; }
            char path[4096];
            size_t k = 0;
            bool good = p != NULL;
            for (; good && p < last && k + 1 < sizeof path; p++) {
                if (*p == '%' && last - p >= 3 && hex(p[1]) >= 0 && hex(p[2]) >= 0) { path[k++] = (char)(hex(p[1]) * 16 + hex(p[2])); p += 2; }
                else path[k++] = *p;
            }
            path[k] = 0;
            good = good && p == last && k > 1 && !memchr(path, '\n', k) && !memchr(path, 0, k) && !(other_forms && temporary(path));
            if (good && used + k + 1 <= room) { memcpy(out + used, path, k); used += k; out[used++] = '\n'; }
        }
        at = stop ? stop + 1 : end;
    }
    return used ? used - 1 : 0;
}

// The name of the app in front, which is most likely the one that copied.
static void front_app(char *app, size_t room) {
    xcb_get_property_reply_t *r = xcb_get_property_reply(conn, xcb_get_property(conn, 0, root, ACTIVE, XCB_ATOM_WINDOW, 0, 1), NULL);
    if (r && xcb_get_property_value_length(r) == 4) orlok_x11_app_name(conn, *(xcb_window_t *)xcb_get_property_value(r), app, room);
    free(r);
}

static void look(void) {
    Got forms = ask(TARGETS);
    bool secret = false, text = offers(forms, UTF8), picture = offers(forms, PNG), offers_files = offers(forms, URIS);
    if (offers(forms, HINT)) { // password managers mark what nobody should keep
        Got hint = ask(HINT);
        secret = !hint.length || !strncmp(hint.bytes, "secret", 6);
        free(hint.bytes);
    }
    free(forms.bytes);
    if (again || (secret && !text)) return;
    char app[256] = "";
    // Files first: a file manager puts their names beside them as text.
    if (!secret && offers_files) {
        Got list = ask(URIS);
        char *paths = list.bytes ? malloc(list.length + 1) : NULL;
        size_t length = paths ? paths_of(&list, text || picture, paths, list.length + 1) : 0;
        free(list.bytes);
        if (length && !again) { front_app(app, sizeof app); orlok_clip_push_files(app, paths, length); }
        free(paths);
        if (length || again) return;
    }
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

// What the launcher put on the clipboard, in each form it offers, and the one answer that comes in parts. Other
// forms are refused.
typedef struct { xcb_atom_t type; uint8_t *bytes; size_t length; } Form;
enum { FORMS = 3 };
static Form served[FORMS];
static atomic_flag served_busy = ATOMIC_FLAG_INIT;
typedef struct { xcb_window_t to; xcb_atom_t property, type; uint8_t *bytes; size_t length, sent; } Sending;
static Sending sending;
enum { PART = 65536 };

static void lock_served(void) { while (atomic_flag_test_and_set_explicit(&served_busy, memory_order_acquire)) { } }
static void unlock_served(void) { atomic_flag_clear_explicit(&served_busy, memory_order_release); }

static void forget_served(void) { for (int i = 0; i < FORMS; i++) { free(served[i].bytes); served[i] = (Form){ 0 }; } }

static void answer(xcb_selection_request_event_t *e) {
    xcb_atom_t property = e->property ? e->property : e->target;
    bool given = false;
    lock_served();
    if (e->selection == CLIPBOARD && e->target == TARGETS && served[0].bytes) {
        xcb_atom_t forms[FORMS + 1] = { TARGETS };
        uint32_t n = 1;
        for (int i = 0; i < FORMS; i++) if (served[i].bytes) forms[n++] = served[i].type;
        xcb_change_property(conn, XCB_PROP_MODE_REPLACE, e->requestor, property, XCB_ATOM_ATOM, 32, n, forms);
        given = true;
    }
    for (int i = 0; i < FORMS && e->selection == CLIPBOARD && e->target != TARGETS; i++) {
        Form f = served[i];
        if (!f.bytes || f.type != e->target) continue;
        if (f.length <= PART) {
            xcb_change_property(conn, XCB_PROP_MODE_REPLACE, e->requestor, property, f.type, 8, (uint32_t)f.length, f.bytes);
            given = true;
        } else if (!sending.bytes && (sending.bytes = malloc(f.length))) {
            // Too long for one answer: the other app deletes each part, and that asks for the next.
            memcpy(sending.bytes, f.bytes, f.length);
            sending = (Sending){ e->requestor, property, f.type, sending.bytes, f.length, 0 };
            const uint32_t events = XCB_EVENT_MASK_PROPERTY_CHANGE;
            xcb_change_window_attributes(conn, e->requestor, XCB_CW_EVENT_MASK, &events);
            uint32_t size = (uint32_t)f.length;
            xcb_change_property(conn, XCB_PROP_MODE_REPLACE, e->requestor, property, INCR, 32, 1, &size);
            given = true;
        }
        break;
    }
    unlock_served();
    xcb_selection_notify_event_t note = { .response_type = XCB_SELECTION_NOTIFY, .time = e->time, .requestor = e->requestor, .selection = e->selection, .target = e->target, .property = given ? property : XCB_ATOM_NONE };
    xcb_send_event(conn, 0, e->requestor, XCB_EVENT_MASK_NO_EVENT, (const char *)&note);
    xcb_flush(conn);
}

static void send_part(xcb_property_notify_event_t *p) {
    if (!sending.bytes || p->window != sending.to || p->atom != sending.property || p->state != XCB_PROPERTY_DELETE) return;
    size_t part = sending.length - sending.sent < PART ? sending.length - sending.sent : PART;
    xcb_change_property(conn, XCB_PROP_MODE_REPLACE, sending.to, sending.property, sending.type, 8, (uint32_t)part, sending.bytes + sending.sent);
    sending.sent += part;
    // An empty part is the end.
    if (!part) { free(sending.bytes); sending = (Sending){ 0 }; }
    xcb_flush(conn);
}

// Offers these forms on the clipboard, from the watcher's own window.
static uint32_t offer(const Form *forms, int count) {
    if (!running) return 0;
    Form copies[FORMS] = { 0 };
    for (int i = 0; i < count && i < FORMS; i++) {
        copies[i] = (Form){ forms[i].type, malloc(forms[i].length ? forms[i].length : 1), forms[i].length };
        if (!copies[i].bytes) { for (int j = 0; j <= i; j++) free(copies[j].bytes); return 0; }
        memcpy(copies[i].bytes, forms[i].bytes, forms[i].length);
    }
    lock_served();
    forget_served();
    memcpy(served, copies, sizeof served);
    unlock_served();
    xcb_set_selection_owner(conn, own, CLIPBOARD, XCB_CURRENT_TIME);
    xcb_get_selection_owner_reply_t *r = xcb_get_selection_owner_reply(conn, xcb_get_selection_owner(conn, CLIPBOARD), NULL);
    bool ours = r && r->owner == own;
    free(r);
    return ours;
}

uint32_t orlok_clip_put_picture(const uint8_t *png, uint64_t length, const uint8_t *pixels, uint64_t room, uint32_t w, uint32_t h) {
    (void)pixels; (void)room; (void)w; (void)h;
    if (!length || length > PICTURE_MOST) return 0;
    Form f = { PNG, (uint8_t *)png, length };
    return offer(&f, 1);
}

// Offers a file as file managers expect it: as a link, as GNOME's own form, and as its path for anything that wants words.
uint32_t orlok_clip_put_file(const uint8_t *path, uint64_t length) {
    if (!length || length >= 4096) return 0;
    char link[4096 * 3 + 8] = "file://", gnome[sizeof link + 8] = "copy\n";
    size_t k = 7;
    for (uint64_t i = 0; i < length; i++) {
        uint8_t c = path[i];
        bool plain = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || strchr("/-_.~", c);
        if (plain) link[k++] = (char)c; else k += (size_t)snprintf(link + k, 4, "%%%02X", c);
    }
    link[k] = 0;
    strcat(gnome, link);
    Form forms[] = { { URIS, (uint8_t *)link, k }, { GNOME_FILES, (uint8_t *)gnome, strlen(gnome) }, { UTF8, (uint8_t *)path, length } };
    return offer(forms, 3);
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
        if (kind == XCB_SELECTION_CLEAR) { lock_served(); forget_served(); unlock_served(); }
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
    HINT = atom("x-kde-passwordManagerHint"); PLACE = atom("ORLOK_CLIP"); ACTIVE = atom("_NET_ACTIVE_WINDOW"); PNG = atom("image/png"); URIS = atom("text/uri-list"); GNOME_FILES = atom("x-special/gnome-copied-files");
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
