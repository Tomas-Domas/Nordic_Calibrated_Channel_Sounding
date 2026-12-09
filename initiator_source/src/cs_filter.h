/** @file
 *  @brief Zephyr glue around the Kalman filter in cs_kalman.c.
 *
 *  The IMU client feeds it every IMU sample; the main thread passes each calibrated distance
 *  through it. With no IMU data (a stock reflector) the filter does nothing and the distance is
 *  returned unchanged, because the filter's tuning depends on knowing when the Tag moves.
 */

#ifndef CS_FILTER_H_
#define CS_FILTER_H_

#include <stdint.h>

#if defined(CONFIG_CS_FILTER)

/** Forget the filter state. Call when a connection starts or ends. */
void cs_filter_reset(void);

/** One IMU sample, as received: acceleration in milli-g, angular rate in 0.1 deg/s. */
void cs_filter_imu_sample(const int16_t acc_mg[3], const int16_t gyr_dps10[3]);

/**
 * Process one calibrated distance in meters.
 *
 * @param filtered Kalman-filtered distance. Equal to the input while there is no IMU data.
 * @param avg5     Plain average of the last 5 distances.
 */
void cs_filter_update(float distance_m, float *filtered, float *avg5);

#else

static inline void cs_filter_reset(void) {}
static inline void cs_filter_imu_sample(const int16_t acc_mg[3], const int16_t gyr_dps10[3])
{
	(void)acc_mg;
	(void)gyr_dps10;
}
static inline void cs_filter_update(float distance_m, float *filtered, float *avg5)
{
	*filtered = distance_m;
	*avg5 = distance_m;
}

#endif

#endif /* CS_FILTER_H_ */
