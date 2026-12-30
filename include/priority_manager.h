#ifndef EPS_PRIORITY_MANAGER_H
#define EPS_PRIORITY_MANAGER_H

#include <stdint.h>
#include "telemetry.h"

enum class ShedCause : uint8_t {
  NONE = 0,
  POWER_SHORTAGE,
  LOCKOUT,
  STARTUP_DISARMED,
  HARD_GATE
};

struct PriorityInput {
  uint32_t now_ms;
  float availablePower_mW;
  bool batteryOk;
  bool powerDataValid;
  bool lockoutHigh[3];
  bool startupDisarmed[3];
};

struct PriorityDecision {
  bool reqOn[3];
  DisconnectReason disconnectReason[3];
  OperatingMode operatingMode;
};

struct RestoreTimerState {
  bool holdActive;
  uint32_t holdRemainingMs;
  bool gapActive;
  uint32_t gapRemainingMs;
};

class PriorityManager {
 public:
  PriorityManager();
  void seedStartupLockout(uint32_t timestampMs, const bool lockoutHigh[3]);
  PriorityDecision evaluate(const PriorityInput& input);
  const EventRing& eventHistory() const { return events_; }
  EventRing& eventHistoryMutable() { return events_; }
  ShedCause shedCause(uint8_t index) const {
    return (index < 3) ? shedCause_[index] : ShedCause::NONE;
  }
  RestoreTimerState restoreTimerState(uint8_t load) const;

 private:
  bool prevReqOn_[3];
  bool prevLockoutHigh_[3];
  bool everEvaluated_;
  bool restoreCandidateActive_[3];
  uint32_t restoreCandidateSinceMs_[3];
  ShedCause shedCause_[3];
  bool lastStartupValid_;
  uint32_t lastStartupMs_;
  uint32_t lastNowMs_;
  bool gapBlocked_[3];
  EventRing events_;
};

#endif // EPS_PRIORITY_MANAGER_H
