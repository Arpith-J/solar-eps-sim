#ifndef EPS_TELEMETRY_H
#define EPS_TELEMETRY_H

#include <stdint.h>
#include "config.h"
#include "current_monitor.h"

enum class LoadIndex : uint8_t { P1 = 0, P2 = 1, P3 = 2, COUNT = 3 };

enum class LockoutEventType : uint8_t {
  NONE = 0,
  STARTUP_DISARMED,
  FAULT_LATCHED,
  MANUAL_CLEARED
};

enum class ManualClearReason : uint8_t {
  NONE = 0,
  HARD_GATE,
  LOCKOUT
};

// §11 operating-condition table only; no other states.
enum class OperatingMode : uint8_t {
  NORMAL = 0,
  POWER_SHORTAGE_MODERATE,
  POWER_SHORTAGE_SEVERE,
  INSUFFICIENT_POWER,
  BATTERY_CUTOFF,
  INVALID_POWER_DATA
};

// §15 item 12: reason for each load disconnection.
enum class DisconnectReason : uint8_t {
  NONE = 0,
  POWER_SHORTAGE,
  LOCKOUT,
  BATTERY_CUTOFF,
  INVALID_DATA,
  STARTUP_DISARMED
};

enum class SwitchingEvent : uint8_t {
  NONE = 0,
  SHED,
  RESTORE
};

struct EventRecord {
  uint32_t timestampMs;
  LockoutEventType type;
  SwitchingEvent switching;
  LoadIndex load;
  ManualClearReason manualClearReason;
};

#define EVENT_RING_CAPACITY 16

struct EventRing {
  EventRecord records[EVENT_RING_CAPACITY];
  uint8_t head;
  uint8_t count;
};

struct TelemetrySnapshot {
  uint32_t uptimeMs;
  int32_t availablePower_mW;
  bool batteryOk;
  bool powerDataValid;
  OperatingMode operatingMode;
  float adcMV[3];
  float currentMA[3];
  bool currentValid[3];
  CurrentStatus currentStatus[3];
  float power_mW[3];
  bool reqOn[3];
  bool lockoutHigh[3];
  bool startupDisarmed[3];
  DisconnectReason disconnectReason[3];
  float totalConsumedPower_mW;
  float remainingBudget_mW;
  const EventRing* eventHistory;
};

void eventRingInit(EventRing& ring);
void eventRingPush(EventRing& ring, uint32_t timestampMs,
                   LockoutEventType type, LoadIndex load,
                   SwitchingEvent switching = SwitchingEvent::NONE,
                   ManualClearReason reason = ManualClearReason::NONE);
bool timerElapsedMs(uint32_t nowMs, uint32_t& lastMs, uint32_t periodMs);

#endif // EPS_TELEMETRY_H
