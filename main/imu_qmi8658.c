#include "imu_qmi8658.h"
#include "driver/i2c.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include <stdbool.h>

/* Onboard QMI8658, shared I2C bus per Waveshare's pinout docs for the
 * ESP32-S3-Touch-LCD-2.8. This bus is also used internally by the touch
 * controller and RTC -- if you add drivers for those, share this same
 * i2c_driver_install() call rather than initializing the bus twice. */
#define I2C_PORT       I2C_NUM_0
#define I2C_SDA_PIN    11
#define I2C_SCL_PIN    10
#define I2C_FREQ_HZ    400000

/* QMI8658 can sit at either address depending on the AD0/SDO strap; we
 * probe both at init. Register map cross-referenced against the QMI8658
 * datasheet and a known-working config for the same chip on a related
 * Waveshare board -- same level of "sourced, not build-tested on this
 * exact unit" as the rest of this firmware. */
#define QMI8658_ADDR_A       0x6B
#define QMI8658_ADDR_B       0x6A
#define QMI8658_REG_WHO_AM_I 0x00
#define QMI8658_REG_CTRL1    0x02
#define QMI8658_REG_CTRL2    0x03
#define QMI8658_REG_CTRL3    0x04
#define QMI8658_REG_CTRL7    0x08
#define QMI8658_REG_AX_L     0x35
#define QMI8658_EXPECTED_ID  0x05

static const char *TAG = "imu_qmi8658";
static uint8_t s_addr = QMI8658_ADDR_A;
static bool s_ok = false;
static bool s_initialized = false;

static esp_err_t qmi_write_reg(uint8_t reg, uint8_t val)
{
    uint8_t buf[2] = { reg, val };
    return i2c_master_write_to_device(I2C_PORT, s_addr, buf, sizeof(buf), pdMS_TO_TICKS(100));
}

static esp_err_t qmi_read_regs(uint8_t reg, uint8_t *data, size_t len)
{
    return i2c_master_write_read_device(I2C_PORT, s_addr, &reg, 1, data, len, pdMS_TO_TICKS(100));
}

void imu_qmi8658_init(void)
{
    if (s_initialized) return; /* idempotent -- both data sources call this independently */
    s_initialized = true;

    i2c_config_t conf = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = I2C_SDA_PIN,
        .scl_io_num = I2C_SCL_PIN,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = I2C_FREQ_HZ,
    };
    ESP_ERROR_CHECK(i2c_param_config(I2C_PORT, &conf));
    ESP_ERROR_CHECK(i2c_driver_install(I2C_PORT, conf.mode, 0, 0, 0));

    uint8_t who = 0;
    esp_err_t err = qmi_read_regs(QMI8658_REG_WHO_AM_I, &who, 1);
    if (err != ESP_OK || who != QMI8658_EXPECTED_ID) {
        s_addr = QMI8658_ADDR_B;
        err = qmi_read_regs(QMI8658_REG_WHO_AM_I, &who, 1);
    }

    if (err == ESP_OK && who == QMI8658_EXPECTED_ID) {
        s_ok = true;
        ESP_LOGI(TAG, "QMI8658 found at 0x%02X (WHO_AM_I=0x%02X)", s_addr, who);
    } else {
        ESP_LOGE(TAG, "QMI8658 not responding on either address (last WHO_AM_I=0x%02X, err=%s)",
                 who, esp_err_to_name(err));
        return;
    }

    qmi_write_reg(QMI8658_REG_CTRL1, 0x60); /* auto-increment addressing on */
    qmi_write_reg(QMI8658_REG_CTRL2, 0x23); /* accel: +/-8g, 1000 Hz ODR */
    qmi_write_reg(QMI8658_REG_CTRL3, 0x63); /* gyro: +/-1024 dps, 1000 Hz ODR -- matched to accel's
                                                ODR since the lean-angle complementary filter assumes
                                                both channels update together */
    qmi_write_reg(QMI8658_REG_CTRL7, 0x07); /* enable sensor block + accelerometer + gyro */
}

imu_raw_sample_t imu_qmi8658_read(void)
{
    imu_raw_sample_t s = { 0 };
    if (!s_ok) return s;

    uint8_t raw[12]; /* AX_L..AZ_H (6 bytes) then GX_L..GZ_H (6 bytes), auto-incremented */
    if (qmi_read_regs(QMI8658_REG_AX_L, raw, sizeof(raw)) != ESP_OK) {
        return s;
    }

    int16_t ax = (int16_t)((raw[1] << 8) | raw[0]);
    int16_t ay = (int16_t)((raw[3] << 8) | raw[2]);
    int16_t az = (int16_t)((raw[5] << 8) | raw[4]);
    int16_t gx = (int16_t)((raw[7] << 8) | raw[6]);
    int16_t gy = (int16_t)((raw[9] << 8) | raw[8]);
    int16_t gz = (int16_t)((raw[11] << 8) | raw[10]);

    const float g_per_lsb   = 8.0f / 32768.0f;    /* matches +/-8g in CTRL2 */
    const float dps_per_lsb = 1024.0f / 32768.0f; /* matches +/-1024dps in CTRL3 */

    s.ax_g = ax * g_per_lsb;
    s.ay_g = ay * g_per_lsb;
    s.az_g = az * g_per_lsb;
    s.gx_dps = gx * dps_per_lsb;
    s.gy_dps = gy * dps_per_lsb;
    s.gz_dps = gz * dps_per_lsb;
    return s;
}
