#ifndef EPS_POWER_CALC_H
#define EPS_POWER_CALC_H

#include <stdint.h>
#include "telemetry.h"

struct PowerCalculation {
  float loadPower_mW[3];
  float totalPower_mW;
  float remainingBudget_mW;
};

// §09: estimated power using nominal load voltages (3.3 / 5.0 / 15.0 V),
// because direct output voltage measurement is not connected to the ESP32.
// remainingBudget_mW is returned SIGNED (available - total); do not clamp here.
// A negative value is information: the requested load set exceeds available
// power. Output sinks clamp the display if desired.
PowerCalculation calculateLoadPower(const float currentMA[3],
                                    int32_t availablePower_mW);
OperatingMode deriveOperatingMode(bool powerDataValid, bool batteryOk,
                                  int32_t availablePower_mW);

#endif // EPS_POWER_CALC_H
