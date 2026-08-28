#ifndef FRAMEBUFFER_H
#define FRAMEBUFFER_H

#include <stdint.h>

/* Everything here operates on a caller-owned linear RGB565 buffer, exactly
 * the memory layout described in the project brief:
 *   buffer[y * width + x] = pixel
 * No platform code, no globals -- same file on desktop and ESP32-S3. */

static inline uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b)
{
    return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

/* Linear-interpolates two 8-bit-per-channel colors by alpha (0=bg, 255=fg)
 * and packs the result to RGB565. Used for the fading trail -- since the
 * background is always a flat, known color right after a clear, we can
 * blend against it directly with no pixel readback. */
static inline uint16_t rgb565_blend(uint8_t bg_r, uint8_t bg_g, uint8_t bg_b,
                                     uint8_t fg_r, uint8_t fg_g, uint8_t fg_b,
                                     uint8_t alpha)
{
    uint8_t r = (uint8_t)((fg_r * alpha + bg_r * (255 - alpha)) / 255);
    uint8_t g = (uint8_t)((fg_g * alpha + bg_g * (255 - alpha)) / 255);
    uint8_t b = (uint8_t)((fg_b * alpha + bg_b * (255 - alpha)) / 255);
    return rgb565(r, g, b);
}

static inline void fb_set_pixel(uint16_t *fb, int w, int h, int x, int y, uint16_t color)
{
    if (x >= 0 && x < w && y >= 0 && y < h) {
        fb[y * w + x] = color;
    }
}

static inline void fb_clear(uint16_t *fb, int w, int h, uint16_t color)
{
    for (int i = 0; i < w * h; i++) fb[i] = color;
}

static inline void fb_fill_rect(uint16_t *fb, int w, int h, int x0, int y0, int rw, int rh, uint16_t color)
{
    for (int y = y0; y < y0 + rh; y++)
        for (int x = x0; x < x0 + rw; x++)
            fb_set_pixel(fb, w, h, x, y, color);
}

/* Midpoint circle algorithm -- plots only the outline (used for the g-rings,
 * where a brute-force filled-disk scan would waste cycles on a 100+ px ring). */
static inline void fb_draw_circle(uint16_t *fb, int w, int h, int cx, int cy, int r, uint16_t color)
{
    int x = r, y = 0, err = 0;
    while (x >= y) {
        fb_set_pixel(fb, w, h, cx + x, cy + y, color);
        fb_set_pixel(fb, w, h, cx + y, cy + x, color);
        fb_set_pixel(fb, w, h, cx - y, cy + x, color);
        fb_set_pixel(fb, w, h, cx - x, cy + y, color);
        fb_set_pixel(fb, w, h, cx - x, cy - y, color);
        fb_set_pixel(fb, w, h, cx - y, cy - x, color);
        fb_set_pixel(fb, w, h, cx + y, cy - x, color);
        fb_set_pixel(fb, w, h, cx + x, cy - y, color);
        y++;
        if (err <= 0) { err += 2 * y + 1; }
        if (err > 0)  { x--; err -= 2 * x + 1; }
    }
}

/* Brute-force filled disk -- fine for the small trail/current dots (radius <= ~6px). */
static inline void fb_fill_circle(uint16_t *fb, int w, int h, int cx, int cy, int r, uint16_t color)
{
    for (int y = -r; y <= r; y++)
        for (int x = -r; x <= r; x++)
            if (x * x + y * y <= r * r)
                fb_set_pixel(fb, w, h, cx + x, cy + y, color);
}

#endif /* FRAMEBUFFER_H */
