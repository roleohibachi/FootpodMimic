#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "belt.h"
#include "sdm.h"

static void check_belt(void)
{
    struct belt belt = {0};
    const uint64_t start = UINT32_MAX - 50U;
    assert(!belt_read(&belt, start).speed256);
    belt_pulse(&belt, start);
    belt_pulse(&belt, start + 299);
    belt_pulse(&belt, start + 12000);
    assert(!belt_read(&belt, start + 18000).speed256);
    for (uint32_t i = 1; i <= 100; i++) {
        uint64_t pulse = start + i * 319500U;
        belt_pulse(&belt, pulse);
        belt_pulse(&belt, pulse + 80000);
        struct reading value = belt_read(&belt, pulse + 80001);
        assert(value.speed256 == 550);
        assert(value.distance_mm == i * 686U);
    }
    uint64_t now = belt.last_us;
    assert(belt_read(&belt, now + 999999).speed256 == 550);
    assert(belt_read(&belt, now + 1000000).speed256 == 0);
    now += UINT64_C(10000000000);
    assert(belt_read(&belt, now).speed256 == 0);
    belt_pulse(&belt, now);
    assert(!belt_read(&belt, now).speed256);
    belt_pulse(&belt, now + 213000);
    struct reading sample = belt_read(&belt, now + 213000);
    assert(sample.speed256 == 824 && sample.distance_mm == 69286U);
    belt_pulse(&belt, now + 1213000);
    belt_pulse(&belt, now + 2213001);
    assert(!belt_read(&belt, now + 2213001).speed256);
    assert(belt.distance_mm == 69972);

    /* Changing calibration affects future pulses and speed, preserving history. */
    struct belt changed = {0};
    belt_pulse(&changed, 1000000);
    belt_pulse(&changed, 1300000);
    assert(changed.distance_mm == 686);
    changed.mm_per_pulse = 700;
    belt_pulse(&changed, 1600000);
    assert(changed.distance_mm == 1386);
    assert(belt_read(&changed, 1600000).speed256 == 597);
}

static void check_pages(void)
{
    uint8_t packet[8];
    struct reading sample = {.speed256 = 569, .distance_mm = 266750};
    const uint8_t p1[] = {1, 50, 1, 10, 0xc2, 0x39, 0, 0};
    const uint8_t p2[] = {2, 255, 255, 0, 2, 0x39, 255, 0x91};
    const uint8_t p16[] = {16, 0, 0, 0, 0xc0, 0x0a, 1, 0};
    const uint8_t p22[] = {22, 7, 255, 255, 255, 255, 255, 255};
    assert(sdm_encode(packet, 1, sample, 257250) && !memcmp(p1, packet, 8));
    assert(sdm_encode(packet, 2, sample, 257250) && !memcmp(p2, packet, 8));
    assert(sdm_encode(packet, 16, sample, 0) && !memcmp(p16, packet, 8));
    assert(sdm_encode(packet, 22, sample, 0) && !memcmp(p22, packet, 8));
    assert(!sdm_encode(packet, 99, sample, 0));
    sample.speed256 = 0;
    assert(sdm_encode(packet, 2, sample, 0) && packet[4] == 0 && packet[5] == 0);
    assert(!(packet[7] & 1));
    for (unsigned v = 0; v <= 4095; v++) {
        sample.speed256 = v;
        sample.distance_mm = v * 125U;
        for (uint8_t page = 1; page <= 2; page++) {
            assert(sdm_encode(packet, page, sample, UINT64_C(9000000000)));
            assert((((packet[4] & 0xfU) << 8) | packet[5]) == v);
            if (page == 1) {
                assert((((unsigned)packet[3] << 4U) | (packet[4] >> 4)) == ((v * 2U) & 4095U));
            }
        }
    }
    sample.speed256 = 4096;
    assert(!sdm_encode(packet, 1, sample, 0));

    uint8_t slot = 0;
    uint32_t counts[82] = {0};
    for (unsigned i = 0; i < 132; i++) {
        uint8_t page = sdm_next_page(&slot);
        assert(page == 1 || page == 2 || page == 80 || page == 81);
        counts[page]++;
    }
    assert(!slot && counts[1] == 64 && counts[2] == 64 && counts[80] == 2 && counts[81] == 2);
}

int main(void)
{
    check_belt();
    check_pages();
    puts("PASS belt timing, filtering, restart, rollover, SDM encoding and schedule");
    return 0;
}
