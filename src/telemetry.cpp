#include "telemetry.h"

void eventRingInit(EventRing& ring) {
  ring.head = 0;
  ring.count = 0;
  for (uint8_t i = 0; i < EVENT_RING_CAPACITY; i++) {
    ring.records[i] = EventRecord{0, LockoutEventType::NONE,
                                  SwitchingEvent::NONE, LoadIndex::P1,
                                  ManualClearReason::NONE};
  }
}

void eventRingPush(EventRing& ring, uint32_t timestampMs,
                   LockoutEventType type, LoadIndex load,
                   SwitchingEvent switching, ManualClearReason reason) {
  ring.records[ring.head] =
      EventRecord{timestampMs, type, switching, load, reason};
  ring.head = static_cast<uint8_t>((ring.head + 1) % EVENT_RING_CAPACITY);
  if (ring.count < EVENT_RING_CAPACITY) ring.count++;
}

bool timerElapsedMs(uint32_t nowMs, uint32_t& lastMs, uint32_t periodMs) {
  if (static_cast<uint32_t>(nowMs - lastMs) < periodMs) return false;
  lastMs = nowMs;
  return true;
}
