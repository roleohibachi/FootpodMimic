#include "belt.h"

/* Reject pulses too fast for the 12-bit SDM speed field. This also catches
 * electrical bounce before a previous interval is available for comparison. */
static uint32_t calibration(const struct belt *belt)
{
    return belt->mm_per_pulse ? belt->mm_per_pulse : BELT_MM_PER_PULSE;
}

void belt_pulse(struct belt *belt, uint64_t now_us)
{
    uint64_t dt = now_us - belt->last_us;
    uint32_t scale = calibration(belt);
    uint32_t min_interval = (scale * 256000U + 4094U) / 4095U;
    if (!belt->armed || dt > BELT_STOP_US) {
        belt->armed = true;
        belt->last_us = now_us;
        belt->previous_us = 0;
        belt->count = 0;
        belt->next = 0;
        return;
    }
    if (dt < min_interval || dt <= belt->previous_us / 2U) {
        return;
    }
    belt->last_us = now_us;
    belt->previous_us = dt;
    belt->distance_mm += scale;
    belt->interval_us[belt->next] = dt;
    belt->next = (belt->next + 1U) % 3U;
    if (belt->count < 3U) {
        belt->count++;
    }
}

struct reading belt_read(const struct belt *belt, uint64_t now_us)
{
    struct reading result = {.distance_mm = belt->distance_mm};
    /* Stopping generates no interrupt. Expire the speed on every read, even
     * when the last three measured intervals still imply motion. */
    if (!belt->count || now_us - belt->last_us >= BELT_STOP_US) {
        return result;
    }
    uint32_t total = 0;
    for (uint8_t i = 0; i < belt->count; i++) {
        total += belt->interval_us[i];
    }
    uint32_t numerator = calibration(belt) * 256000U * belt->count;
    result.speed256 = (numerator + total / 2U) / total;
    return result;
}
