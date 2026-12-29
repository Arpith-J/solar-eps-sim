#include <cmath>
#include <limits>
#include <unity.h>
#include "current_monitor.h"

void test_normal_adc_mv_to_current_ma(void) {
  AdcMonitorState state;
  adcMonitorInit(state);
  LoadAdcReading p1 = adcMonitorUpdate(state, 0, P1_NORMAL_ADC_MV);
  LoadAdcReading p2 = adcMonitorUpdate(state, 1, P2_NORMAL_ADC_MV);
  LoadAdcReading p3 = adcMonitorUpdate(state, 2, P3_NORMAL_ADC_MV);
  TEST_ASSERT_TRUE(p1.valid);
  TEST_ASSERT_TRUE(p2.valid);
  TEST_ASSERT_TRUE(p3.valid);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, P1_NORMAL_CURRENT_MA, p1.currentMA);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, P2_NORMAL_CURRENT_MA, p2.currentMA);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, P3_NORMAL_CURRENT_MA, p3.currentMA);
}

void test_moving_average_window(void) {
  AdcMonitorState state;
  adcMonitorInit(state);
  for (int i = 0; i < ADC_FILTER_WINDOW - 1; i++) {
    adcMonitorUpdate(state, 0, 100.0f);
  }
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 50.0f,
                           adcMonitorUpdate(state, 0, 100.0f).currentMA);
  for (int i = 0; i < ADC_FILTER_WINDOW; i++) {
    adcMonitorUpdate(state, 0, 200.0f);
  }
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 100.0f,
                           adcMonitorUpdate(state, 0, 200.0f).currentMA);
}

void test_zero_offset_correction(void) {
  AdcMonitorState state;
  adcMonitorInit(state);
  adcMonitorSetZeroOffset(state, 4.94f);
  for (int i = 0; i < ADC_FILTER_WINDOW; i++) {
    adcMonitorUpdate(state, 0, P1_NORMAL_ADC_MV + 4.94f);
  }
  LoadAdcReading r = adcMonitorUpdate(state, 0, P1_NORMAL_ADC_MV + 4.94f);
  TEST_ASSERT_TRUE(r.valid);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, P1_NORMAL_CURRENT_MA, r.currentMA);
}

void test_calibration_from_reference_current(void) {
  AdcMonitorState state;
  adcMonitorInit(state);
  float scale = adcMonitorCalibrateFromReference(state, 1, P2_NORMAL_CURRENT_MA, 200.0f);
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, P2_NORMAL_ADC_MV / 200.0f, scale);
  for (int i = 0; i < ADC_FILTER_WINDOW; i++) {
    adcMonitorUpdate(state, 1, 200.0f);
  }
  LoadAdcReading r = adcMonitorUpdate(state, 1, 200.0f);
  TEST_ASSERT_TRUE(r.valid);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, P2_NORMAL_CURRENT_MA, r.currentMA);
}

void test_config_linear_fit_applied(void) {
  AdcMonitorState state;
  adcMonitorInit(state);
  adcMonitorSetLinearFit(state, 0, 0.9f, 1.5f);
  for (int i = 0; i < ADC_FILTER_WINDOW; i++) {
    adcMonitorUpdate(state, 0, P1_NORMAL_ADC_MV);
  }
  LoadAdcReading r = adcMonitorUpdate(state, 0, P1_NORMAL_ADC_MV);
  TEST_ASSERT_TRUE(r.valid);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.9f * P1_NORMAL_CURRENT_MA + 1.5f, r.currentMA);
}

void test_invalid_readings_rejected(void) {
  AdcMonitorState state;
  adcMonitorInit(state);
  LoadAdcReading high = adcMonitorUpdate(state, 0, ADC_MAX_VALID_MV + 10.0f);
  TEST_ASSERT_FALSE(high.valid);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, high.currentMA);

  adcMonitorInit(state);
  LoadAdcReading nanReading = adcMonitorUpdate(state, 0, std::numeric_limits<float>::quiet_NaN());
  TEST_ASSERT_FALSE(nanReading.valid);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, nanReading.currentMA);

  adcMonitorInit(state);
  for (int i = 0; i < ADC_FILTER_WINDOW; i++) adcMonitorUpdate(state, 0, -100.0f);
  LoadAdcReading negative = adcMonitorUpdate(state, 0, -100.0f);
  TEST_ASSERT_FALSE(negative.valid);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, negative.currentMA);

  LoadAdcReading badIndex = adcMonitorUpdate(state, 3, P1_NORMAL_ADC_MV);
  TEST_ASSERT_FALSE(badIndex.valid);
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_normal_adc_mv_to_current_ma);
  RUN_TEST(test_moving_average_window);
  RUN_TEST(test_zero_offset_correction);
  RUN_TEST(test_calibration_from_reference_current);
  RUN_TEST(test_config_linear_fit_applied);
  RUN_TEST(test_invalid_readings_rejected);
  return UNITY_END();
}
