#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_cache.h"
#include <string.h>
#include <stdio.h>
#include <inttypes.h>

#include "display_init.h"
#include "framebuffer.h"
#include "font.h"
#include "gg_diagram.h"
#include "data_source.h"
#include "lean_angle_gauge.h"
#include "lean_data_source.h"

#define SCREEN_W 320
#define SCREEN_H 240

/* Same layout as the hybrid simulator: timer strip on top, G-G diagram and
 * lean gauge side by side below it. */
#define TIMER_STRIP_H 34
#define PANEL_Y       TIMER_STRIP_H
#define PANEL_H       (SCREEN_H - TIMER_STRIP_H)
#define PANEL_W       (SCREEN_W / 2)

/* Matches gg_diagram.c's internal trail-blend background assumption --
 * see the hybrid sim's README note on this. */
#define BG_R 30
#define BG_G 30
#define BG_B 30

static const char *TAG = "main";

/* Free-running elapsed-time stopwatch, same H:mm:ss:ms format as the
 * simulator. Starts counting from boot -- start/stop/lap-split behavior
 * for real track telemetry would replace this later. */
static void format_timer(uint32_t elapsed_ms, char *buf, size_t buf_size)
{
    uint32_t ms = elapsed_ms % 1000;
    uint32_t total_s = elapsed_ms / 1000;
    uint32_t s = total_s % 60;
    uint32_t total_m = total_s / 60;
    uint32_t m = total_m % 60;
    uint32_t h = total_m / 60;
    snprintf(buf, buf_size, "%" PRIu32 ":%02" PRIu32 ":%02" PRIu32 ":%03" PRIu32, h, m, s, ms);
}

void app_main(void)
{
    esp_lcd_panel_handle_t panel = display_init();

    /* All three buffers in PSRAM: 320x240 (150KB) + two 160x206 panels
     * (~65KB each) = ~280KB total, comfortably inside the board's 8MB, and
     * leaves internal SRAM free for everything else. */
    /* framebuffer alone goes through esp_cache_msync(), which requires both
     * its address and size to be aligned to the data cache line size --
     * plain heap_caps_malloc doesn't guarantee that for PSRAM. */
    uint16_t *framebuffer = heap_caps_aligned_alloc(CONFIG_ESP32S3_DATA_CACHE_LINE_SIZE, SCREEN_W * SCREEN_H * sizeof(uint16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    uint16_t *gg_panel_buf = heap_caps_malloc(PANEL_W * PANEL_H * sizeof(uint16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    uint16_t *lean_panel_buf = heap_caps_malloc(PANEL_W * PANEL_H * sizeof(uint16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!framebuffer || !gg_panel_buf || !lean_panel_buf) {
        ESP_LOGE(TAG, "Failed to allocate framebuffers in PSRAM");
        return;
    }

    gg_diagram_t *gg = gg_diagram_create(PANEL_W, PANEL_H, 1.5f /* max g */, 40 /* trail length */);
    lean_gauge_t *lean = lean_gauge_create(PANEL_W, PANEL_H, 65.0f /* max lean deg */);
    data_source_init();
    lean_data_source_init();

    int64_t start_us = esp_timer_get_time();

    ESP_LOGI(TAG, "Starting hybrid render loop");

    while (1) {
        accel_sample_t a = data_source_read();
        gg_diagram_push_sample(gg, a.lateral_g, a.long_g);

        lean_sample_t l = lean_data_source_read();
        lean_gauge_set_angle(lean, l.lean_deg);

        fb_clear(gg_panel_buf, PANEL_W, PANEL_H, rgb565(BG_R, BG_G, BG_B));
        gg_diagram_render(gg, gg_panel_buf);

        fb_clear(lean_panel_buf, PANEL_W, PANEL_H, rgb565(BG_R, BG_G, BG_B));
        lean_gauge_render(lean, lean_panel_buf);

        fb_clear(framebuffer, SCREEN_W, SCREEN_H, rgb565(BG_R, BG_G, BG_B));
        fb_blit(framebuffer, SCREEN_W, SCREEN_H, 0, PANEL_Y, gg_panel_buf, PANEL_W, PANEL_H);
        fb_blit(framebuffer, SCREEN_W, SCREEN_H, PANEL_W, PANEL_Y, lean_panel_buf, PANEL_W, PANEL_H);

        uint16_t divider = rgb565(70, 70, 70);
        fb_fill_rect(framebuffer, SCREEN_W, SCREEN_H, 0, TIMER_STRIP_H, SCREEN_W, 1, divider);
        fb_fill_rect(framebuffer, SCREEN_W, SCREEN_H, PANEL_W, TIMER_STRIP_H, 1, PANEL_H, divider);

        char timer_buf[16];
        uint32_t elapsed_ms = (uint32_t)((esp_timer_get_time() - start_us) / 1000);
        format_timer(elapsed_ms, timer_buf, sizeof(timer_buf));
        int scale = 3;
        int text_w = fb_text_width(scale, (int)strlen(timer_buf));
        int text_x = (SCREEN_W - text_w) / 2;
        int text_y = (TIMER_STRIP_H - 5 * scale) / 2;
        fb_draw_text(framebuffer, SCREEN_W, SCREEN_H, text_x, text_y, scale, rgb565(255, 255, 255), timer_buf);

        fb_swap_bytes_inplace(framebuffer, SCREEN_W * SCREEN_H);
        esp_cache_msync(framebuffer, SCREEN_W * SCREEN_H * sizeof(uint16_t),
                         ESP_CACHE_MSYNC_FLAG_DIR_C2M); /* flush CPU cache -> PSRAM before DMA reads it */
        esp_lcd_panel_draw_bitmap(panel, 0, 0, SCREEN_W, SCREEN_H, framebuffer);

        vTaskDelay(pdMS_TO_TICKS(33)); /* ~30 Hz */
    }
}
