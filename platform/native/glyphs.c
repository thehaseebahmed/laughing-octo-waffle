// Draws glyphs one after the other on a thread of its own, so that the window never waits for a font. The thread sleeps
// while there is nothing to draw.
#include "glyphs.h"
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
static SRWLOCK lock = SRWLOCK_INIT;
static CONDITION_VARIABLE asked = CONDITION_VARIABLE_INIT;
static void take(void) { AcquireSRWLockExclusive(&lock); }
static void leave(void) { ReleaseSRWLockExclusive(&lock); }
static void sleep_on(void) { SleepConditionVariableSRW(&asked, &lock, INFINITE, 0); }
static void wake(void) { WakeConditionVariable(&asked); }
#else
#include <pthread.h>
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t asked = PTHREAD_COND_INITIALIZER;
static void take(void) { pthread_mutex_lock(&lock); }
static void leave(void) { pthread_mutex_unlock(&lock); }
static void sleep_on(void) { pthread_cond_wait(&asked, &lock); }
static void wake(void) { pthread_cond_signal(&asked); }
#endif

// More than fit on the panel, so a queue that is full only means that the rest has to be asked for again.
enum { ROOM = 128, TEXT_MOST = 64, SIDE_MOST = 256 };

typedef struct { char text[TEXT_MOST]; size_t length; bool picture; uint32_t ink, ticket; int side; } Job;
typedef struct { uint8_t *pixels; uint32_t ticket; int side; } Drawn; // no pixels where nothing could be drawn

static Job waiting[ROOM];
static Drawn done[ROOM];
static int jobs, drawn;
static bool running;

// Colours that are multiplied by their alpha become plain ones.
static void straighten(uint8_t *p, int side) {
    for (uint8_t *end = p + side * side * 4; p < end; p += 4) {
        for (int c = 0; c < 3; c++) {
            uint32_t v = p[3] ? (p[c] * 255u + p[3] / 2) / p[3] : 0;
            p[c] = v > 255 ? 255 : (uint8_t)v;
        }
    }
}

static void work(void) {
    take();
    for (;;) {
        // What is drawn waits until the launcher takes it, and it can come back for more only after that.
        while (!jobs || drawn == ROOM) sleep_on();
        Job job = waiting[0];
        memmove(waiting, waiting + 1, --jobs * sizeof *waiting);
        leave();
        uint8_t *pixels = calloc((size_t)(job.side * job.side), 4);
        if (pixels && orlok_draw_glyph(job.text, job.length, job.picture, job.ink, job.side, pixels)) {
            straighten(pixels, job.side);
        } else {
            free(pixels);
            pixels = NULL;
        }
        take();
        done[drawn++] = (Drawn){ pixels, job.ticket, job.side };
    }
}

#ifdef _WIN32
static DWORD WINAPI run(void *unused) { (void)unused; work(); return 0; }
static bool begin(void) {
    HANDLE thread = CreateThread(NULL, 0, run, NULL, 0, NULL);
    if (thread) CloseHandle(thread);
    return thread != NULL;
}
#else
static void *run(void *unused) { (void)unused; work(); return NULL; }
static bool begin(void) {
    pthread_t thread;
    if (pthread_create(&thread, NULL, run, NULL) != 0) return false;
    pthread_detach(thread);
    return true;
}
#endif

// Asks for a glyph. `ticket` says later which one it was. Answers 0 when there is no room now.
uint32_t orlok_ask_glyph(const uint8_t *text, uint64_t length, uint32_t picture, uint32_t ink, uint64_t side, uint32_t ticket) {
    if (!length || length > TEXT_MOST || !side || side > SIDE_MOST) return 0;
    take();
    if (!running) running = begin();
    bool fits = running && jobs < ROOM;
    if (fits) {
        Job *job = &waiting[jobs++];
        memcpy(job->text, text, length);
        job->length = length; job->picture = picture != 0; job->ink = ink; job->side = (int)side; job->ticket = ticket;
        wake();
    }
    leave();
    return fits;
}

// Hands over the next glyph that is drawn: twice its ticket, and one more when there is a picture of it in `out`. Answers
// 0 when none is ready.
uint64_t orlok_take_glyph(uint8_t *out, uint64_t room) {
    take();
    Drawn first = drawn ? done[0] : (Drawn){ 0 };
    if (drawn) { memmove(done, done + 1, --drawn * sizeof *done); wake(); }
    leave();
    uint64_t size = (uint64_t)first.side * (uint64_t)first.side * 4;
    bool have = first.pixels && size <= room;
    if (have) memcpy(out, first.pixels, size);
    free(first.pixels);
    return (uint64_t)first.ticket * 2 + have;
}
