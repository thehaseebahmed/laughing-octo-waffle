// Whether the desktop is set to dark, from the portal that GNOME, KDE and others answer. libdbus is loaded while
// running, so a machine without it only cannot say.
#include <dlfcn.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

typedef struct DBusConnection DBusConnection;
typedef struct DBusMessage DBusMessage;
typedef struct { void *inside[16]; } Iter; // at least as large as DBusMessageIter
enum { SESSION = 0, STRING = 's', VARIANT = 'v', NUMBER = 'u', WAIT_MS = 300 };

#define PARTS(X) \
    X(unsigned, threads_init_default, (void)) \
    X(DBusConnection *, bus_get_private, (int, void *)) \
    X(void, connection_set_exit_on_disconnect, (DBusConnection *, unsigned)) \
    X(DBusMessage *, connection_send_with_reply_and_block, (DBusConnection *, DBusMessage *, int, void *)) \
    X(DBusMessage *, message_new_method_call, (const char *, const char *, const char *, const char *)) \
    X(void, message_set_auto_start, (DBusMessage *, unsigned)) \
    X(void, message_unref, (DBusMessage *)) \
    X(unsigned, message_iter_init, (DBusMessage *, Iter *)) \
    X(void, message_iter_init_append, (DBusMessage *, Iter *)) \
    X(unsigned, message_iter_append_basic, (Iter *, int, const void *)) \
    X(int, message_iter_get_arg_type, (Iter *)) \
    X(void, message_iter_get_basic, (Iter *, void *)) \
    X(void, message_iter_recurse, (Iter *, Iter *))

#define DECLARE(result, part, takes) static result (*part) takes;
PARTS(DECLARE)

// Asked for a bus that is not there, libdbus would start its own.
static bool has_bus(void) {
    if (getenv("DBUS_SESSION_BUS_ADDRESS")) return true;
    const char *folder = getenv("XDG_RUNTIME_DIR");
    if (!folder || strlen(folder) > 200) return false;
    char path[256];
    strcat(strcpy(path, folder), "/bus");
    return access(path, F_OK) == 0;
}

static DBusConnection *join_bus(void) {
    void *lib = has_bus() ? dlopen("libdbus-1.so.3", RTLD_NOW | RTLD_LOCAL) : NULL;
    if (!lib) return NULL;
#define FIND(result, part, takes) if (!(part = (result (*) takes)dlsym(lib, "dbus_" #part))) return NULL;
    PARTS(FIND)
    if (!threads_init_default()) return NULL;
    DBusConnection *bus = bus_get_private(SESSION, NULL);
    if (bus) connection_set_exit_on_disconnect(bus, 0);
    return bus;
}

// 1 for dark, 0 for light, -1 when nobody says.
int32_t orlok_dark(void) {
    static DBusConnection *bus;
    static bool tried;
    if (!tried) { tried = true; bus = join_bus(); }
    if (!bus) return -1;
    DBusMessage *ask = message_new_method_call("org.freedesktop.portal.Desktop", "/org/freedesktop/portal/desktop", "org.freedesktop.portal.Settings", "Read");
    if (!ask) return -1;
    message_set_auto_start(ask, 0); // a desktop without a portal should not start one for this
    Iter at, in;
    const char *space = "org.freedesktop.appearance", *key = "color-scheme";
    message_iter_init_append(ask, &at);
    message_iter_append_basic(&at, STRING, &space);
    message_iter_append_basic(&at, STRING, &key);
    struct timespec before, after;
    clock_gettime(CLOCK_MONOTONIC, &before);
    DBusMessage *said = connection_send_with_reply_and_block(bus, ask, WAIT_MS, NULL);
    message_unref(ask);
    // A portal that does not answer would hold up every opening of the panel, so it is asked once.
    clock_gettime(CLOCK_MONOTONIC, &after);
    if (!said && (after.tv_sec - before.tv_sec) * 1000 + (after.tv_nsec - before.tv_nsec) / 1000000 >= WAIT_MS) bus = NULL;
    if (!said) return -1;
    uint32_t scheme = 0; // 1 prefers dark, 2 prefers light. 0 has no preference, and GNOME says so for its light look
    bool told = false;
    if (message_iter_init(said, &at)) {
        // The number comes in a variant, and from this call in one more.
        while (message_iter_get_arg_type(&at) == VARIANT) { message_iter_recurse(&at, &in); at = in; }
        if (message_iter_get_arg_type(&at) == NUMBER) { message_iter_get_basic(&at, &scheme); told = true; }
    }
    message_unref(said);
    return told ? scheme == 1 : -1;
}
