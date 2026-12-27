#include <errno.h>
#include <string.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/bluetooth/uuid.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/settings/settings.h>
#include <zephyr/sys/byteorder.h>
#include "belt.h"
#include "sensor.h"
#include "calibration.h"

LOG_MODULE_REGISTER(footpod_calibration, LOG_LEVEL_INF);

/* Both UUIDs are project-specific. The value is uint16, little-endian, mm/pulse. */
static struct bt_uuid_128 calibration_service_uuid = BT_UUID_INIT_128(
    BT_UUID_128_ENCODE(0x6b9f9100, 0x6b75, 0x4b5b, 0x9b4e, 0x5fd7e4360c99));
static struct bt_uuid_128 calibration_value_uuid = BT_UUID_INIT_128(
    BT_UUID_128_ENCODE(0x6b9f9101, 0x6b75, 0x4b5b, 0x9b4e, 0x5fd7e4360c99));
K_MUTEX_DEFINE(calibration_mutex);
static bool storage_ready;

static int load_value(const char *name, size_t len, settings_read_cb read_cb, void *cb_arg)
{
    if (strcmp(name, "mm_per_pulse") != 0) {
        return -ENOENT;
    }
    uint8_t value[2];
    if (len != sizeof(value) || read_cb(cb_arg, value, sizeof(value)) != sizeof(value)) {
        return -EINVAL;
    }
    uint16_t mm = sys_get_le16(value);
    if (mm < BELT_CAL_MIN_MM || mm > BELT_CAL_MAX_MM) {
        return -EINVAL;
    }
    sensor_calibration_apply(mm);
    return 0;
}
SETTINGS_STATIC_HANDLER_DEFINE(footpod, "footpod", NULL, load_value, NULL, NULL);

static ssize_t read_calibration(struct bt_conn *conn, const struct bt_gatt_attr *attr,
                                void *buf, uint16_t len, uint16_t offset)
{
    uint8_t value[2];
    sys_put_le16(sensor_calibration_get(), value);
    return bt_gatt_attr_read(conn, attr, buf, len, offset, value, sizeof(value));
}

static ssize_t write_calibration(struct bt_conn *conn, const struct bt_gatt_attr *attr,
                                 const void *buf, uint16_t len, uint16_t offset, uint8_t flags)
{
    ARG_UNUSED(conn);
    ARG_UNUSED(attr);
    ARG_UNUSED(flags);
    if (offset != 0 || len != 2) {
        return BT_GATT_ERR(BT_ATT_ERR_INVALID_ATTRIBUTE_LEN);
    }
    uint16_t mm = sys_get_le16(buf);
    if (mm < BELT_CAL_MIN_MM || mm > BELT_CAL_MAX_MM) {
        return BT_GATT_ERR(BT_ATT_ERR_VALUE_NOT_ALLOWED);
    }
    if (!storage_ready) {
        return BT_GATT_ERR(BT_ATT_ERR_UNLIKELY);
    }
    k_mutex_lock(&calibration_mutex, K_FOREVER);
    int err = settings_save_one("footpod/mm_per_pulse", buf, len);
    if (!err) {
        sensor_calibration_apply(mm);
        LOG_INF("Calibration saved: %u mm/pulse", mm);
    }
    k_mutex_unlock(&calibration_mutex);
    if (err) {
        LOG_ERR("Unable to save calibration (%d)", err);
        return BT_GATT_ERR(BT_ATT_ERR_UNLIKELY);
    }
    return len;
}

BT_GATT_SERVICE_DEFINE(calibration_svc,
    BT_GATT_PRIMARY_SERVICE(&calibration_service_uuid.uuid),
    BT_GATT_CHARACTERISTIC(&calibration_value_uuid.uuid, BT_GATT_CHRC_READ | BT_GATT_CHRC_WRITE,
                           BT_GATT_PERM_READ | BT_GATT_PERM_WRITE,
                           read_calibration, write_calibration, NULL)
);

int calibration_init(void)
{
    int err = settings_subsys_init();
    if (!err) {
        err = settings_load_subtree("footpod");
    }
    if (err) {
        LOG_ERR("Calibration storage unavailable (%d); using default", err);
        return err;
    }
    storage_ready = true;
    LOG_INF("Calibration loaded: %u mm/pulse", sensor_calibration_get());
    return 0;
}
