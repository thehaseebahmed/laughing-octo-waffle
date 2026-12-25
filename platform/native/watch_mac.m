// macOS: says when the settings file changes, however an editor saves it. Sleeps on a thread of its own until then.
#include <fcntl.h>
#include <limits.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/event.h>
#include <unistd.h>

uint32_t orlok_tell(uint32_t number);
enum { RELOAD = 4, QUIET_MS = 150 };

static char folder[PATH_MAX], path[PATH_MAX];

static int look_at(int queue, const char *what) {
    int fd = open(what, O_EVTONLY | O_CLOEXEC);
    if (fd < 0) return -1;
    struct kevent on;
    EV_SET(&on, fd, EVFILT_VNODE, EV_ADD | EV_CLEAR, NOTE_WRITE | NOTE_EXTEND | NOTE_RENAME | NOTE_DELETE, 0, NULL);
    kevent(queue, &on, 1, NULL, 0, NULL);
    return fd;
}

static void *run(void *unused) {
    (void)unused;
    int queue = kqueue();
    if (queue < 0 || look_at(queue, folder) < 0) return NULL;
    struct kevent event;
    for (;;) {
        // Saving often puts a new file in the old one's place, so look at whichever is there now.
        int file = look_at(queue, path);
        if (kevent(queue, NULL, 0, &event, 1, NULL) < 0) return NULL;
        // An editor writes, renames and removes in one go. Wait until it is done.
        const struct timespec quiet = { .tv_nsec = QUIET_MS * 1000000L };
        while (kevent(queue, NULL, 0, &event, 1, &quiet) > 0) { }
        if (file >= 0) close(file);
        orlok_tell(RELOAD);
    }
}

uint32_t orlok_watch(const uint8_t *what, uint64_t len) {
    const char *in = (const char *)what, *file = in + strnlen(in, len) + 1;
    if (len < 4 || what[len - 1] != 0 || file >= in + len) return 0;
    if (snprintf(folder, sizeof folder, "%s", in) >= (int)sizeof folder || snprintf(path, sizeof path, "%s/%s", in, file) >= (int)sizeof path) return 0;
    pthread_t thread;
    if (pthread_create(&thread, NULL, run, NULL) != 0) return 0;
    pthread_detach(thread);
    return 1;
}
