#ifndef EPS_POWER_SOURCE_H
#define EPS_POWER_SOURCE_H

#include <stdint.h>

// §10 / §18: power-side interface. Control logic depends only on this abstract
// type; simulated and live power inputs are cleanly separable.
class PowerSource {
 public:
  virtual ~PowerSource() = default;
  virtual int32_t readAvailablePower_mW() const = 0;
  virtual bool readBatteryStatus() const = 0;
  virtual bool validatePowerData() const = 0;
};

// §10 simulated inputs. Serial command namespace:
//   SET POWER <mW> | SET BATT <0|1> | SET VALID <0|1>
// (parsed by SerialReporter; setters below are the only mutation API).
class SimulatedPowerSource : public PowerSource {
 public:
  SimulatedPowerSource();
  int32_t readAvailablePower_mW() const override;
  bool readBatteryStatus() const override;
  bool validatePowerData() const override;
  void setAvailablePower_mW(int32_t mw);
  void setBatteryStatus(bool ok);
  void setPowerDataValid(bool valid);

 private:
  int32_t availablePowerMW_;
  bool batteryOk_;
  bool powerDataValid_;
};

// TODO(§18): interface TBD. No GPIOs assigned to power-side signals.
// Reports Power_Data_Valid = false so all REQ stay LOW until agreed.
class LivePowerSource : public PowerSource {
 public:
  int32_t readAvailablePower_mW() const override;
  bool readBatteryStatus() const override;
  bool validatePowerData() const override;
};

#endif // EPS_POWER_SOURCE_H
