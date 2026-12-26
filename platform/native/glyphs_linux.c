// Draws a glyph with the desktop's own Pango and Cairo when they are there, so the launcher does not need them. They pick
// the font, as in every other app: Noto Color Emoji on most systems.
#include "glyphs.h"
#include <dlfcn.h>
#include <math.h>
#include <string.h>

typedef struct { int x, y, w, h; } Box; // PangoRectangle
enum { UNIT = 1024 }; // PANGO_SCALE

#define FUNCTIONS(X) \
    X(pangocairo, void *, pango_cairo_create_layout, void *) \
    X(pangocairo, void, pango_cairo_show_layout, void *, void *) \
    X(pangocairo, void, pango_cairo_context_set_font_options, void *, const void *) \
    X(pango, void *, pango_layout_get_context, void *) \
    X(pango, void, pango_layout_context_changed, void *) \
    X(cairo, void *, cairo_font_options_create, void) \
    X(cairo, void, cairo_font_options_set_antialias, void *, int) \
    X(cairo, void, cairo_font_options_destroy, void *) \
    X(pango, void, pango_layout_set_text, void *, const char *, int) \
    X(pango, void, pango_layout_set_font_description, void *, const void *) \
    X(pango, void, pango_layout_get_extents, void *, Box *, Box *) \
    X(pango, int, pango_layout_get_unknown_glyphs_count, void *) \
    X(pango, void *, pango_font_description_from_string, const char *) \
    X(pango, void, pango_font_description_set_absolute_size, void *, double) \
    X(pango, void, pango_font_description_free, void *) \
    X(gobject, void, g_object_unref, void *) \
    X(cairo, void *, cairo_image_surface_create_for_data, unsigned char *, int, int, int, int) \
    X(cairo, void, cairo_surface_flush, void *) \
    X(cairo, void, cairo_surface_destroy, void *) \
    X(cairo, void *, cairo_create, void *) \
    X(cairo, void, cairo_destroy, void *) \
    X(cairo, void, cairo_translate, void *, double, double) \
    X(cairo, void, cairo_scale, void *, double, double) \
    X(cairo, void, cairo_move_to, void *, double, double) \
    X(cairo, void, cairo_set_source_rgb, void *, double, double, double)

#define DECLARE(lib, type, name, ...) static type (*name)(__VA_ARGS__);
FUNCTIONS(DECLARE)
#undef DECLARE

static bool find(void) {
    static int state; // 0: not looked yet, 1: all there, 2: not all there
    if (state) return state == 1;
    state = 2;
    void *pangocairo = dlopen("libpangocairo-1.0.so.0", RTLD_NOW | RTLD_LOCAL);
    void *pango = dlopen("libpango-1.0.so.0", RTLD_NOW | RTLD_LOCAL);
    void *gobject = dlopen("libgobject-2.0.so.0", RTLD_NOW | RTLD_LOCAL);
    void *cairo = dlopen("libcairo.so.2", RTLD_NOW | RTLD_LOCAL);
    if (!pangocairo || !pango || !gobject || !cairo) return false;
#define FIND(lib, type, name, ...) name = (type (*)(__VA_ARGS__))dlsym(lib, #name); if (!name) return false;
    FUNCTIONS(FIND)
#undef FIND
    state = 1;
    return true;
}

bool orlok_draw_glyph(const char *text, size_t length, bool picture, uint32_t ink, int side, uint8_t *out) {
    if (!find()) return false;
    void *surface = cairo_image_surface_create_for_data(out, 0 /* ARGB32 */, side, side, side * 4);
    void *pen = cairo_create(surface);
    void *layout = pango_cairo_create_layout(pen);
    // Never with coloured edges, which are for a screen whose ground is known, and here it is not.
    void *edges = cairo_font_options_create();
    cairo_font_options_set_antialias(edges, 2 /* gray */);
    pango_cairo_context_set_font_options(pango_layout_get_context(layout), edges);
    pango_layout_context_changed(layout);
    cairo_font_options_destroy(edges);
    // "emoji" is what fontconfig calls the font with pictures, whichever it is.
    void *font = pango_font_description_from_string(picture ? "emoji" : "sans");
    pango_font_description_set_absolute_size(font, (picture ? GLYPH_PICTURE : GLYPH_LETTER) * side * UNIT);
    pango_layout_set_font_description(layout, font);
    pango_layout_set_text(layout, text, (int)length);
    Box marks, line;
    pango_layout_get_extents(layout, &marks, &line);
    bool can = pango_layout_get_unknown_glyphs_count(layout) == 0 && marks.w > 0 && marks.h > 0;
    if (can) {
        double w = (double)marks.w / UNIT, h = (double)marks.h / UNIT, most = GLYPH_MOST * side;
        double fit = fmin(1, most / fmax(w, h));
        // A picture stands in the middle by what is seen of it, and a letter keeps its height on the line, so that a dot
        // is not as high as a dash.
        double x = (double)marks.x / UNIT + w / 2;
        double y = picture ? (double)marks.y / UNIT + h / 2 : (double)(line.y + line.h / 2) / UNIT;
        double top = side / 2.0 - (y - (double)marks.y / UNIT) * fit, room = (side - most) / 2;
        double push = fmax(0, room - top) - fmax(0, top + h * fit - (side - room));
        cairo_translate(pen, side / 2.0, side / 2.0 + push);
        cairo_scale(pen, fit, fit);
        cairo_move_to(pen, -x, -y);
        cairo_set_source_rgb(pen, (ink >> 16 & 255) / 255.0, (ink >> 8 & 255) / 255.0, (ink & 255) / 255.0);
        pango_cairo_show_layout(pen, layout);
    }
    pango_font_description_free(font);
    g_object_unref(layout);
    cairo_destroy(pen);
    cairo_surface_flush(surface);
    cairo_surface_destroy(surface);
    // Cairo has the alpha in the highest byte of a number, so blue comes first here.
    for (int i = 0; i < side * side * 4; i += 4) {
        uint32_t p;
        memcpy(&p, out + i, 4);
        out[i] = (uint8_t)(p >> 16); out[i + 1] = (uint8_t)(p >> 8); out[i + 2] = (uint8_t)p; out[i + 3] = (uint8_t)(p >> 24);
    }
    return can;
}
