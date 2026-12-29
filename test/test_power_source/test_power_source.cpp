#include <unity.h>
#include "power_source.h"

void test_live_power_source_never_reports_valid(void) {
  LivePowerSource live;
  PowerSource* src = &live;
  for (int i = 0; i < 10; i++) {
    TEST_ASSERT_FALSE(src->validatePowerData());
    TEST_ASSERT_FALSE(src->readBatteryStatus());
    TEST_ASSERT_EQUAL_INT32(0, src->readAvailablePower_mW());
  }
}

void test_simulated_defaults_are_invalid_and_safe(void) {
  SimulatedPowerSource sim;
  PowerSource* src = &sim;
  TEST_ASSERT_FALSE(src->validatePowerData());
  TEST_ASSERT_FALSE(src->readBatteryStatus());
  TEST_ASSERT_EQUAL_INT32(0, src->readAvailablePower_mW());
}

void test_simulated_setters_via_interface(void) {
  SimulatedPowerSource sim;
  PowerSource* src = &sim;
  sim.setAvailablePower_mW(2000);
  sim.setBatteryStatus(true);
  sim.setPowerDataValid(true);
  TEST_ASSERT_EQUAL_INT32(2000, src->readAvailablePower_mW());
  TEST_ASSERT_TRUE(src->readBatteryStatus());
  TEST_ASSERT_TRUE(src->validatePowerData());

  sim.setAvailablePower_mW(-50);
  TEST_ASSERT_EQUAL_INT32(0, src->readAvailablePower_mW());
  sim.setPowerDataValid(false);
  TEST_ASSERT_FALSE(src->validatePowerData());
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_live_power_source_never_reports_valid);
  RUN_TEST(test_simulated_defaults_are_invalid_and_safe);
  RUN_TEST(test_simulated_setters_via_interface);
  return UNITY_END();
}
