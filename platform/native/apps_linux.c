// Starts programs so that they live on when the launcher ends.
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

// Linux describes its apps in text files, which Blood reads by itself.
uint64_t orlok_app_facts(const uint8_t *of, uint64_t of_len, uint8_t *out, uint64_t room) {
    (void)of; (void)of_len; (void)out; (void)room;
    return 0;
}

// Linux discovers its settings pages from .desktop files and desktop tables in Blood.
uint64_t orlok_settings_facts(uint8_t *out, uint64_t room) {
    (void)out; (void)room;
    return 0;
}

// 'what' is the folder to start in, or nothing, and then the program and its arguments, each ending in
// a zero byte. Answers 1 once the program itself runs, 0 when it cannot.
uint32_t orlok_open_app(const uint8_t *what, uint64_t len) {
    if (len < 2 || what[len - 1] != 0) return 0;
    const char *text = (const char *)what;
    uint64_t parts = 0;
    for (uint64_t i = 0; i < len; i++) parts += what[i] == 0;
    if (parts < 2) return 0;
    char **argv = calloc(parts, sizeof *argv); // one fewer argument than parts, and the null at the end
    if (!argv) return 0;
    const char *dir = text, *at = text + strlen(text) + 1;
    for (uint64_t i = 0; i + 1 < parts; i++, at += strlen(at) + 1) argv[i] = (char *)at;

    int report[2];
    if (pipe2(report, O_CLOEXEC) != 0) { free(argv); return 0; }
    pid_t child = fork();
    if (child == 0) {
        // A grandchild in its own session: closing the launcher or its terminal does not end it, and
        // the system collects it, not us.
        setsid();
        pid_t app = fork();
        if (app != 0) _exit(app < 0 ? 1 : 0);
        if (*dir && chdir(dir) != 0) { /* the app still starts, in our folder */ }
        int nowhere = open("/dev/null", O_RDWR);
        if (nowhere >= 0) { dup2(nowhere, 0); dup2(nowhere, 1); dup2(nowhere, 2); if (nowhere > 2) close(nowhere); }
        sigset_t none;
        sigemptyset(&none);
        sigprocmask(SIG_SETMASK, &none, NULL);
        signal(SIGPIPE, SIG_DFL);
        execvp(argv[0], argv);
        int why = errno;
        (void)!write(report[1], &why, sizeof why);
        _exit(127);
    }
    free(argv);
    close(report[1]);
    int status = 1, why = 0;
    if (child > 0) while (waitpid(child, &status, 0) < 0 && errno == EINTR) { }
    // Nothing to read means the pipe closed as the program started.
    ssize_t n;
    while ((n = read(report[0], &why, sizeof why)) < 0 && errno == EINTR) { }
    close(report[0]);
    return child > 0 && status == 0 && n == 0;
}

// ---- Icons ----

#include <dlfcn.h>

typedef struct { double x, y, w, h; } Rect;

// Draws the SVG file at 'of' into side * side RGBA pixels. Uses the desktop's own librsvg when it is
// there, so the launcher does not need it. Answers 0 when it is missing or the file is no picture.
uint32_t orlok_draw_icon(const uint8_t *of, uint64_t of_len, uint64_t side, uint8_t *out, uint64_t room) {
    if (side == 0 || side > 1024 || room < side * side * 4) return 0;
    static void *rsvg, *cairo, *gobject;
    if (!rsvg) rsvg = dlopen("librsvg-2.so.2", RTLD_LAZY | RTLD_LOCAL);
    if (!cairo) cairo = dlopen("libcairo.so.2", RTLD_LAZY | RTLD_LOCAL);
    if (!gobject) gobject = dlopen("libgobject-2.0.so.0", RTLD_LAZY | RTLD_LOCAL);
    if (!rsvg || !cairo || !gobject) return 0;
#define FIND(lib, type, name, ...) type (*name)(__VA_ARGS__) = (type (*)(__VA_ARGS__))dlsym(lib, #name); if (!name) return 0
    FIND(rsvg, void *, rsvg_handle_new_from_file, const char *, void **);
    FIND(rsvg, int, rsvg_handle_render_document, void *, void *, const Rect *, void **);
    FIND(gobject, void, g_object_unref, void *);
    FIND(cairo, void *, cairo_image_surface_create, int, int, int);
    FIND(cairo, void *, cairo_create, void *);
    FIND(cairo, void, cairo_destroy, void *);
    FIND(cairo, void, cairo_surface_flush, void *);
    FIND(cairo, void, cairo_surface_destroy, void *);
    FIND(cairo, unsigned char *, cairo_image_surface_get_data, void *);
    FIND(cairo, int, cairo_image_surface_get_stride, void *);
#undef FIND
    char *path = strndup((const char *)of, of_len);
    void *picture = path ? rsvg_handle_new_from_file(path, NULL) : NULL;
    free(path);
    if (!picture) return 0;
    void *surface = cairo_image_surface_create(0 /* ARGB32 */, (int)side, (int)side);
    void *pen = cairo_create(surface);
    Rect all = { 0, 0, (double)side, (double)side };
    uint32_t drawn = rsvg_handle_render_document(picture, pen, &all, NULL) != 0;
    cairo_surface_flush(surface);
    const unsigned char *from = cairo_image_surface_get_data(surface);
    int stride = cairo_image_surface_get_stride(surface);
    if (!from) drawn = 0;
    for (uint64_t y = 0; drawn && y < side; y++) {
        for (uint64_t x = 0; x < side; x++, out += 4) {
            uint32_t p;
            memcpy(&p, from + y * stride + x * 4, 4);
            uint32_t a = p >> 24;
            // Cairo multiplies colours by their alpha; ours stay as they are.
            for (int c = 0; c < 3; c++) {
                uint32_t v = a ? (((p >> (16 - 8 * c)) & 255) * 255 + a / 2) / a : 0;
                out[c] = v > 255 ? 255 : (uint8_t)v;
            }
            out[3] = (uint8_t)a;
        }
    }
    cairo_destroy(pen);
    cairo_surface_destroy(surface);
    g_object_unref(picture);
    return drawn;
}

// Looking for apps is quick here, so it happens when somebody asks for them.
void orlok_begin_apps(void) { }
uint32_t orlok_apps_ready(void) { return 1; }
uint32_t orlok_icon_ready(const uint8_t *of, uint64_t of_len, uint64_t side, uint32_t wait) { (void)of; (void)of_len; (void)side; (void)wait; return 1; }
