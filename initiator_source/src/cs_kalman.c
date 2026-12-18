#include "cs_kalman.h"

#include <math.h>
#include <string.h>

static float clampf(float x, float lo, float hi)
{
	return x < lo ? lo : (x > hi ? hi : x);
}

void cs_kf_reset(struct cs_kf *kf)
{
	memset(kf, 0, sizeof(*kf));
	kf->r = NAN;
}

void cs_avg_reset(struct cs_avg *a)
{
	memset(a, 0, sizeof(*a));
}

float cs_avg_add(struct cs_avg *a, float v)
{
	if (isfinite(v)) {
		a->buf[a->head] = v;
		a->head = (a->head + 1) % CS_AVG_N;
		if (a->n < CS_AVG_N) {
			a->n++;
		}
	}
	if (a->n == 0) {
		return NAN;
	}

	float sum = 0.0f;

	for (int i = 0; i < a->n; i++) {
		sum += a->buf[(a->head - 1 - i + 2 * CS_AVG_N) % CS_AVG_N];
	}
	return sum / a->n;
}

void cs_kf_add_imu(struct cs_kf *kf, uint32_t t_ms, float acc_g, float gyr_dps)
{
	kf->imu_t_ms[kf->imu_head] = t_ms;
	kf->imu_acc[kf->imu_head] = acc_g;
	kf->imu_gyr[kf->imu_head] = gyr_dps;
	kf->imu_head = (kf->imu_head + 1) % CS_KF_IMU_RING;
	if (kf->imu_count < CS_KF_IMU_RING) {
		kf->imu_count++;
	}
}

/* Activity level of the samples that arrived within window_ms before now. Returns false when
 * there are fewer than 3 of them.
 */
static bool window_level(const struct cs_kf *kf, uint32_t now_ms, uint32_t window_ms, float *out)
{
	int idx[CS_KF_IMU_RING];
	int n = 0;

	for (int k = 0; k < kf->imu_count; k++) {
		int i = (kf->imu_head - 1 - k + 2 * CS_KF_IMU_RING) % CS_KF_IMU_RING;
		int32_t age = (int32_t)(now_ms - kf->imu_t_ms[i]);

		if (age > (int32_t)window_ms) {
			break;	/* older samples are all older still */
		}
		idx[n++] = i;
	}
	if (n < 3) {
		return false;
	}

	float mean = 0.0f, gyr2 = 0.0f;

	for (int k = 0; k < n; k++) {
		mean += kf->imu_acc[idx[k]];
		gyr2 += kf->imu_gyr[idx[k]] * kf->imu_gyr[idx[k]];
	}
	mean /= n;

	float var = 0.0f;

	for (int k = 0; k < n; k++) {
		float d = kf->imu_acc[idx[k]] - mean;

		var += d * d;
	}
	float acc_act = sqrtf(var / n);
	float gyr_act = sqrtf(gyr2 / n);
	float a = acc_act / CS_KF_ACC_THRESH_G, g = gyr_act / CS_KF_GYR_THRESH_DPS;

	*out = a > g ? a : g;
	return true;
}

float cs_kf_motion_level(const struct cs_kf *kf, uint32_t now_ms)
{
	float level, fast;

	if (!window_level(kf, now_ms, CS_KF_MOTION_WINDOW_MS, &level)) {
		return CS_KF_LEVEL_HI;
	}
	if (window_level(kf, now_ms, CS_KF_ATTACK_WINDOW_MS, &fast) && fast > level) {
		level = fast;
	}
	return level;
}

static void start_at(struct cs_kf *kf, uint32_t t_ms, float z)
{
	kf->r = z;
	kf->v = 0.0f;
	kf->p00 = CS_KF_SIGMA_Z * CS_KF_SIGMA_Z;
	kf->p01 = 0.0f;
	kf->p11 = 1.0f;
	kf->t_ms = t_ms;
	kf->rejects = 0;
	kf->have_state = 1;
}

float cs_kf_update(struct cs_kf *kf, uint32_t t_ms, float z)
{
	if (!isfinite(z)) {
		return kf->have_state ? fmaxf(kf->r, 0.0f) : NAN;
	}

	float level = cs_kf_motion_level(kf, t_ms);
	float dt = (float)(int32_t)(t_ms - kf->t_ms) / 1000.0f;

	if (!kf->have_state || dt > CS_KF_MAX_GAP_S) {
		start_at(kf, t_ms, z);
		return fmaxf(z, 0.0f);
	}
	if (dt < 1e-3f) {
		dt = 1e-3f;
	}
	kf->t_ms = t_ms;

	float f = clampf((level - 1.0f) / (CS_KF_LEVEL_HI - 1.0f), 0.0f, 1.0f);
	float q = CS_KF_Q_STILL + f * (CS_KF_Q_MOVE - CS_KF_Q_STILL);

	/* predict */
	kf->r += kf->v * dt;
	float p00 = kf->p00 + 2.0f * dt * kf->p01 + dt * dt * kf->p11 + q * dt * dt * dt / 3.0f;
	float p01 = kf->p01 + dt * kf->p11 + q * dt * dt / 2.0f;
	float p11 = kf->p11 + q * dt;

	/* update, with innovation gating. Measurements are worse at long range and while moving. */
	float sig = (CS_KF_SIGMA_Z + CS_KF_SIGMA_REL * fmaxf(kf->r, 0.0f)) *
		    (1.0f + (CS_KF_Z_MOVE_SCALE - 1.0f) * f);
	float r_meas = sig * sig;
	float innov = z - kf->r;
	float s = p00 + r_meas;
	float nis = innov * innov / s;

	if (nis > CS_KF_NIS_GATE) {
		if (++kf->rejects >= CS_KF_RELOCK_N) {	/* it really moved: start over from here */
			start_at(kf, t_ms, z);
			return fmaxf(z, 0.0f);
		}
		r_meas *= nis / CS_KF_NIS_GATE;
		s = p00 + r_meas;
	} else {
		kf->rejects = 0;
	}
	float k0 = p00 / s, k1 = p01 / s;

	kf->r += k0 * innov;
	kf->v += k1 * innov;

	float n00 = (1.0f - k0) * p00;
	float n01 = p01 - k0 * p01;
	float n11 = p11 - k1 * p01;

	p00 = n00;
	p01 = n01;
	p11 = n11;

	/* zero-velocity update while the IMU says the Tag is still */
	if (level <= 1.0f) {
		float sz = p11 + CS_KF_SIGMA_V_STILL * CS_KF_SIGMA_V_STILL;
		float z0 = p01 / sz, z1 = p11 / sz;

		kf->r += z0 * (0.0f - kf->v);
		kf->v += z1 * (0.0f - kf->v);

		float m00 = p00 - z0 * p01;
		float m01 = p01 - z0 * p11;
		float m11 = p11 - z1 * p11;

		p00 = m00;
		p01 = m01;
		p11 = m11;
	}

	/* The speed was learned from measurements that lag behind the Tag, so it is still positive when
	 * the Tag stops and the range would overshoot. Let it fade (first order, no expf).
	 */
	if (CS_KF_V_TAU_S > 0.0f) {
		kf->v *= fmaxf(0.0f, 1.0f - dt / CS_KF_V_TAU_S);
	}

	kf->p00 = p00;
	kf->p01 = p01;
	kf->p11 = p11;
	return fmaxf(kf->r, 0.0f);
}
