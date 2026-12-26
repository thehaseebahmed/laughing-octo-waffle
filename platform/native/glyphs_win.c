// Draws a glyph with DirectWrite and Direct2D, which pick the font as in every other app: Segoe UI Emoji for pictures.
// Windows has no pictures of flags, and shows the two letters of the country instead.
#define COBJMACROS
#include "glyphs.h"
#include <windows.h>

// The headers of both are for C++ alone, so what is needed of them stands here: a method is a place in the object's table.
typedef HRESULT (STDMETHODCALLTYPE *CreateTextFormat)(void *, const WCHAR *, void *, int, int, int, float, const WCHAR *, void **);
typedef HRESULT (STDMETHODCALLTYPE *CreateTextLayout)(void *, const WCHAR *, UINT32, void *, float, float, void **);
typedef HRESULT (STDMETHODCALLTYPE *Wrap)(void *, int);
typedef struct { float left, top, width, all_width, height, box_width, box_height; UINT32 depth, lines; } Metrics;
typedef HRESULT (STDMETHODCALLTYPE *GetMetrics)(void *, Metrics *);
typedef struct { float left, top, right, bottom; } Overhang;
typedef HRESULT (STDMETHODCALLTYPE *GetOverhang)(void *, Overhang *);
typedef struct { int type, format, alpha; float dpi_x, dpi_y; int usage, level; } Target;
typedef HRESULT (STDMETHODCALLTYPE *CreateDCTarget)(void *, const Target *, void **);
typedef struct { float r, g, b, a; } Color;
typedef HRESULT (STDMETHODCALLTYPE *CreateBrush)(void *, const Color *, const void *, void **);
typedef struct { float x, y; } Point;
typedef void (STDMETHODCALLTYPE *DrawTextLayout)(void *, Point, void *, void *, int);
typedef struct { float xx, xy, yx, yy, dx, dy; } Matrix;
typedef void (STDMETHODCALLTYPE *SetTransform)(void *, const Matrix *);
typedef void (STDMETHODCALLTYPE *SetTextMode)(void *, int);
typedef void (STDMETHODCALLTYPE *Clear)(void *, const Color *);
typedef void (STDMETHODCALLTYPE *BeginDraw)(void *);
typedef HRESULT (STDMETHODCALLTYPE *EndDraw)(void *, UINT64 *, UINT64 *);
typedef HRESULT (STDMETHODCALLTYPE *BindDC)(void *, HDC, const RECT *);
enum {
    FACTORY_CREATE_FORMAT = 15, FACTORY_CREATE_LAYOUT = 18, FORMAT_WRAP = 5, LAYOUT_METRICS = 60, LAYOUT_OVERHANG = 61,
    PAINTER_CREATE_DC_TARGET = 16, TARGET_CREATE_BRUSH = 8, TARGET_DRAW_LAYOUT = 28, TARGET_TRANSFORM = 30,
    TARGET_TEXT_MODE = 34, TARGET_CLEAR = 47, TARGET_BEGIN = 48, TARGET_END = 49, TARGET_BIND_DC = 57,
};
enum { NO_WRAP = 1, BGRA = 87, MULTIPLIED = 1, GRAY_EDGES = 2, IN_COLOR = 4, NORMAL = 400, UPRIGHT = 0, NOT_STRETCHED = 5 };
#define METHOD(object, type, place) ((type)(*(void ***)(object))[place])

static void release(void *object) { if (object) IUnknown_Release((IUnknown *)object); }

static const GUID WRITER = { 0xb859ee5a, 0xd838, 0x4b5b, { 0xa2, 0xe8, 0x1a, 0xdc, 0x7d, 0x93, 0xdb, 0x48 } };
static const GUID PAINTER = { 0x06152247, 0x6f50, 0x465a, { 0x92, 0x45, 0x11, 0x8b, 0xfd, 0x3b, 0x60, 0x07 } };
static void *writer, *target;

static bool find(void) {
    static bool looked;
    if (looked) return writer && target;
    looked = true;
    HMODULE write = LoadLibraryExW(L"dwrite.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32), paint = LoadLibraryExW(L"d2d1.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!write || !paint) return false;
    HRESULT (WINAPI *create_writer)(int, const GUID *, void **) = (void *)GetProcAddress(write, "DWriteCreateFactory");
    HRESULT (WINAPI *create_painter)(int, const GUID *, const void *, void **) = (void *)GetProcAddress(paint, "D2D1CreateFactory");
    void *painter = NULL;
    if (!create_writer || !create_painter || FAILED(create_writer(0, &WRITER, &writer)) || FAILED(create_painter(0, &PAINTER, NULL, &painter))) return false;
    Target how = { .format = BGRA, .alpha = MULTIPLIED, .dpi_x = 96, .dpi_y = 96 };
    if (FAILED(METHOD(painter, CreateDCTarget, PAINTER_CREATE_DC_TARGET)(painter, &how, &target))) target = NULL;
    release(painter);
    return target != NULL;
}

// Paints the words with their middle in the middle, and smaller when they are too large.
static bool paint(void *layout, bool picture, uint32_t ink, float side) {
    Metrics line;
    Overhang over;
    if (FAILED(METHOD(layout, GetMetrics, LAYOUT_METRICS)(layout, &line)) || FAILED(METHOD(layout, GetOverhang, LAYOUT_OVERHANG)(layout, &over))) return false;
    float left = -over.left, top = -over.top, w = line.box_width + over.right - left, h = line.box_height + over.bottom - top;
    if (w <= 0 || h <= 0) return false;
    float most = (float)GLYPH_MOST * side, longest = w > h ? w : h, fit = longest > most ? most / longest : 1;
    // A picture stands in the middle by what is seen of it, and a letter keeps its height on the line, so that a dot is not
    // as high as a dash.
    float x = left + w / 2, y = picture ? top + h / 2 : line.top + line.height / 2;
    float begin = side / 2 - (y - top) * fit, room = (side - most) / 2, end = begin + h * fit;
    float push = begin < room ? room - begin : end > side - room ? side - room - end : 0;
    Color color = { (float)(ink >> 16 & 255) / 255, (float)(ink >> 8 & 255) / 255, (float)(ink & 255) / 255, 1 }, clear = { 0 };
    Matrix place = { fit, 0, 0, fit, side / 2 - x * fit, side / 2 - y * fit + push };
    void *brush = NULL;
    if (FAILED(METHOD(target, CreateBrush, TARGET_CREATE_BRUSH)(target, &color, NULL, &brush))) return false;
    METHOD(target, BeginDraw, TARGET_BEGIN)(target);
    METHOD(target, Clear, TARGET_CLEAR)(target, &clear);
    METHOD(target, SetTextMode, TARGET_TEXT_MODE)(target, GRAY_EDGES);
    METHOD(target, SetTransform, TARGET_TRANSFORM)(target, &place);
    METHOD(target, DrawTextLayout, TARGET_DRAW_LAYOUT)(target, (Point){ 0, 0 }, layout, brush, picture ? IN_COLOR : 0);
    bool can = SUCCEEDED(METHOD(target, EndDraw, TARGET_END)(target, NULL, NULL));
    release(brush);
    return can;
}

bool orlok_draw_glyph(const char *text, size_t length, bool picture, uint32_t ink, int side, uint8_t *out) {
    WCHAR words[64];
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, (int)length, words, 64);
    if (n <= 0 || !find()) return false;
    void *format = NULL, *layout = NULL, *pixels = NULL;
    HDC to = CreateCompatibleDC(NULL);
    BITMAPINFO want = { .bmiHeader = { .biSize = sizeof(BITMAPINFOHEADER), .biWidth = side, .biHeight = -side, .biPlanes = 1, .biBitCount = 32, .biCompression = BI_RGB } };
    HBITMAP square = CreateDIBSection(to, &want, DIB_RGB_COLORS, &pixels, NULL, 0);
    HGDIOBJ before = square ? SelectObject(to, square) : NULL;
    float size = (float)((picture ? GLYPH_PICTURE : GLYPH_LETTER) * side);
    RECT all = { 0, 0, side, side };
    bool can = square
        && SUCCEEDED(METHOD(writer, CreateTextFormat, FACTORY_CREATE_FORMAT)(writer, picture ? L"Segoe UI Emoji" : L"Segoe UI", NULL, NORMAL, UPRIGHT, NOT_STRETCHED, size, L"en-us", &format))
        && SUCCEEDED(METHOD(format, Wrap, FORMAT_WRAP)(format, NO_WRAP))
        && SUCCEEDED(METHOD(writer, CreateTextLayout, FACTORY_CREATE_LAYOUT)(writer, words, (UINT32)n, format, (float)side, (float)side, &layout))
        && SUCCEEDED(METHOD(target, BindDC, TARGET_BIND_DC)(target, to, &all))
        && paint(layout, picture, ink, (float)side);
    GdiFlush();
    // Blue comes first here.
    const uint8_t *from = pixels;
    for (int i = 0; can && i < side * side * 4; i += 4) { out[i] = from[i + 2]; out[i + 1] = from[i + 1]; out[i + 2] = from[i]; out[i + 3] = from[i + 3]; }
    release(layout);
    release(format);
    if (before) SelectObject(to, before);
    if (square) DeleteObject(square);
    if (to) DeleteDC(to);
    return can;
}
