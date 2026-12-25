// A stand-in for the desktop's portal for global shortcuts, in place of KDE's or GNOME's.
// usage: portal KEYS   says that it took KEYS, and prints what it was asked for. Its own method "Press" is a press.
#include "../../platform/native/dbus.h"
#include <string.h>

static DBusMessage *(*message_new_signal)(const char *, const char *, const char *);
static const char *(*message_get_sender)(DBusMessage *);
static const char *keys;
static char session[256];
static const char SHORTCUTS[] = "org.freedesktop.portal.GlobalShortcuts", OBJECT[] = "/org/freedesktop/portal/desktop";

static void put(Iter *to, int type, const char *value) { message_iter_append_basic(to, type, &value); }

static void put_option(Iter *options, const char *key, const char *value) {
    Iter pair, inside;
    message_iter_open_container(options, 'e', NULL, &pair);
    put(&pair, 's', key);
    message_iter_open_container(&pair, 'v', "s", &inside);
    put(&inside, 's', value);
    message_iter_close_container(&pair, &inside);
    message_iter_close_container(options, &pair);
}

static const char *text(Iter *in) {
    const char *value = "";
    message_iter_get_basic(in, &value);
    return value;
}

// Prints the texts in a shortcut's options, and finds the caller's token.
static void read_options(Iter *options, char *token) {
    Iter all, pair, value;
    message_iter_recurse(options, &all);
    for (; message_iter_get_arg_type(&all) == 'e'; message_iter_next(&all)) {
        message_iter_recurse(&all, &pair);
        const char *key = text(&pair);
        message_iter_next(&pair);
        message_iter_recurse(&pair, &value);
        if (!strcmp(key, "handle_token")) snprintf(token, 64, "%s", text(&value));
        else printf("%s=%s\n", key, text(&value));
    }
}

static int hear(DBusConnection *bus, DBusMessage *m, void *nothing) {
    (void)nothing;
    const char *member = message_get_member(m);
    if (message_get_type(m) != 1 || !member) return NOT_YET_HANDLED;
    Iter in, out, results, pair, inside, all, one, options;
    if (!strcmp(member, "Press")) {
        DBusMessage *s = message_new_signal(OBJECT, SHORTCUTS, "Activated");
        uint64_t when = 1;
        message_iter_init_append(s, &out);
        put(&out, 'o', session);
        put(&out, 's', "toggle");
        message_iter_append_basic(&out, 't', &when);
        message_iter_open_container(&out, 'a', "{sv}", &options);
        message_iter_close_container(&out, &options);
        connection_send(bus, s, NULL);
        message_unref(s);
        DBusMessage *reply = message_new_method_return(m);
        connection_send(bus, reply, NULL);
        message_unref(reply);
        return HANDLED;
    }
    bool makes = !strcmp(member, "CreateSession"), binds = !strcmp(member, "BindShortcuts");
    if (!makes && !binds) return NOT_YET_HANDLED;
    char sender[128], token[64] = "", request[256];
    snprintf(sender, sizeof sender, "%s", message_get_sender(m) + 1);
    for (char *c = sender; *c; c++) if (*c == '.') *c = '_';
    message_iter_init(m, &in);
    if (binds) {
        message_iter_next(&in);
        message_iter_recurse(&in, &all);
        message_iter_recurse(&all, &one);
        printf("id=%s\n", text(&one));
        message_iter_next(&one);
        read_options(&one, token);
        message_iter_next(&in);
        message_iter_next(&in);
    }
    read_options(&in, token);
    fflush(stdout);
    snprintf(request, sizeof request, "/org/freedesktop/portal/desktop/request/%s/%s", sender, token);
    if (makes) snprintf(session, sizeof session, "/org/freedesktop/portal/desktop/session/%s/orlok", sender);
    DBusMessage *reply = message_new_method_return(m);
    message_iter_init_append(reply, &out);
    put(&out, 'o', request);
    connection_send(bus, reply, NULL);
    message_unref(reply);
    DBusMessage *answer = message_new_signal(request, "org.freedesktop.portal.Request", "Response");
    uint32_t fine = 0;
    message_iter_init_append(answer, &out);
    message_iter_append_basic(&out, 'u', &fine);
    message_iter_open_container(&out, 'a', "{sv}", &results);
    if (makes) put_option(&results, "session_handle", session);
    else {
        message_iter_open_container(&results, 'e', NULL, &pair);
        put(&pair, 's', "shortcuts");
        message_iter_open_container(&pair, 'v', "a(sa{sv})", &inside);
        message_iter_open_container(&inside, 'a', "(sa{sv})", &all);
        message_iter_open_container(&all, 'r', NULL, &one);
        put(&one, 's', "toggle");
        message_iter_open_container(&one, 'a', "{sv}", &options);
        put_option(&options, "trigger_description", keys);
        message_iter_close_container(&one, &options);
        message_iter_close_container(&all, &one);
        message_iter_close_container(&inside, &all);
        message_iter_close_container(&pair, &inside);
        message_iter_close_container(&results, &pair);
    }
    message_iter_close_container(&out, &results);
    connection_send(bus, answer, NULL);
    message_unref(answer);
    return HANDLED;
}

int main(int count, char **words) {
    keys = count > 1 ? words[1] : "";
    if (!has_bus() || !load()) return 1;
    void *lib = dlopen("libdbus-1.so.3", RTLD_NOW);
    message_new_signal = (DBusMessage *(*)(const char *, const char *, const char *))dlsym(lib, "dbus_message_new_signal");
    message_get_sender = (const char *(*)(DBusMessage *))dlsym(lib, "dbus_message_get_sender");
    DBusConnection *bus = bus_get_private(SESSION, NULL);
    if (!bus) return 1;
    connection_add_filter(bus, hear, NULL, NULL);
    bus_request_name(bus, "org.freedesktop.portal.Desktop", 0, NULL);
    while (connection_read_write_dispatch(bus, -1)) { }
    return 0;
}
