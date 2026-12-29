#ifndef EPS_CURRENT_MONITOR_H
#define EPS_CURRENT_MONITOR_H

#include <stdint.h>
#include "config.h"

struct AdcFilter {
  float samples[ADC_FILTER_WINDOW];
  uint8_t head;
  uint8_t count;
  float sum;
};

struct AdcCalibration {
  float zeroOffsetMV;
  float scale;
  float gain;
  float offsetMA;
};

struct LoadAdcReading {
  float adcMV;
  float currentMA;
  bool valid;
};

struct AdcMonitorState {
  AdcFilter filters[3];
  AdcCalibration calibration[3];
};

enum CurrentStatus : uint8_t {
    CURRENT_VALID = 0,
    CURRENT_OUT_OF_RANGE,      // ADC < MIN or > MAX
    CURRENT_REQ_INCONSISTENT   // in range but contradicts req_on state
};
CurrentStatus classifyCurrent(float adc_mV, bool req_on, float normal_mV);

void adcFilterInit(AdcFilter& filter);
float adcFilterPush(AdcFilter& filter, float rawMV);
void adcMonitorInit(AdcMonitorState& state);
void adcMonitorSetZeroOffset(AdcMonitorState& state, float offsetMV);
void adcMonitorSetLinearFit(AdcMonitorState& state, uint8_t loadIndex,
                            float gain, float offsetMA);
float adcMonitorCalibrateFromReference(AdcMonitorState& state, uint8_t loadIndex,
                                       float referenceCurrentMA, float measuredMV);
LoadAdcReading adcMonitorUpdate(AdcMonitorState& state, uint8_t loadIndex,
                                float rawMV);

#endif // EPS_CURRENT_MONITOR_H
