#include "lean_angle_gauge.h"
#include "framebuffer.h"
#include "font.h"
#include <stdlib.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

#define TICKS_PER_SIDE   5   /* + center = 11 ticks total */
#define MINOR_TICK_LEN  10
#define MAJOR_TICK_LEN  16
#define PIVOT_DOT_R      4

#define ARC_R    120
#define ARC_G    120
#define ARC_B    120
#define NEEDLE_R 220
#define NEEDLE_G  30
#define NEEDLE_B  30

struct lean_gauge_t {
    int fb_w, fb_h;
    int pivot_x, pivot_y;
    float radius;
    float max_angle_deg;
    float angle_deg;
};

lean_gauge_t *lean_gauge_create(int fb_w, int fb_h, float max_angle_deg)
{
    lean_gauge_t *g = (lean_gauge_t *)malloc(sizeof(lean_gauge_t));
    if (!g) return NULL;

    g->fb_w = fb_w;
    g->fb_h = fb_h;
    g->max_angle_deg = max_angle_deg;
    g->angle_deg = 0.0f;

    int side_margin = 14;
    int vertical_margin = 12; /* breathing room at both the very top and bottom of the panel */

    g->pivot_x = fb_w / 2;

    /* Radius is whichever is smaller: what fits vertically in the panel,
     * or what keeps the +/-max_angle_deg endpoints inside the side margins.
     * In a wide-but-short panel (like this gauge's half of the hybrid
     * screen), width is usually the binding constraint. */
    float max_rad = max_angle_deg * FB_PI / 180.0f;
    float radius_by_height = (float)(fb_h - 2 * vertical_margin - PIVOT_DOT_R);
    float radius_by_width = (float)(fb_w / 2 - side_margin) / sinf(max_rad);
    g->radius = radius_by_height < radius_by_width ? radius_by_height : radius_by_width;

    /* Center the gauge's actual visual span (arc top down to the bottom of
     * the pivot dot) within the panel, rather than anchoring the pivot to
     * the bottom edge. Anchoring to the bottom left a large empty gap above
     * the arc whenever radius ended up width-constrained (the usual case
     * in a wide, short panel) -- this fixes that. */
    g->pivot_y = (int)lroundf(((float)fb_h + g->radius - PIVOT_DOT_R) / 2.0f);

    return g;
}

void lean_gauge_set_angle(lean_gauge_t *g, float angle_deg)
{
    if (angle_deg > g->max_angle_deg) angle_deg = g->max_angle_deg;
    if (angle_deg < -g->max_angle_deg) angle_deg = -g->max_angle_deg;
    g->angle_deg = angle_deg;
}

/* angle: 0 = straight up from pivot, + = clockwise (right) */
static void angle_to_point(lean_gauge_t *g, float angle_deg, float radius, int *x, int *y)
{
    float rad = angle_deg * FB_PI / 180.0f;
    *x = g->pivot_x + (int)lroundf(radius * sinf(rad));
    *y = g->pivot_y - (int)lroundf(radius * cosf(rad));
}

static void draw_angle_label(lean_gauge_t *g, uint16_t *fb, float angle_pos, int label_val, int scale)
{
    char buf[8];
    snprintf(buf, sizeof(buf), "%d", label_val);
    int lx, ly;
    angle_to_point(g, angle_pos, g->radius + 6, &lx, &ly);
    int tw = fb_text_width(scale, (int)strlen(buf));
    lx -= tw / 2;
    ly -= (5 * scale) / 2;
    fb_draw_text(fb, g->fb_w, g->fb_h, lx, ly, scale, rgb565(190, 190, 190), buf);
}

void lean_gauge_render(lean_gauge_t *g, uint16_t *fb)
{
    uint16_t arc_color = rgb565(ARC_R, ARC_G, ARC_B);

    /* protractor scale arc, spanning -max..+max around the pivot */
    fb_draw_arc(fb, g->fb_w, g->fb_h, g->pivot_x, g->pivot_y, (int)g->radius,
                -g->max_angle_deg, g->max_angle_deg, arc_color);

    /* tick marks every max_angle/TICKS_PER_SIDE degrees; center and the two
     * end-stops drawn longer, matching a typical protractor/gauge scale */
    float step = g->max_angle_deg / TICKS_PER_SIDE;
    for (int i = -TICKS_PER_SIDE; i <= TICKS_PER_SIDE; i++) {
        float a = step * (float)i;
        bool major = (i == 0) || (i == -TICKS_PER_SIDE) || (i == TICKS_PER_SIDE);
        float inner_r = g->radius - (major ? MAJOR_TICK_LEN : MINOR_TICK_LEN);
        int x0, y0, x1, y1;
        angle_to_point(g, a, inner_r, &x0, &y0);
        angle_to_point(g, a, g->radius, &x1, &y1);
        fb_draw_line(fb, g->fb_w, g->fb_h, x0, y0, x1, y1, arc_color);
    }

    /* labels at the scale bounds and center -- adaptive scale so it stays
     * legible when squeezed into a smaller hybrid panel */
    int label_scale = (g->radius >= 90) ? 2 : 1;
    draw_angle_label(g, fb, -g->max_angle_deg, -(int)g->max_angle_deg, label_scale);
    draw_angle_label(g, fb, 0.0f, 0, label_scale);
    draw_angle_label(g, fb, g->max_angle_deg, (int)g->max_angle_deg, label_scale);

    /* needle: three parallel 1px lines for a bit of visual weight */
    uint16_t needle_color = rgb565(NEEDLE_R, NEEDLE_G, NEEDLE_B);
    int nx, ny;
    angle_to_point(g, g->angle_deg, g->radius - 6, &nx, &ny);
    fb_draw_line(fb, g->fb_w, g->fb_h, g->pivot_x - 1, g->pivot_y, nx - 1, ny, needle_color);
    fb_draw_line(fb, g->fb_w, g->fb_h, g->pivot_x,     g->pivot_y, nx,     ny, needle_color);
    fb_draw_line(fb, g->fb_w, g->fb_h, g->pivot_x + 1, g->pivot_y, nx + 1, ny, needle_color);

    fb_fill_circle(fb, g->fb_w, g->fb_h, g->pivot_x, g->pivot_y, PIVOT_DOT_R, needle_color);
}

void lean_gauge_delete(lean_gauge_t *g)
{
    free(g);
}
