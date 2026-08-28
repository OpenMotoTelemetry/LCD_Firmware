#include "gg_diagram.h"
#include "framebuffer.h"
#include <stdlib.h>
#include <math.h>

#define GG_NUM_RINGS  3
#define GG_DOT_R      3   /* trail dot radius, px */
#define GG_CUR_R      5   /* current-sample dot radius, px */

/* Palette (8-bit per channel; converted to RGB565 at draw time) */
#define BG_R  247
#define BG_G  240
#define BG_B  242
#define RING_R 232
#define RING_G 220
#define RING_B 223
#define TRAIL_R 99
#define TRAIL_G 13
#define TRAIL_B 32
#define CUR_R 237
#define CUR_G 5
#define CUR_B 67

struct gg_diagram_t {
    int fb_w, fb_h;
    int cx, cy;
    int outer_r;
    float max_g;
    float px_per_g;

    int trail_len;
    float *lat_buf;
    float *lon_buf;
    int count;
    int head;
};

gg_diagram_t *gg_diagram_create(int fb_w, int fb_h, float max_g, int trail_len)
{
    gg_diagram_t *gg = (gg_diagram_t *)malloc(sizeof(gg_diagram_t));
    if (!gg) return NULL;

    gg->fb_w = fb_w;
    gg->fb_h = fb_h;
    gg->cx = fb_w / 2;
    gg->cy = fb_h / 2;

    int min_dim = (fb_w < fb_h) ? fb_w : fb_h;
    int margin = GG_CUR_R + 4;
    gg->outer_r = min_dim / 2 - margin;
    gg->max_g = max_g;
    gg->px_per_g = (float)gg->outer_r / max_g;

    gg->trail_len = trail_len;
    gg->lat_buf = (float *)calloc(trail_len, sizeof(float));
    gg->lon_buf = (float *)calloc(trail_len, sizeof(float));
    gg->count = 0;
    gg->head = 0;

    return gg;
}

void gg_diagram_push_sample(gg_diagram_t *gg, float lateral_g, float long_g)
{
    gg->lat_buf[gg->head] = lateral_g;
    gg->lon_buf[gg->head] = long_g;
    gg->head = (gg->head + 1) % gg->trail_len;
    if (gg->count < gg->trail_len) gg->count++;
}

void gg_diagram_reset(gg_diagram_t *gg)
{
    gg->count = 0;
    gg->head = 0;
}

static void gg_to_px(gg_diagram_t *gg, float lat_g, float lon_g, int *px, int *py)
{
    float mag = sqrtf(lat_g * lat_g + lon_g * lon_g);
    if (mag > gg->max_g && mag > 0.0f) {
        float k = gg->max_g / mag;
        lat_g *= k;
        lon_g *= k;
    }
    *px = gg->cx + (int)lroundf(lat_g * gg->px_per_g);
    *py = gg->cy - (int)lroundf(lon_g * gg->px_per_g); /* invert: +g draws upward */
}

static void draw_background(gg_diagram_t *gg, uint16_t *fb)
{
    uint16_t ring_color = rgb565_blend(BG_R, BG_G, BG_B, RING_R, RING_G, RING_B, 160);
    for (int i = 1; i <= GG_NUM_RINGS; i++) {
        int r = (gg->outer_r * i) / GG_NUM_RINGS;
        fb_draw_circle(fb, gg->fb_w, gg->fb_h, gg->cx, gg->cy, r, ring_color);
    }
    fb_fill_rect(fb, gg->fb_w, gg->fb_h, gg->cx - gg->outer_r, gg->cy, gg->outer_r * 2, 1, ring_color);
    fb_fill_rect(fb, gg->fb_w, gg->fb_h, gg->cx, gg->cy - gg->outer_r, 1, gg->outer_r * 2, ring_color);
}

void gg_diagram_render(gg_diagram_t *gg, uint16_t *fb)
{
    draw_background(gg, fb);

    /* oldest first so the newest trail dot ends up drawn on top */
    for (int age = gg->count - 1; age >= 0; age--) {
        int idx = (gg->head - 1 - age + gg->trail_len) % gg->trail_len;
        int px, py;
        gg_to_px(gg, gg->lat_buf[idx], gg->lon_buf[idx], &px, &py);
        uint8_t alpha = (uint8_t)(180 - (age * 140) / (gg->trail_len > 1 ? gg->trail_len - 1 : 1));
        uint16_t color = rgb565_blend(BG_R, BG_G, BG_B, TRAIL_R, TRAIL_G, TRAIL_B, alpha);
        fb_fill_circle(fb, gg->fb_w, gg->fb_h, px, py, GG_DOT_R, color);
    }

    if (gg->count > 0) {
        int newest = (gg->head - 1 + gg->trail_len) % gg->trail_len;
        int px, py;
        gg_to_px(gg, gg->lat_buf[newest], gg->lon_buf[newest], &px, &py);
        fb_fill_circle(fb, gg->fb_w, gg->fb_h, px, py, GG_CUR_R + 1, rgb565(255, 255, 255));
        fb_fill_circle(fb, gg->fb_w, gg->fb_h, px, py, GG_CUR_R, rgb565(CUR_R, CUR_G, CUR_B));
    }
}

void gg_diagram_delete(gg_diagram_t *gg)
{
    if (!gg) return;
    free(gg->lat_buf);
    free(gg->lon_buf);
    free(gg);
}
