#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/logging/log.h>

#include "imu_service.h"

LOG_MODULE_REGISTER(imu_service, LOG_LEVEL_INF);

BUILD_ASSERT(CONFIG_CS_IMU_SAMPLES_PER_NOTIFY <= CS_IMU_MAX_SAMPLES,
	     "CS_IMU_SAMPLES_PER_NOTIFY is too large");

static const struct device *const imu = DEVICE_DT_GET(DT_NODELABEL(bmi270));

static atomic_t subscribed;
static K_SEM_DEFINE(sem_subscribed, 0, 1);

static void ccc_changed(const struct bt_gatt_attr *attr, uint16_t value)
{
	ARG_UNUSED(attr);

	bool on = (value == BT_GATT_CCC_NOTIFY);

	atomic_set(&subscribed, on);
	LOG_INF("IMU notifications %s", on ? "enabled" : "disabled");
	if (on) {
		k_sem_give(&sem_subscribed);
	}
}

BT_GATT_SERVICE_DEFINE(imu_svc,
	BT_GATT_PRIMARY_SERVICE(BT_UUID_CS_IMU_SERVICE),
	BT_GATT_CHARACTERISTIC(BT_UUID_CS_IMU_DATA, BT_GATT_CHRC_NOTIFY, BT_GATT_PERM_NONE,
			       NULL, NULL, NULL),
	BT_GATT_CCC(ccc_changed, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),
);

static int read_sample(uint8_t *out)
{
	struct sensor_value acc[3], gyr[3];
	int err = sensor_sample_fetch(imu);

	if (err) {
		return err;
	}
	sensor_channel_get(imu, SENSOR_CHAN_ACCEL_XYZ, acc);
	sensor_channel_get(imu, SENSOR_CHAN_GYRO_XYZ, gyr);

	sys_put_le32((uint32_t)k_uptime_get(), &out[0]);
	for (int i = 0; i < 3; i++) {
		/* m/s^2 -> milli-g, rad/s -> 0.1 deg/s */
		int16_t a = (int16_t)(sensor_value_to_double(&acc[i]) / 9.80665 * 1000.0);
		int16_t g = (int16_t)(sensor_value_to_double(&gyr[i]) * 572.957795);

		sys_put_le16((uint16_t)a, &out[4 + 2 * i]);
		sys_put_le16((uint16_t)g, &out[10 + 2 * i]);
	}
	return 0;
}

static void imu_thread(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	uint8_t batch[CS_IMU_HEADER_LEN + CONFIG_CS_IMU_SAMPLES_PER_NOTIFY * CS_IMU_SAMPLE_LEN];
	uint16_t seq = 0;
	const int64_t period_us = 1000000 / CONFIG_CS_IMU_RATE_HZ;

	for (;;) {
		k_sem_take(&sem_subscribed, K_FOREVER);
		int64_t next = k_uptime_get() * 1000;
		uint8_t n = 0;

		while (atomic_get(&subscribed)) {
			next += period_us;
			if (read_sample(&batch[CS_IMU_HEADER_LEN + n * CS_IMU_SAMPLE_LEN]) == 0) {
				n++;
			}
			if (n == CONFIG_CS_IMU_SAMPLES_PER_NOTIFY) {
				sys_put_le16(seq++, &batch[0]);
				batch[2] = n;
				int err = bt_gatt_notify_uuid(NULL, BT_UUID_CS_IMU_DATA,
							      imu_svc.attrs, batch,
							      CS_IMU_HEADER_LEN +
								      n * CS_IMU_SAMPLE_LEN);
				if (err) {
					/* Queue full or link busy: this batch is lost. The
					 * sequence number shows the gap on the receiving side.
					 */
					LOG_DBG("IMU notify failed (err %d)", err);
				}
				n = 0;
			}
			int64_t wait = next - k_uptime_get() * 1000;

			if (wait > 0) {
				k_usleep(wait);
			}
		}
	}
}

K_THREAD_DEFINE(imu_tid, 1536, imu_thread, NULL, NULL, NULL, 10, 0, 0);

int imu_service_init(void)
{
	if (!device_is_ready(imu)) {
		LOG_ERR("BMI270 is not ready");
		return -ENODEV;
	}
	/* The BMI270 driver leaves the accelerometer and gyroscope off until an output data rate
	 * is set. Without this, every sample reads as zero.
	 */
	const struct sensor_value odr = {.val1 = 100, .val2 = 0};
	const struct sensor_value acc_range = {.val1 = 8, .val2 = 0};     /* +-8 g */
	const struct sensor_value gyr_range = {.val1 = 2000, .val2 = 0};  /* +-2000 deg/s */
	int err = sensor_attr_set(imu, SENSOR_CHAN_ACCEL_XYZ, SENSOR_ATTR_FULL_SCALE, &acc_range);

	err |= sensor_attr_set(imu, SENSOR_CHAN_ACCEL_XYZ, SENSOR_ATTR_SAMPLING_FREQUENCY, &odr);
	err |= sensor_attr_set(imu, SENSOR_CHAN_GYRO_XYZ, SENSOR_ATTR_FULL_SCALE, &gyr_range);
	err |= sensor_attr_set(imu, SENSOR_CHAN_GYRO_XYZ, SENSOR_ATTR_SAMPLING_FREQUENCY, &odr);
	if (err) {
		LOG_ERR("Could not configure the BMI270 (err %d)", err);
		return -EIO;
	}

	LOG_INF("IMU service ready (%d Hz, %d samples per notification)", CONFIG_CS_IMU_RATE_HZ,
		CONFIG_CS_IMU_SAMPLES_PER_NOTIFY);
	return 0;
}
