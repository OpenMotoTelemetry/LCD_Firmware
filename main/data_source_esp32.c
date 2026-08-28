#include "data_source.h"
#include "driver/i2c.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"

/* Onboard QMI8658 6-axis IMU, shared I2C bus per Waveshare's pinout docs
 * for the ESP32-S3-Touch-LCD-2.8. This bus is also used internally by the
 * touch controller and RTC -- if you add drivers for those, share this
 * same i2c_driver_install() call rather than initializing the bus twice. */
#define I2C_PORT       I2C_NUM_0
#define I2C_SDA_PIN    11
#define I2C_SCL_PIN    10
#define I2C_FREQ_HZ    400000

/* QMI8658 can sit at either address depending on the AD0/SDO strap;
 * we probe both at init. Register map confirmed against the QMI8658
 * datasheet (QST Corp, Doc# 13-52-25 / 13-52-27). */
#define QMI8658_ADDR_A      0x6B
#define QMI8658_ADDR_B      0x6A
#define QMI8658_REG_WHO_AM_I 0x00
#define QMI8658_REG_CTRL1    0x02
#define QMI8658_REG_CTRL2    0x03
#define QMI8658_REG_CTRL7    0x08
#define QMI8658_REG_AX_L     0x35
#define QMI8658_EXPECTED_ID  0x05

static const char *TAG = "data_source_esp32";
static uint8_t s_addr = QMI8658_ADDR_A;
static bool s_ok = false;

static esp_err_t qmi_write_reg(uint8_t reg, uint8_t val)
{
    uint8_t buf[2] = { reg, val };
    return i2c_master_write_to_device(I2C_PORT, s_addr, buf, sizeof(buf), pdMS_TO_TICKS(100));
}

static esp_err_t qmi_read_regs(uint8_t reg, uint8_t *data, size_t len)
{
    return i2c_master_write_read_device(I2C_PORT, s_addr, &reg, 1, data, len, pdMS_TO_TICKS(100));
}

void data_source_init(void)
{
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
    qmi_write_reg(QMI8658_REG_CTRL2, 0x23); /* accel: +/-8g full scale, 1000 Hz ODR */
    qmi_write_reg(QMI8658_REG_CTRL7, 0x03); /* enable sensor block + accelerometer (gyro left off) */
}

accel_sample_t data_source_read(void)
{
    accel_sample_t s = { 0 };
    if (!s_ok) return s;

    uint8_t raw[6];
    if (qmi_read_regs(QMI8658_REG_AX_L, raw, sizeof(raw)) != ESP_OK) {
        return s; /* on I2C error, report zero g rather than garbage */
    }

    int16_t ax = (int16_t)((raw[1] << 8) | raw[0]);
    int16_t ay = (int16_t)((raw[3] << 8) | raw[2]);
    /* az at raw[4..5] -- unused for a 2D lateral/longitudinal G-G diagram */

    const float g_per_lsb = 8.0f / 32768.0f; /* matches +/-8g full scale set above */

    /* !!! Axis mapping depends on how you mount the board in the vehicle.
     * These are a starting guess (board flat, USB-C pointing rearward) --
     * verify by watching the live diagram during a real turn/stop and
     * swap/negate lateral_g / long_g below until it matches reality. */
    s.lateral_g = ax * g_per_lsb;
    s.long_g    = ay * g_per_lsb;
    return s;
}
