// The copied texts that the launcher has not taken yet. A watcher puts them in from its own thread.
#include "clips.h"
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

uint32_t orlok_tell(uint32_t number);
enum { COPIED = 5, ROOM = 16 };

typedef struct { char *bytes; size_t length; } Item; // the app's name, a zero and the text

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

void orlok_clip_push(const char *app, const char *text, size_t length) {
    size_t name = strlen(app) + 1;
    if (!length || length > CLIP_MOST || numbered(text, length) == atomic_load(&secret)) return;
    char *bytes = malloc(name + length);
    if (!bytes) return;
    memcpy(bytes, app, name);
    memcpy(bytes + name, text, length);
    lock();
    char *oldest = NULL;
    if (count == ROOM) {
        oldest = waiting[0].bytes;
        memmove(waiting, waiting + 1, sizeof waiting - sizeof *waiting);
        count--;
    }
    waiting[count++] = (Item){ bytes, name + length };
    unlock();
    free(oldest);
    orlok_tell(COPIED);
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
