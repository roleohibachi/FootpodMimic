#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <string.h>
#include "sensor.h"

LOG_MODULE_REGISTER(sensor, LOG_LEVEL_INF);

static const struct gpio_dt_spec hall = GPIO_DT_SPEC_GET(DT_PATH(zephyr_user), hall_gpios);
static struct gpio_callback hall_cb;
static struct belt belt;
static struct k_spinlock lock;

static uint64_t now_us(void)
{
    return k_ticks_to_us_floor64(k_uptime_ticks());
}

#ifdef CONFIG_FOOTPOD_USB_TEST
static uint64_t next_us;
static uint64_t end_us;
static uint32_t period_us;
static bool saw_hall;
static enum bench_format format;
static const struct device *const console = DEVICE_DT_GET(DT_CHOSEN(zephyr_console));
K_MSGQ_DEFINE(usb_input, sizeof(uint8_t), 96, 1);

static void usb_rx(const struct device *dev, void *user_data)
{
    ARG_UNUSED(user_data);
    if (!uart_irq_update(dev) || !uart_irq_rx_ready(dev)) {
        return;
    }
    uint8_t bytes[32];
    int n;
    do {
        n = uart_fifo_read(dev, bytes, sizeof(bytes));
        for (int i = 0; i < n; ++i) {
            (void)k_msgq_put(&usb_input, &bytes[i], K_NO_WAIT);
        }
    } while (n == sizeof(bytes));
}

enum bench_format sensor_test_format(void)
{
    k_spinlock_key_t key = k_spin_lock(&lock);
    enum bench_format current = period_us ? format : SPEED_DISTANCE;
    k_spin_unlock(&lock, key);
    return current;
}
#endif

static void hall_edge(const struct device *port, struct gpio_callback *cb, uint32_t pins)
{
    ARG_UNUSED(port);
    ARG_UNUSED(cb);
    ARG_UNUSED(pins);
    k_spinlock_key_t key = k_spin_lock(&lock);
#ifdef CONFIG_FOOTPOD_USB_TEST
    /* Real edges always take priority. Never measure across a source change. */
    if (!saw_hall) {
        belt.armed = false;
        period_us = 0;
    }
    saw_hall = true;
#endif
    belt_pulse(&belt, now_us());
    k_spin_unlock(&lock, key);
}

int sensor_init(void)
{
#ifdef CONFIG_FOOTPOD_USB_TEST
    /* CDC ACM won't enqueue a USB OUT transfer until RX is explicitly enabled. */
    if (device_is_ready(console) && !uart_irq_callback_user_data_set(console, usb_rx, NULL)) {
        uart_irq_rx_enable(console);
    } else {
        LOG_ERR("USB bench input unavailable");
    }
#endif
    if (!gpio_is_ready_dt(&hall)) {
        return -ENODEV;
    }
    int err = gpio_pin_configure_dt(&hall, GPIO_INPUT);
    if (err) {
        return err;
    }
    gpio_init_callback(&hall_cb, hall_edge, BIT(hall.pin));
    err = gpio_add_callback(hall.port, &hall_cb);
    if (err) {
        return err;
    }
    return gpio_pin_interrupt_configure_dt(&hall, GPIO_INT_EDGE_TO_ACTIVE);
}

uint16_t sensor_calibration_get(void)
{
    k_spinlock_key_t key = k_spin_lock(&lock);
    uint16_t mm = belt.mm_per_pulse ? belt.mm_per_pulse : BELT_MM_PER_PULSE;
    k_spin_unlock(&lock, key);
    return mm;
}

void sensor_calibration_apply(uint16_t mm)
{
    k_spinlock_key_t key = k_spin_lock(&lock);
    belt.mm_per_pulse = mm;
    k_spin_unlock(&lock, key);
}

struct reading sensor_read(void)
{
    k_spinlock_key_t key = k_spin_lock(&lock);
    struct belt snapshot = belt;
    k_spin_unlock(&lock, key);
    return belt_read(&snapshot, now_us());
}

#ifdef CONFIG_FOOTPOD_USB_TEST
/* Bench injection is opt-in over USB only. No stored settings, bootloader
 * commands or button handlers. After any Hall input, tests require power up
 * with the sensor disconnected. Test distance is cleared on power loss. */
static void test_command(const char *line)
{
    /* Vary optional RSC fields to diagnose phone parsers with the same image.
     * No synthetic gait data can be emitted from a physical Hall measurement. */
    if (!strcmp(line, "bench plain") || !strcmp(line, "bench cadence") ||
        !strcmp(line, "bench stride")) {
        format = !strcmp(line, "bench plain") ? SPEED_DISTANCE :
                 !strcmp(line, "bench cadence") ? WITH_CADENCE : WITH_STRIDE;
        LOG_INF("USB bench RSC format %d", format);
        return;
    }
    uint32_t kmh;
    if (!strcmp(line, "bench 8")) {
        kmh = 8;
    } else if (!strcmp(line, "bench 12")) {
        kmh = 12;
    } else if (!strcmp(line, "bench stop")) {
        kmh = 0;
    } else {
        return;
    }
    k_spinlock_key_t key = k_spin_lock(&lock);
    if (saw_hall) {
        k_spin_unlock(&lock, key);
        LOG_WRN("Hall input detected, ignoring test");
        return;
    }
    uint64_t now = now_us();
    if (kmh) {
        uint32_t interval = (belt.mm_per_pulse ? belt.mm_per_pulse : BELT_MM_PER_PULSE) * 3600U / kmh;
        if (!period_us) {
            belt.armed = false;
            belt_pulse(&belt, now);
        }
        period_us = interval;
        next_us = belt.last_us + interval;
        end_us = now + 180000000U;
    } else {
        period_us = 0;
    }
    k_spin_unlock(&lock, key);
    LOG_INF("USB bench pulses %u km/h", kmh);
}

void sensor_poll(void)
{
    static char command[24];
    static size_t length;
    uint8_t ch;

    for (unsigned i = 0; i < 32 && !k_msgq_get(&usb_input, &ch, K_NO_WAIT); i++) {
        if (ch == '\r' || ch == '\n') {
            if (length && length < sizeof(command)) {
                command[length] = '\0';
                test_command(command);
            }
            length = 0;
        } else if (length < sizeof(command)) {
            command[length++] = ch;
        }
    }

    k_spinlock_key_t key = k_spin_lock(&lock);
    uint64_t now = now_us();
    if (period_us && now >= end_us) {
        period_us = 0;
    }
    if (period_us && now >= next_us) {
        belt_pulse(&belt, next_us);
        next_us += period_us;
    }
    k_spin_unlock(&lock, key);
}
#else
void sensor_poll(void) {}
#endif
