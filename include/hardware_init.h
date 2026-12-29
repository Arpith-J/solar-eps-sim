#ifndef EPS_HARDWARE_INIT_H
#define EPS_HARDWARE_INIT_H

#include "config.h"
#include "telemetry.h"

void initLockoutInputs();
bool sampleLockoutHigh(uint8_t loadIndex);
void initAdcInputs();

#endif // EPS_HARDWARE_INIT_H
