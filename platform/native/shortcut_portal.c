// Linux on Wayland: asks the desktop to open the launcher with a shortcut, through its portal for global
// shortcuts. KDE, GNOME 48 and Hyprland have one. The desktop asks the person, and may pick other keys. It all
// happens on a thread of its own.
#include "dbus.h"
#include "wayland.h"
#include <pthread.h>
#include <stdatomic.h>
#include <string.h>
#include <xkbcommon/xkbcommon.h>

uint32_t orlok_tell(uint32_t number);
enum { TOGGLE = 1, SHORTCUT = 6 }; // as core.Call numbers them

// As core.KeysWay numbers them. A person has to make the shortcut themselves where the desktop has no portal for
// it, or says no, or does not say which keys it took.
enum { OURS = 0, ASKING = 1, DESKTOP = 2, BY_HAND = 3 };

static const char PORTAL[] = "org.freedesktop.portal.Desktop", OBJECT[] = "/org/freedesktop/portal/desktop", SHORTCUTS[] = "org.freedesktop.portal.GlobalShortcuts";

static atomic_int way = OURS;
static char wish[128];
static char taken[128]; // written before `way` says so
static char session[256];
static char making[256], binding[256]; // what the two answers come from
static bool begun;

static void now_it_is(int to) {
    atomic_store(&way, to);
    orlok_tell(SHORTCUT);
}

static void put_text(Iter *to, const char *value) { message_iter_append_basic(to, 's', &value); }

static void put_option(Iter *options, const char *key, const char *value) {
    Iter pair, inside;
    message_iter_open_container(options, 'e', NULL, &pair);
    put_text(&pair, key);
    message_iter_open_container(&pair, 'v', "s", &inside);
    put_text(&inside, value);
    message_iter_close_container(&pair, &inside);
    message_iter_close_container(options, &pair);
}

// Sends a request whose answer comes later, as a signal from a place that both sides know beforehand.
static bool request(DBusConnection *bus, DBusMessage *m, const char *token, char *from, size_t room) {
    char sender[128];
    snprintf(sender, sizeof sender, "%s", bus_get_unique_name(bus) + 1);
    for (char *c = sender; *c; c++) if (*c == '.') *c = '_';
    snprintf(from, room, "/org/freedesktop/portal/desktop/request/%s/%s", sender, token);
    DBusMessage *reply = connection_send_with_reply_and_block(bus, m, 10000, NULL);
    message_unref(m);
    if (!reply) return false;
    message_unref(reply);
    return true;
}

static bool make_session(DBusConnection *bus) {
    // Newer portals want to know which app this is. Older ones have no such call.
    DBusMessage *m = message_new_method_call(PORTAL, OBJECT, "org.freedesktop.host.portal.Registry", "Register");
    Iter in, options;
    message_iter_init_append(m, &in);
    put_text(&in, "orlok");
    message_iter_open_container(&in, 'a', "{sv}", &options);
    message_iter_close_container(&in, &options);
    DBusMessage *reply = connection_send_with_reply_and_block(bus, m, 10000, NULL);
    message_unref(m);
    if (reply) message_unref(reply);
    m = message_new_method_call(PORTAL, OBJECT, SHORTCUTS, "CreateSession");
    message_iter_init_append(m, &in);
    message_iter_open_container(&in, 'a', "{sv}", &options);
    put_option(&options, "handle_token", "orlok_session");
    put_option(&options, "session_handle_token", "orlok");
    message_iter_close_container(&in, &options);
    return request(bus, m, "orlok_session", making, sizeof making);
}

static bool bind_keys(DBusConnection *bus) {
    DBusMessage *m = message_new_method_call(PORTAL, OBJECT, SHORTCUTS, "BindShortcuts");
    Iter in, all, one, options;
    message_iter_init_append(m, &in);
    const char *path = session;
    message_iter_append_basic(&in, 'o', &path);
    message_iter_open_container(&in, 'a', "(sa{sv})", &all);
    message_iter_open_container(&all, 'r', NULL, &one);
    put_text(&one, "toggle");
    message_iter_open_container(&one, 'a', "{sv}", &options);
    put_option(&options, "description", "Show or hide Orlok");
    put_option(&options, "preferred_trigger", wish);
    message_iter_close_container(&one, &options);
    message_iter_close_container(&all, &one);
    message_iter_close_container(&in, &all);
    put_text(&in, ""); // no window to stand over
    message_iter_open_container(&in, 'a', "{sv}", &options);
    put_option(&options, "handle_token", "orlok_keys");
    message_iter_close_container(&in, &options);
    return request(bus, m, "orlok_keys", binding, sizeof binding);
}

// Goes to `key` in a dictionary and into its value.
static bool find(Iter *dictionary, const char *key, Iter *value) {
    Iter all, pair;
    if (message_iter_get_arg_type(dictionary) != 'a') return false;
    message_iter_recurse(dictionary, &all);
    for (; message_iter_get_arg_type(&all) == 'e'; message_iter_next(&all)) {
        const char *name = "";
        message_iter_recurse(&all, &pair);
        if (message_iter_get_arg_type(&pair) != 's') return false;
        message_iter_get_basic(&pair, &name);
        if (strcmp(name, key) != 0) continue;
        if (!message_iter_next(&pair) || message_iter_get_arg_type(&pair) != 'v') return false;
        message_iter_recurse(&pair, value);
        return true;
    }
    return false;
}

static bool text_of(Iter *value, char *out, size_t room) {
    const char *text = "";
    int type = message_iter_get_arg_type(value);
    if (type != 's' && type != 'o') return false;
    message_iter_get_basic(value, &text);
    snprintf(out, room, "%s", text);
    return true;
}

// The keys that the desktop took, in its own words.
static bool read_keys(Iter *results) {
    Iter value, all, one, told;
    if (!find(results, "shortcuts", &value) || message_iter_get_arg_type(&value) != 'a') return false;
    message_iter_recurse(&value, &all);
    if (message_iter_get_arg_type(&all) != 'r') return false;
    message_iter_recurse(&all, &one);
    return message_iter_next(&one) && find(&one, "trigger_description", &told) && text_of(&told, taken, sizeof taken) && *taken;
}

static int hear(DBusConnection *bus, DBusMessage *m, void *nothing) {
    (void)nothing;
    const char *path = message_get_path(m), *interface = message_get_interface(m), *member = message_get_member(m);
    Iter in;
    if (message_get_type(m) != 4 || !path || !interface || !member || !message_iter_init(m, &in)) return NOT_YET_HANDLED;
    if (!strcmp(interface, SHORTCUTS) && !strcmp(member, "Activated")) {
        char from[sizeof session];
        if (text_of(&in, from, sizeof from) && !strcmp(from, session)) orlok_tell(TOGGLE);
        return HANDLED;
    }
    if (strcmp(interface, "org.freedesktop.portal.Request") != 0 || strcmp(member, "Response") != 0 || message_iter_get_arg_type(&in) != 'u') return NOT_YET_HANDLED;
    uint32_t refused = 0;
    message_iter_get_basic(&in, &refused);
    Iter handle;
    if (!strcmp(path, making)) {
        *making = 0;
        if (refused || !message_iter_next(&in) || !find(&in, "session_handle", &handle) || !text_of(&handle, session, sizeof session) || !bind_keys(bus)) now_it_is(BY_HAND);
    } else if (!strcmp(path, binding)) {
        *binding = 0;
        now_it_is(!refused && message_iter_next(&in) && read_keys(&in) ? DESKTOP : BY_HAND);
    }
    return HANDLED;
}

static void *run(void *nothing) {
    (void)nothing;
    DBusConnection *bus = has_bus() && load() && threads_init_default() ? bus_get_private(SESSION, NULL) : NULL;
    if (!bus) { now_it_is(BY_HAND); return NULL; }
    connection_set_exit_on_disconnect(bus, 0);
    connection_add_filter(bus, hear, NULL, NULL);
    bus_add_match(bus, "type='signal',sender='org.freedesktop.portal.Desktop',interface='org.freedesktop.portal.Request'", NULL);
    bus_add_match(bus, "type='signal',sender='org.freedesktop.portal.Desktop',interface='org.freedesktop.portal.GlobalShortcuts'", NULL);
    if (!make_session(bus)) now_it_is(BY_HAND);
    while (connection_read_write_dispatch(bus, -1)) { }
    return NULL;
}

// The desktop keeps what it once agreed to, so it is asked once in a run.
void orlok_ask_desktop(uint32_t keysym, uint32_t mods) {
    if (begun) return;
    begun = true;
    char key[64] = "";
    xkb_keysym_get_name(keysym, key, sizeof key);
    snprintf(wish, sizeof wish, "%s%s%s%s%s", mods & 4 ? "CTRL+" : "", mods & 8 ? "ALT+" : "", mods & 1 ? "SHIFT+" : "", mods & 64 ? "LOGO+" : "", key);
    atomic_store(&way, ASKING);
    pthread_t thread;
    if (pthread_create(&thread, NULL, run, NULL) == 0) pthread_detach(thread);
    else atomic_store(&way, BY_HAND);
}

// Who takes the shortcut. Where it is the desktop, `out` says with which keys, ended by a zero.
uint32_t orlok_keys_way(uint8_t *out, uint64_t room) {
    int now = atomic_load(&way);
    if (room) snprintf((char *)out, room, "%s", now == DESKTOP ? taken : "");
    return (uint32_t)now;
}
