#ifndef FOOTPOD_BELT_H
#define FOOTPOD_BELT_H

#include <stdbool.h>
#include <stdint.h>

/* One falling edge per 686 mm. Field-calibrated against the treadmill display
 * (Dec 2026): the recovered AssaultRunner value of 710 mm/pulse read ~3.4% fast
 * (19:20 vs 20:00 min/mi), so it was scaled by the pace ratio. See FIELD-NOTES.md. */
#define BELT_MM_PER_PULSE 686U
#define BELT_CAL_MIN_MM 100U
#define BELT_CAL_MAX_MM 2000U
#define BELT_STOP_US 1000000U

struct belt {
    uint64_t last_us;
    uint64_t distance_mm;
    uint32_t interval_us[3];
    uint32_t previous_us;
    uint16_t mm_per_pulse;
    uint8_t next;
    uint8_t count;
    bool armed;
};

struct reading {
    uint64_t distance_mm;
    uint16_t speed256; /* 1/256 m/s for both RSC and SDM */
};

void belt_pulse(struct belt *belt, uint64_t now_us);
struct reading belt_read(const struct belt *belt, uint64_t now_us);

#endif
