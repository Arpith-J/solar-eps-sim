#ifndef EPS_CONFIG_H
#define EPS_CONFIG_H

// All numeric constants from ESP32_Firmware_Requirements.pdf (handoff document).
// The handoff document is authoritative. No control-path literal outside this header.

// ---------------------------------------------------------------------------
// Serial (§06.4, §21)
// ---------------------------------------------------------------------------
#define SERIAL_BAUD_HZ 115200UL

// ---------------------------------------------------------------------------
// GPIO connections (§04)
// ---------------------------------------------------------------------------
#define P1_REQ_PIN 25
#define P1_IS_PIN  32
#define P1_LOCK_PIN 18

#define P2_REQ_PIN 26
#define P2_IS_PIN  33
#define P2_LOCK_PIN 19

#define P3_REQ_PIN 27
#define P3_IS_PIN  34
#define P3_LOCK_PIN 23

// ---------------------------------------------------------------------------
// Load specifications and nominal voltages (§02, §09)
// ---------------------------------------------------------------------------
#define P1_NOMINAL_VOLTAGE_MV 3300
#define P2_NOMINAL_VOLTAGE_MV 5000
#define P3_NOMINAL_VOLTAGE_MV 15000

#define P1_LOAD_RESISTANCE_OHM 68.0f
#define P2_LOAD_RESISTANCE_OHM 47.0f
#define P3_LOAD_RESISTANCE_OHM 330.0f

#define P1_NORMAL_CURRENT_MA 52.47f
#define P2_NORMAL_CURRENT_MA 110.79f
#define P3_NORMAL_CURRENT_MA 49.39f

#define P1_NOMINAL_POWER_MW 173.147f
#define P2_NOMINAL_POWER_MW 553.974f
#define P3_NOMINAL_POWER_MW 740.909f
#define TOTAL_LOAD_POWER_MW 1468.030f

// ---------------------------------------------------------------------------
// Hardware protection trip values (§02) — REFERENCE ONLY.
// §03 / §05: these are implemented in dedicated hardware circuits. The ESP32
// observes LOCK only and must NEVER implement soft OCP/OVP/UVP tripping.
// ---------------------------------------------------------------------------
#define P1_OVERCURRENT_TRIP_MA 149.6f
#define P2_OVERCURRENT_TRIP_MA 300.0f
#define P3_OVERCURRENT_TRIP_MA 149.6f

#define P1_UNDERVOLTAGE_TRIP_MV 2971
#define P2_UNDERVOLTAGE_TRIP_MV 4503
#define P3_UNDERVOLTAGE_TRIP_MV 13490

#define P1_OVERVOLTAGE_TRIP_MV 3630
#define P2_OVERVOLTAGE_TRIP_MV 5502
#define P3_OVERVOLTAGE_TRIP_MV 16482

// ---------------------------------------------------------------------------
// Current sensing (§08): INA301A1, shunt 0.1 ohm, gain 20 V/V
// Vsense = Iload * 0.1 * 20 = Iload * 2  ->  I(mA) = V_adc(mV) / 2
// ---------------------------------------------------------------------------
#define IS_SHUNT_RESISTANCE_OHM 0.1f
#define IS_AMPLIFIER_GAIN_V_PER_V 20.0f
#define IS_MV_PER_MA 2.0f

#define P1_NORMAL_ADC_MV 104.94f
#define P2_NORMAL_ADC_MV 221.58f
#define P3_NORMAL_ADC_MV 98.78f

// ---------------------------------------------------------------------------
// Priority thresholds (§11, §13): rounded-UP integer mW.
// Shedding uses these exact integers immediately, with no margin.
// ---------------------------------------------------------------------------
#define P1_CUMULATIVE_POWER_MW 173.147f
#define P1_P2_CUMULATIVE_POWER_MW 727.121f
#define ALL_LOADS_CUMULATIVE_POWER_MW 1468.030f

#define P1_AVAIL_THRESHOLD_MW 174
#define P2_AVAIL_THRESHOLD_MW 728
#define P3_AVAIL_THRESHOLD_MW 1469

// Restoration thresholds (§14 asymmetric restore-up margin of 5%, rounded UP per
// §11 convention): ceil(threshold * (1 + RESTORATION_POWER_MARGIN_PCT / 100)).
// INTERPRETATION: §14 specifies "Restoration power margin 5%" and recovery delays
// applied "when restoring eligible loads" but does not state the direction explicitly;
// restore-up is the locked-in interpretation and is tunable here. Shedding is unaffected.
#define P1_RESTORE_THRESHOLD_MW 183   // ceil(174 * 1.05) = 183
#define P2_RESTORE_THRESHOLD_MW 765   // ceil(728 * 1.05) = 765
#define P3_RESTORE_THRESHOLD_MW 1543  // ceil(1469 * 1.05) = 1543

// ---------------------------------------------------------------------------
// Power-side input selection (§10, §18)
// 1 = SimulatedPowerSource (Serial SET POWER/BATT/VALID commands),
// 0 = LivePowerSource stub (reports Power_Data_Valid=0 until §18 is agreed).
// ---------------------------------------------------------------------------
#define USE_SIMULATED_POWER_SOURCE 1
#define POWER_DATA_STALE_TIMEOUT_MS 0

// ---------------------------------------------------------------------------
// PROVISIONAL tunable constants (§14)
// PROVISIONAL — §14 says adjust after hardware testing. Handoff doc is
// authoritative. No MATLAB model exists in repo; do not fabricate one.
// ---------------------------------------------------------------------------
#define POWER_MONITOR_INTERVAL_MS    100
#define SERIAL_DISPLAY_INTERVAL_MS   500
#define LOAD_RESTORATION_DELAY_MS    2000
#define RESTORATION_POWER_MARGIN_PCT 5.0f
#define INTER_LOAD_STARTUP_GAP_MS    200
#define ADC_FILTER_WINDOW            16  // doc silent on window size
#define CURRENT_DEADBAND_FRAC        0.1f // provisional; §08.8 unspecified

// ADC validity limits (provisional; INA301 normal range ~99-222 mV at 0 dB attenuation)
#define ADC_ZERO_OFFSET_MV           0.0f
#define ADC_MIN_VALID_MV             0.0f
#define ADC_MAX_VALID_MV             950.0f

// §08.4 calibration — per-channel 2-point linear fit: I_true = a * I_measured + b
// Defaults identity until §19 step 8 calibration is performed.
// Procedure: with a known reference load (or inline ammeter), record ADC mV at
// two known currents (e.g. 0 mA and nominal), solve a and b, and paste here.
// DOC DISCREPANCY: §02 stated currents (52.47 / 110.79 / 49.39 mA) do not
// equal V/R at the stated nominal voltages and resistances (48.53 / 106.38 /
// 45.45 mA). Treat the stated currents as authoritative — they are what the
// ADC will measure and what §09 power calc uses. Do not "correct" to V/R.

#define P1_CAL_GAIN 1.0f
#define P1_CAL_OFFSET_MA 0.0f
#define P2_CAL_GAIN 1.0f
#define P2_CAL_OFFSET_MA 0.0f
#define P3_CAL_GAIN 1.0f
#define P3_CAL_OFFSET_MA 0.0f

#endif // EPS_CONFIG_H
