#ifndef IMU_QMI8658_H
#define IMU_QMI8658_H

/* Owns the I2C bus and the onboard QMI8658 6-axis IMU. Both
 * data_source_esp32.c (accel only, for the G-G diagram) and
 * lean_data_source_esp32.c (accel+gyro fused, for lean angle) read through
 * this one module instead of each independently owning the I2C bus -- it's
 * the same physical sensor underneath both, so a single init/read path
 * avoids double-initializing the bus or fighting over its configuration. */

typedef struct {
    float ax_g, ay_g, az_g;       /* +/-8g full scale (set in CTRL2) */
    float gx_dps, gy_dps, gz_dps; /* +/-1024 deg/s full scale (set in CTRL3) */
} imu_raw_sample_t;

/* Safe to call from multiple places (both data sources call this in their
 * own _init()) -- only actually touches hardware on the first call. */
void imu_qmi8658_init(void);

/* Returns an all-zero sample if the sensor isn't responding or hasn't been
 * initialized -- callers don't need to separately track "is it working". */
imu_raw_sample_t imu_qmi8658_read(void);

#endif /* IMU_QMI8658_H */
