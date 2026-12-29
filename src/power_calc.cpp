#include "power_calc.h"

PowerCalculation calculateLoadPower(const float currentMA[3],
                                    int32_t availablePower_mW) {
  PowerCalculation calc{};
  const float nominalVoltageV[3] = {
    P1_NOMINAL_VOLTAGE_MV / 1000.0f,
    P2_NOMINAL_VOLTAGE_MV / 1000.0f,
    P3_NOMINAL_VOLTAGE_MV / 1000.0f
  };
  for (uint8_t i = 0; i < 3; i++) {
    calc.loadPower_mW[i] = nominalVoltageV[i] * currentMA[i];
    calc.totalPower_mW += calc.loadPower_mW[i];
  }
  calc.remainingBudget_mW = static_cast<float>(availablePower_mW) - calc.totalPower_mW;
  return calc;
}

OperatingMode deriveOperatingMode(bool powerDataValid, bool batteryOk,
                                  int32_t availablePower_mW) {
  if (!powerDataValid) return OperatingMode::INVALID_POWER_DATA;
  if (!batteryOk) return OperatingMode::BATTERY_CUTOFF;
  if (availablePower_mW >= P3_AVAIL_THRESHOLD_MW) return OperatingMode::NORMAL;
  if (availablePower_mW >= P2_AVAIL_THRESHOLD_MW) return OperatingMode::POWER_SHORTAGE_MODERATE;
  if (availablePower_mW >= P1_AVAIL_THRESHOLD_MW) return OperatingMode::POWER_SHORTAGE_SEVERE;
  return OperatingMode::INSUFFICIENT_POWER;
}
