/*
 * IMU reporting service for the Tag (reflector).
 *
 * A custom GATT service with one notify characteristic. While the initiator is subscribed, the Tag
 * samples its BMI270 and sends batches of samples. Nothing is sampled or sent while nobody is
 * subscribed, so a stock initiator is unaffected.
 *
 * Notification payload (little endian):
 *   u16 seq        batch counter, to detect lost notifications
 *   u8  count      samples in this batch
 *   count x sample (16 bytes each):
 *     u32 t_ms     Tag uptime when the sample was read
 *     i16 ax ay az acceleration, milli-g
 *     i16 gx gy gz angular rate, 0.1 degrees per second
 */
#ifndef IMU_SERVICE_H_
#define IMU_SERVICE_H_

#include <stdint.h>
#include <zephyr/bluetooth/uuid.h>

#define BT_UUID_CS_IMU_SERVICE_VAL \
	BT_UUID_128_ENCODE(0xc0de1001, 0x5ec5, 0x4d1f, 0x9a30, 0x1b3f5a7d9e01)
#define BT_UUID_CS_IMU_DATA_VAL \
	BT_UUID_128_ENCODE(0xc0de1002, 0x5ec5, 0x4d1f, 0x9a30, 0x1b3f5a7d9e01)

#define BT_UUID_CS_IMU_SERVICE BT_UUID_DECLARE_128(BT_UUID_CS_IMU_SERVICE_VAL)
#define BT_UUID_CS_IMU_DATA    BT_UUID_DECLARE_128(BT_UUID_CS_IMU_DATA_VAL)

#define CS_IMU_HEADER_LEN 3
#define CS_IMU_SAMPLE_LEN 16
#define CS_IMU_MAX_SAMPLES 8

/** Start the sampling thread. Call once after bt_enable(). Returns 0 or a negative error. */
int imu_service_init(void);

#endif /* IMU_SERVICE_H_ */
