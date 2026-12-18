/** @file
 *  @brief Motion-aware Kalman filter for the Channel Sounding distance.
 *
 *  Plain C with no operating-system dependencies, so it can also be compiled and tested on a host. It is a
 *  direct port of the Python filter used for the offline analysis (not part of this repository).
 *
 *  State x = [range (m), range rate (m/s)], constant-velocity model, 2x2 covariance.
 *    predict  The process noise follows the Tag's motion, measured by the Tag's IMU: low while it
 *             is still, high while it moves.
 *    update   One distance measurement per CS result. The measurement noise grows with range
 *             (multipath gets worse) and while the Tag moves. A measurement that disagrees with the
 *             prediction is trusted less, and after CS_KF_RELOCK_N in a row the filter jumps to it.
 *    fade     After each update the speed estimate is multiplied by max(0, 1 - dt / CS_KF_V_TAU_S), so the
 *             range does not keep running past the Tag's real position when it stops.
 *    still    While the IMU says the Tag is still, a zero-velocity update pulls the rate to zero.
 *
 *  Motion level: max(std of |accel| / CS_KF_ACC_THRESH_G, rms of |gyro| / CS_KF_GYR_THRESH_DPS)
 *  over the last CS_KF_MOTION_WINDOW_MS, and the same over the last CS_KF_ATTACK_WINDOW_MS so that
 *  the start of a movement is seen at once. 1 or less is still, CS_KF_LEVEL_HI or more is moving.
 */

#ifndef CS_KALMAN_H_
#define CS_KALMAN_H_

#include <stdbool.h>
#include <stdint.h>

/* Tuned on recorded runs in the offline analysis. */
#define CS_KF_SIGMA_Z		0.10f	/* m, measurement noise at 0 m */
#define CS_KF_SIGMA_REL		0.07f	/* extra measurement noise per meter of range */
#define CS_KF_Z_MOVE_SCALE	1.0f	/* measurement noise multiplier while moving */
#define CS_KF_V_TAU_S		0.3f	/* s, time constant of the speed estimate fading (0 = off) */
#define CS_KF_Q_STILL		0.3f	/* process noise (m^2/s^3) while still */
#define CS_KF_Q_MOVE		2.0f	/* process noise (m^2/s^3) while moving */
#define CS_KF_SIGMA_V_STILL	0.03f	/* m/s, zero-velocity measurement noise */
#define CS_KF_ACC_THRESH_G	0.03f	/* accel activity (g) that counts as level 1 */
#define CS_KF_GYR_THRESH_DPS	15.0f	/* gyro activity (deg/s) that counts as level 1 */
#define CS_KF_LEVEL_HI		4.0f	/* level at which the Tag counts as fully moving */
#define CS_KF_MOTION_WINDOW_MS	500
#define CS_KF_ATTACK_WINDOW_MS	200
#define CS_KF_NIS_GATE		9.0f
#define CS_KF_RELOCK_N		4
#define CS_KF_MAX_GAP_S		5.0f	/* start over after this long without a result */

#define CS_KF_IMU_RING		32	/* IMU samples kept: 0.5 s at 50 Hz is 25 */

struct cs_kf {
	/* IMU activity, newest sample at (head - 1) */
	uint32_t imu_t_ms[CS_KF_IMU_RING];
	float imu_acc[CS_KF_IMU_RING];	/* |accel|, g */
	float imu_gyr[CS_KF_IMU_RING];	/* |gyro|, deg/s */
	uint8_t imu_head;
	uint8_t imu_count;
	/* Filter */
	float r, v;
	float p00, p01, p11;
	uint32_t t_ms;
	uint8_t rejects;
	uint8_t have_state;
};

#define CS_AVG_N 5	/* length of the plain moving average */

/** Plain moving average of the last CS_AVG_N values (fewer at the start). */
struct cs_avg {
	float buf[CS_AVG_N];
	uint8_t n;
	uint8_t head;
};

void cs_avg_reset(struct cs_avg *a);

/** Add a value and return the average of the last CS_AVG_N values. A non-finite value is ignored. */
float cs_avg_add(struct cs_avg *a, float v);

/** Forget everything. */
void cs_kf_reset(struct cs_kf *kf);

/** Add one IMU sample: |accel| in g, |gyro| in deg/s, arrival time in ms. */
void cs_kf_add_imu(struct cs_kf *kf, uint32_t t_ms, float acc_g, float gyr_dps);

/** Motion level now (see above). Without at least 3 recent IMU samples it is CS_KF_LEVEL_HI. */
float cs_kf_motion_level(const struct cs_kf *kf, uint32_t now_ms);

/**
 * Feed one distance measurement.
 *
 * @param t_ms Time of the measurement in ms (any clock that is also used for the IMU samples).
 * @param z    Distance in meters. A value that is not finite is ignored.
 *
 * @return Filtered distance in meters (never negative), or NAN before the first valid measurement.
 */
float cs_kf_update(struct cs_kf *kf, uint32_t t_ms, float z);

#endif /* CS_KALMAN_H_ */
