#include <string.h>
#include "sdm.h"

uint8_t sdm_next_page(uint8_t *slot)
{
    uint8_t pos = *slot;
    *slot = (pos + 1U) % 132U;
    if (pos % 66U >= 64U) {
        return pos < 66U ? 80 : 81;
    }
    return (pos % 66U) & 2U ? 2 : 1;
}

bool sdm_encode(uint8_t data[8], uint8_t page, struct reading value, uint64_t now_ms)
{
    /* Speed has 4 integer bits and 8 fractional bits in both measurement pages.
     * A belt sensor cannot measure foot strikes, stride length or calories. */
    if (value.speed256 > 4095U) {
        return false;
    }
    memset(data, 0xff, 8);
    data[0] = page;
    switch (page) {
    case 1: {
        uint32_t distance16 = value.distance_mm * 16U / 1000U;
        data[1] = (now_ms / 5U) % 200U;
        data[2] = now_ms / 1000U;
        data[3] = distance16 >> 4;
        data[4] = (distance16 << 4) | (value.speed256 >> 8);
        data[5] = value.speed256;
        data[6] = 0;
        data[7] = 0;
        break;
    }
    case 2:
        data[3] = 0;
        data[4] = value.speed256 >> 8;
        data[5] = value.speed256;
        data[7] = 0x90U | (value.speed256 != 0); /* other location, good power */
        break;
    case 16: {
        uint32_t distance256 = value.distance_mm * 256U / 1000U;
        data[1] = data[2] = data[3] = 0;
        data[4] = distance256;
        data[5] = distance256 >> 8;
        data[6] = distance256 >> 16;
        data[7] = distance256 >> 24;
        break;
    }
    case 22:
        data[1] = 0x07; /* valid time, distance, speed */
        break;
    case 80:
        data[3] = 1;
        data[4] = 0xff; /* development manufacturer, 255 */
        data[5] = 0;
        data[6] = 1;
        data[7] = 0;
        break;
    case 81:
        data[3] = 1;
        data[4] = SDM_DEVICE_ID & 0xff;
        data[5] = SDM_DEVICE_ID >> 8;
        data[6] = data[7] = 0;
        break;
    default:
        return false;
    }
    return true;
}
