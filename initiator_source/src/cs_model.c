#include <math.h>

#include "cs_model.h"

/* Piecewise-linear bend of the result, see cs_model.h. m is not negative. */
static float near_bend(float m)
{
	const float v_end = CS_MODEL_NEAR_START_M +
			    CS_MODEL_NEAR_SLOPE * (CS_MODEL_NEAR_END_M - CS_MODEL_NEAR_START_M);

	if (m <= CS_MODEL_NEAR_START_M) {
		return m;
	}
	if (m <= CS_MODEL_NEAR_END_M) {
		return CS_MODEL_NEAR_START_M + CS_MODEL_NEAR_SLOPE * (m - CS_MODEL_NEAR_START_M);
	}
	if (m <= CS_MODEL_NEAR_RECOVER_M) {
		return v_end + (CS_MODEL_NEAR_RECOVER_M - v_end) /
				       (CS_MODEL_NEAR_RECOVER_M - CS_MODEL_NEAR_END_M) *
				       (m - CS_MODEL_NEAR_END_M);
	}
	return m;
}

float cs_model_combine(const float measured[CS_CAL_NUM_SERIES],
		       const struct cs_model_term term[CS_CAL_NUM_SERIES], uint8_t *used)
{
	static const enum cs_cal_series ifft[] = {CS_CAL_IFFT_P0, CS_CAL_IFFT_P1};
	static const enum cs_cal_series slope[] = {CS_CAL_PHASE_SLOPE_P0, CS_CAL_PHASE_SLOPE_P1};
	float i_sum = 0.0f, s_sum = 0.0f;
	uint8_t i_n = 0, s_n = 0;

	*used = 0;

	for (int k = 0; k < 2; k++) {
		const struct cs_model_term *ti = &term[ifft[k]];
		const struct cs_model_term *ts = &term[slope[k]];

		if (isfinite(measured[ifft[k]]) && ti->w > 0.0f) {
			i_sum += ti->a * measured[ifft[k]] + ti->b;
			i_n++;
		}
		if (isfinite(measured[slope[k]]) && ts->w > 0.0f) {
			s_sum += ts->a * measured[slope[k]] + ts->b;
			s_n++;
		}
	}

	if (i_n == 0) {
		return NAN;
	}

	float i = i_sum / i_n;
	float w = 0.0f;
	float s = 0.0f;

	if (s_n > 0) {
		s = s_sum / s_n;
		w = fmaxf(0.0f, 1.0f - fabsf(i - s) / CS_MODEL_TAU_M);
	}

	*used = i_n + (w > 0.0f ? s_n : 0);

	/* A distance cannot be negative. */
	return near_bend(fmaxf(0.0f, (i + w * s) / (1.0f + w)));
}
