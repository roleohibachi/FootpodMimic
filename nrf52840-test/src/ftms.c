#include <errno.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/bluetooth/uuid.h>
#include <zephyr/logging/log.h>
#include "ftms.h"

LOG_MODULE_REGISTER(footpod_ftms, LOG_LEVEL_INF);

static const struct bt_uuid_16 ftms = BT_UUID_INIT_16(0x1826);
static const struct bt_uuid_16 feature = BT_UUID_INIT_16(0x2acc);
static const struct bt_uuid_16 treadmill = BT_UUID_INIT_16(0x2acd);
/* Total Distance Supported. No target-setting features or controls. */
static const uint8_t features[8] = {0x04, 0, 0, 0, 0, 0, 0, 0};

static ssize_t read_features(struct bt_conn *conn, const struct bt_gatt_attr *attr,
                             void *buf, uint16_t len, uint16_t offset)
{
    return bt_gatt_attr_read(conn, attr, buf, len, offset, features, sizeof(features));
}

static void ccc_changed(const struct bt_gatt_attr *attr, uint16_t value)
{
    ARG_UNUSED(attr);
    LOG_INF("FTMS treadmill notifications %s", value == BT_GATT_CCC_NOTIFY ? "enabled" : "disabled");
}

BT_GATT_SERVICE_DEFINE(treadmill_service,
    BT_GATT_PRIMARY_SERVICE(&ftms.uuid),
    BT_GATT_CHARACTERISTIC(&feature.uuid, BT_GATT_CHRC_READ, BT_GATT_PERM_READ,
                           read_features, NULL, NULL),
    BT_GATT_CHARACTERISTIC(&treadmill.uuid, BT_GATT_CHRC_NOTIFY, BT_GATT_PERM_NONE,
                           NULL, NULL, NULL),
    BT_GATT_CCC(ccc_changed, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE)
);

int ftms_notify(struct reading reading)
{
    uint8_t data[7];
    ftms_encode(data, reading);
    return bt_gatt_notify(NULL, &treadmill_service.attrs[3], data, sizeof(data));
}
