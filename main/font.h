#ifndef FONT_H
#define FONT_H

#include <stdint.h>
#include "framebuffer.h"

/* Minimal 3x5 pixel font: digits 0-9, '-', '.', ':'. Not general-purpose --
 * just enough to label the gauges and render a H:mm:ss:ms timer without
 * pulling in a real font renderer. Each glyph is 5 rows of 3 bits
 * (bit 2 = leftmost column, bit 0 = rightmost column), scaled up by an
 * integer factor and drawn as filled blocks so it's visible at small sizes
 * on a low-res panel. */

static inline void fb_draw_char(uint16_t *fb, int w, int h, int x, int y, char c, int scale, uint16_t color)
{
    static const uint8_t digits[10][5] = {
        {0b111,0b101,0b101,0b101,0b111}, /* 0 */
        {0b010,0b110,0b010,0b010,0b111}, /* 1 */
        {0b111,0b001,0b111,0b100,0b111}, /* 2 */
        {0b111,0b001,0b111,0b001,0b111}, /* 3 */
        {0b101,0b101,0b111,0b001,0b001}, /* 4 */
        {0b111,0b100,0b111,0b001,0b111}, /* 5 */
        {0b111,0b100,0b111,0b101,0b111}, /* 6 */
        {0b111,0b001,0b001,0b001,0b001}, /* 7 */
        {0b111,0b101,0b111,0b101,0b111}, /* 8 */
        {0b111,0b101,0b111,0b001,0b111}, /* 9 */
    };
    static const uint8_t minus_glyph[5]  = {0b000,0b000,0b111,0b000,0b000};
    static const uint8_t colon_glyph[5]  = {0b000,0b010,0b000,0b010,0b000};
    static const uint8_t period_glyph[5] = {0b000,0b000,0b000,0b000,0b010};

    const uint8_t *glyph;
    if (c >= '0' && c <= '9') glyph = digits[c - '0'];
    else if (c == '-') glyph = minus_glyph;
    else if (c == ':') glyph = colon_glyph;
    else if (c == '.') glyph = period_glyph;
    else return; /* space / unsupported char -> blank, not an error */

    for (int row = 0; row < 5; row++) {
        for (int col = 0; col < 3; col++) {
            if (glyph[row] & (1 << (2 - col))) {
                fb_fill_rect(fb, w, h, x + col * scale, y + row * scale, scale, scale, color);
            }
        }
    }
}

/* Draws left-to-right starting at (x,y). Returns total pixel width drawn,
 * so callers can center/right-align by measuring first via fb_text_width(). */
static inline int fb_draw_text(uint16_t *fb, int w, int h, int x, int y, int scale, uint16_t color, const char *text)
{
    int cursor_x = x;
    int advance = 4 * scale; /* 3px glyph + 1px gap, scaled */
    for (const char *p = text; *p; p++) {
        fb_draw_char(fb, w, h, cursor_x, y, *p, scale, color);
        cursor_x += advance;
    }
    return cursor_x - x;
}

/* Width fb_draw_text() would occupy for `char_count` characters, without
 * needing the actual string -- for centering/right-aligning ahead of time. */
static inline int fb_text_width(int scale, int char_count)
{
    if (char_count <= 0) return 0;
    return char_count * 4 * scale - scale; /* no trailing gap after the last glyph */
}

#endif /* FONT_H */
