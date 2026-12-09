/*
 * Receives the Tag's IMU samples (see reflector_source/src/imu_service.h for the payload format).
 *
 * imu_client_start() discovers the IMU service on the connected peer and subscribes to it. If the
 * peer has no IMU service (a stock reflector), it returns -ENOENT and nothing else changes.
 *
 * Every received sample is logged as one line:
 *   IMU,<dk_ms>,<seq>,<tag_ms>,<ax>,<ay>,<az>,<gx>,<gy>,<gz>
 * dk_ms: DK uptime when the notification arrived (the same for all samples of one batch)
 * seq: batch counter, tag_ms: Tag uptime at the sample, a: milli-g, g: 0.1 degrees per second
 */
#ifndef IMU_CLIENT_H_
#define IMU_CLIENT_H_

#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/uuid.h>

/* Keep in sync with reflector_source/src/imu_service.h */
#define BT_UUID_CS_IMU_SERVICE_VAL \
	BT_UUID_128_ENCODE(0xc0de1001, 0x5ec5, 0x4d1f, 0x9a30, 0x1b3f5a7d9e01)
#define BT_UUID_CS_IMU_DATA_VAL \
	BT_UUID_128_ENCODE(0xc0de1002, 0x5ec5, 0x4d1f, 0x9a30, 0x1b3f5a7d9e01)

#define BT_UUID_CS_IMU_SERVICE BT_UUID_DECLARE_128(BT_UUID_CS_IMU_SERVICE_VAL)
#define BT_UUID_CS_IMU_DATA    BT_UUID_DECLARE_128(BT_UUID_CS_IMU_DATA_VAL)

int imu_client_start(struct bt_conn *conn);

#endif /* IMU_CLIENT_H_ */
