#ifndef FOOTPOD_SDM_H
#define FOOTPOD_SDM_H

#include "belt.h"

#define SDM_DEVICE_ID 12345U
#define SDM_PERIOD 8134U
#define SDM_TYPE 124U
#define SDM_FREQUENCY 57U

/* Two copies of the same page. Alternate common pages after 64 data messages. */
uint8_t sdm_next_page(uint8_t *slot);
bool sdm_encode(uint8_t data[8], uint8_t page, struct reading value, uint64_t now_ms);

#endif
