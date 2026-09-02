#ifndef FRAMEBUFFER_H
#define FRAMEBUFFER_H

#include <stdint.h>
#include <math.h>

/* Everything here operates on a caller-owned linear RGB565 buffer, exactly
 * the memory layout described in the project brief:
 *   buffer[y * width + x] = pixel
 * No platform code, no globals -- same file on desktop and ESP32-S3. */

#define FB_PI 3.14159265358979323846f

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

/* Bresenham's line algorithm. */
static inline void fb_draw_line(uint16_t *fb, int w, int h, int x0, int y0, int x1, int y1, uint16_t color)
{
    int dx = x1 - x0; if (dx < 0) dx = -dx;
    int dy = y1 - y0; if (dy < 0) dy = -dy;
    dy = -dy;
    int sx = x0 < x1 ? 1 : -1;
    int sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    while (1) {
        fb_set_pixel(fb, w, h, x0, y0, color);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

/* Arc from start_deg to end_deg around (cx, cy), using the same angle
 * convention as the lean gauge: 0 deg = straight up, + = clockwise.
 * Sampled a point per degree and connected with fb_draw_line -- plenty
 * smooth at the small radii these panels use. */
static inline void fb_draw_arc(uint16_t *fb, int w, int h, int cx, int cy, int r,
                                float start_deg, float end_deg, uint16_t color)
{
    float span = end_deg - start_deg;
    int steps = (int)(span < 0 ? -span : span) + 1;
    int prev_x = 0, prev_y = 0;
    for (int i = 0; i <= steps; i++) {
        float t = start_deg + span * ((float)i / (float)steps);
        float rad = t * FB_PI / 180.0f;
        int x = cx + (int)lroundf(r * sinf(rad));
        int y = cy - (int)lroundf(r * cosf(rad));
        if (i > 0) fb_draw_line(fb, w, h, prev_x, prev_y, x, y, color);
        prev_x = x;
        prev_y = y;
    }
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

/* Copies a src_w x src_h sub-buffer into fb at (x0, y0), clipping any part
 * that falls outside fb's bounds. Used to compose the two panel buffers
 * into the main framebuffer before pushing it to the display. */
static inline void fb_blit(uint16_t *fb, int w, int h, int x0, int y0,
                            const uint16_t *src, int src_w, int src_h)
{
    for (int y = 0; y < src_h; y++) {
        int dy = y0 + y;
        if (dy < 0 || dy >= h) continue;
        for (int x = 0; x < src_w; x++) {
            int dx = x0 + x;
            if (dx < 0 || dx >= w) continue;
            fb[dy * w + dx] = src[y * src_w + x];
        }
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

/* The ST7789 SPI panel driver expects each 16-bit RGB565 pixel MSB-first
 * over the wire, but rgb565() packs values in the CPU's native (little-
 * endian) byte order in memory. Byte-swapping in place before handing the
 * buffer to esp_lcd_panel_draw_bitmap fixes the resulting color corruption
 * (e.g. a dark gray background reading back as purple). */
static inline void fb_swap_bytes_inplace(uint16_t *fb, int pixel_count)
{
    for (int i = 0; i < pixel_count; i++) {
        fb[i] = (uint16_t)((fb[i] << 8) | (fb[i] >> 8));
    }
}

#endif /* FRAMEBUFFER_H */
