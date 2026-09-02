#include "lean_data_source.h"
#include "imu_qmi8658.h"
#include "esp_timer.h"
#include <math.h>
#include <stdbool.h>

/* Real lean angle needs sensor fusion, not just a raw accelerometer
 * reading. Mid-corner, gravity and centripetal force combine so the
 * accelerometer alone reads close to "straight down relative to the bike"
 * even at extreme lean -- it physically can't tell "leaned over
 * correctly" from "upright, IMU tilted." This is a complementary filter:
 * integrate the gyro's roll rate for fast, short-term response, and
 * slowly correct against the accelerometer's tilt estimate to cancel the
 * gyro's long-term drift.
 *
 * !!! Which physical axis is "roll" depends on mount orientation, same
 * caveat as the G-G diagram's axis mapping in data_source_esp32.c. This
 * assumes the accelerometer's X axis is lateral and Z is vertical (so
 * roll = atan2(ax, az)), and that the gyro's Y axis reports rotation rate
 * about that same physical roll axis. Verify and adjust once mounted --
 * watch this gauge during a real, controlled lean and correct the sign/
 * axis choice if it doesn't match. */

#define ROLL_PI 3.14159265358979323846f
#define COMPLEMENTARY_ALPHA 0.98f /* trust the gyro short-term, accel long-term; needs real-world tuning */

static float s_roll_deg = 0.0f;
static int64_t s_last_read_us = 0;
static bool s_first_read = true;

void lean_data_source_init(void)
{
    imu_qmi8658_init(); /* idempotent -- data_source_init() likely already called this */
    s_first_read = true;
    s_last_read_us = 0;
}

lean_sample_t lean_data_source_read(void)
{
    imu_raw_sample_t r = imu_qmi8658_read();
    float roll_accel_deg = atan2f(r.ax_g, r.az_g) * 180.0f / ROLL_PI;

    int64_t now_us = esp_timer_get_time();
    if (s_first_read) {
        s_roll_deg = roll_accel_deg; /* seed from the accel estimate rather than assuming upright at boot */
        s_first_read = false;
    } else {
        float dt = (float)(now_us - s_last_read_us) / 1000000.0f;
        if (dt > 0.0f && dt < 0.5f) { /* guard against a stalled/first-call dt */
            float gyro_integrated = s_roll_deg + r.gy_dps * dt;
            s_roll_deg = COMPLEMENTARY_ALPHA * gyro_integrated + (1.0f - COMPLEMENTARY_ALPHA) * roll_accel_deg;
        }
    }
    s_last_read_us = now_us;

    lean_sample_t s = { .lean_deg = s_roll_deg };
    return s;
}
