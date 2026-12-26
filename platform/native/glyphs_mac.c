// Draws a glyph with Core Text, which picks the font as in every other app: Apple Color Emoji for pictures.
#include "glyphs.h"
#include <ApplicationServices/ApplicationServices.h>
#include <math.h>

// Whether the last resort had to draw any of it: that font has a box for every letter.
static bool is_missing(CTLineRef line) {
    CFArrayRef runs = CTLineGetGlyphRuns(line);
    for (CFIndex i = 0; i < CFArrayGetCount(runs); i++) {
        CFDictionaryRef looks = CTRunGetAttributes((CTRunRef)CFArrayGetValueAtIndex(runs, i));
        CFStringRef name = CTFontCopyPostScriptName((CTFontRef)CFDictionaryGetValue(looks, kCTFontAttributeName));
        bool last = name && CFStringCompare(name, CFSTR("LastResort"), 0) == kCFCompareEqualTo;
        if (name) CFRelease(name);
        if (last) return true;
    }
    return false;
}

bool orlok_draw_glyph(const char *text, size_t length, bool picture, uint32_t ink, int side, uint8_t *out) {
    CFStringRef words = CFStringCreateWithBytes(NULL, (const UInt8 *)text, (CFIndex)length, kCFStringEncodingUTF8, false);
    if (!words) return false;
    double size = (picture ? GLYPH_PICTURE : GLYPH_LETTER) * side;
    CTFontRef font = picture ? CTFontCreateWithName(CFSTR("AppleColorEmoji"), size, NULL) : CTFontCreateUIFontForLanguage(kCTFontUIFontSystem, size, NULL);
    CGColorSpaceRef srgb = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGColorRef color = CGColorCreate(srgb, (CGFloat[]){ (ink >> 16 & 255) / 255.0, (ink >> 8 & 255) / 255.0, (ink & 255) / 255.0, 1 });
    CGContextRef to = CGBitmapContextCreate(out, (size_t)side, (size_t)side, 8, (size_t)side * 4, srgb, (uint32_t)kCGImageAlphaPremultipliedLast | (uint32_t)kCGBitmapByteOrder32Big);
    CTLineRef line = NULL;
    if (font && color) {
        const void *keys[] = { kCTFontAttributeName, kCTForegroundColorAttributeName }, *values[] = { font, color };
        CFDictionaryRef looks = CFDictionaryCreate(NULL, keys, values, 2, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
        CFAttributedStringRef styled = CFAttributedStringCreate(NULL, words, looks);
        line = CTLineCreateWithAttributedString(styled);
        CFRelease(styled);
        CFRelease(looks);
    }
    bool can = false;
    if (line && to && !is_missing(line)) {
        CGRect marks = CTLineGetImageBounds(line, to);
        CGFloat above = 0, below = 0;
        CTLineGetTypographicBounds(line, &above, &below, NULL);
        can = !CGRectIsNull(marks) && marks.size.width > 0 && marks.size.height > 0;
        if (can) {
            double w = marks.size.width, h = marks.size.height, most = GLYPH_MOST * side, fit = fmin(1, most / fmax(w, h));
            // A picture stands in the middle by what is seen of it, and a letter keeps its height on the line, so that a
            // dot is not as high as a dash. Up is more here.
            double x = marks.origin.x + w / 2, y = picture ? marks.origin.y + h / 2 : (above - below) / 2;
            double foot = side / 2.0 - (y - marks.origin.y) * fit, room = (side - most) / 2;
            double push = fmax(0, room - foot) - fmax(0, foot + h * fit - (side - room));
            CGContextTranslateCTM(to, side / 2.0, side / 2.0 + push);
            CGContextScaleCTM(to, fit, fit);
            CGContextSetTextPosition(to, -x, -y);
            CTLineDraw(line, to);
            CGContextFlush(to);
        }
    }
    if (line) CFRelease(line);
    CGContextRelease(to);
    CGColorRelease(color);
    CGColorSpaceRelease(srgb);
    if (font) CFRelease(font);
    CFRelease(words);
    return can;
}
