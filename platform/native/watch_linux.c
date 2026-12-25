// Linux: says when the settings file changes, however an editor saves it. Sleeps on a thread of its own until then.
#include <limits.h>
#include <poll.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/inotify.h>
#include <unistd.h>

uint32_t orlok_tell(uint32_t number);
enum { RELOAD = 4, QUIET_MS = 150 };

static char folder[PATH_MAX], name[NAME_MAX + 1], path[PATH_MAX + NAME_MAX + 2];

// Whether any of these events are about the file.
static bool concerns(const char *events, ssize_t length, int whole_folder) {
    bool ours = false;
    for (const char *at = events; at < events + length;) {
        const struct inotify_event *e = (const struct inotify_event *)at;
        ours |= e->wd != whole_folder || (e->len && !strcmp(e->name, name));
        at += sizeof *e + e->len;
    }
    return ours;
}

static void *run(void *unused) {
    (void)unused;
    int fd = inotify_init1(IN_CLOEXEC);
    int whole_folder = fd < 0 ? -1 : inotify_add_watch(fd, folder, IN_CLOSE_WRITE | IN_MOVED_TO | IN_MOVED_FROM | IN_DELETE);
    if (whole_folder < 0) { if (fd >= 0) close(fd); return NULL; }
    alignas(struct inotify_event) char events[4096];
    for (;;) {
        // A link to a file elsewhere: what is written there does not show in this folder. A new file is a new watch.
        inotify_add_watch(fd, path, IN_CLOSE_WRITE);
        ssize_t got = read(fd, events, sizeof events);
        if (got <= 0) return NULL;
        bool ours = concerns(events, got, whole_folder);
        // An editor writes, renames and removes in one go. Wait until it is done.
        struct pollfd more = { .fd = fd, .events = POLLIN };
        while (poll(&more, 1, QUIET_MS) > 0) {
            if ((got = read(fd, events, sizeof events)) <= 0) return NULL;
            ours |= concerns(events, got, whole_folder);
        }
        if (ours) orlok_tell(RELOAD);
    }
}

uint32_t orlok_watch(const uint8_t *what, uint64_t len) {
    const char *in = (const char *)what, *file = in + strnlen(in, len) + 1;
    if (len < 4 || what[len - 1] != 0 || file >= in + len) return 0;
    if (snprintf(folder, sizeof folder, "%s", in) >= (int)sizeof folder || snprintf(name, sizeof name, "%s", file) >= (int)sizeof name) return 0;
    snprintf(path, sizeof path, "%s/%s", folder, name);
    pthread_t thread;
    if (pthread_create(&thread, NULL, run, NULL) != 0) return 0;
    pthread_detach(thread);
    return 1;
}
