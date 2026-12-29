#include "telemetry.h"

StartupLockoutState classifyStartupLockout(bool lock1, bool lock2, bool lock3) {
  StartupLockoutState state{};
  state.lockHigh[0] = lock1;
  state.lockHigh[1] = lock2;
  state.lockHigh[2] = lock3;
  for (uint8_t i = 0; i < 3; i++) {
    state.event[i] = state.lockHigh[i] ? LockoutEventType::STARTUP_DISARMED
                                      : LockoutEventType::NONE;
  }
  return state;
}

void eventRingInit(EventRing& ring) {
  ring.head = 0;
  ring.count = 0;
  for (uint8_t i = 0; i < 16; i++) {
    ring.records[i] = EventRecord{0, LockoutEventType::NONE, LoadIndex::P1};
  }
}

void eventRingPush(EventRing& ring, uint32_t timestampMs,
                   LockoutEventType type, LoadIndex load) {
  ring.records[ring.head] = EventRecord{timestampMs, type, load};
  ring.head = static_cast<uint8_t>((ring.head + 1) % 16);
  if (ring.count < 16) ring.count++;
}

bool timerElapsedMs(uint32_t nowMs, uint32_t& lastMs, uint32_t periodMs) {
  if (static_cast<uint32_t>(nowMs - lastMs) < periodMs) return false;
  lastMs = nowMs;
  return true;
}
