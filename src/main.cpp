#include <Arduino.h>
#include "config.h"
#include "telemetry.h"
#include "hardware_init.h"
#include "adc_reader.h"
#include "current_monitor.h"
#include "power_source.h"

#if USE_SIMULATED_POWER_SOURCE
static SimulatedPowerSource g_simulatedPowerSource;
static PowerSource* g_powerSource = &g_simulatedPowerSource;
#else
static LivePowerSource g_livePowerSource;
static PowerSource* g_powerSource = &g_livePowerSource;
#endif

static TelemetrySnapshot g_telemetry{};
static AdcMonitorState g_adcMonitor{};
static EventRing g_eventRing{};
static StartupLockoutState g_startupLockout{};
static uint32_t g_lastMonitorMs = 0;
static uint32_t g_lastDisplayMs = 0;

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
  g_telemetry.availablePowerMW = g_powerSource->readAvailablePower_mW();
  g_telemetry.uptimeMs = 0;
  eventRingInit(g_eventRing);
  g_lastMonitorMs = 0;
  g_lastDisplayMs = 0;

  // §12: classify LOCK HIGH at boot as STARTUP_DISARMED, not a runtime fault.
  g_startupLockout = classifyStartupLockout(bootLock[0], bootLock[1], bootLock[2]);
  for (uint8_t i = 0; i < 3; i++) {
    g_telemetry.lockHigh[i] = g_startupLockout.lockHigh[i];
    g_telemetry.lockoutEvent[i] = g_startupLockout.event[i];
    g_telemetry.req[i] = false;
    if (g_startupLockout.event[i] == LockoutEventType::STARTUP_DISARMED) {
      eventRingPush(g_eventRing, 0, LockoutEventType::STARTUP_DISARMED,
                    static_cast<LoadIndex>(i));
    }
  }
}

void loop() {
  uint32_t now = millis();
  g_telemetry.uptimeMs = now;
  if (timerElapsedMs(now, g_lastMonitorMs, POWER_MONITOR_INTERVAL_MS)) {
    g_telemetry.powerDataValid = g_powerSource->validatePowerData();
    g_telemetry.batteryOk = g_powerSource->readBatteryStatus();
    g_telemetry.availablePowerMW = g_powerSource->readAvailablePower_mW();
    for (uint8_t i = 0; i < 3; i++) {
      LoadAdcReading r = adcMonitorUpdate(g_adcMonitor, i, readRawAdcMilliVolts(i));
      g_telemetry.adcMV[i] = r.adcMV;
      g_telemetry.currentMA[i] = r.currentMA;
      g_telemetry.currentValid[i] = r.valid;
    }
  }
  // Control logic arrives in later work items; REQ stays LOW until valid +
  // battery OK + available power >= threshold (§06.8, §06.9, §13).
}
