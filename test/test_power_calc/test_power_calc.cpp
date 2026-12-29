#include <unity.h>
#include "power_calc.h"

void test_nominal_load_powers(void) {
  const float currents[3] = {P1_NORMAL_CURRENT_MA, P2_NORMAL_CURRENT_MA, P3_NORMAL_CURRENT_MA};
  PowerCalculation calc = calculateLoadPower(currents, 2000);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 173.147f, calc.loadPower_mW[0]);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 553.95f, calc.loadPower_mW[1]);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 740.85f, calc.loadPower_mW[2]);
  TEST_ASSERT_FLOAT_WITHIN(0.5f, 1468.030f, calc.totalPower_mW);
  TEST_ASSERT_FLOAT_WITHIN(0.5f, 532.0f, calc.remainingBudget_mW);
}

void test_negative_remaining_budget_signed(void) {
  const float currents[3] = {P1_NORMAL_CURRENT_MA, P2_NORMAL_CURRENT_MA, P3_NORMAL_CURRENT_MA};
  PowerCalculation calc = calculateLoadPower(currents, 400);
  TEST_ASSERT_FLOAT_WITHIN(0.5f, -1068.0f, calc.remainingBudget_mW);
  TEST_ASSERT_TRUE(calc.remainingBudget_mW < 0.0f);
}

void test_zero_currents(void) {
  const float currents[3] = {0.0f, 0.0f, 0.0f};
  PowerCalculation calc = calculateLoadPower(currents, 2000);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, calc.loadPower_mW[0]);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, calc.loadPower_mW[1]);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, calc.loadPower_mW[2]);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, calc.totalPower_mW);
  TEST_ASSERT_EQUAL_FLOAT(2000.0f, calc.remainingBudget_mW);
}

void test_operating_mode_section_11_table(void) {
  TEST_ASSERT_EQUAL(OperatingMode::INVALID_POWER_DATA,
                    deriveOperatingMode(false, true, 2000));
  TEST_ASSERT_EQUAL(OperatingMode::BATTERY_CUTOFF,
                    deriveOperatingMode(true, false, 2000));
  TEST_ASSERT_EQUAL(OperatingMode::NORMAL,
                    deriveOperatingMode(true, true, 2000));
  TEST_ASSERT_EQUAL(OperatingMode::NORMAL,
                    deriveOperatingMode(true, true, 1469));
  TEST_ASSERT_EQUAL(OperatingMode::POWER_SHORTAGE_MODERATE,
                    deriveOperatingMode(true, true, 1000));
  TEST_ASSERT_EQUAL(OperatingMode::POWER_SHORTAGE_MODERATE,
                    deriveOperatingMode(true, true, 728));
  TEST_ASSERT_EQUAL(OperatingMode::POWER_SHORTAGE_SEVERE,
                    deriveOperatingMode(true, true, 400));
  TEST_ASSERT_EQUAL(OperatingMode::POWER_SHORTAGE_SEVERE,
                    deriveOperatingMode(true, true, 174));
  TEST_ASSERT_EQUAL(OperatingMode::INSUFFICIENT_POWER,
                    deriveOperatingMode(true, true, 0));
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_nominal_load_powers);
  RUN_TEST(test_negative_remaining_budget_signed);
  RUN_TEST(test_zero_currents);
  RUN_TEST(test_operating_mode_section_11_table);
  return UNITY_END();
}
