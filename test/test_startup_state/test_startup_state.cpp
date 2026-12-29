#include <unity.h>
#include "startup_state.h"

void test_startup_lockout_all_armed(void) {
  StartupLockoutState s = classifyStartupLockout(false, false, false);
  TEST_ASSERT_FALSE(s.lockHigh[0]);
  TEST_ASSERT_FALSE(s.lockHigh[1]);
  TEST_ASSERT_FALSE(s.lockHigh[2]);
}

void test_startup_lockout_mixed_raw_samples(void) {
  StartupLockoutState s = classifyStartupLockout(true, false, true);
  TEST_ASSERT_TRUE(s.lockHigh[0]);
  TEST_ASSERT_FALSE(s.lockHigh[1]);
  TEST_ASSERT_TRUE(s.lockHigh[2]);
}

void test_startup_lockout_all_disarmed(void) {
  StartupLockoutState s = classifyStartupLockout(true, true, true);
  for (uint8_t i = 0; i < 3; i++) {
    TEST_ASSERT_TRUE(s.lockHigh[i]);
  }
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_startup_lockout_all_armed);
  RUN_TEST(test_startup_lockout_mixed_raw_samples);
  RUN_TEST(test_startup_lockout_all_disarmed);
  return UNITY_END();
}
