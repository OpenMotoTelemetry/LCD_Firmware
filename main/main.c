#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_cache.h"

#include "display_init.h"
#include "framebuffer.h"
#include "gg_diagram.h"
#include "data_source.h"

/* Landscape: panel is native 240x320 portrait, rotated 90 deg via
 * esp_lcd_panel_swap_xy()/mirror() in display_init.c. */
#define SCREEN_W 320
#define SCREEN_H 240

static const char *TAG = "main";

static inline void fb_swap_bytes_inplace(uint16_t *fb, size_t pixel_count) {
    for (size_t i = 0; i < pixel_count; i++) {
        fb[i] = __builtin_bswap16(fb[i]);
    }
}


void app_main(void)
{
    esp_lcd_panel_handle_t panel = display_init();

    /* 240*320*2 = 150KB -- fits in internal SRAM, but this board has 8MB of
     * PSRAM, so use it and leave internal SRAM free for everything else. */
    uint16_t *framebuffer = heap_caps_malloc(
        SCREEN_W * SCREEN_H * sizeof(uint16_t),
        MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT | MALLOC_CAP_CACHE_ALIGNED
    );
    if (!framebuffer) {
        ESP_LOGE(TAG, "Failed to allocate framebuffer in PSRAM");
        return;
    }


    
    gg_diagram_t *gg = gg_diagram_create(SCREEN_W, SCREEN_H, 1.5f /* max g */, 40 /* trail length */);
    data_source_init();

    ESP_LOGI(TAG, "Starting render loop");



    while (1) {
        accel_sample_t s = data_source_read();
        gg_diagram_push_sample(gg, s.lateral_g, s.long_g);

        fb_clear(framebuffer, SCREEN_W, SCREEN_H, rgb565(30, 30, 30));
        gg_diagram_render(gg, framebuffer);

        fb_swap_bytes_inplace(framebuffer, SCREEN_W * SCREEN_H);
        esp_cache_msync(framebuffer,
                 SCREEN_W * SCREEN_H * sizeof(uint16_t),
                 ESP_CACHE_MSYNC_FLAG_DIR_C2M);
        esp_lcd_panel_draw_bitmap(panel, 0, 0, SCREEN_W, SCREEN_H, framebuffer);

        vTaskDelay(pdMS_TO_TICKS(33)); /* ~30 Hz -- plenty for accelerometer data */
    }
}
