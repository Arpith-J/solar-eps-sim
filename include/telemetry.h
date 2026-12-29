#ifndef EPS_TELEMETRY_H
#define EPS_TELEMETRY_H

#include <stdint.h>
#include "config.h"

enum class LoadIndex : uint8_t { P1 = 0, P2 = 1, P3 = 2, COUNT = 3 };

enum class LockoutEventType : uint8_t {
  NONE = 0,
  STARTUP_DISARMED,
  FAULT_LATCHED
};

struct StartupLockoutState {
  bool lockHigh[3];
  LockoutEventType event[3];
};

struct EventRecord {
  uint32_t timestampMs;
  LockoutEventType type;
  LoadIndex load;
};

struct EventRing {
  EventRecord records[16];
  uint8_t head;
  uint8_t count;
};

struct TelemetrySnapshot {
  uint32_t uptimeMs;
  bool powerDataValid;
  bool batteryOk;
  int32_t availablePowerMW;
  float adcMV[3];
  float currentMA[3];
  bool currentValid[3];
  bool lockHigh[3];
  LockoutEventType lockoutEvent[3];
  bool req[3];
};

StartupLockoutState classifyStartupLockout(bool lock1, bool lock2, bool lock3);
void eventRingInit(EventRing& ring);
void eventRingPush(EventRing& ring, uint32_t timestampMs,
                   LockoutEventType type, LoadIndex load);
bool timerElapsedMs(uint32_t nowMs, uint32_t& lastMs, uint32_t periodMs);

#endif // EPS_TELEMETRY_H
