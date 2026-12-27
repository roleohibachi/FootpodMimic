#include <assert.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include "ftms.h"

int main(void)
{
    uint8_t data[7];
    struct reading m = {.speed256 = 569, .distance_mm = 1234567};
    const uint8_t expected[] = {4, 0, 0x20, 0x03, 0xd2, 0x04, 0};
    ftms_encode(data, m);
    assert(!memcmp(data, expected, sizeof(data)));
    m.speed256 = 0;
    m.distance_mm = 0;
    ftms_encode(data, m);
    const uint8_t zero[] = {4, 0, 0, 0, 0, 0, 0};
    assert(!memcmp(data, zero, sizeof(data)));
    m.speed256 = 4095;
    m.distance_mm = UINT64_C(16777216000);
    ftms_encode(data, m);
    assert(data[2] == 0x7f && data[3] == 0x16);
    assert(data[4] == 0 && data[5] == 0 && data[6] == 0);
    puts("FTMS speed, distance and rollover vectors passed");
}
