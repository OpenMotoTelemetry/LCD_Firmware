#ifndef GG_DIAGRAM_H
#define GG_DIAGRAM_H

#include <stdint.h>

/*
 * G-G diagram ("friction circle") drawn directly into a caller-owned RGB565
 * framebuffer -- no middleware, matches the raw-pixel architecture in the
 * project brief. Same file compiles unchanged for the desktop simulator and
 * the ESP32-S3 firmware; only the code that gets the finished buffer onto
 * a screen (SDL texture vs esp_lcd_panel_draw_bitmap) differs per target.
 *
 * Convention:
 *   lateral_g -> horizontal axis, + = right-hand cornering load
 *   long_g    -> vertical axis,   + = accelerating (drawn up), - = braking (drawn down)
 */

typedef struct gg_diagram_t gg_diagram_t;

/* fb_w/fb_h  - dimensions of the framebuffer this instance will draw into
 * max_g      - g value represented by the outermost ring (full-scale)
 * trail_len  - number of past samples kept as a fading trail (e.g. 40) */
gg_diagram_t *gg_diagram_create(int fb_w, int fb_h, float max_g, int trail_len);

/* Feed one new accelerometer sample. Call at your sampling rate (e.g. 20-50 Hz). */
void gg_diagram_push_sample(gg_diagram_t *gg, float lateral_g, float long_g);

/* Clears the trail history (e.g. wire this to a touch event). */
void gg_diagram_reset(gg_diagram_t *gg);

/* Draws the current state (background rings + crosshair + trail + current
 * point) into `fb`, which must be fb_w * fb_h uint16_t RGB565 pixels.
 * Call once per rendered frame. This does NOT clear the rest of the screen --
 * call fb_clear() yourself first if the widget doesn't cover the full buffer. */
void gg_diagram_render(gg_diagram_t *gg, uint16_t *fb);

void gg_diagram_delete(gg_diagram_t *gg);

#endif /* GG_DIAGRAM_H */
