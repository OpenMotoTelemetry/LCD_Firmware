#ifndef LEAN_ANGLE_GAUGE_H
#define LEAN_ANGLE_GAUGE_H

#include <stdint.h>

/*
 * Protractor-style lean-angle gauge drawn directly into a caller-owned
 * RGB565 framebuffer. Same shared-code pattern as gg_diagram.h: portable
 * between the desktop simulator and firmware, no middleware.
 *
 * Convention: 0 deg = upright, + = leaned right, - = leaned left.
 */

typedef struct lean_gauge_t lean_gauge_t;

/* fb_w/fb_h      - framebuffer dimensions this instance draws into
 * max_angle_deg  - full-scale angle at each end of the scale (e.g. 65) */
lean_gauge_t *lean_gauge_create(int fb_w, int fb_h, float max_angle_deg);

/* Sets the current needle angle. Values beyond +/-max_angle_deg are clamped. */
void lean_gauge_set_angle(lean_gauge_t *gauge, float angle_deg);

/* Draws the protractor scale + needle into `fb` (fb_w * fb_h RGB565 pixels).
 * Does NOT clear the rest of the screen -- call fb_clear() first. */
void lean_gauge_render(lean_gauge_t *gauge, uint16_t *fb);

void lean_gauge_delete(lean_gauge_t *gauge);

#endif /* LEAN_ANGLE_GAUGE_H */
