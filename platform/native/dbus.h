// Linux: the session bus, for what talks to the desktop. libdbus is loaded while running, so a machine
// without it only lacks those parts. Each file that includes this has its own.
#pragma once
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

// ---- The few parts of libdbus this needs, as its headers have them ----

typedef struct DBusConnection DBusConnection;
typedef struct DBusMessage DBusMessage;
typedef struct { void *inside[16]; } Iter; // at least as large as DBusMessageIter
typedef int (*Handler)(DBusConnection *, DBusMessage *, void *);
enum { HANDLED = 0, NOT_YET_HANDLED = 1, SESSION = 0 };

#define PARTS(X) \
    X(unsigned, threads_init_default, (void)) \
    X(DBusConnection *, bus_get_private, (int, void *)) \
    X(int, bus_request_name, (DBusConnection *, const char *, unsigned, void *)) \
    X(void, bus_add_match, (DBusConnection *, const char *, void *)) \
    X(void, connection_set_exit_on_disconnect, (DBusConnection *, unsigned)) \
    X(unsigned, connection_add_filter, (DBusConnection *, Handler, void *, void *)) \
    X(unsigned, connection_send, (DBusConnection *, DBusMessage *, uint32_t *)) \
    X(DBusMessage *, connection_send_with_reply_and_block, (DBusConnection *, DBusMessage *, int, void *)) \
    X(const char *, bus_get_unique_name, (DBusConnection *)) \
    X(unsigned, connection_read_write_dispatch, (DBusConnection *, int)) \
    X(unsigned, connection_get_socket, (DBusConnection *, int *)) \
    X(void, connection_close, (DBusConnection *)) \
    X(void, connection_unref, (DBusConnection *)) \
    X(DBusMessage *, message_new_method_call, (const char *, const char *, const char *, const char *)) \
    X(DBusMessage *, message_new_signal, (const char *, const char *, const char *)) \
    X(DBusMessage *, message_new_method_return, (DBusMessage *)) \
    X(DBusMessage *, message_new_error, (DBusMessage *, const char *, const char *)) \
    X(void, message_unref, (DBusMessage *)) \
    X(void, message_set_no_reply, (DBusMessage *, unsigned)) \
    X(int, message_get_type, (DBusMessage *)) \
    X(const char *, message_get_path, (DBusMessage *)) \
    X(const char *, message_get_interface, (DBusMessage *)) \
    X(const char *, message_get_member, (DBusMessage *)) \
    X(unsigned, message_iter_init, (DBusMessage *, Iter *)) \
    X(void, message_iter_init_append, (DBusMessage *, Iter *)) \
    X(int, message_iter_get_arg_type, (Iter *)) \
    X(void, message_iter_get_basic, (Iter *, void *)) \
    X(unsigned, message_iter_next, (Iter *)) \
    X(void, message_iter_recurse, (Iter *, Iter *)) \
    X(unsigned, message_iter_append_basic, (Iter *, int, const void *)) \
    X(unsigned, message_iter_open_container, (Iter *, int, const char *, Iter *)) \
    X(unsigned, message_iter_close_container, (Iter *, Iter *))

#define DECLARE(result, part, takes) static result (*part) takes;
PARTS(DECLARE)

static bool load(void) {
    void *lib = dlopen("libdbus-1.so.3", RTLD_NOW | RTLD_LOCAL);
    if (!lib) return false;
#define FIND(result, part, takes) if (!(part = (result (*) takes)dlsym(lib, "dbus_" #part))) return false;
    PARTS(FIND)
    return true;
}

// Whether somebody runs a session bus. Asked for one that is not there, libdbus would start its own.
static bool has_bus(void) {
    if (getenv("DBUS_SESSION_BUS_ADDRESS")) return true;
    const char *folder = getenv("XDG_RUNTIME_DIR");
    char path[256];
    return folder && snprintf(path, sizeof path, "%s/bus", folder) < (int)sizeof path && access(path, F_OK) == 0;
}
