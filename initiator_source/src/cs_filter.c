#include <math.h>

#include <zephyr/kernel.h>
#include <zephyr/spinlock.h>

#include "cs_filter.h"
#include "cs_kalman.h"

#if defined(CONFIG_CS_FILTER)

/* The IMU samples arrive on the Bluetooth thread and the distances on the main thread. */
static struct cs_kf kf;
static struct k_spinlock lock;
static struct cs_avg avg;
static bool imu_seen;

void cs_filter_reset(void)
{
	K_SPINLOCK(&lock) {
		cs_kf_reset(&kf);
		cs_avg_reset(&avg);
		imu_seen = false;
	}
}

void cs_filter_imu_sample(const int16_t acc_mg[3], const int16_t gyr_dps10[3])
{
	float ax = acc_mg[0], ay = acc_mg[1], az = acc_mg[2];
	float gx = gyr_dps10[0], gy = gyr_dps10[1], gz = gyr_dps10[2];
	float acc_g = sqrtf(ax * ax + ay * ay + az * az) / 1000.0f;
	float gyr_dps = sqrtf(gx * gx + gy * gy + gz * gz) / 10.0f;
	uint32_t now = k_uptime_get_32();

	K_SPINLOCK(&lock) {
		cs_kf_add_imu(&kf, now, acc_g, gyr_dps);
		imu_seen = true;
	}
}

void cs_filter_update(float distance_m, float *filtered, float *avg5)
{
	uint32_t now = k_uptime_get_32();

	*filtered = distance_m;
	K_SPINLOCK(&lock) {
		*avg5 = cs_avg_add(&avg, distance_m);
		if (imu_seen) {
			*filtered = cs_kf_update(&kf, now, distance_m);
		}
	}
}

/* A new connection has a new clock for the Tag and no history. */
static int cs_filter_init(void)
{
	cs_kf_reset(&kf);
	cs_avg_reset(&avg);
	return 0;
}
SYS_INIT(cs_filter_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);

#endif /* CONFIG_CS_FILTER */
