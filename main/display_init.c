#include "display_init.h"
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_log.h"

static const char *TAG = "display_init";

/* Confirmed pin assignments for the Waveshare ESP32-S3-Touch-LCD-2.8
 * (ST7789, 240x320), taken from Waveshare's own demo source
 * (main/LCD_Driver/ST7789.h in their ESP-IDF demo package). */
#define PIN_LCD_MOSI     45
#define PIN_LCD_SCLK     40
#define PIN_LCD_CS       42
#define PIN_LCD_DC       41
#define PIN_LCD_RST      39
#define PIN_LCD_BL       5
#define PIN_LCD_MISO    -1  /* not used, write-only display */

/* Panel's native orientation is 240x320 portrait; these reflect the logical
 * landscape resolution after the swap_xy/mirror rotation applied below. */
#define LCD_H_RES        320
#define LCD_V_RES         240
#define LCD_SPI_HOST      SPI3_HOST   /* matches Waveshare's LCD_HOST = SPI3_HOST */
#define LCD_PIXEL_CLOCK_HZ (80 * 1000 * 1000)

esp_lcd_panel_handle_t display_init(void)
{
    ESP_LOGI(TAG, "Configuring SPI bus");
    spi_bus_config_t buscfg = {
        .sclk_io_num = PIN_LCD_SCLK,
        .mosi_io_num = PIN_LCD_MOSI,
        .miso_io_num = PIN_LCD_MISO,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = LCD_H_RES * 60 * sizeof(uint16_t),
    };
    ESP_ERROR_CHECK(spi_bus_initialize(LCD_SPI_HOST, &buscfg, SPI_DMA_CH_AUTO));

    ESP_LOGI(TAG, "Installing panel IO");
    esp_lcd_panel_io_handle_t io_handle = NULL;
    esp_lcd_panel_io_spi_config_t io_config = {
        .cs_gpio_num = PIN_LCD_CS,
        .dc_gpio_num = PIN_LCD_DC,
        .spi_mode = 0,
        .pclk_hz = LCD_PIXEL_CLOCK_HZ,
        .trans_queue_depth = 10,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)LCD_SPI_HOST, &io_config, &io_handle));

    ESP_LOGI(TAG, "Installing ST7789 panel driver (built into esp_lcd, no extra component needed)");
    esp_lcd_panel_handle_t panel_handle = NULL;
    esp_lcd_panel_dev_config_t panel_config = {
        .reset_gpio_num = PIN_LCD_RST,
        .bits_per_pixel = 16,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_st7789(io_handle, &panel_config, &panel_handle));

    ESP_ERROR_CHECK(esp_lcd_panel_reset(panel_handle));
    ESP_ERROR_CHECK(esp_lcd_panel_init(panel_handle));
    ESP_ERROR_CHECK(esp_lcd_panel_invert_color(panel_handle, true)); /* standard for this ST7789 module */

    /* Rotate 90 deg to landscape. NOT verified on real hardware -- if the
     * image comes up mirrored or upside-down, try flipping the two mirror_x
     * argument (last two args) to (false, true) instead. */
    ESP_ERROR_CHECK(esp_lcd_panel_swap_xy(panel_handle, true));
    ESP_ERROR_CHECK(esp_lcd_panel_mirror(panel_handle, true, false));

    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel_handle, true));

    gpio_set_direction(PIN_LCD_BL, GPIO_MODE_OUTPUT);
    gpio_set_level(PIN_LCD_BL, 1);

    return panel_handle;
}
