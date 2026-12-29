#ifndef EPS_ADC_READER_H
#define EPS_ADC_READER_H

#include <stdint.h>

void initAdcHardware();
float readRawAdcMilliVolts(uint8_t loadIndex);

#endif // EPS_ADC_READER_H
