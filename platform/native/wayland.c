// Linux on Wayland: sees what is copied, knows the app in front and presses the paste keys in it, on the
// desktops that offer this: sway, Hyprland, niri and others made with wlroots, and in part KDE. GNOME offers none
// of it. On a connection of its own, which a thread listens to.
#include "wayland.h"
#include "clips.h"
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>
#include <wayland-client.h>
#include "protocols/virtual-keyboard-unstable-v1.h"
#include "protocols/wlr-data-control-unstable-v1.h"
#include "protocols/wlr-foreign-toplevel-management-unstable-v1.h"
#include "protocols/virtual-keyboard-unstable-v1.c"
#include "protocols/wlr-data-control-unstable-v1.c"
#include "protocols/wlr-foreign-toplevel-management-unstable-v1.c"

enum { PATIENCE_MS = 1000, SCREENS = 8 };

typedef struct Window {
    struct zwlr_foreign_toplevel_handle_v1 *handle;
    uint64_t number;
    char app[128];
    char title[256];
    bool active, minimized;
    // When it was last in front, by `clock`. 0 when never since Orlok started.
    uint64_t used;
    // What was announced and does not count before `done`.
    char next_app[128];
    char next_title[256];
    bool next_active, next_minimized;
    struct Window *next;
} Window;

typedef struct { struct wl_output *output; int32_t height, scale; } Screen;

static struct wl_display *display;
static struct wl_seat *seat;
static bool title_bars; // the desktop puts one on a window that asks
static bool layers; // windows can float over the others without taking the keyboard
static struct zwlr_data_control_manager_v1 *copies;
static struct zwp_virtual_keyboard_manager_v1 *keyboards;
static struct zwlr_foreign_toplevel_manager_v1 *list;
static Screen screens[SCREENS];
static int screen_count;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER; // for the windows
static Window *windows;
static uint64_t numbers;
static uint64_t clock_now; // counts each time a window comes to the front
static atomic_bool watching;

// ---- The windows of other apps ----

static bool is_ours(const char *app) { return !strncmp(app, "orlok", 5) && (!app[5] || app[5] == '-'); }

static void window_title(void *data, struct zwlr_foreign_toplevel_handle_v1 *h, const char *title) {
    (void)h;
    Window *w = data;
    strncpy(w->next_title, title, sizeof w->next_title - 1);
}
static void window_output(void *w, struct zwlr_foreign_toplevel_handle_v1 *h, struct wl_output *o) { (void)w; (void)h; (void)o; }
static void window_parent(void *w, struct zwlr_foreign_toplevel_handle_v1 *h, struct zwlr_foreign_toplevel_handle_v1 *p) { (void)w; (void)h; (void)p; }

static void window_app(void *data, struct zwlr_foreign_toplevel_handle_v1 *h, const char *app) {
    (void)h;
    Window *w = data;
    strncpy(w->next_app, app, sizeof w->next_app - 1);
}

static void window_state(void *data, struct zwlr_foreign_toplevel_handle_v1 *h, struct wl_array *states) {
    (void)h;
    Window *w = data;
    w->next_active = w->next_minimized = false;
    const uint32_t *all = states->data;
    for (size_t i = 0; i < states->size / sizeof *all; i++) {
        w->next_active |= all[i] == ZWLR_FOREIGN_TOPLEVEL_HANDLE_V1_STATE_ACTIVATED;
        w->next_minimized |= all[i] == ZWLR_FOREIGN_TOPLEVEL_HANDLE_V1_STATE_MINIMIZED;
    }
}

static void window_done(void *data, struct zwlr_foreign_toplevel_handle_v1 *h) {
    (void)h;
    Window *w = data;
    pthread_mutex_lock(&lock);
    memcpy(w->app, w->next_app, sizeof w->app);
    memcpy(w->title, w->next_title, sizeof w->title);
    if (w->next_active && !w->active) w->used = ++clock_now;
    w->active = w->next_active;
    w->minimized = w->next_minimized;
    pthread_mutex_unlock(&lock);
}

static void window_closed(void *data, struct zwlr_foreign_toplevel_handle_v1 *h) {
    Window *w = data;
    pthread_mutex_lock(&lock);
    for (Window **at = &windows; *at; at = &(*at)->next) if (*at == w) { *at = w->next; break; }
    zwlr_foreign_toplevel_handle_v1_destroy(h);
    pthread_mutex_unlock(&lock);
    free(w);
}

static const struct zwlr_foreign_toplevel_handle_v1_listener on_window = {
    .title = window_title, .app_id = window_app, .output_enter = window_output, .output_leave = window_output,
    .state = window_state, .done = window_done, .closed = window_closed, .parent = window_parent,
};

static void window_opened(void *nothing, struct zwlr_foreign_toplevel_manager_v1 *m, struct zwlr_foreign_toplevel_handle_v1 *h) {
    (void)nothing; (void)m;
    Window *w = calloc(1, sizeof *w);
    if (!w) { zwlr_foreign_toplevel_handle_v1_destroy(h); return; }
    w->handle = h;
    zwlr_foreign_toplevel_handle_v1_add_listener(h, &on_window, w);
    pthread_mutex_lock(&lock);
    w->number = ++numbers;
    w->next = windows;
    windows = w;
    pthread_mutex_unlock(&lock);
}

static void windows_finished(void *nothing, struct zwlr_foreign_toplevel_manager_v1 *m) { (void)nothing; zwlr_foreign_toplevel_manager_v1_destroy(m); }

static const struct zwlr_foreign_toplevel_manager_v1_listener on_list = { .toplevel = window_opened, .finished = windows_finished };

// With `lock` held.
static Window *front_window(void) {
    for (Window *w = windows; w; w = w->next) if (w->active && !is_ours(w->app)) return w;
    return NULL;
}

static Window *window_by(uint64_t number) {
    for (Window *w = windows; w; w = w->next) if (w->number == number) return w;
    return NULL;
}

// ---- What is copied ----

typedef struct { struct zwlr_data_control_offer_v1 *offer; const char *text; bool marked; } Offer;

static Offer *copied;
static bool settled; // what was copied before this program started is not news

// The best form of a text that an app offers.
static void offer_form(void *data, struct zwlr_data_control_offer_v1 *offer, const char *form) {
    (void)offer;
    static const char *const forms[] = { "text/plain;charset=utf-8", "UTF8_STRING", "text/plain" };
    Offer *o = data;
    if (!strcmp(form, "x-kde-passwordManagerHint")) o->marked = true;
    for (size_t i = 0; i < sizeof forms / sizeof *forms && o->text != forms[i]; i++) if (!strcmp(form, forms[i])) { o->text = forms[i]; break; }
}

static const struct zwlr_data_control_offer_v1_listener on_offer = { .offer = offer_form };

static void offer_made(void *nothing, struct zwlr_data_control_device_v1 *d, struct zwlr_data_control_offer_v1 *offer) {
    (void)nothing; (void)d;
    Offer *o = calloc(1, sizeof *o);
    if (!o) return;
    o->offer = offer;
    zwlr_data_control_offer_v1_add_listener(offer, &on_offer, o);
}

static void forget(Offer *o) {
    if (!o) return;
    zwlr_data_control_offer_v1_destroy(o->offer);
    free(o);
}

static int64_t now_ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

// Asks the app that copied for one form. Answers how long it is, or 0 when it is too long or nothing came.
static size_t ask(Offer *o, const char *form, char *out, size_t room) {
    int ends[2];
    if (pipe2(ends, O_CLOEXEC) != 0) return 0;
    zwlr_data_control_offer_v1_receive(o->offer, form, ends[1]);
    wl_display_flush(display);
    close(ends[1]);
    size_t length = 0;
    bool whole = false;
    for (int64_t until = now_ms() + PATIENCE_MS; length < room;) {
        struct pollfd more = { .fd = ends[0], .events = POLLIN };
        int64_t left = until - now_ms();
        if (left <= 0 || poll(&more, 1, (int)left) <= 0) break;
        ssize_t n = read(ends[0], out + length, room - length);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) { whole = n == 0; break; }
        length += (size_t)n;
    }
    close(ends[0]);
    return whole ? length : 0;
}

static void look(Offer *o) {
    if (!o->text) return;
    char *bytes = malloc(CLIP_MOST + 1);
    if (!bytes) return;
    // Password managers mark what nobody should keep.
    size_t hint = o->marked ? ask(o, "x-kde-passwordManagerHint", bytes, 64) : 0;
    bool secret = o->marked && (!hint || (hint >= 6 && !memcmp(bytes, "secret", 6)));
    size_t length = ask(o, o->text, bytes, CLIP_MOST + 1);
    if (secret) orlok_clip_secret(bytes, length);
    else if (length && length <= CLIP_MOST) {
        char app[128] = "";
        pthread_mutex_lock(&lock);
        Window *w = front_window();
        if (w) memcpy(app, w->app, sizeof app);
        pthread_mutex_unlock(&lock);
        orlok_clip_push(app, bytes, length);
    }
    free(bytes);
}

static void selection(void *nothing, struct zwlr_data_control_device_v1 *d, struct zwlr_data_control_offer_v1 *offer) {
    (void)nothing; (void)d;
    forget(copied);
    copied = offer ? zwlr_data_control_offer_v1_get_user_data(offer) : NULL;
    if (copied && settled && atomic_load(&watching)) look(copied);
}

// Selecting a text with the mouse is no copy.
static void only_selected(void *nothing, struct zwlr_data_control_device_v1 *d, struct zwlr_data_control_offer_v1 *offer) {
    (void)nothing; (void)d;
    if (offer) forget(zwlr_data_control_offer_v1_get_user_data(offer));
}

static void copies_finished(void *nothing, struct zwlr_data_control_device_v1 *d) { (void)nothing; zwlr_data_control_device_v1_destroy(d); }

static const struct zwlr_data_control_device_v1_listener on_copies = {
    .data_offer = offer_made, .selection = selection, .finished = copies_finished, .primary_selection = only_selected,
};

// ---- What the desktop has ----

static void screen_place(void *s, struct wl_output *o, int32_t x, int32_t y, int32_t w, int32_t h, int32_t sub, const char *make, const char *model, int32_t turned) {
    (void)s; (void)o; (void)x; (void)y; (void)w; (void)h; (void)sub; (void)make; (void)model; (void)turned;
}
static void screen_mode(void *data, struct wl_output *o, uint32_t flags, int32_t w, int32_t h, int32_t rate) {
    (void)o; (void)rate;
    if (flags & WL_OUTPUT_MODE_CURRENT) ((Screen *)data)->height = w < h ? w : h; // it may stand on its side
}
static void screen_done(void *s, struct wl_output *o) { (void)s; (void)o; }
static void screen_scale(void *data, struct wl_output *o, int32_t scale) { (void)o; ((Screen *)data)->scale = scale; }
static const struct wl_output_listener on_screen = { .geometry = screen_place, .mode = screen_mode, .done = screen_done, .scale = screen_scale };

static void found(void *nothing, struct wl_registry *all, uint32_t name, const char *what, uint32_t version) {
    (void)nothing;
    // The newer name of the same thing. Only the name of the first part is ever sent.
    static struct wl_interface newer;
    newer = zwlr_data_control_manager_v1_interface;
    newer.name = "ext_data_control_manager_v1";
    newer.version = 1;
    if (!strcmp(what, "zwlr_layer_shell_v1")) layers = true;
    else if (!strcmp(what, "zxdg_decoration_manager_v1")) title_bars = true;
    else if (!seat && !strcmp(what, wl_seat_interface.name)) seat = wl_registry_bind(all, name, &wl_seat_interface, 1);
    else if (!copies && !strcmp(what, zwlr_data_control_manager_v1_interface.name)) copies = wl_registry_bind(all, name, &zwlr_data_control_manager_v1_interface, version < 2 ? version : 2);
    else if (!copies && !strcmp(what, newer.name)) copies = wl_registry_bind(all, name, &newer, 1);
    else if (!keyboards && !strcmp(what, zwp_virtual_keyboard_manager_v1_interface.name)) keyboards = wl_registry_bind(all, name, &zwp_virtual_keyboard_manager_v1_interface, 1);
    else if (!list && !strcmp(what, zwlr_foreign_toplevel_manager_v1_interface.name)) {
        list = wl_registry_bind(all, name, &zwlr_foreign_toplevel_manager_v1_interface, version < 3 ? version : 3);
        zwlr_foreign_toplevel_manager_v1_add_listener(list, &on_list, NULL);
    } else if (screen_count < SCREENS && version >= 2 && !strcmp(what, wl_output_interface.name)) {
        Screen *s = &screens[screen_count++];
        *s = (Screen){ .output = wl_registry_bind(all, name, &wl_output_interface, 2), .scale = 1 };
        wl_output_add_listener(s->output, &on_screen, s);
    }
}

static void gone(void *nothing, struct wl_registry *all, uint32_t name) { (void)nothing; (void)all; (void)name; }
static const struct wl_registry_listener on_registry = { .global = found, .global_remove = gone };

static void *run(void *nothing) {
    (void)nothing;
    while (wl_display_dispatch(display) != -1) { }
    return NULL;
}

static void connect_once(void) {
    if (!getenv("WAYLAND_DISPLAY") || !(display = wl_display_connect(NULL))) return;
    struct wl_registry *all = wl_display_get_registry(display);
    wl_registry_add_listener(all, &on_registry, NULL);
    wl_display_roundtrip(display);
    if (copies && seat) zwlr_data_control_device_v1_add_listener(zwlr_data_control_manager_v1_get_data_device(copies, seat), &on_copies, NULL);
    wl_display_roundtrip(display);
    settled = true;
    pthread_t thread;
    if (pthread_create(&thread, NULL, run, NULL) == 0) pthread_detach(thread);
}

bool orlok_on_wayland(void) {
    static pthread_once_t once = PTHREAD_ONCE_INIT;
    pthread_once(&once, connect_once);
    return display != NULL;
}

uint32_t orlok_bare_windows(void) { return orlok_on_wayland() && !title_bars; }

uint32_t orlok_wayland_watch_copies(uint32_t start) {
    atomic_store(&watching, start != 0);
    return !start || (copies && seat);
}

// ---- The panel's place, and pasting ----

// As ui.WaylandOptions, in the way that Blood's ui hands it over. Its app loop opens windows with none of these.
typedef struct { uint32_t layer, anchors; int32_t top, right, bottom, left, zone; uint32_t keyboard, output; } LayerRequest;
__attribute__((weak)) void blood_linux_stage_layer(const LayerRequest *request, uint64_t count);
enum { OVER_EVERYTHING = 3, TOP = 1, BOTTOM = 2, NO_KEYS = 0, ALL_KEYS = 1 };

// How windows that float are to stand from now on: the launcher this part of the screen's height from the top, and
// with every key, or a notice this far from the lower edge and with none. Answers 0 where nothing can float, as in GNOME.
uint32_t orlok_stage_panel(float from_top, float from_bottom) {
    if (!orlok_on_wayland()) return 1;
    if (!blood_linux_stage_layer || !layers) return 0;
    int32_t height = 0;
    for (int i = 0; i < screen_count; i++) {
        int32_t own = screens[i].height / (screens[i].scale > 0 ? screens[i].scale : 1);
        if (own > 0 && (!height || own < height)) height = own;
    }
    bool notice = from_bottom > 0;
    LayerRequest r = { .layer = OVER_EVERYTHING, .keyboard = notice ? NO_KEYS : ALL_KEYS, .output = UINT32_MAX };
    if (notice) { r.anchors = BOTTOM; r.bottom = (int32_t)from_bottom; }
    else if (height) { r.anchors = TOP; r.top = (int32_t)((float)height * from_top); }
    blood_linux_stage_layer(&r, 1);
    return 1;
}

uint64_t orlok_wayland_front(void) {
    pthread_mutex_lock(&lock);
    Window *w = front_window();
    uint64_t number = w ? w->number : 0;
    pthread_mutex_unlock(&lock);
    return number;
}

uint32_t orlok_wayland_can_paste(uint64_t target) { (void)target; return keyboards && seat; }

void orlok_wayland_bring(uint64_t target) {
    pthread_mutex_lock(&lock);
    Window *w = window_by(target);
    if (w && !w->active && seat) zwlr_foreign_toplevel_handle_v1_activate(w->handle, seat);
    pthread_mutex_unlock(&lock);
    wl_display_flush(display);
}

// ---- Switching windows ----

uint32_t orlok_wayland_lists_windows(void) { return list != NULL; }

// The windows of other apps, as orlok_window_list in apps_linux.c writes them. The process is not known here, and
// the place from the front is by when each was last in front. Orlok's own windows are there, but not the launcher.
uint64_t orlok_wayland_windows(uint8_t *out, uint64_t room) {
    uint64_t used = 0;
    pthread_mutex_lock(&lock);
    for (Window *w = windows; w; w = w->next) {
        if (!strcmp(w->app, "orlok")) continue;
        uint64_t newer = 0;
        for (Window *o = windows; o; o = o->next) if (o != w && strcmp(o->app, "orlok") && (o->used > w->used || (o->used == w->used && o->number > w->number))) newer++;
        char app[128], title[256], line[512];
        strncpy(app, w->app, sizeof app); app[sizeof app - 1] = 0;
        strncpy(title, w->title, sizeof title); title[sizeof title - 1] = 0;
        for (char *c = app; *c; c++) if (*c == '\t' || *c == '\n') *c = ' ';
        for (char *c = title; *c; c++) if (*c == '\t' || *c == '\n') *c = ' ';
        int len = snprintf(line, sizeof line, "%llu\t0\t%d\t%llu\t%s\t%s\n", (unsigned long long)w->number, w->minimized ? 1 : 0, (unsigned long long)newer, app, title);
        if (len < 0) continue;
        if (used + (uint64_t)len <= room) memcpy(out + used, line, (size_t)len);
        used += (uint64_t)len;
    }
    pthread_mutex_unlock(&lock);
    return used;
}

// 0 brings a window to the front, 1 minimises it and 2 asks it to close. Answers 0 when it is gone.
uint32_t orlok_wayland_window_do(uint64_t number, uint32_t what) {
    pthread_mutex_lock(&lock);
    Window *w = window_by(number);
    if (w) {
        if (what == 0 && seat) { if (w->minimized) zwlr_foreign_toplevel_handle_v1_unset_minimized(w->handle); zwlr_foreign_toplevel_handle_v1_activate(w->handle, seat); }
        else if (what == 1) zwlr_foreign_toplevel_handle_v1_set_minimized(w->handle);
        else if (what == 2) zwlr_foreign_toplevel_handle_v1_close(w->handle);
    }
    pthread_mutex_unlock(&lock);
    wl_display_flush(display);
    return w != NULL;
}

// A keyboard with three keys, so the person's own layout does not matter.
static const char KEYS[] =
    "xkb_keymap {\n"
    "xkb_keycodes { minimum = 8; maximum = 255; <LCTL> = 37; <LFSH> = 50; <AB04> = 55; };\n"
    "xkb_types { include \"complete\" };\n"
    "xkb_compatibility { include \"complete\" };\n"
    "xkb_symbols { key <LCTL> { [ Control_L ] }; key <LFSH> { [ Shift_L ] }; key <AB04> { [ v, V ] };\n"
    "modifier_map Control { <LCTL> }; modifier_map Shift { <LFSH> }; };\n"
    "};\n";
enum { CONTROL_KEY = 29, SHIFT_KEY = 42, V_KEY = 47, SHIFT_HELD = 1, CONTROL_HELD = 4 };

uint32_t orlok_wayland_press_paste(uint64_t target) {
    char app[128] = "";
    pthread_mutex_lock(&lock);
    Window *w = front_window();
    bool there = w && w->number == target;
    if (there) memcpy(app, w->app, sizeof app);
    pthread_mutex_unlock(&lock);
    if (!there || !keyboards || !seat) return 0;
    for (char *c = app; *c; c++) if (*c >= 'A' && *c <= 'Z') *c = (char)(*c + 32);
    int fd = memfd_create("orlok-keys", MFD_CLOEXEC);
    if (fd < 0) return 0;
    if (write(fd, KEYS, sizeof KEYS) != (ssize_t)sizeof KEYS) { close(fd); return 0; }
    struct wl_event_queue *queue = wl_display_create_queue(display);
    struct zwp_virtual_keyboard_v1 *keys = zwp_virtual_keyboard_manager_v1_create_virtual_keyboard(keyboards, seat);
    zwp_virtual_keyboard_v1_keymap(keys, WL_KEYBOARD_KEYMAP_FORMAT_XKB_V1, fd, sizeof KEYS);
    bool shift = orlok_is_terminal(app);
    uint32_t at = (uint32_t)now_ms();
    zwp_virtual_keyboard_v1_key(keys, at, CONTROL_KEY, WL_KEYBOARD_KEY_STATE_PRESSED);
    if (shift) zwp_virtual_keyboard_v1_key(keys, at, SHIFT_KEY, WL_KEYBOARD_KEY_STATE_PRESSED);
    zwp_virtual_keyboard_v1_modifiers(keys, CONTROL_HELD | (shift ? SHIFT_HELD : 0), 0, 0, 0);
    zwp_virtual_keyboard_v1_key(keys, at + 1, V_KEY, WL_KEYBOARD_KEY_STATE_PRESSED);
    zwp_virtual_keyboard_v1_key(keys, at + 2, V_KEY, WL_KEYBOARD_KEY_STATE_RELEASED);
    if (shift) zwp_virtual_keyboard_v1_key(keys, at + 3, SHIFT_KEY, WL_KEYBOARD_KEY_STATE_RELEASED);
    zwp_virtual_keyboard_v1_key(keys, at + 3, CONTROL_KEY, WL_KEYBOARD_KEY_STATE_RELEASED);
    zwp_virtual_keyboard_v1_modifiers(keys, 0, 0, 0, 0);
    // Only once the desktop has all of it may the keyboard go away again.
    bool done = wl_display_roundtrip_queue(display, queue) >= 0;
    zwp_virtual_keyboard_v1_destroy(keys);
    wl_display_flush(display);
    wl_event_queue_destroy(queue);
    close(fd);
    return done;
}

uint64_t orlok_wayland_app_name(uint64_t target, uint8_t *out, uint64_t room) {
    uint64_t length = 0;
    pthread_mutex_lock(&lock);
    Window *w = window_by(target);
    if (w && room) {
        length = strnlen(w->app, sizeof w->app);
        if (length >= room) length = room - 1;
        memcpy(out, w->app, length);
        out[length] = 0;
    }
    pthread_mutex_unlock(&lock);
    return length;
}
