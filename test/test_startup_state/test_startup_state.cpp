#include <unity.h>
#include "telemetry.h"

void test_startup_lockout_all_armed(void) {
  StartupLockoutState s = classifyStartupLockout(false, false, false);
  TEST_ASSERT_FALSE(s.lockHigh[0]);
  TEST_ASSERT_FALSE(s.lockHigh[1]);
  TEST_ASSERT_FALSE(s.lockHigh[2]);
  TEST_ASSERT_EQUAL(LockoutEventType::NONE, s.event[0]);
  TEST_ASSERT_EQUAL(LockoutEventType::NONE, s.event[1]);
  TEST_ASSERT_EQUAL(LockoutEventType::NONE, s.event[2]);
}

void test_startup_lockout_high_is_disarmed_not_fault(void) {
  StartupLockoutState s = classifyStartupLockout(true, false, true);
  TEST_ASSERT_EQUAL(LockoutEventType::STARTUP_DISARMED, s.event[0]);
  TEST_ASSERT_EQUAL(LockoutEventType::NONE, s.event[1]);
  TEST_ASSERT_EQUAL(LockoutEventType::STARTUP_DISARMED, s.event[2]);
  for (uint8_t i = 0; i < 3; i++) {
    TEST_ASSERT_TRUE(s.event[i] != LockoutEventType::FAULT_LATCHED);
  }
}

void test_startup_lockout_all_disarmed(void) {
  StartupLockoutState s = classifyStartupLockout(true, true, true);
  for (uint8_t i = 0; i < 3; i++) {
    TEST_ASSERT_TRUE(s.lockHigh[i]);
    TEST_ASSERT_EQUAL(LockoutEventType::STARTUP_DISARMED, s.event[i]);
  }
}

void test_event_ring_init_and_push(void) {
  EventRing ring;
  eventRingInit(ring);
  TEST_ASSERT_EQUAL_UINT8(0, ring.head);
  TEST_ASSERT_EQUAL_UINT8(0, ring.count);

  eventRingPush(ring, 1234, LockoutEventType::STARTUP_DISARMED, LoadIndex::P2);
  TEST_ASSERT_EQUAL_UINT8(1, ring.count);
  TEST_ASSERT_EQUAL_UINT32(1234, ring.records[0].timestampMs);
  TEST_ASSERT_EQUAL(LockoutEventType::STARTUP_DISARMED, ring.records[0].type);
  TEST_ASSERT_EQUAL(LoadIndex::P2, ring.records[0].load);
}

void test_event_ring_rollover(void) {
  EventRing ring;
  eventRingInit(ring);
  for (uint8_t i = 0; i < 20; i++) {
    eventRingPush(ring, i, LockoutEventType::FAULT_LATCHED, LoadIndex::P1);
  }
  TEST_ASSERT_EQUAL_UINT8(16, ring.count);
  TEST_ASSERT_EQUAL_UINT8(4, ring.head);
  TEST_ASSERT_EQUAL_UINT32(4, ring.records[4].timestampMs);
  TEST_ASSERT_EQUAL_UINT32(19, ring.records[3].timestampMs);
}

void test_timer_elapsed_non_blocking(void) {
  uint32_t last = 1000;
  TEST_ASSERT_FALSE(timerElapsedMs(1099, last, 100));
  TEST_ASSERT_EQUAL_UINT32(1000, last);
  TEST_ASSERT_TRUE(timerElapsedMs(1100, last, 100));
  TEST_ASSERT_EQUAL_UINT32(1100, last);
  TEST_ASSERT_TRUE(timerElapsedMs(5000, last, 100));
  TEST_ASSERT_EQUAL_UINT32(5000, last);
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_startup_lockout_all_armed);
  RUN_TEST(test_startup_lockout_high_is_disarmed_not_fault);
  RUN_TEST(test_startup_lockout_all_disarmed);
  RUN_TEST(test_event_ring_init_and_push);
  RUN_TEST(test_event_ring_rollover);
  RUN_TEST(test_timer_elapsed_non_blocking);
  return UNITY_END();
}
