// macOS and Linux: one running copy per person. The running copy holds a lock, which the system lets go
// of however it ends, and listens on a socket beside it. Both are in a folder only that person can use.
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>

static int calls = -1;

// Room for the folder, "/orlok.sock" and what a socket's name may hold.
static bool folder(char *out, size_t room) {
#ifdef __APPLE__
    const char *own = getenv("TMPDIR");
    if (own && own[0] == '/') return snprintf(out, room, "%s", own) < (int)room;
    size_t n = confstr(_CS_DARWIN_USER_TEMP_DIR, out, room);
    return n > 0 && n <= room;
#else
    const char *own = getenv("XDG_RUNTIME_DIR");
    if (own && own[0] == '/') return snprintf(out, room, "%s", own) < (int)room;
    // Anybody can write in /tmp, so make sure that the folder there is ours alone.
    snprintf(out, room, "/tmp/orlok-%u", (unsigned)getuid());
    if (mkdir(out, 0700) != 0 && errno != EEXIST) return false;
    struct stat s;
    return lstat(out, &s) == 0 && S_ISDIR(s.st_mode) && s.st_uid == getuid() && (s.st_mode & 077) == 0;
#endif
}

static bool address(struct sockaddr_un *a) {
    char dir[sizeof a->sun_path];
    *a = (struct sockaddr_un){ .sun_family = AF_UNIX };
    return folder(dir, sizeof dir) && snprintf(a->sun_path, sizeof a->sun_path, "%s/orlok.sock", dir) < (int)sizeof a->sun_path;
}

static int quiet_socket(void) {
    int fd = socket(AF_UNIX, SOCK_DGRAM, 0);
    if (fd >= 0) { fcntl(fd, F_SETFD, FD_CLOEXEC); fcntl(fd, F_SETFL, O_NONBLOCK); }
    return fd;
}

uint32_t orlok_claim(void) {
    struct sockaddr_un at;
    char path[sizeof at.sun_path + 8];
    if (!address(&at)) return 2;
    snprintf(path, sizeof path, "%s.lock", at.sun_path);
    int lock = open(path, O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0600);
    if (lock < 0) return 2;
    if (flock(lock, LOCK_EX | LOCK_NB) != 0) { close(lock); return errno == EWOULDBLOCK ? 0 : 2; }
    // The lock stays open for as long as the program runs. A socket that is there belonged to a copy that is gone.
    unlink(at.sun_path);
    int fd = quiet_socket();
    if (fd < 0) return 2;
    if (bind(fd, (struct sockaddr *)&at, sizeof at) != 0 || chmod(at.sun_path, 0600) != 0) { close(fd); return 2; }
    calls = fd;
    return 1;
}

uint32_t orlok_tell(uint32_t number) {
    struct sockaddr_un at;
    if (!address(&at)) return 0;
    int fd = quiet_socket();
    uint8_t byte = (uint8_t)number;
    bool told = false;
    // The running copy may hold the lock and not listen yet, so try for two seconds.
    for (int i = 0; fd >= 0 && !told && i < 100; i++) {
        told = sendto(fd, &byte, 1, 0, (struct sockaddr *)&at, sizeof at) == 1;
        if (!told) nanosleep(&(struct timespec){ .tv_nsec = 20 * 1000 * 1000 }, NULL);
    }
    if (fd >= 0) close(fd);
    return told;
}

int32_t orlok_arrivals(void) { return calls; }

uint32_t orlok_next_call(void) {
    uint8_t byte = 0;
    return calls >= 0 && recv(calls, &byte, 1, 0) == 1 ? byte : 0;
}

#ifndef __APPLE__
// Linux starts `orlok open LINK` for a link, from its desktop file. macOS has its own, in links_mac.m.
uint32_t orlok_listen_links(void) { return 0; }
#endif
