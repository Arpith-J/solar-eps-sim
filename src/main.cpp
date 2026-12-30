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
#include "loop_body.h"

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
static LockInputMapper g_lockInputMapper{};
static uint32_t g_lastMonitorMs = 0;
#if USE_SIMULATED_POWER_SOURCE
static SerialCommandParser g_commandParser(
    &g_simulatedPowerSource, &g_priorityManager.eventHistoryMutable(), true);
#else
static SerialCommandParser g_commandParser(
    nullptr, &g_priorityManager.eventHistoryMutable(), false);
#endif
static SerialReporter g_serialReporter(&g_telemetry, &g_priorityManager);

static const uint8_t g_reqPins[3] = {P1_REQ_PIN, P2_REQ_PIN, P3_REQ_PIN};
static LoopDeps g_deps;

static uint32_t productionNowMs() { return millis(); }
static float productionReadAdc(uint8_t load) {
  return readRawAdcMilliVolts(load);
}
static bool productionReadLock(uint8_t load) { return sampleLockoutHigh(load); }
static void productionWriteReq(uint8_t load, bool on) {
  digitalWrite(g_reqPins[load], on ? HIGH : LOW);
}
static void printStatusNow() { g_serialReporter.printNow(); }
static void productionPollParser(SerialCommandParser* parser, uint32_t) {
  parser->poll(Serial, printStatusNow);
}
static void productionTickReporter(uint32_t nowMs) {
  g_serialReporter.tick(nowMs);
}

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

  Serial.begin(SERIAL_BAUD_HZ);

  g_deps.powerSource = g_powerSource;
  g_deps.manager = &g_priorityManager;
  g_deps.telemetry = &g_telemetry;
  g_deps.adcMonitor = &g_adcMonitor;
  g_deps.lockMapper = &g_lockInputMapper;
  g_deps.lastMonitorMs = &g_lastMonitorMs;
  g_deps.parser = &g_commandParser;
  g_deps.now_ms_fn = productionNowMs;
  g_deps.read_adc_fn = productionReadAdc;
  g_deps.read_lock_fn = productionReadLock;
  g_deps.write_req_fn = productionWriteReq;
  g_deps.poll_parser_fn = productionPollParser;
  g_deps.tick_reporter_fn = productionTickReporter;
  initLoopBody(g_deps, bootLock);
}

void loop() { runLoopTick(g_deps); }
