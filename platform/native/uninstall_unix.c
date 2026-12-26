// macOS and Linux: what the rules of uninstalling may know about a path, read without following a link, and the size
// of a folder, walked without following one either. Nothing here removes anything.
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <dirent.h>
#include <fts.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>

static char *cstr(const uint8_t *s, uint64_t n) {
    char *c = malloc(n + 1);
    if (!c) return NULL;
    memcpy(c, s, n);
    c[n] = 0;
    return c;
}

// Bits: 1 exists, 2 a link, 4 a read-only volume, 8 restricted by the system, 16 locked in the Finder, 32 a folder,
// 64 writable, 128 owned by this user, 256 its folder is writable, 512 its folder is sticky.
uint32_t orlok_path_facts(const uint8_t *path, uint64_t n) {
    char *p = cstr(path, n);
    if (!p) return 0;
    struct stat st;
    uint32_t bits = 0;
    if (lstat(p, &st) == 0) {
        bits |= 1;
        if (S_ISLNK(st.st_mode)) bits |= 2;
        struct statvfs vfs;
        if (statvfs(p, &vfs) == 0 && (vfs.f_flag & ST_RDONLY)) bits |= 4;
#ifdef __APPLE__
        if (st.st_flags & (SF_RESTRICTED | SF_IMMUTABLE)) bits |= 8;
        if (st.st_flags & UF_IMMUTABLE) bits |= 16;
#endif
        if (S_ISDIR(st.st_mode)) bits |= 32;
        if (access(p, W_OK) == 0) bits |= 64;
        if (st.st_uid == getuid()) bits |= 128;
        char *slash = strrchr(p, '/');
        if (slash) {
            if (slash == p) slash[1] = 0; else *slash = 0;
            struct stat up;
            if (access(p, W_OK) == 0) bits |= 256;
            if (stat(p, &up) == 0 && (up.st_mode & S_ISVTX)) bits |= 512;
        }
    }
    free(p);
    return bits;
}

// The names in a folder, one to a line, as many as fit. Answers how many bytes they need.
uint64_t orlok_list_folder(const uint8_t *path, uint64_t n, uint8_t *out, uint64_t room) {
    char *p = cstr(path, n);
    if (!p) return 0;
    DIR *d = opendir(p);
    free(p);
    if (!d) return 0;
    uint64_t used = 0;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..") || strchr(e->d_name, '\n')) continue;
        size_t len = strlen(e->d_name);
        if (used + len + 1 <= room) { memcpy(out + used, e->d_name, len); out[used + len] = '\n'; }
        used += len + 1;
    }
    closedir(d);
    return used;
}

// Where a link points, made whole when it is relative. Empty for anything that is not a link.
uint64_t orlok_link_target(const uint8_t *path, uint64_t n, uint8_t *out, uint64_t room) {
    char *p = cstr(path, n);
    if (!p) return 0;
    char target[4096];
    ssize_t got = readlink(p, target, sizeof target - 1);
    uint64_t used = 0;
    if (got > 0) {
        target[got] = 0;
        char whole[8192];
        if (target[0] == '/') { strncpy(whole, target, sizeof whole - 1); whole[sizeof whole - 1] = 0; }
        else {
            char *slash = strrchr(p, '/');
            size_t keep = slash ? (size_t)(slash - p) : 0;
            if (keep + 1 + strlen(target) + 1 > sizeof whole) { free(p); return 0; }
            memcpy(whole, p, keep); whole[keep] = '/'; strcpy(whole + keep + 1, target);
        }
        used = strlen(whole);
        if (used <= room) memcpy(out, whole, used);
    }
    free(p);
    return used;
}

// The logical bytes of everything under a path, never following a link. The top bit says that the walk stopped at
// `most` entries, so the size is only a floor.
uint64_t orlok_tree_size(const uint8_t *path, uint64_t n, uint64_t most) {
    char *p = cstr(path, n);
    if (!p) return 0;
    char *roots[] = {p, NULL};
    FTS *f = fts_open(roots, FTS_PHYSICAL | FTS_NOCHDIR | FTS_XDEV, NULL);
    uint64_t bytes = 0, seen = 0, cut = 0;
    if (f) {
        FTSENT *e;
        while ((e = fts_read(f))) {
            if (e->fts_info == FTS_DP) continue;
            if (++seen > most) { cut = 1; break; }
            if (e->fts_statp && (e->fts_info == FTS_F || e->fts_info == FTS_SL || e->fts_info == FTS_SLNONE || e->fts_info == FTS_DEFAULT)) bytes += (uint64_t)e->fts_statp->st_size;
        }
        fts_close(f);
    }
    free(p);
    return (bytes & ~(1ull << 63)) | (cut << 63);
}
