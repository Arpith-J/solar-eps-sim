#include <cmath>
#include <limits>
#include "current_monitor.h"

CurrentStatus classifyCurrent(float adc_mV, bool req_on, float normal_mV) {
  if (!std::isfinite(adc_mV) || !std::isfinite(normal_mV) ||
      adc_mV < ADC_MIN_VALID_MV || adc_mV > ADC_MAX_VALID_MV) {
    return CURRENT_OUT_OF_RANGE;
  }
  const float threshold = CURRENT_DEADBAND_FRAC * normal_mV;
  if (req_on && adc_mV < threshold) return CURRENT_REQ_INCONSISTENT;
  if (!req_on && adc_mV > threshold) return CURRENT_REQ_INCONSISTENT;
  return CURRENT_VALID;
}

void adcFilterInit(AdcFilter& filter) {
  filter.head = 0;
  filter.count = 0;
  filter.sum = 0.0f;
  for (uint8_t i = 0; i < ADC_FILTER_WINDOW; i++) filter.samples[i] = 0.0f;
}

float adcFilterPush(AdcFilter& filter, float rawMV) {
  if (filter.count == ADC_FILTER_WINDOW) {
    filter.sum -= filter.samples[filter.head];
  } else {
    filter.count++;
  }
  filter.samples[filter.head] = rawMV;
  filter.sum += rawMV;
  filter.head = static_cast<uint8_t>((filter.head + 1) % ADC_FILTER_WINDOW);
  return (filter.count > 0) ? (filter.sum / static_cast<float>(filter.count)) : 0.0f;
}

void adcMonitorInit(AdcMonitorState& state) {
  const float gains[3] = {P1_CAL_GAIN, P2_CAL_GAIN, P3_CAL_GAIN};
  const float offsets[3] = {P1_CAL_OFFSET_MA, P2_CAL_OFFSET_MA, P3_CAL_OFFSET_MA};
  for (uint8_t i = 0; i < 3; i++) {
    adcFilterInit(state.filters[i]);
    state.calibration[i].zeroOffsetMV = ADC_ZERO_OFFSET_MV;
    state.calibration[i].scale = 1.0f;
    state.calibration[i].gain = gains[i];
    state.calibration[i].offsetMA = offsets[i];
  }
}

void adcMonitorSetZeroOffset(AdcMonitorState& state, float offsetMV) {
  for (uint8_t i = 0; i < 3; i++) state.calibration[i].zeroOffsetMV = offsetMV;
}

void adcMonitorSetLinearFit(AdcMonitorState& state, uint8_t loadIndex,
                            float gain, float offsetMA) {
  if (loadIndex >= 3) return;
  state.calibration[loadIndex].gain = gain;
  state.calibration[loadIndex].offsetMA = offsetMA;
}

float adcMonitorCalibrateFromReference(AdcMonitorState& state, uint8_t loadIndex,
                                       float referenceCurrentMA, float measuredMV) {
  if (loadIndex >= 3) return 0.0f;
  AdcCalibration& cal = state.calibration[loadIndex];
  float corrected = measuredMV - cal.zeroOffsetMV;
  if (referenceCurrentMA <= 0.0f || corrected <= 0.0f) return cal.scale;
  float expectedMV = referenceCurrentMA * IS_MV_PER_MA;
  cal.scale = expectedMV / corrected;
  return cal.scale;
}

LoadAdcReading adcMonitorUpdate(AdcMonitorState& state, uint8_t loadIndex,
                                float rawMV) {
  LoadAdcReading reading{std::numeric_limits<float>::quiet_NaN(), 0.0f, false};
  if (loadIndex >= 3 || !std::isfinite(rawMV)) return reading;

  float filteredMV = adcFilterPush(state.filters[loadIndex], rawMV);
  const AdcCalibration& cal = state.calibration[loadIndex];
  float correctedMV = (filteredMV - cal.zeroOffsetMV) * cal.scale;
  reading.adcMV = correctedMV;
  if (!std::isfinite(correctedMV) ||
      correctedMV < ADC_MIN_VALID_MV || correctedMV > ADC_MAX_VALID_MV) {
    reading.adcMV = std::numeric_limits<float>::quiet_NaN();
    return reading;
  }
  float measuredMA = correctedMV / IS_MV_PER_MA;
  reading.currentMA = cal.gain * measuredMA + cal.offsetMA;
  if (!std::isfinite(reading.currentMA)) {
    reading.currentMA = 0.0f;
    reading.adcMV = std::numeric_limits<float>::quiet_NaN();
    return reading;
  }
  reading.valid = true;
  return reading;
}
