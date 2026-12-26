// What the drawing of glyphs shares on all three systems.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Draws one glyph, which can be several characters joined into one, into the middle of side * side pixels that are
// clear. `picture` asks for the font with colour pictures. Any other is drawn in the colour `ink`, as 0xRRGGBB. The
// pixels are red, green, blue and alpha, with the colours multiplied by the alpha. Answers false when the system has
// nothing to draw it with. Only ever called on one thread.
bool orlok_draw_glyph(const char *text, size_t length, bool picture, uint32_t ink, int side, uint8_t *out);

// The size of the letters, as a share of the side. A picture fills more of its square than a letter does.
#define GLYPH_PICTURE 0.80
#define GLYPH_LETTER 0.66
// The most of the side that a glyph may take. A wider one is drawn smaller.
#define GLYPH_MOST 0.98
