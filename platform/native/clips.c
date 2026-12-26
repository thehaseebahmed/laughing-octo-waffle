// The copies that the launcher has not taken yet. A watcher puts them in from its own thread.
#include "clips.h"
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <direct.h>
#include <io.h>
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

uint32_t orlok_tell(uint32_t number);
enum { COPIED = 5, ROOM = 16 };

typedef struct { char *bytes; size_t length; } Item; // what it is, the app's name, a zero, and the text or the path

static Item waiting[ROOM];
static int count;
static atomic_flag busy = ATOMIC_FLAG_INIT;

static void lock(void) { while (atomic_flag_test_and_set_explicit(&busy, memory_order_acquire)) { } }
static void unlock(void) { atomic_flag_clear_explicit(&busy, memory_order_release); }

static _Atomic uint64_t secret;

// FNV-1a, with where this program lies in memory to start from, so that the number means nothing elsewhere.
static uint64_t numbered(const char *text, size_t length) {
    uint64_t n = 0xcbf29ce484222325u ^ (uint64_t)(uintptr_t)&secret;
    for (size_t i = 0; i < length; i++) n = (n ^ (uint8_t)text[i]) * 0x100000001b3u;
    return n ? n : 1;
}

void orlok_clip_secret(char *text, size_t length) {
    if (!text || !length) return;
    atomic_store(&secret, numbered(text, length));
    for (volatile char *c = text; length--; c++) *c = 0;
}

static void keep(int kind, const char *app, const char *payload, size_t length) {
    size_t name = strlen(app) + 1;
    char *bytes = malloc(1 + name + length);
    if (!bytes) return;
    bytes[0] = (char)kind;
    memcpy(bytes + 1, app, name);
    memcpy(bytes + 1 + name, payload, length);
    lock();
    char *oldest = NULL;
    if (count == ROOM) {
        oldest = waiting[0].bytes;
        memmove(waiting, waiting + 1, sizeof waiting - sizeof *waiting);
        count--;
    }
    waiting[count++] = (Item){ bytes, 1 + name + length };
    unlock();
    free(oldest);
    orlok_tell(COPIED);
}

void orlok_clip_push(const char *app, const char *text, size_t length) {
    if (!length || length > CLIP_MOST || numbered(text, length) == atomic_load(&secret)) return;
    keep(COPY_TEXT, app, text, length);
}

void orlok_clip_push_files(const char *app, const char *paths, size_t length) {
    if (length && length <= CLIP_MOST) keep(COPY_FILES, app, paths, length);
}

// Where pictures go, and how many came since the program started, so that two never share a name.
static char folder[4096];
static atomic_flag folder_busy = ATOMIC_FLAG_INIT;
static uint64_t pictures;

uint32_t orlok_clip_folder(const uint8_t *path, uint64_t length) {
    if (length >= sizeof folder) return 0;
    while (atomic_flag_test_and_set_explicit(&folder_busy, memory_order_acquire)) { }
    memcpy(folder, path, length);
    folder[length] = 0;
    atomic_flag_clear_explicit(&folder_busy, memory_order_release);
    return 1;
}

static uint64_t process(void) {
#ifdef _WIN32
    return GetCurrentProcessId();
#else
    return (uint64_t)getpid();
#endif
}

// Only the person themselves may read it, as with the history's own file.
static FILE *private_file(const char *path) {
#ifdef _WIN32
    return fopen(path, "wb");
#else
    int fd = open(path, O_WRONLY | O_CREAT | O_EXCL, 0600);
    return fd < 0 ? NULL : fdopen(fd, "wb");
#endif
}

void orlok_clip_push_picture(const char *app, const void *bytes, size_t length, int kind) {
    if (!length || length > PICTURE_MOST) return;
    char path[4200];
    while (atomic_flag_test_and_set_explicit(&folder_busy, memory_order_acquire)) { }
    bool known = folder[0] != 0;
    if (known) snprintf(path, sizeof path, "%s/incoming-%llu-%llu.%s", folder, (unsigned long long)process(), (unsigned long long)++pictures, kind == COPY_BMP ? "bmp" : "png");
    char where[4096];
    if (known) memcpy(where, folder, sizeof where);
    atomic_flag_clear_explicit(&folder_busy, memory_order_release);
    if (!known) return;
#ifdef _WIN32
    _mkdir(where);
#else
    mkdir(where, 0700);
#endif
    FILE *f = private_file(path);
    if (!f) return;
    bool whole = fwrite(bytes, 1, length, f) == length;
    if (fclose(f) != 0 || !whole) { remove(path); return; }
    keep(kind, app, path, strlen(path));
}

// Answers how long the oldest one is, or 0. It is taken once `out` has room for it.
uint64_t orlok_next_clip(uint8_t *out, uint64_t room) {
    lock();
    Item first = count ? waiting[0] : (Item){ 0 };
    bool fits = first.length && first.length <= room;
    if (fits) {
        memcpy(out, first.bytes, first.length);
        memmove(waiting, waiting + 1, sizeof waiting - sizeof *waiting);
        count--;
    }
    unlock();
    if (fits) free(first.bytes);
    return first.length;
}
