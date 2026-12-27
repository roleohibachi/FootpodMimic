#ifndef FOOTPOD_FTMS_H
#define FOOTPOD_FTMS_H

#include <stdint.h>
#include "belt.h"

/* Seven bytes: flags, speed in 0.01 km/h, total distance in metres. */
void ftms_encode(uint8_t data[7], struct reading reading);
int ftms_notify(struct reading reading);

#endif
