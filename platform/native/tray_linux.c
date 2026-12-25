// Linux: the icon in the tray, as a StatusNotifierItem on the session bus, with its menu as a dbusmenu.
// KDE, Xfce, Cinnamon and others show it. GNOME needs an extension. libdbus is loaded while running, so
// a machine without it only lacks the icon. It all happens on a thread of its own.
#include <dlfcn.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

uint32_t orlok_tell(uint32_t number);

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
    X(unsigned, connection_read_write_dispatch, (DBusConnection *, int)) \
    X(unsigned, connection_get_socket, (DBusConnection *, int *)) \
    X(void, connection_close, (DBusConnection *)) \
    X(void, connection_unref, (DBusConnection *)) \
    X(DBusMessage *, message_new_method_call, (const char *, const char *, const char *, const char *)) \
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

// ---- What there is to show ----

static char *words, *pictures, *name;
static struct { int32_t number; const char *label; } rows[8];
static int32_t row_count;
static char own_name[64];

// ---- Writing answers ----

static void text(Iter *to, int type, const char *value) { message_iter_append_basic(to, type, &value); }

static void variant_text(Iter *to, int type, const char *value) {
    Iter v;
    message_iter_open_container(to, 'v', (char[]){ (char)type, 0 }, &v);
    text(&v, type, value);
    message_iter_close_container(to, &v);
}

static void variant_number(Iter *to, int type, uint32_t value) { // a bool, an int or an unsigned int
    Iter v;
    message_iter_open_container(to, 'v', (char[]){ (char)type, 0 }, &v);
    message_iter_append_basic(&v, type, &value);
    message_iter_close_container(to, &v);
}

static void variant_tooltip(Iter *to) {
    Iter v, s, none;
    message_iter_open_container(to, 'v', "(sa(iiay)ss)", &v);
    message_iter_open_container(&v, 'r', NULL, &s);
    text(&s, 's', "");
    message_iter_open_container(&s, 'a', "(iiay)", &none);
    message_iter_close_container(&s, &none);
    text(&s, 's', name);
    text(&s, 's', "");
    message_iter_close_container(&v, &s);
    message_iter_close_container(to, &v);
}

static void variant_no_texts(Iter *to) {
    Iter v, a;
    message_iter_open_container(to, 'v', "as", &v);
    message_iter_open_container(&v, 'a', "s", &a);
    message_iter_close_container(&v, &a);
    message_iter_close_container(to, &v);
}

static bool item_property(Iter *to, const char *what) {
    if (!strcmp(what, "Category")) variant_text(to, 's', "ApplicationStatus");
    else if (!strcmp(what, "Id")) variant_text(to, 's', "orlok");
    else if (!strcmp(what, "Title")) variant_text(to, 's', name);
    else if (!strcmp(what, "Status")) variant_text(to, 's', "Active");
    else if (!strcmp(what, "IconName")) variant_text(to, 's', "orlok-symbolic");
    else if (!strcmp(what, "IconThemePath")) variant_text(to, 's', pictures);
    else if (!strcmp(what, "Menu")) variant_text(to, 'o', "/MenuBar");
    else if (!strcmp(what, "ItemIsMenu")) variant_number(to, 'b', 0);
    else if (!strcmp(what, "WindowId")) variant_number(to, 'i', 0);
    else if (!strcmp(what, "ToolTip")) variant_tooltip(to);
    else return false;
    return true;
}

static bool menu_property(Iter *to, const char *what) {
    if (!strcmp(what, "Version")) variant_number(to, 'u', 3);
    else if (!strcmp(what, "TextDirection")) variant_text(to, 's', "ltr");
    else if (!strcmp(what, "Status")) variant_text(to, 's', "normal");
    else if (!strcmp(what, "IconThemePath")) variant_no_texts(to);
    else return false;
    return true;
}

static const char *const ITEM[] = { "Category", "Id", "Title", "Status", "IconName", "IconThemePath", "Menu", "ItemIsMenu", "WindowId", "ToolTip", NULL };
static const char *const MENU[] = { "Version", "TextDirection", "Status", "IconThemePath", NULL };

static void entry(Iter *dict, const char *key, bool (*write)(Iter *, const char *)) {
    Iter e;
    message_iter_open_container(dict, 'e', NULL, &e);
    text(&e, 's', key);
    write(&e, key);
    message_iter_close_container(dict, &e);
}

// A row's own properties. The menu itself is row 0, and the others count from 1.
static int32_t writing_row;
static bool row_property(Iter *to, const char *what) {
    if (!strcmp(what, "children-display")) variant_text(to, 's', "submenu");
    else if (!strcmp(what, "type")) variant_text(to, 's', "separator");
    else if (!strcmp(what, "label")) variant_text(to, 's', rows[writing_row - 1].label);
    else return false;
    return true;
}

static void row_properties(Iter *to, int32_t row) {
    Iter dict;
    writing_row = row;
    message_iter_open_container(to, 'a', "{sv}", &dict);
    entry(&dict, row == 0 ? "children-display" : rows[row - 1].number ? "label" : "type", row_property);
    message_iter_close_container(to, &dict);
}

static void row_layout(Iter *to, int32_t row, bool children) {
    Iter s, list;
    message_iter_open_container(to, 'r', NULL, &s);
    message_iter_append_basic(&s, 'i', &row);
    row_properties(&s, row);
    message_iter_open_container(&s, 'a', "v", &list);
    for (int32_t i = 1; row == 0 && children && i <= row_count; i++) {
        Iter v;
        message_iter_open_container(&list, 'v', "(ia{sv}av)", &v);
        row_layout(&v, i, false);
        message_iter_close_container(&list, &v);
    }
    message_iter_close_container(&s, &list);
    message_iter_close_container(to, &s);
}

// ---- Answering calls ----

static bool next_text(Iter *in, const char **out) {
    int type = message_iter_get_arg_type(in);
    if (type != 's' && type != 'o') return false;
    message_iter_get_basic(in, out);
    message_iter_next(in);
    return true;
}

static bool next_number(Iter *in, int32_t *out) {
    if (message_iter_get_arg_type(in) != 'i') return false;
    message_iter_get_basic(in, out);
    message_iter_next(in);
    return true;
}

// Reads a menu event: which row, and what happened to it.
static void menu_event(Iter *in) {
    int32_t row;
    const char *kind;
    if (!next_number(in, &row) || !next_text(in, &kind)) return;
    if (!strcmp(kind, "clicked") && row > 0 && row <= row_count && rows[row - 1].number) orlok_tell((uint32_t)rows[row - 1].number);
}

static bool answer_properties(const char *member, bool menu, Iter *in, Iter *out) {
    const char *interface, *what;
    bool (*write)(Iter *, const char *) = menu ? menu_property : item_property;
    if (!next_text(in, &interface)) return false;
    if (!strcmp(member, "Get")) return next_text(in, &what) && write(out, what);
    if (strcmp(member, "GetAll") != 0) return false;
    Iter dict;
    message_iter_open_container(out, 'a', "{sv}", &dict);
    for (const char *const *p = menu ? MENU : ITEM; *p; p++) entry(&dict, *p, write);
    message_iter_close_container(out, &dict);
    return true;
}

static bool answer_menu(const char *member, Iter *in, Iter *out) {
    uint32_t revision = 1, no = 0;
    int32_t row = 0, depth = -1;
    Iter list, s;
    if (!strcmp(member, "GetLayout")) {
        if (!next_number(in, &row) || row < 0 || row > row_count) return false;
        next_number(in, &depth);
        message_iter_append_basic(out, 'u', &revision);
        row_layout(out, row, depth != 0);
    } else if (!strcmp(member, "GetGroupProperties")) {
        bool wanted[9] = { 0 }, any = false;
        if (message_iter_get_arg_type(in) == 'a') {
            message_iter_recurse(in, &list);
            while (next_number(&list, &row)) { any = true; if (row >= 0 && row <= row_count) wanted[row] = true; }
        }
        message_iter_open_container(out, 'a', "(ia{sv})", &list);
        for (int32_t i = 0; i <= row_count; i++) {
            if (any && !wanted[i]) continue;
            message_iter_open_container(&list, 'r', NULL, &s);
            message_iter_append_basic(&s, 'i', &i);
            row_properties(&s, i);
            message_iter_close_container(&list, &s);
        }
        message_iter_close_container(out, &list);
    } else if (!strcmp(member, "Event")) {
        menu_event(in);
    } else if (!strcmp(member, "EventGroup")) {
        if (message_iter_get_arg_type(in) == 'a') {
            message_iter_recurse(in, &list);
            for (; message_iter_get_arg_type(&list) == 'r'; message_iter_next(&list)) { message_iter_recurse(&list, &s); menu_event(&s); }
        }
        message_iter_open_container(out, 'a', "i", &list);
        message_iter_close_container(out, &list);
    } else if (!strcmp(member, "AboutToShow")) {
        message_iter_append_basic(out, 'b', &no);
    } else if (!strcmp(member, "AboutToShowGroup")) {
        for (int i = 0; i < 2; i++) {
            message_iter_open_container(out, 'a', "i", &list);
            message_iter_close_container(out, &list);
        }
    } else return false;
    return true;
}

// Tells the desktop's tray that there is an icon. Without a tray nobody hears it.
static void register_icon(DBusConnection *bus) {
    DBusMessage *m = message_new_method_call("org.kde.StatusNotifierWatcher", "/StatusNotifierWatcher", "org.kde.StatusNotifierWatcher", "RegisterStatusNotifierItem");
    Iter in;
    message_iter_init_append(m, &in);
    text(&in, 's', own_name);
    message_set_no_reply(m, 1);
    connection_send(bus, m, NULL);
    message_unref(m);
}

static int handle(DBusConnection *bus, DBusMessage *m, void *nothing) {
    (void)nothing;
    const char *path = message_get_path(m), *interface = message_get_interface(m), *member = message_get_member(m);
    int type = message_get_type(m);
    if (!member) return NOT_YET_HANDLED;
    Iter in, out;
    bool some = message_iter_init(m, &in);
    if (type == 4) { // a signal: a tray started, now or again
        const char *who = "", *before = "", *now = "";
        if (some && !strcmp(member, "NameOwnerChanged") && next_text(&in, &who) && next_text(&in, &before) && next_text(&in, &now)
            && !strcmp(who, "org.kde.StatusNotifierWatcher") && *now) register_icon(bus);
        return NOT_YET_HANDLED;
    }
    if (type != 1 || !path) return NOT_YET_HANDLED;
    bool menu = !strcmp(path, "/MenuBar");
    if (!menu && strcmp(path, "/StatusNotifierItem") != 0) return NOT_YET_HANDLED;
    if (!some) memset(&in, 0, sizeof in);
    DBusMessage *reply = message_new_method_return(m);
    message_iter_init_append(reply, &out);
    bool done;
    if (interface && !strcmp(interface, "org.freedesktop.DBus.Properties")) done = some && answer_properties(member, menu, &in, &out);
    else if (menu) done = some && answer_menu(member, &in, &out);
    else {
        done = !strcmp(member, "Activate") || !strcmp(member, "SecondaryActivate") || !strcmp(member, "ContextMenu") || !strcmp(member, "Scroll");
        if (!strcmp(member, "Activate")) orlok_tell((uint32_t)rows[0].number);
    }
    if (!done) {
        message_unref(reply);
        reply = message_new_error(m, "org.freedesktop.DBus.Error.InvalidArgs", "nothing here answers that");
    }
    connection_send(bus, reply, NULL);
    message_unref(reply);
    return HANDLED;
}

static DBusConnection *joined;
static pthread_t thread;

static void *run(void *bus) {
    while (connection_read_write_dispatch(bus, -1)) { }
    return NULL;
}

// Whether somebody runs a session bus. Asked for one that is not there, libdbus would start its own.
static bool has_bus(void) {
    if (getenv("DBUS_SESSION_BUS_ADDRESS")) return true;
    const char *folder = getenv("XDG_RUNTIME_DIR");
    char path[256];
    return folder && snprintf(path, sizeof path, "%s/bus", folder) < (int)sizeof path && access(path, F_OK) == 0;
}

uint32_t orlok_show_tray(const uint8_t *what, uint64_t len) {
    if (words || !(words = malloc(len + 1))) return 0;
    memcpy(words, what, len);
    words[len] = 0;
    int i = 0;
    for (char *at = words; at < words + len; at += strlen(at) + 1, i++) {
        if (i == 0) pictures = at;
        else if (i == 1) name = at;
        else if (row_count < 8 && *at) { rows[row_count].number = *at - '0'; rows[row_count++].label = at + 1; }
    }
    // The desktop does not know where this program runs, so it needs the whole path.
    char *whole = realpath(pictures, NULL);
    if (whole) pictures = whole;
    if (!row_count || !has_bus() || !load() || !threads_init_default()) return 0;
    DBusConnection *bus = bus_get_private(SESSION, NULL);
    if (!bus) return 0;
    connection_set_exit_on_disconnect(bus, 0);
    snprintf(own_name, sizeof own_name, "org.kde.StatusNotifierItem-%d-1", (int)getpid());
    bus_request_name(bus, own_name, 0, NULL);
    connection_add_filter(bus, handle, NULL, NULL);
    bus_add_match(bus, "type='signal',sender='org.freedesktop.DBus',member='NameOwnerChanged',arg0='org.kde.StatusNotifierWatcher'", NULL);
    register_icon(bus);
    if (pthread_create(&thread, NULL, run, bus) != 0) return 0;
    joined = bus;
    return 1;
}

// The icon goes with the connection. The thread sleeps on its socket, and wakes up when that ends.
void orlok_hide_tray(void) {
    int fd;
    if (joined && connection_get_socket(joined, &fd)) {
        shutdown(fd, SHUT_RDWR);
        pthread_join(thread, NULL);
        connection_close(joined);
        connection_unref(joined);
        joined = NULL;
    }
    free(words);
    words = NULL;
    row_count = 0;
}
