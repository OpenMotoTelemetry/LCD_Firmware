#include "data_source.h"
#include "imu_qmi8658.h"

/* !!! Axis mapping depends on how you mount the board in the vehicle.
 * These are a starting guess (board flat, USB-C pointing rearward) --
 * verify by watching the live diagram during a real turn/stop and
 * swap/negate lateral_g / long_g below until it matches reality. */

void data_source_init(void)
{
    imu_qmi8658_init();
}

accel_sample_t data_source_read(void)
{
    imu_raw_sample_t r = imu_qmi8658_read();
    accel_sample_t s;
    s.lateral_g = r.ax_g;
    s.long_g    = r.ay_g;
    return s;
}
