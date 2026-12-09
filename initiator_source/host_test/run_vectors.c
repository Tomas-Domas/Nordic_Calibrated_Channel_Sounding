/* Reads a test vector file from analysis/ and prints the filter output for every result.
 *
 * Input lines:   I <t_ms> <acc_g> <gyr_dps>      an IMU sample
 *                Z <t_ms> <distance_m|nan>       a CS result (the filter runs, one output line)
 * Output lines:  "<filtered> <avg5>" per Z line (nan until the first result).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/cs_kalman.h"

int main(int argc, char **argv)
{
	FILE *f = argc > 1 ? fopen(argv[1], "r") : stdin;
	struct cs_kf kf;
	char line[128];

	if (!f) {
		perror("open");
		return 1;
	}
	struct cs_avg avg;

	cs_kf_reset(&kf);
	cs_avg_reset(&avg);
	while (fgets(line, sizeof(line), f)) {
		unsigned t;
		float a, b;
		char z[32];

		if (sscanf(line, "I %u %f %f", &t, &a, &b) == 3) {
			cs_kf_add_imu(&kf, t, a, b);
		} else if (sscanf(line, "Z %u %31s", &t, z) == 2) {
			float v = strcmp(z, "nan") == 0 ? __builtin_nanf("") : strtof(z, NULL);

			float k = cs_kf_update(&kf, t, v);

			printf("%.6f %.6f\n", (double)k, (double)cs_avg_add(&avg, v));
		}
	}
	return 0;
}
