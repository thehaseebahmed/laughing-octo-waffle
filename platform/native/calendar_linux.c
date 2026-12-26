// Linux: the calendars that Evolution Data Server keeps, which GNOME Calendar, Evolution and GNOME Online Accounts
// fill. Its source registry lists them; its calendar factory opens one, and the backend it starts gives the events of
// a span as iCalendar text. All of it is asked on a thread of its own, since a backend can take seconds to start.
#include "dbus.h"
#include <pthread.h>
#include <stdatomic.h>
#include <string.h>

#define SOURCES "org.gnome.evolution.dataserver.Sources5"
#define SOURCE_PATH "/org/gnome/evolution/dataserver/SourceManager"
#define SOURCE_FACE "org.gnome.evolution.dataserver.Source"
#define FACTORY "org.gnome.evolution.dataserver.Calendar8"
#define FACTORY_PATH "/org/gnome/evolution/dataserver/CalendarFactory"
#define FACTORY_FACE "org.gnome.evolution.dataserver.CalendarFactory"
#define CALENDAR_FACE "org.gnome.evolution.dataserver.Calendar"
enum { STRING = 's', PATH = 'o', ARRAY = 'a', VARIANT = 'v', STRUCT = 'r', ENTRY = 'e', MOST = 64, WAIT = 20000 };

typedef struct { char *at; size_t used, room; bool short_of; } Text;

static void add(Text *t, const char *s, size_t n) {
    if (t->short_of) return;
    if (t->used + n + 1 > t->room) {
        size_t room = (t->room ? t->room : 1 << 16);
        while (t->used + n + 1 > room) room *= 2;
        char *more = realloc(t->at, room);
        if (!more) { t->short_of = true; return; }
        t->at = more; t->room = room;
    }
    memcpy(t->at + t->used, s, n);
    t->used += n;
    t->at[t->used] = 0;
}
static void add_text(Text *t, const char *s) { add(t, s, strlen(s)); }

static DBusMessage *ask(DBusConnection *c, const char *to, const char *path, const char *face, const char *method, const char *word) {
    DBusMessage *m = message_new_method_call(to, path, face, method);
    if (!m) return NULL;
    if (word) {
        Iter i;
        message_iter_init_append(m, &i);
        if (!message_iter_append_basic(&i, STRING, &word)) { message_unref(m); return NULL; }
    }
    DBusMessage *answer = connection_send_with_reply_and_block(c, m, WAIT, NULL);
    message_unref(m);
    return answer;
}

// The line `key=value` of an ini text, in the section named, copied into `out`.
static bool ini_value(const char *data, const char *section, const char *key, char *out, size_t room) {
    const char *at = strstr(data, section);
    if (!at) return false;
    size_t k = strlen(key);
    for (const char *line = strchr(at, '\n'); line && line[1] && line[1] != '['; line = strchr(line + 1, '\n')) {
        if (strncmp(line + 1, key, k) == 0 && line[1 + k] == '=') {
            const char *value = line + 2 + k;
            size_t n = strcspn(value, "\n");
            if (n >= room) n = room - 1;
            memcpy(out, value, n);
            out[n] = 0;
            return true;
        }
    }
    return false;
}

typedef struct { char uid[256], name[256], me[256]; } Calendar;

// The calendars that are switched on, from the registry's objects: a{oa{sa{sv}}}.
static int calendars(DBusConnection *c, Calendar *list) {
    DBusMessage *answer = ask(c, SOURCES, SOURCE_PATH, "org.freedesktop.DBus.ObjectManager", "GetManagedObjects", NULL);
    if (!answer) return 0;
    int count = 0;
    Iter top, objects;
    if (message_iter_init(answer, &top) && message_iter_get_arg_type(&top) == ARRAY) {
        message_iter_recurse(&top, &objects);
        for (; message_iter_get_arg_type(&objects) == ENTRY && count < MOST; message_iter_next(&objects)) {
            Iter object, faces;
            message_iter_recurse(&objects, &object);
            if (!message_iter_next(&object) || message_iter_get_arg_type(&object) != ARRAY) continue;
            message_iter_recurse(&object, &faces);
            const char *uid = NULL, *data = NULL;
            for (; message_iter_get_arg_type(&faces) == ENTRY; message_iter_next(&faces)) {
                Iter face, props;
                const char *name;
                message_iter_recurse(&faces, &face);
                message_iter_get_basic(&face, &name);
                if (strcmp(name, SOURCE_FACE) != 0 || !message_iter_next(&face)) continue;
                message_iter_recurse(&face, &props);
                for (; message_iter_get_arg_type(&props) == ENTRY; message_iter_next(&props)) {
                    Iter prop, value;
                    const char *key;
                    message_iter_recurse(&props, &prop);
                    message_iter_get_basic(&prop, &key);
                    if (!message_iter_next(&prop) || message_iter_get_arg_type(&prop) != VARIANT) continue;
                    message_iter_recurse(&prop, &value);
                    if (message_iter_get_arg_type(&value) != STRING) continue;
                    if (strcmp(key, "UID") == 0) message_iter_get_basic(&value, &uid);
                    else if (strcmp(key, "Data") == 0) message_iter_get_basic(&value, &data);
                }
            }
            if (!uid || !data || !strstr(data, "\n[Calendar]")) continue;
            char word[16];
            if (ini_value(data, "[Data Source]", "Enabled", word, sizeof word) && strcmp(word, "false") == 0) continue;
            if (ini_value(data, "[Calendar]", "Selected", word, sizeof word) && strcmp(word, "false") == 0) continue;
            Calendar *one = &list[count++];
            snprintf(one->uid, sizeof one->uid, "%s", uid);
            if (!ini_value(data, "[Data Source]", "DisplayName", one->name, sizeof one->name)) snprintf(one->name, sizeof one->name, "Calendar");
            one->me[0] = 0;
        }
    }
    message_unref(answer);
    return count;
}

// The backend's own word for whose calendar it is, which says which guest is the person.
static void owner(DBusConnection *c, const char *to, const char *path, Calendar *one) {
    DBusMessage *m = message_new_method_call(to, path, "org.freedesktop.DBus.Properties", "Get");
    if (!m) return;
    Iter i;
    const char *face = CALENDAR_FACE, *name = "CalEmailAddress";
    message_iter_init_append(m, &i);
    message_iter_append_basic(&i, STRING, &face);
    message_iter_append_basic(&i, STRING, &name);
    DBusMessage *answer = connection_send_with_reply_and_block(c, m, WAIT, NULL);
    message_unref(m);
    if (!answer) return;
    Iter top, value;
    if (message_iter_init(answer, &top) && message_iter_get_arg_type(&top) == VARIANT) {
        message_iter_recurse(&top, &value);
        if (message_iter_get_arg_type(&value) == STRING) {
            const char *s;
            message_iter_get_basic(&value, &s);
            snprintf(one->me, sizeof one->me, "%s", s);
        }
    }
    message_unref(answer);
}

// One calendar's events in the span, each after a line that names its calendar and its owner.
static void read_calendar(DBusConnection *c, Calendar *one, const char *span, Text *out) {
    DBusMessage *opened = ask(c, FACTORY, FACTORY_PATH, FACTORY_FACE, "OpenCalendar", one->uid);
    if (!opened) return;
    Iter i;
    const char *path = NULL, *to = NULL;
    if (message_iter_init(opened, &i)) {
        if (message_iter_get_arg_type(&i) == STRING || message_iter_get_arg_type(&i) == PATH) message_iter_get_basic(&i, &path);
        if (message_iter_next(&i) && message_iter_get_arg_type(&i) == STRING) message_iter_get_basic(&i, &to);
    }
    if (path && to) {
        DBusMessage *ready = ask(c, to, path, CALENDAR_FACE, "Open", NULL);
        if (ready) {
            message_unref(ready);
            owner(c, to, path, one);
            DBusMessage *events = ask(c, to, path, CALENDAR_FACE, "GetObjectList", span);
            if (events) {
                Iter list, item;
                if (message_iter_init(events, &list) && message_iter_get_arg_type(&list) == ARRAY) {
                    // A tab or a break in a name would break the line apart.
                    for (char *s = one->name; *s; s++) if (*s == '\r' || *s == '\n') *s = ' ';
                    for (char *s = one->me; *s; s++) if (*s == '\r' || *s == '\n') *s = ' ';
                    add_text(out, "X-ORLOK-CALENDAR:"); add_text(out, one->name); add_text(out, "\r\n");
                    add_text(out, "X-ORLOK-ME:"); add_text(out, one->me); add_text(out, "\r\n");
                    message_iter_recurse(&list, &item);
                    for (; message_iter_get_arg_type(&item) == STRING; message_iter_next(&item)) {
                        const char *event;
                        message_iter_get_basic(&item, &event);
                        add_text(out, event);
                        add_text(out, "\r\n");
                    }
                }
                message_unref(events);
            }
            DBusMessage *closed = ask(c, to, path, CALENDAR_FACE, "Close", NULL);
            if (closed) message_unref(closed);
        }
    }
    message_unref(opened);
}

static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;
static atomic_bool reading;
static Text done;
static char span[160];

static void *read_all(void *unused) {
    (void)unused;
    Text out = { 0 };
    DBusConnection *c = bus_get_private(SESSION, NULL);
    if (c) {
        connection_set_exit_on_disconnect(c, 0);
        Calendar *list = calloc(MOST, sizeof *list);
        if (list) {
            int count = calendars(c, list);
            for (int k = 0; k < count; k++) read_calendar(c, &list[k], span, &out);
            free(list);
        }
        connection_close(c);
        connection_unref(c);
    }
    pthread_mutex_lock(&guard);
    free(done.at);
    done = out;
    if (!done.at) add_text(&done, "");
    pthread_mutex_unlock(&guard);
    atomic_store(&reading, false);
    return NULL;
}

static bool loaded, has_eds;

// Whether this machine has Evolution Data Server's calendars to read: a session bus that can start its factory.
uint32_t orlok_calendar_able(void) {
    if (loaded) return has_eds;
    loaded = true;
    if (!load() || !has_bus()) return 0;
    threads_init_default();
    DBusConnection *c = bus_get_private(SESSION, NULL);
    if (!c) return 0;
    connection_set_exit_on_disconnect(c, 0);
    DBusMessage *answer = ask(c, "org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus", "ListActivatableNames", NULL);
    if (answer) {
        Iter top, names;
        if (message_iter_init(answer, &top) && message_iter_get_arg_type(&top) == ARRAY) {
            message_iter_recurse(&top, &names);
            for (; message_iter_get_arg_type(&names) == STRING; message_iter_next(&names)) {
                const char *name;
                message_iter_get_basic(&names, &name);
                if (strcmp(name, FACTORY) == 0) has_eds = true;
            }
        }
        message_unref(answer);
    }
    connection_close(c);
    connection_unref(c);
    return has_eds;
}

// Starts reading the events between two moments, given as UTC times like 20261226T000000Z. Answers 0 when there is
// nothing to read here, and 1 when it reads, or already did.
uint32_t orlok_calendar_begin(const uint8_t *from, uint64_t from_len, const uint8_t *to, uint64_t to_len) {
    if (!orlok_calendar_able()) return 0;
    if (atomic_exchange(&reading, true)) return 1;
    snprintf(span, sizeof span, "(occur-in-time-range? (make-time \"%.*s\") (make-time \"%.*s\"))", (int)(from_len < 20 ? from_len : 20), (const char *)from, (int)(to_len < 20 ? to_len : 20), (const char *)to);
    pthread_t thread;
    if (pthread_create(&thread, NULL, read_all, NULL) != 0) { atomic_store(&reading, false); return 0; }
    pthread_detach(thread);
    return 1;
}

// The last events read, as `core.system_calendars` reads them. Answers how many bytes, and writes them only when they
// all fit; 1 << 63 while they are still being read.
uint64_t orlok_calendar_read(uint8_t *out, uint64_t room) {
    if (atomic_load(&reading)) return 1ull << 63;
    pthread_mutex_lock(&guard);
    uint64_t used = done.used;
    if (used <= room && done.at) memcpy(out, done.at, used);
    pthread_mutex_unlock(&guard);
    return used;
}
