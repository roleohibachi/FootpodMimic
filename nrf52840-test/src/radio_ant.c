#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/atomic.h>
#include <ant_init.h>
#include <ant_channel_config.h>
#include <ant_interface.h>
#include <ant_key_manager.h>
#include "radio_ant.h"
#include "sdm.h"
#include "sensor.h"

LOG_MODULE_REGISTER(footpod_ant, LOG_LEVEL_INF);

static atomic_t events;
static uint8_t slot;
static struct {
    uint8_t page;
    uint8_t remaining;
    bool acknowledged;
    bool until_success;
} request;

static ant_err_t send_page(void)
{
    struct reading value = sensor_read();
    uint8_t data[8];
    uint64_t now = k_uptime_get();
    if (request.remaining && sdm_encode(data, request.page, value, now)) {
        request.remaining--;
        if (request.acknowledged) {
            return ant_acknowledge_message_tx(0, sizeof(data), data);
        }
    } else {
        request.remaining = 0;
        if (!sdm_encode(data, sdm_next_page(&slot), value, now)) {
            return -EINVAL;
        }
    }
    return ant_broadcast_message_tx(0, sizeof(data), data);
}

static void on_ant(ant_evt_t *event)
{
    if (event->channel != 0) {
        return;
    }
    switch (event->event) {
    case EVENT_RX: {
        const uint8_t *p = event->message.ANT_MESSAGE_aucPayload;
        if (event->message.ANT_MESSAGE_ucSize >= MESG_DATA_SIZE &&
            p[0] == 70 && p[7] == 1 && p[5] != 0) {
            /* Page 70, data request. Limit ACK retries so a display that
             * disappears cannot indefinitely interrupt speed broadcasts. */
            request.page = p[6];
            request.acknowledged = (p[5] & 0x80U) != 0;
            request.until_success = p[5] == 0x80;
            request.remaining = request.until_success ? 4 : (p[5] & 0x7fU);
            LOG_INF("ANT requested page %u", request.page);
        }
        return;
    }
    case EVENT_TRANSFER_TX_COMPLETED:
        if (request.until_success) {
            request.remaining = 0;
        }
        break;
    case EVENT_TRANSFER_TX_FAILED:
        break;
    case EVENT_TX:
        atomic_inc(&events);
        break;
    default:
        return;
    }
    ant_err_t err = send_page();
    if (err) {
        LOG_WRN("ANT queue error %d", (int)err);
    }
}

int radio_ant_init(void)
{
    const ant_channel_config_t config = {
        .channel_number = 0, .channel_type = CHANNEL_TYPE_MASTER,
        .rf_freq = SDM_FREQUENCY, .transmission_type = 1, .device_type = SDM_TYPE,
        .device_number = SDM_DEVICE_ID, .channel_period = SDM_PERIOD, .network_number = 0
    };
    ant_err_t err = ant_init();
    if (!err) {
        err = ant_cb_register(on_ant);
    }
    if (!err) {
        err = ant_plus_key_set(0);
    }
    if (!err) {
        err = ant_channel_init(&config);
    }
    return err;
}

int radio_ant_start(void)
{
    ant_err_t err = send_page();
    return err ? err : ant_channel_open(0);
}

uint32_t radio_ant_events(void)
{
    return atomic_get(&events);
}
