#ifndef FOOTPOD_SENSOR_H
#define FOOTPOD_SENSOR_H

#include "belt.h"

int sensor_init(void);
struct reading sensor_read(void);
uint16_t sensor_calibration_get(void);
void sensor_calibration_apply(uint16_t mm);
void sensor_poll(void);
#ifdef CONFIG_FOOTPOD_USB_TEST
enum bench_format { SPEED_DISTANCE, WITH_CADENCE, WITH_STRIDE };
enum bench_format sensor_test_format(void);
#endif

#endif
