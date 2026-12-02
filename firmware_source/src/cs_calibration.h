/** @file
 *  @brief Linear calibration of the Channel Sounding distance estimates.
 *
 *  Each estimate is corrected with calibrated = a * measured + b, and the corrected values
 *  are combined with a weighted average. Until a calibration is stored with the `cal set`
 *  shell command, the identity correction (a = 1, b = 0) with equal weights is used, so the
 *  result is the plain average of the raw estimates. Every corrected value is clamped at 0 m
 *  before it is averaged, because a distance cannot be negative.
 */

#ifndef CS_CALIBRATION_H_
#define CS_CALIBRATION_H_

#include <stdint.h>

/** Distance estimates that take part in the calibration. */
enum cs_cal_series {
	CS_CAL_IFFT_P0,
	CS_CAL_PHASE_SLOPE_P0,
	CS_CAL_RTT_P0,
	CS_CAL_IFFT_P1,
	CS_CAL_PHASE_SLOPE_P1,
	CS_CAL_NUM_SERIES,
};

/**
 * @brief Load the stored calibration, falling back to the built-in defaults.
 *
 * Initializes the settings subsystem. Call once, before the first call to
 * cs_cal_apply().
 *
 * @return 0 on success (also when defaults are used), negative errno otherwise.
 */
int cs_cal_init(void);

/**
 * @brief Apply the active calibration to a set of raw estimates.
 *
 * @param measured Raw estimates in meters, indexed by enum cs_cal_series. Entries that are
 *                 not finite are skipped.
 * @param used     Set to the number of estimates that contributed to the result.
 *
 * @return Calibrated distance in meters, or NAN when no estimate was usable.
 */
float cs_cal_apply(const float measured[CS_CAL_NUM_SERIES], uint8_t *used);

#endif /* CS_CALIBRATION_H_ */
