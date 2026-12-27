/* Makerdiary nRF52840 MDK USB Dongle. RSC to phones, ANT+ SDM to watches. */
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/uuid.h>
#include <bluetooth/services/rscs.h>
#ifdef CONFIG_FOOTPOD_USB_TEST
#include <hal/nrf_clock.h>
#endif
#include "sensor.h"
#include "ftms.h"
#include "calibration.h"
#include "radio_ant.h"
#include "sdm.h"

LOG_MODULE_REGISTER(footpod, LOG_LEVEL_INF);

static atomic_t connections;
static atomic_t need_adv;
static atomic_t distance_offset;
static atomic_t subscribed;

static const struct bt_data ad[] = {
    BT_DATA_BYTES(BT_DATA_FLAGS, BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR),
    BT_DATA_BYTES(BT_DATA_UUID16_ALL, BT_UUID_16_ENCODE(BT_UUID_RSCS_VAL),
                  BT_UUID_16_ENCODE(0x1826)),
    BT_DATA_BYTES(BT_DATA_GAP_APPEARANCE, BT_BYTES_LIST_LE16(CONFIG_BT_DEVICE_APPEARANCE)),
    BT_DATA_BYTES(BT_DATA_SVC_DATA16, 0x26, 0x18, 0x01, 0x01, 0x00),
};

static const struct bt_data scan_response[] = {
    BT_DATA(BT_DATA_NAME_COMPLETE, CONFIG_BT_DEVICE_NAME, sizeof(CONFIG_BT_DEVICE_NAME) - 1),
};

static void connected(struct bt_conn *conn, uint8_t err)
{
    ARG_UNUSED(conn);
    if (err) {
        LOG_WRN("BLE connection failed, HCI %u", err);
    } else {
        atomic_inc(&connections);
        LOG_INF("BLE connected, %ld client(s)", (long)atomic_get(&connections));
    }
    /* Connectable advertising ends on connection. Start from the main thread. */
    atomic_set(&need_adv, 1);
}

static void disconnected(struct bt_conn *conn, uint8_t reason)
{
    ARG_UNUSED(conn);
    atomic_dec(&connections);
    LOG_INF("BLE disconnected, reason %u, %ld left", reason, (long)atomic_get(&connections));
}

static void recycled(void)
{
    /* The connection object is available again, including after a full house. */
    atomic_set(&need_adv, 1);
}

BT_CONN_CB_DEFINE(callbacks) = {
    .connected = connected,
    .disconnected = disconnected,
    .recycled = recycled,
};

static void advertise(void)
{
    static int64_t retry_at;
    if (atomic_get(&connections) >= CONFIG_BT_MAX_CONN || k_uptime_get() < retry_at ||
        !atomic_cas(&need_adv, 1, 0)) {
        return;
    }
    int err = bt_le_adv_start(BT_LE_ADV_CONN_FAST_2, ad, ARRAY_SIZE(ad), scan_response, ARRAY_SIZE(scan_response));
    if (!err) {
        LOG_INF("BLE advertising %s", CONFIG_BT_DEVICE_NAME);
    } else if (err != -EALREADY) {
        LOG_WRN("BLE advertising error %d, retry in one second", err);
        retry_at = k_uptime_get() + 1000;
        atomic_set(&need_adv, 1);
    }
}

static void on_subscription(enum bt_rscs_evt event)
{
    bool enabled = event == RSCS_EVT_MEAS_NOTIFY_ENABLE;
    atomic_set(&subscribed, enabled);
    LOG_INF("BLE RSC subscription %s", enabled ? "enabled" : "disabled");
}

static int set_distance(uint32_t dm)
{
    /* BLE control point affects only the BLE odometer, in tenths of a metre. */
    uint32_t current = sensor_read().distance_mm / 100U;
    atomic_set(&distance_offset, (atomic_val_t)(dm - current));
    return 0;
}

static const struct bt_rscs_cp_cb control = {.set_cumulative = set_distance};

static int start_ble(void)
{
    int err = bt_enable(NULL);
    if (err) {
        return err;
    }
    const struct bt_rscs_init_params init = {
        .features.inst_stride_len = IS_ENABLED(CONFIG_FOOTPOD_USB_TEST),
        .features.total_distance = 1,
        .supported_locations.other = 1,
        .location = RSC_LOC_OTHER,
        .evt_handler = on_subscription,
        .cp_cb = &control,
    };
    err = bt_rscs_init(&init);
    if (err) {
        return err;
    }
    atomic_set(&need_adv, 1);
    advertise();
    return 0;
}

int main(void)
{
    int sensor = sensor_init();
    if (sensor) {
        LOG_ERR("Hall input error %d", sensor);
    }
    calibration_init();
    /* Follow Garmin's combined sample. Keep each radio usable independently. */
    int ant = radio_ant_init();
    int ble = start_ble();
    if (!ant) {
        ant = radio_ant_start();
    }
    if (ant) {
        LOG_ERR("ANT startup failed %d", ant);
    }
    if (ble) {
        LOG_ERR("BLE startup failed %d", ble);
    }
    LOG_INF("FootpodMimic, ANT+ %u, %u mm/pulse, USB test commands %d",
            SDM_DEVICE_ID, sensor_calibration_get(), IS_ENABLED(CONFIG_FOOTPOD_USB_TEST));
#ifdef CONFIG_FOOTPOD_USB_TEST
    /* Compare a cold boot with the first start after a UF2 copy, read only. */
    LOG_INF("Reset reason %x, HFCLK %x LFCLK %x", NRF_POWER->RESETREAS,
            NRF_CLOCK->HFCLKSTAT, NRF_CLOCK->LFCLKSTAT);
#endif
    int64_t next_send = 0;
    int64_t next_log = 0;
    while (true) {
        sensor_poll();
        if (!ble) {
            advertise();
        }
        int64_t now = k_uptime_get();
        if (now >= next_send) {
            struct reading current = sensor_read();
            if (!ble && atomic_get(&subscribed)) {
                struct bt_rscs_measurement m = {
                    .inst_speed = current.speed256,
                    .inst_cadence = 0, /* belt speed gives no independent step count */
                    .is_total_distance = true,
                    .total_distance = (uint32_t)(current.distance_mm / 100U) +
                                      (uint32_t)atomic_get(&distance_offset)
                };
#ifdef CONFIG_FOOTPOD_USB_TEST
                enum bench_format format = sensor_test_format();
                if (format != SPEED_DISTANCE && current.speed256) {
                    m.inst_cadence = 160;
                    m.is_inst_stride_len = format == WITH_STRIDE;
                    m.inst_stride_length = (current.speed256 * 6000U + 20480U) / 40960U;
                }
#endif
                int err = bt_rscs_measurement_send(NULL, &m);
                if (err && err != -ENOTCONN) {
                    LOG_WRN("RSC notify error %d", err);
                }
            }
            if (!ble) {
                int ftms_err = ftms_notify(current);
                if (ftms_err && ftms_err != -ENOTCONN) {
                    LOG_WRN("FTMS notify error %d", ftms_err);
                }
            }
            if (now >= next_log) {
#ifdef CONFIG_FOOTPOD_USB_TEST
                if (now < 20000) {
                    LOG_INF("Clock HF %x LF %x, radio mode %u frequency %u",
                            NRF_CLOCK->HFCLKSTAT, NRF_CLOCK->LFCLKSTAT,
                            NRF_RADIO->MODE, NRF_RADIO->FREQUENCY);
                }
#endif
                LOG_INF("speed256=%u mm=%llu BLE links=%ld notify=%ld ANT events=%u",
                        current.speed256, (unsigned long long)current.distance_mm,
                        (long)atomic_get(&connections), (long)atomic_get(&subscribed),
                        radio_ant_events());
                next_log = now + 5000;
            }
            next_send = now + 500;
        }
        k_sleep(K_MSEC(25));
    }
}
