#include <zephyr/kernel.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/logging/log.h>
#include <bluetooth/gatt_dm.h>

#include "cs_filter.h"
#include "imu_client.h"

#if defined(CONFIG_CS_IMU_SUBSCRIBE)

LOG_MODULE_REGISTER(imu_client, LOG_LEVEL_INF);

#define HEADER_LEN 3
#define SAMPLE_LEN 16

static K_SEM_DEFINE(sem_done, 0, 1);
static int dm_result;
static struct bt_gatt_subscribe_params sub;

static uint8_t notify_cb(struct bt_conn *conn, struct bt_gatt_subscribe_params *params,
			 const void *data, uint16_t length)
{
	ARG_UNUSED(conn);

	if (!data) {
		LOG_INF("IMU subscription ended");
		params->value_handle = 0;
		return BT_GATT_ITER_STOP;
	}

	const uint8_t *p = data;

	if (length < HEADER_LEN) {
		return BT_GATT_ITER_CONTINUE;
	}

	uint16_t seq = sys_get_le16(&p[0]);
	uint8_t count = p[2];
	uint32_t now = k_uptime_get_32();

	if (length < HEADER_LEN + count * SAMPLE_LEN) {
		return BT_GATT_ITER_CONTINUE;
	}

	for (uint8_t i = 0; i < count; i++) {
		const uint8_t *s = &p[HEADER_LEN + i * SAMPLE_LEN];

		const int16_t acc[3] = {(int16_t)sys_get_le16(&s[4]), (int16_t)sys_get_le16(&s[6]),
					(int16_t)sys_get_le16(&s[8])};
		const int16_t gyr[3] = {(int16_t)sys_get_le16(&s[10]), (int16_t)sys_get_le16(&s[12]),
					(int16_t)sys_get_le16(&s[14])};

		cs_filter_imu_sample(acc, gyr);
		LOG_INF("IMU,%u,%u,%u,%d,%d,%d,%d,%d,%d", now, seq, sys_get_le32(&s[0]), acc[0],
			acc[1], acc[2], gyr[0], gyr[1], gyr[2]);
	}

	return BT_GATT_ITER_CONTINUE;
}

static void dm_completed(struct bt_gatt_dm *dm, void *context)
{
	ARG_UNUSED(context);

	const struct bt_gatt_dm_attr *chrc = bt_gatt_dm_char_by_uuid(dm, BT_UUID_CS_IMU_DATA);
	const struct bt_gatt_dm_attr *ccc =
		chrc ? bt_gatt_dm_desc_by_uuid(dm, chrc, BT_UUID_GATT_CCC) : NULL;

	if (!chrc || !ccc) {
		LOG_WRN("IMU service found, but its characteristic is incomplete");
		dm_result = -EINVAL;
	} else {
		sub.notify = notify_cb;
		sub.value = BT_GATT_CCC_NOTIFY;
		sub.value_handle = bt_gatt_dm_attr_chrc_val(chrc)->value_handle;
		sub.ccc_handle = ccc->handle;
		atomic_set_bit(sub.flags, BT_GATT_SUBSCRIBE_FLAG_VOLATILE);
		dm_result = bt_gatt_subscribe(bt_gatt_dm_conn_get(dm), &sub);
		if (dm_result) {
			LOG_ERR("IMU subscribe failed (err %d)", dm_result);
		} else {
			LOG_INF("Subscribed to the Tag's IMU");
		}
	}

	bt_gatt_dm_data_release(dm);
	k_sem_give(&sem_done);
}

static void dm_not_found(struct bt_conn *conn, void *context)
{
	ARG_UNUSED(conn);
	ARG_UNUSED(context);

	LOG_INF("The peer has no IMU service. Continuing without IMU data.");
	dm_result = -ENOENT;
	k_sem_give(&sem_done);
}

static void dm_error(struct bt_conn *conn, int err, void *context)
{
	ARG_UNUSED(conn);
	ARG_UNUSED(context);

	LOG_WRN("IMU service discovery failed (err %d)", err);
	dm_result = err;
	k_sem_give(&sem_done);
}

static const struct bt_gatt_dm_cb dm_cb = {
	.completed = dm_completed,
	.service_not_found = dm_not_found,
	.error_found = dm_error,
};

int imu_client_start(struct bt_conn *conn)
{
	int err = bt_gatt_dm_start(conn, BT_UUID_CS_IMU_SERVICE, &dm_cb, NULL);

	if (err) {
		LOG_WRN("Could not start IMU service discovery (err %d)", err);
		return err;
	}
	k_sem_take(&sem_done, K_FOREVER);
	return dm_result;
}

#else /* !CONFIG_CS_IMU_SUBSCRIBE */

int imu_client_start(struct bt_conn *conn)
{
	ARG_UNUSED(conn);
	return -ENOTSUP;
}

#endif
