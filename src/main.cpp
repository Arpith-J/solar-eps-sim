#include <Arduino.h>
#include "config.h"
#include "telemetry.h"
#include "startup_state.h"
#include "lock_input_mapper.h"
#include "hardware_init.h"
#include "adc_reader.h"
#include "current_monitor.h"
#include "power_calc.h"
#include "power_source.h"
#include "priority_manager.h"
#include "reporter_format.h"
#include "serial_command_parser.h"
#include "serial_reporter.h"

#if USE_SIMULATED_POWER_SOURCE
static SimulatedPowerSource g_simulatedPowerSource;
static PowerSource* g_powerSource = &g_simulatedPowerSource;
#else
static LivePowerSource g_livePowerSource;
static PowerSource* g_powerSource = &g_livePowerSource;
#endif

static TelemetrySnapshot g_telemetry{};
static AdcMonitorState g_adcMonitor{};
static PriorityManager g_priorityManager;
static StartupLockoutState g_startupLockout{};
static LockInputMapper g_lockInputMapper{};
static bool g_bootLockHigh[3] = {false, false, false};
static const uint8_t g_reqPins[3] = {P1_REQ_PIN, P2_REQ_PIN, P3_REQ_PIN};
static const float g_normalAdcMV[3] = {P1_NORMAL_ADC_MV, P2_NORMAL_ADC_MV,
                                       P3_NORMAL_ADC_MV};
static uint32_t g_lastMonitorMs = 0;
#if USE_SIMULATED_POWER_SOURCE
static SerialCommandParser g_commandParser(
    &g_simulatedPowerSource, &g_priorityManager.eventHistoryMutable(), true);
#else
static SerialCommandParser g_commandParser(
    nullptr, &g_priorityManager.eventHistoryMutable(), false);
#endif
static SerialReporter g_serialReporter(&g_telemetry, &g_priorityManager);

static void printStatusNow() { g_serialReporter.printNow(); }

void setup() {
  // §06.5 & §06.9: set all REQ outputs LOW before ANY other init, including
  // Serial.begin() — a reset during USB CDC enumeration must not leave REQ floating.
  pinMode(P1_REQ_PIN, OUTPUT); digitalWrite(P1_REQ_PIN, LOW);
  pinMode(P2_REQ_PIN, OUTPUT); digitalWrite(P2_REQ_PIN, LOW);
  pinMode(P3_REQ_PIN, OUTPUT); digitalWrite(P3_REQ_PIN, LOW);

  initLockoutInputs();
  bool bootLock[3] = {sampleLockoutHigh(0), sampleLockoutHigh(1), sampleLockoutHigh(2)};
  initAdcInputs();
  initAdcHardware();
  adcMonitorInit(g_adcMonitor);

  Serial.begin(SERIAL_BAUD_HZ);

  // §10 / §18: PowerSource init. Defaults: Power_Data_Valid=0, Battery_OK=0.
  g_telemetry.powerDataValid = g_powerSource->validatePowerData();
  g_telemetry.batteryOk = g_powerSource->readBatteryStatus();
  g_telemetry.availablePower_mW = g_powerSource->readAvailablePower_mW();
  g_telemetry.operatingMode = deriveOperatingMode(
      g_telemetry.powerDataValid, g_telemetry.batteryOk, g_telemetry.availablePower_mW);
  g_telemetry.uptimeMs = 0;
  g_telemetry.eventHistory = &g_priorityManager.eventHistory();
  g_lastMonitorMs = 0;

  g_startupLockout = classifyStartupLockout(bootLock[0], bootLock[1], bootLock[2]);
  for (uint8_t i = 0; i < 3; i++) {
    g_bootLockHigh[i] = g_startupLockout.lockHigh[i];
    g_telemetry.lockoutHigh[i] = g_startupLockout.lockHigh[i];
    g_telemetry.startupDisarmed[i] = g_bootLockHigh[i];
    g_telemetry.reqOn[i] = false;
    g_telemetry.disconnectReason[i] = DisconnectReason::NONE;
    g_telemetry.currentStatus[i] = CURRENT_OUT_OF_RANGE;
    g_telemetry.currentValid[i] = false;
  }
  g_priorityManager.seedStartupLockout(0, g_bootLockHigh);
  lockInputMapperInit(g_lockInputMapper, g_bootLockHigh);
  g_commandParser.syncGates(0, g_telemetry.batteryOk,
                            g_telemetry.powerDataValid, g_telemetry.lockoutHigh);
}

void loop() {
  uint32_t now = millis();
  g_telemetry.uptimeMs = now;
  g_commandParser.poll(Serial, printStatusNow);
  if (timerElapsedMs(now, g_lastMonitorMs, POWER_MONITOR_INTERVAL_MS)) {
    g_telemetry.powerDataValid = g_powerSource->validatePowerData();
    g_telemetry.batteryOk = g_powerSource->readBatteryStatus();
    g_telemetry.availablePower_mW = g_powerSource->readAvailablePower_mW();
    g_telemetry.operatingMode = deriveOperatingMode(
        g_telemetry.powerDataValid, g_telemetry.batteryOk, g_telemetry.availablePower_mW);
    bool adcValid[3] = {false, false, false};
    for (uint8_t i = 0; i < 3; i++) {
      LoadAdcReading r = adcMonitorUpdate(g_adcMonitor, i, readRawAdcMilliVolts(i));
      g_telemetry.adcMV[i] = r.adcMV;
      g_telemetry.currentMA[i] = r.currentMA;
      g_telemetry.currentValid[i] = r.valid;
      adcValid[i] = r.valid;
    }
    PowerCalculation calc = calculateLoadPower(g_telemetry.currentMA,
                                               g_telemetry.availablePower_mW);
    for (uint8_t i = 0; i < 3; i++) g_telemetry.power_mW[i] = calc.loadPower_mW[i];
    g_telemetry.totalConsumedPower_mW = calc.totalPower_mW;
    g_telemetry.remainingBudget_mW = calc.remainingBudget_mW;

    bool lockSample[3] = {sampleLockoutHigh(0), sampleLockoutHigh(1),
                          sampleLockoutHigh(2)};
    bool startupDisarmed[3] = {false, false, false};
    bool mappedLockoutHigh[3] = {false, false, false};
    lockInputMapperUpdate(g_lockInputMapper, lockSample, startupDisarmed,
                          mappedLockoutHigh);
    for (uint8_t i = 0; i < 3; i++) {
      g_telemetry.lockoutHigh[i] = lockSample[i];
      g_telemetry.startupDisarmed[i] = startupDisarmed[i];
    }

    PriorityInput input{};
    input.now_ms = now;
    input.availablePower_mW = g_telemetry.availablePower_mW;
    input.batteryOk = g_telemetry.batteryOk;
    input.powerDataValid = g_telemetry.powerDataValid;
    for (uint8_t i = 0; i < 3; i++) {
      input.lockoutHigh[i] = mappedLockoutHigh[i];
      input.startupDisarmed[i] = startupDisarmed[i];
    }
    PriorityDecision decision = g_priorityManager.evaluate(input);
    g_commandParser.syncGates(now, g_telemetry.batteryOk,
                              g_telemetry.powerDataValid, g_telemetry.lockoutHigh);
    g_telemetry.operatingMode = decision.operatingMode;
    for (uint8_t i = 0; i < 3; i++) {
      g_telemetry.reqOn[i] =
          g_commandParser.effectiveReqOn(i, decision.reqOn[i]);
      g_telemetry.disconnectReason[i] =
          (g_commandParser.manualActive(i) && g_commandParser.manualReq(i))
              ? DisconnectReason::NONE
              : decision.disconnectReason[i];
      digitalWrite(g_reqPins[i], g_telemetry.reqOn[i] ? HIGH : LOW);
      g_telemetry.currentStatus[i] = adcValid[i]
          ? classifyCurrent(g_telemetry.adcMV[i], g_telemetry.reqOn[i],
                            g_normalAdcMV[i])
          : CURRENT_OUT_OF_RANGE;
      g_telemetry.currentValid[i] =
          (g_telemetry.currentStatus[i] == CURRENT_VALID);
    }
  }
  g_serialReporter.tick(now);
}
