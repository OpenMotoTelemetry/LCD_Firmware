#ifndef DISPLAY_INIT_H
#define DISPLAY_INIT_H

#include "esp_lcd_panel_ops.h"

/* Brings up the SPI bus and ST7789 panel for the Waveshare
 * ESP32-S3-Touch-LCD-2.8. Pins below are confirmed from Waveshare's own
 * demo firmware (ESP32-S3-Touch-LCD-2.8-Demo/.../LCD_Driver/ST7789.h),
 * not guessed. Returns a panel handle -- push frames to it with
 * esp_lcd_panel_draw_bitmap(), no middleware involved. */
esp_lcd_panel_handle_t display_init(void);

#endif /* DISPLAY_INIT_H */
