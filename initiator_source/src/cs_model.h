/** @file
 *  @brief Combines the corrected Channel Sounding estimates into one distance.
 *
 *  Plain C with no operating-system dependencies, so it can also be compiled and tested on a host. The web
 *  app (cs_calibration_tool.html) holds a copy of this arithmetic: keep the two in sync.
 *
 *  Every estimate is first corrected with a * measured + b. Then
 *    i = mean of the corrected IFFT distances (the two antenna paths),
 *    s = mean of the corrected phase-slope distances,
 *    w = max(0, 1 - |i - s| / tau),
 *    result = (i + w * s) / (1 + w).
 *  The IFFT distance is accurate at every range but noisy; the phase slope is very accurate at short
 *  range but fails at long range or in multipath. The weight w trusts the phase slope only while it
 *  agrees with the IFFT distance, and goes smoothly to zero as they drift apart, so the result has no
 *  switching steps. The RTT estimate is not used.
 *
 *  Last, a gentle bend takes out part of the over-reading that nearby surfaces (a desk, a table) cause
 *  between about 0.4 and 3.5 m: the result is unchanged up to NEAR_START, rises at NEAR_SLOPE times
 *  the speed up to NEAR_END, and then returns to the unchanged value at NEAR_RECOVER.
 */

#ifndef CS_MODEL_H_
#define CS_MODEL_H_

#include <stdint.h>

#include "cs_calibration.h"

/** Disagreement (m) between the IFFT and phase-slope distances at which the phase slope gets no weight. */
#define CS_MODEL_TAU_M 1.5f

/** The bend of the result (m). Values were chosen on the calibration recordings only. */
#define CS_MODEL_NEAR_START_M	0.4f
#define CS_MODEL_NEAR_END_M	0.9f
#define CS_MODEL_NEAR_SLOPE	0.7f
#define CS_MODEL_NEAR_RECOVER_M	3.5f

/** Correction of one estimate: a * measured + b. An estimate with w = 0 is left out. */
struct cs_model_term {
	float a;
	float b;
	float w;
};

/**
 * @param measured Raw estimates in meters, indexed by enum cs_cal_series. Entries that are not
 *                 finite are skipped.
 * @param term     One correction per estimate, indexed by enum cs_cal_series.
 * @param used     Set to the number of estimates that contributed to the result.
 *
 * @return Distance in meters, or NAN when there was no IFFT estimate.
 */
float cs_model_combine(const float measured[CS_CAL_NUM_SERIES],
		       const struct cs_model_term term[CS_CAL_NUM_SERIES], uint8_t *used);

#endif /* CS_MODEL_H_ */
