#include "power_source.h"

SimulatedPowerSource::SimulatedPowerSource()
    : availablePowerMW_(0), batteryOk_(false), powerDataValid_(false) {}

int32_t SimulatedPowerSource::readAvailablePower_mW() const {
  return availablePowerMW_;
}

bool SimulatedPowerSource::readBatteryStatus() const {
  return batteryOk_;
}

bool SimulatedPowerSource::validatePowerData() const {
  return powerDataValid_;
}

void SimulatedPowerSource::setAvailablePower_mW(int32_t mw) {
  availablePowerMW_ = (mw < 0) ? 0 : mw;
}

void SimulatedPowerSource::setBatteryStatus(bool ok) {
  batteryOk_ = ok;
}

void SimulatedPowerSource::setPowerDataValid(bool valid) {
  powerDataValid_ = valid;
}

int32_t LivePowerSource::readAvailablePower_mW() const {
  return 0;
}

bool LivePowerSource::readBatteryStatus() const {
  return false;
}

bool LivePowerSource::validatePowerData() const {
  return false;
}
