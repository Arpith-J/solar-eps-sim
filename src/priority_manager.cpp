#include "priority_manager.h"
#include "power_calc.h"

// §12: LOCK HIGH at boot is classified as STARTUP_DISARMED, not a runtime fault.
// Runtime LOCK LOW→HIGH transitions emit FAULT_LATCHED; both block their load
// without the firmware ever clearing the hardware latch.

static DisconnectReason disconnectReasonFor(const PriorityInput& input,
                                            uint8_t i, float shedThreshold) {
  if (!input.powerDataValid) return DisconnectReason::INVALID_DATA;
  if (!input.batteryOk) return DisconnectReason::BATTERY_CUTOFF;
  if (input.lockoutHigh[i]) return DisconnectReason::LOCKOUT;
  if (input.startupDisarmed[i]) return DisconnectReason::STARTUP_DISARMED;
  if (input.availablePower_mW < shedThreshold) return DisconnectReason::POWER_SHORTAGE;
  return DisconnectReason::NONE;
}

static ShedCause shedCauseFor(const PriorityInput& input, uint8_t i,
                              float shedThreshold) {
  if (!input.powerDataValid || !input.batteryOk) return ShedCause::HARD_GATE;
  if (input.lockoutHigh[i]) return ShedCause::LOCKOUT;
  if (input.startupDisarmed[i]) return ShedCause::STARTUP_DISARMED;
  if (input.availablePower_mW < shedThreshold) return ShedCause::POWER_SHORTAGE;
  return ShedCause::NONE;
}

PriorityManager::PriorityManager()
    : prevReqOn_{false, false, false},
      prevLockoutHigh_{false, false, false},
      everEvaluated_(false),
      restoreCandidateActive_{false, false, false},
      restoreCandidateSinceMs_{0, 0, 0},
      shedCause_{ShedCause::NONE, ShedCause::NONE, ShedCause::NONE},
      lastStartupValid_(false),
      lastStartupMs_(0),
      lastNowMs_(0),
      gapBlocked_{false, false, false} {
  eventRingInit(events_);
}

RestoreTimerState PriorityManager::restoreTimerState(uint8_t load) const {
  RestoreTimerState state{false, 0, false, 0};
  if (load >= 3) return state;
  if (restoreCandidateActive_[load]) {
    const uint32_t elapsed = (lastNowMs_ >= restoreCandidateSinceMs_[load])
        ? static_cast<uint32_t>(lastNowMs_ - restoreCandidateSinceMs_[load])
        : 0U;
    if (elapsed < LOAD_RESTORATION_DELAY_MS) {
      state.holdActive = true;
      state.holdRemainingMs = LOAD_RESTORATION_DELAY_MS - elapsed;
    }
  }
  if (gapBlocked_[load]) {
    const uint32_t elapsed = (lastNowMs_ >= lastStartupMs_)
        ? static_cast<uint32_t>(lastNowMs_ - lastStartupMs_)
        : 0U;
    if (elapsed < INTER_LOAD_STARTUP_GAP_MS) {
      state.gapActive = true;
      state.gapRemainingMs = INTER_LOAD_STARTUP_GAP_MS - elapsed;
    }
  }
  return state;
}

void PriorityManager::seedStartupLockout(uint32_t timestampMs,
                                         const bool lockoutHigh[3]) {
  for (uint8_t i = 0; i < 3; i++) {
    prevLockoutHigh_[i] = lockoutHigh[i];
    if (lockoutHigh[i]) {
      shedCause_[i] = ShedCause::STARTUP_DISARMED;
      eventRingPush(events_, timestampMs, LockoutEventType::STARTUP_DISARMED,
                    static_cast<LoadIndex>(i));
    }
  }
  everEvaluated_ = true;
}

PriorityDecision PriorityManager::evaluate(const PriorityInput& input) {
  PriorityDecision decision{};
  lastNowMs_ = input.now_ms;
  const float shedThreshold[3] = {
      static_cast<float>(P1_AVAIL_THRESHOLD_MW),
      static_cast<float>(P2_AVAIL_THRESHOLD_MW),
      static_cast<float>(P3_AVAIL_THRESHOLD_MW)
  };
  const float restoreThreshold[3] = {
      static_cast<float>(P1_RESTORE_THRESHOLD_MW),
      static_cast<float>(P2_RESTORE_THRESHOLD_MW),
      static_cast<float>(P3_RESTORE_THRESHOLD_MW)
  };

  if (everEvaluated_) {
    for (uint8_t i = 0; i < 3; i++) {
      if (input.lockoutHigh[i] && !prevLockoutHigh_[i]) {
        eventRingPush(events_, input.now_ms, LockoutEventType::FAULT_LATCHED,
                      static_cast<LoadIndex>(i));
      }
    }
  }
  for (uint8_t i = 0; i < 3; i++) prevLockoutHigh_[i] = input.lockoutHigh[i];
  everEvaluated_ = true;

  decision.operatingMode = deriveOperatingMode(
      input.powerDataValid, input.batteryOk,
      static_cast<int32_t>(input.availablePower_mW));

  const bool hardGate = !input.powerDataValid || !input.batteryOk;
  if (hardGate) {
    for (uint8_t i = 0; i < 3; i++) {
      restoreCandidateActive_[i] = false;
      restoreCandidateSinceMs_[i] = 0;
    }
  }

  bool restoreEligible[3] = {false, false, false};
  for (uint8_t i = 0; i < 3; i++) {
    const DisconnectReason reason =
        disconnectReasonFor(input, i, shedThreshold[i]);
    if (prevReqOn_[i]) {
      if (reason == DisconnectReason::NONE) {
        decision.reqOn[i] = true;
        decision.disconnectReason[i] = DisconnectReason::NONE;
        shedCause_[i] = ShedCause::NONE;
      } else {
        decision.reqOn[i] = false;
        decision.disconnectReason[i] = reason;
        shedCause_[i] = shedCauseFor(input, i, shedThreshold[i]);
      }
      restoreCandidateActive_[i] = false;
      continue;
    }

    if (reason != DisconnectReason::NONE) {
      decision.reqOn[i] = false;
      decision.disconnectReason[i] = reason;
      shedCause_[i] = shedCauseFor(input, i, shedThreshold[i]);
      restoreCandidateActive_[i] = false;
      continue;
    }

    decision.reqOn[i] = false;
    ShedCause cause = shedCause_[i];
    if (cause == ShedCause::NONE) cause = ShedCause::POWER_SHORTAGE;
    const bool useMargin = (cause == ShedCause::POWER_SHORTAGE);
    const float threshold =
        useMargin ? restoreThreshold[i] : shedThreshold[i];
    decision.disconnectReason[i] =
        useMargin ? DisconnectReason::POWER_SHORTAGE : DisconnectReason::NONE;

    if (useMargin) {
      if (input.availablePower_mW >= threshold) {
        if (!restoreCandidateActive_[i]) {
          restoreCandidateActive_[i] = true;
          restoreCandidateSinceMs_[i] = input.now_ms;
        }
        if (static_cast<uint32_t>(input.now_ms - restoreCandidateSinceMs_[i]) >=
            LOAD_RESTORATION_DELAY_MS) {
          restoreEligible[i] = true;
        }
      } else {
        restoreCandidateActive_[i] = false;
      }
    } else {
      restoreCandidateActive_[i] = false;
      restoreEligible[i] = (input.availablePower_mW >= threshold);
    }
  }

  for (uint8_t i = 0; i < 3; i++) {
    gapBlocked_[i] = false;
    if (!restoreEligible[i]) continue;
    if (lastStartupValid_ &&
        static_cast<uint32_t>(input.now_ms - lastStartupMs_) <
            INTER_LOAD_STARTUP_GAP_MS) {
      gapBlocked_[i] = true;
      break;
    }
    decision.reqOn[i] = true;
    decision.disconnectReason[i] = DisconnectReason::NONE;
    shedCause_[i] = ShedCause::NONE;
    restoreCandidateActive_[i] = false;
    lastStartupValid_ = true;
    lastStartupMs_ = input.now_ms;
    eventRingPush(events_, input.now_ms, LockoutEventType::NONE,
                  static_cast<LoadIndex>(i), SwitchingEvent::RESTORE);
    break;
  }

  for (uint8_t i = 0; i < 3; i++) {
    if (prevReqOn_[i] && !decision.reqOn[i]) {
      eventRingPush(events_, input.now_ms, LockoutEventType::NONE,
                    static_cast<LoadIndex>(i), SwitchingEvent::SHED);
    }
    prevReqOn_[i] = decision.reqOn[i];
  }
  return decision;
}
