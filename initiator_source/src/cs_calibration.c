#include <errno.h>
#include <math.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/settings/settings.h>
#include <zephyr/shell/shell.h>
#include <zephyr/sys/crc.h>
#include <zephyr/logging/log.h>

#include "cs_calibration.h"
#include "cs_model.h"

LOG_MODULE_REGISTER(cs_cal, LOG_LEVEL_INF);

#define CS_CAL_SETTINGS_ROOT "cs_cal"
#define CS_CAL_SETTINGS_KEY  "rec"
#define CS_CAL_SETTINGS_PATH CS_CAL_SETTINGS_ROOT "/" CS_CAL_SETTINGS_KEY
#define CS_CAL_RECORD_VERSION 3U

/* Limits that reject coefficients which cannot come from a real fit. */
#define CS_CAL_A_MIN    0.05f
#define CS_CAL_A_MAX    5.0f
#define CS_CAL_B_ABS_MAX 20.0f
#define CS_CAL_POINTS_MAX 10000U

/* Layout stored in non-volatile memory. All members are 4 bytes wide, so there is no padding. */
struct cs_cal_record {
	uint32_t version;
	uint32_t points;
	float rmse_m;
	float a;
	float b;
	uint32_t crc;
};

/* The built-in corrections: one line for the IFFT estimates and one for the phase-slope estimates (the same
 * for both antenna paths), fitted on recordings in several environments. The RTT estimate is not used
 * (w = 0). The web app adds one more line on top of the result.
 */
#define IFFT_TERM {1.011500f, -0.868600f, 1.0f}
#define PHASE_SLOPE_TERM {0.840300f, -1.023900f, 1.0f}

static const struct cs_model_term builtin[CS_CAL_NUM_SERIES] = {
	[CS_CAL_IFFT_P0] = IFFT_TERM,
	[CS_CAL_PHASE_SLOPE_P0] = PHASE_SLOPE_TERM,
	[CS_CAL_RTT_P0] = {1.0f, 0.0f, 0.0f},
	[CS_CAL_IFFT_P1] = IFFT_TERM,
	[CS_CAL_PHASE_SLOPE_P1] = PHASE_SLOPE_TERM,
};

/* Default: no calibration on top of the built-in corrections. */
static const struct cs_cal_record default_record = {
	.version = CS_CAL_RECORD_VERSION,
	.points = 0,
	.rmse_m = 0.0f,
	.a = 1.0f,
	.b = 0.0f,
};

static K_MUTEX_DEFINE(cal_lock);
static struct cs_cal_record active = default_record;
static bool active_is_stored;

static uint32_t record_crc(const struct cs_cal_record *rec)
{
	return crc32_ieee((const uint8_t *)rec, offsetof(struct cs_cal_record, crc));
}

static bool record_is_valid(const struct cs_cal_record *rec)
{
	return rec->version == CS_CAL_RECORD_VERSION && rec->points <= CS_CAL_POINTS_MAX &&
	       isfinite(rec->rmse_m) && rec->rmse_m >= 0.0f && isfinite(rec->a) && isfinite(rec->b) &&
	       rec->a >= CS_CAL_A_MIN && rec->a <= CS_CAL_A_MAX && fabsf(rec->b) <= CS_CAL_B_ABS_MAX;
}

static int settings_set_cb(const char *name, size_t len, settings_read_cb read_cb, void *cb_arg)
{
	const char *next;
	struct cs_cal_record rec;
	ssize_t read_len;

	if (!settings_name_steq(name, CS_CAL_SETTINGS_KEY, &next) || next) {
		return 0;
	}

	if (len != sizeof(rec)) {
		LOG_WRN("Stored calibration has size %zu, expected %zu: using defaults", len,
			sizeof(rec));
		return 0;
	}

	read_len = read_cb(cb_arg, &rec, sizeof(rec));
	if (read_len != sizeof(rec)) {
		LOG_WRN("Could not read stored calibration (%d): using defaults", (int)read_len);
		return 0;
	}

	if (rec.crc != record_crc(&rec) || !record_is_valid(&rec)) {
		LOG_WRN("Stored calibration failed validation: using defaults");
		return 0;
	}

	k_mutex_lock(&cal_lock, K_FOREVER);
	active = rec;
	active_is_stored = true;
	k_mutex_unlock(&cal_lock);

	return 0;
}

SETTINGS_STATIC_HANDLER_DEFINE(cs_cal, CS_CAL_SETTINGS_ROOT, NULL, settings_set_cb, NULL, NULL);

int cs_cal_init(void)
{
	int err = settings_subsys_init();

	if (err) {
		LOG_ERR("Settings init failed (err %d): using default calibration", err);
		return err;
	}

	err = settings_load_subtree(CS_CAL_SETTINGS_ROOT);
	if (err) {
		LOG_ERR("Loading calibration failed (err %d): using default calibration", err);
		return err;
	}

	LOG_INF("Calibration source: %s", active_is_stored ? "stored" : "default");

	return 0;
}

float cs_cal_apply(const float measured[CS_CAL_NUM_SERIES], uint8_t *used)
{
	struct cs_cal_record cal;
	float result = cs_model_combine(measured, builtin, used);

	k_mutex_lock(&cal_lock, K_FOREVER);
	cal = active;
	k_mutex_unlock(&cal_lock);

	/* A distance cannot be negative. */
	return isfinite(result) ? fmaxf(0.0f, cal.a * result + cal.b) : NAN;
}

/* Machine-readable calibration line:
 * CAL,<source>,<points>,<rmse_m>,<a>,<b>
 */
static void print_record(const struct shell *sh, const struct cs_cal_record *rec,
			 bool stored)
{
	shell_print(sh, "CAL,%s,%u,%.4f,%.6f,%.6f", stored ? "stored" : "default",
		    (unsigned int)rec->points, (double)rec->rmse_m, (double)rec->a, (double)rec->b);
}

static int cmd_cal_get(const struct shell *sh, size_t argc, char **argv)
{
	struct cs_cal_record rec;
	bool stored;

	ARG_UNUSED(argc);
	ARG_UNUSED(argv);

	k_mutex_lock(&cal_lock, K_FOREVER);
	rec = active;
	stored = active_is_stored;
	k_mutex_unlock(&cal_lock);

	print_record(sh, &rec, stored);

	return 0;
}

static bool parse_float(const char *str, float *out)
{
	char *end;
	float val = strtof(str, &end);

	if (end == str || *end != '\0' || !isfinite(val)) {
		return false;
	}

	*out = val;

	return true;
}

/* cal set <points> <rmse_m> <a> <b> */
static int cmd_cal_set(const struct shell *sh, size_t argc, char **argv)
{
	struct cs_cal_record rec = {.version = CS_CAL_RECORD_VERSION};
	float points;
	int err;

	if (!parse_float(argv[1], &points) || points < 0.0f ||
	    points > (float)CS_CAL_POINTS_MAX || !parse_float(argv[2], &rec.rmse_m) ||
	    !parse_float(argv[3], &rec.a) || !parse_float(argv[4], &rec.b)) {
		shell_error(sh, "ERR,bad number");
		return -EINVAL;
	}
	rec.points = (uint32_t)points;

	if (!record_is_valid(&rec)) {
		shell_error(sh, "ERR,coefficients out of range");
		return -EINVAL;
	}

	rec.crc = record_crc(&rec);

	err = settings_save_one(CS_CAL_SETTINGS_PATH, &rec, sizeof(rec));
	if (err) {
		shell_error(sh, "ERR,save failed (%d)", err);
		return err;
	}

	k_mutex_lock(&cal_lock, K_FOREVER);
	active = rec;
	active_is_stored = true;
	k_mutex_unlock(&cal_lock);

	print_record(sh, &rec, true);
	shell_print(sh, "OK");

	return 0;
}

static int cmd_cal_clear(const struct shell *sh, size_t argc, char **argv)
{
	int err;

	ARG_UNUSED(argc);
	ARG_UNUSED(argv);

	err = settings_delete(CS_CAL_SETTINGS_PATH);
	if (err) {
		shell_error(sh, "ERR,clear failed (%d)", err);
		return err;
	}

	k_mutex_lock(&cal_lock, K_FOREVER);
	active = default_record;
	active_is_stored = false;
	k_mutex_unlock(&cal_lock);

	print_record(sh, &default_record, false);
	shell_print(sh, "OK");

	return 0;
}

SHELL_STATIC_SUBCMD_SET_CREATE(
	cal_cmds,
	SHELL_CMD_ARG(get, NULL, "Print the active calibration", cmd_cal_get, 1, 0),
	SHELL_CMD_ARG(set, NULL,
		      "Validate, store and activate a calibration:\n"
		      "set <points> <rmse_m> <a> <b>, result = a * built-in result + b",
		      cmd_cal_set, 5, 0),
	SHELL_CMD_ARG(clear, NULL, "Erase the stored calibration and use the defaults",
		      cmd_cal_clear, 1, 0),
	SHELL_SUBCMD_SET_END);

SHELL_CMD_REGISTER(cal, &cal_cmds, "Distance calibration", NULL);
