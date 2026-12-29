#include <Arduino.h>
#include "config.h"
#include "adc_reader.h"

void initAdcHardware() {
  // 0 dB attenuation keeps ~99-222 mV INA301 outputs in the calibrated linear range.
  analogSetAttenuation(ADC_0db);
}

float readRawAdcMilliVolts(uint8_t loadIndex) {
  // §08: calibrated millivolts from eFuse-calibrated ADC, never raw analogRead() counts.
  switch (loadIndex) {
    case 0: return static_cast<float>(analogReadMilliVolts(P1_IS_PIN));
    case 1: return static_cast<float>(analogReadMilliVolts(P2_IS_PIN));
    case 2: return static_cast<float>(analogReadMilliVolts(P3_IS_PIN));
    default: return 0.0f;
  }
}
