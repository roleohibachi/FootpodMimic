#include "ftms.h"

void ftms_encode(uint8_t data[7], struct reading reading)
{
    /* RSC speed is 1/256 m/s. FTMS is 0.01 km/h, rounded to nearest. */
    uint32_t speed = ((uint32_t)reading.speed256 * 360U + 128U) / 256U;
    uint32_t distance = (reading.distance_mm / 1000U) & 0xffffffU;
    data[0] = 0x04; /* Total Distance Present, instantaneous speed present */
    data[1] = 0;
    data[2] = speed;
    data[3] = speed >> 8;
    data[4] = distance;
    data[5] = distance >> 8;
    data[6] = distance >> 16;
}
