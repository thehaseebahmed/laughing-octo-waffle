// Starts programs so that they live on when the launcher ends.
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <sys/stat.h>
#include <xcb/xcb.h>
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

uint32_t orlok_running_alive(uint64_t pid);

// The person's own programs that run: one line each, the process id, a tab, the path of its program, a
// tab, and its short name. Answers how many bytes that is, and writes them only when they all fit.
uint64_t orlok_running_list(uint8_t *out, uint64_t room) {
    DIR *proc = opendir("/proc");
    if (!proc) return 0;
    uid_t me = getuid();
    uint64_t used = 0;
    struct dirent *e;
    while ((e = readdir(proc))) {
        char *end;
        long pid = strtol(e->d_name, &end, 10);
        if (*end || pid <= 0) continue;
        char at[64], exe[4096] = "", name[64] = "";
        struct stat st;
        snprintf(at, sizeof at, "/proc/%ld", pid);
        if (stat(at, &st) != 0 || st.st_uid != me) continue;
        // One that has ended and only waits to be collected does not run.
        if (!orlok_running_alive((uint64_t)pid)) continue;
        snprintf(at, sizeof at, "/proc/%ld/exe", pid);
        ssize_t n = readlink(at, exe, sizeof exe - 1);
        exe[n > 0 ? n : 0] = 0;
        snprintf(at, sizeof at, "/proc/%ld/comm", pid);
        FILE *f = fopen(at, "r");
        if (f) { if (!fgets(name, sizeof name, f)) name[0] = 0; fclose(f); }
        name[strcspn(name, "\n")] = 0;
        // A tab or a line break in a name would break the line apart.
        for (char *c = exe; *c; c++) if (*c == '\t' || *c == '\n') *c = ' ';
        for (char *c = name; *c; c++) if (*c == '\t') *c = ' ';
        char line[4300];
        int len = snprintf(line, sizeof line, "%ld\t%s\t%s\n", pid, exe, name);
        if (len < 0) continue;
        if (used + (uint64_t)len <= room) memcpy(out + used, line, (size_t)len);
        used += (uint64_t)len;
    }
    closedir(proc);
    return used;
}

static xcb_atom_t atom(xcb_connection_t *c, const char *name) {
    xcb_intern_atom_reply_t *r = xcb_intern_atom_reply(c, xcb_intern_atom(c, 0, (uint16_t)strlen(name), name), NULL);
    xcb_atom_t a = r ? r->atom : XCB_ATOM_NONE;
    free(r);
    return a;
}

// Whether the window takes WM_DELETE_WINDOW, the request to close that its close button sends.
static int takes_delete(xcb_connection_t *c, xcb_window_t w, xcb_atom_t protocols, xcb_atom_t del) {
    xcb_get_property_reply_t *p = xcb_get_property_reply(c, xcb_get_property(c, 0, w, protocols, XCB_ATOM_ATOM, 0, 64), NULL);
    int yes = 0;
    if (p && p->format == 32) {
        xcb_atom_t *a = xcb_get_property_value(p);
        for (int i = 0; i < xcb_get_property_value_length(p) / 4; i++) yes |= a[i] == del;
    }
    free(p);
    return yes;
}

// Asks every window of this process to close, as its close button would. A window that takes
// WM_DELETE_WINDOW gets it itself, which every window manager passes on and some ignore as
// _NET_CLOSE_WINDOW from another program. Any other window is left to the window manager. Answers how many.
static uint32_t close_windows_of(long pid) {
    if (!getenv("DISPLAY")) return 0;
    xcb_connection_t *c = xcb_connect(NULL, NULL);
    if (xcb_connection_has_error(c)) { xcb_disconnect(c); return 0; }
    xcb_window_t root = xcb_setup_roots_iterator(xcb_get_setup(c)).data->root;
    xcb_atom_t list = atom(c, "_NET_CLIENT_LIST"), owner = atom(c, "_NET_WM_PID"), close = atom(c, "_NET_CLOSE_WINDOW");
    xcb_atom_t protocols = atom(c, "WM_PROTOCOLS"), del = atom(c, "WM_DELETE_WINDOW");
    uint32_t closed = 0;
    xcb_get_property_reply_t *all = xcb_get_property_reply(c, xcb_get_property(c, 0, root, list, XCB_ATOM_WINDOW, 0, 4096), NULL);
    if (all && all->format == 32) {
        xcb_window_t *w = xcb_get_property_value(all);
        int n = xcb_get_property_value_length(all) / 4;
        for (int i = 0; i < n; i++) {
            xcb_get_property_reply_t *p = xcb_get_property_reply(c, xcb_get_property(c, 0, w[i], owner, XCB_ATOM_CARDINAL, 0, 1), NULL);
            if (p && p->format == 32 && xcb_get_property_value_length(p) == 4 && *(uint32_t *)xcb_get_property_value(p) == (uint32_t)pid) {
                xcb_client_message_event_t m = { .response_type = XCB_CLIENT_MESSAGE, .format = 32, .window = w[i] };
                if (takes_delete(c, w[i], protocols, del)) {
                    m.type = protocols;
                    m.data.data32[0] = del;
                    m.data.data32[1] = XCB_CURRENT_TIME;
                    xcb_send_event(c, 0, w[i], XCB_EVENT_MASK_NO_EVENT, (const char *)&m);
                } else {
                    m.type = close;
                    m.data.data32[0] = XCB_CURRENT_TIME;
                    m.data.data32[1] = 2; // asked by a pager or a tool, not by the app itself
                    xcb_send_event(c, 0, root, XCB_EVENT_MASK_SUBSTRUCTURE_NOTIFY | XCB_EVENT_MASK_SUBSTRUCTURE_REDIRECT, (const char *)&m);
                }
                closed++;
            }
            free(p);
        }
    }
    free(all);
    // A round trip, so that the server has every request before the connection goes. A flush alone was not
    // always enough for the messages to arrive.
    free(xcb_get_input_focus_reply(c, xcb_get_input_focus(c), NULL));
    xcb_disconnect(c);
    return closed;
}

// Asks a program to end: closes its windows, or when it has none that X11 knows, sends SIGTERM. With
// 'force' it sends SIGKILL. Answers 1 when it was asked.
uint32_t orlok_running_end(uint64_t pid, uint32_t force) {
    if (pid == 0 || pid > INT32_MAX || (pid_t)pid == getpid()) return 0;
    if (force) return kill((pid_t)pid, SIGKILL) == 0;
    if (close_windows_of((long)pid) > 0) return 1;
    return kill((pid_t)pid, SIGTERM) == 0;
}

// Whether a process with this id still runs, and is not only waiting to be collected.
uint32_t orlok_running_alive(uint64_t pid) {
    char at[64], state = 0;
    snprintf(at, sizeof at, "/proc/%llu/stat", (unsigned long long)pid);
    FILE *f = fopen(at, "r");
    if (!f) return 0;
    if (fscanf(f, "%*d (%*[^)]) %c", &state) != 1) state = 0;
    fclose(f);
    return state != 0 && state != 'Z' && state != 'X';
}
