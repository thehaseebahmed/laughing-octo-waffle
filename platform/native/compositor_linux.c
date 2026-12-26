// Linux, Wayland: Hyprland and Sway tile windows themselves and take commands over a socket of their own (#65, step 9).
// Orlok sends the command of a launcher's row there, and does no tiling of its own.
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/un.h>
#include <unistd.h>

enum { HYPRLAND = 1, SWAY = 2 };

// Where the compositor listens, when it is one of the two. Hyprland's socket moved from /tmp to the runtime folder in
// version 0.40, so both are tried.
static bool socket_of(uint32_t kind, char *out, size_t room) {
    struct stat st;
    if (kind == SWAY) {
        const char *sock = getenv("SWAYSOCK");
        return sock && sock[0] == '/' && snprintf(out, room, "%s", sock) < (int)room && stat(out, &st) == 0;
    }
    const char *sig = getenv("HYPRLAND_INSTANCE_SIGNATURE");
    if (!sig || !sig[0] || strchr(sig, '/')) return false;
    const char *runtime = getenv("XDG_RUNTIME_DIR");
    if (runtime && runtime[0] == '/' && snprintf(out, room, "%s/hypr/%s/.socket.sock", runtime, sig) < (int)room && stat(out, &st) == 0) return true;
    return snprintf(out, room, "/tmp/hypr/%s/.socket.sock", sig) < (int)room && stat(out, &st) == 0;
}

uint32_t orlok_compositor(void) {
    const char *wayland = getenv("WAYLAND_DISPLAY");
    if (!wayland || !wayland[0]) return 0;
    char path[sizeof(((struct sockaddr_un *)0)->sun_path)];
    if (socket_of(HYPRLAND, path, sizeof path)) return HYPRLAND;
    if (socket_of(SWAY, path, sizeof path)) return SWAY;
    return 0;
}

static bool all_out(int fd, const void *bytes, size_t n) {
    const char *p = bytes;
    while (n > 0) {
        ssize_t w = write(fd, p, n);
        if (w < 0 && errno == EINTR) continue;
        if (w <= 0) return false;
        p += w;
        n -= (size_t)w;
    }
    return true;
}

static bool all_in(int fd, void *bytes, size_t n) {
    char *p = bytes;
    while (n > 0) {
        ssize_t r = read(fd, p, n);
        if (r < 0 && errno == EINTR) continue;
        if (r <= 0) return false;
        p += r;
        n -= (size_t)r;
    }
    return true;
}

// Sends one command and answers how many bytes the compositor said back, writing them only when they all fit; 0 when it
// could not be reached. Hyprland reads the words as they are and closes; Sway wants i3's frame around them.
uint64_t orlok_compositor_send(uint32_t kind, const uint8_t *command, uint64_t length, uint8_t *out, uint64_t room) {
    struct sockaddr_un at = { .sun_family = AF_UNIX };
    if (!socket_of(kind, at.sun_path, sizeof at.sun_path) || length == 0 || length > 4096) return 0;
    int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0) return 0;
    // A compositor that hangs must not hold up the launcher.
    struct timeval wait = { .tv_sec = 1 };
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &wait, sizeof wait);
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &wait, sizeof wait);
    uint64_t said = 0;
    if (connect(fd, (struct sockaddr *)&at, sizeof at) != 0) goto done;
    if (kind == SWAY) {
        uint8_t head[14] = { 'i', '3', '-', 'i', 'p', 'c' };
        uint32_t size = (uint32_t)length, type = 0;
        memcpy(head + 6, &size, 4);
        memcpy(head + 10, &type, 4);
        if (!all_out(fd, head, sizeof head) || !all_out(fd, command, length)) goto done;
        if (!all_in(fd, head, sizeof head) || memcmp(head, "i3-ipc", 6) != 0) goto done;
        memcpy(&size, head + 6, 4);
        if (size > room) { said = size; goto done; }
        if (!all_in(fd, out, size)) goto done;
        said = size;
    } else {
        if (!all_out(fd, command, length)) goto done;
        shutdown(fd, SHUT_WR);
        char reply[512];
        size_t got = 0;
        for (;;) {
            ssize_t r = read(fd, reply + got, sizeof reply - got);
            if (r < 0 && errno == EINTR) continue;
            if (r <= 0) break;
            got += (size_t)r;
            if (got == sizeof reply) break;
        }
        if (got > 0 && got <= room) memcpy(out, reply, got);
        said = got;
    }
done:
    close(fd);
    return said;
}
