#ifndef FOOTPOD_RADIO_ANT_H
#define FOOTPOD_RADIO_ANT_H

#include <stdint.h>

int radio_ant_init(void);
int radio_ant_start(void);
uint32_t radio_ant_events(void);

#endif
