#include <unity.h>
#include <limits>
#include <string.h>
#include "loop_body.h"
#include "config.h"

namespace {

const bool kNoBootLock[3] = {false, false, false};

struct LoopHarness {
  SimulatedPowerSource source;
  PriorityManager manager;
  TelemetrySnapshot telemetry{};
  AdcMonitorState adcMonitor{};
  LockInputMapper lockMapper{};
  uint32_t lastMonitorMs = 0;
  uint32_t nowMs = 0;
  SerialCommandParser parser;
  LoopDeps deps{};
  float adcMV[3] = {P1_NORMAL_ADC_MV, P2_NORMAL_ADC_MV, P3_NORMAL_ADC_MV};
  bool lockHigh[3] = {false, false, false};
  bool reqPins[3] = {false, false, false};
  uint32_t reqHighTransitions[3] = {0, 0, 0};
  char pendingLine[COMMAND_LINE_BUFFER_SIZE] = {0};
  char lastResponse[COMMAND_RESPONSE_BUFFER_SIZE] = {0};
  bool hasResponse = false;
  int pollCalls = 0;
  int reporterTicks = 0;
  bool verifyPinsEachTick = true;

  LoopHarness() : parser(&source, &manager.eventHistoryMutable(), true) {}

  void boot(const bool bootLockHigh[3] = kNoBootLock);
  void tick();
  void drive(uint32_t durationMs);
  void injectCommand(const char* line);
  bool pinsMatch() const;
};

LoopHarness* g_harness = nullptr;

uint32_t fakeNowMs() { return g_harness->nowMs; }
float fakeReadAdc(uint8_t load) { return g_harness->adcMV[load]; }
bool fakeReadLock(uint8_t load) { return g_harness->lockHigh[load]; }

void fakeWriteReq(uint8_t load, bool on) {
  if (on && !g_harness->reqPins[load]) g_harness->reqHighTransitions[load]++;
  g_harness->reqPins[load] = on;
}

void fakePollParser(SerialCommandParser* parser, uint32_t nowMs) {
  (void)nowMs;
  LoopHarness& h = *g_harness;
  h.pollCalls++;
  if (h.pendingLine[0] == '\0') return;
  h.hasResponse = false;
  for (size_t i = 0; h.pendingLine[i] != '\0'; i++) {
    parser->feed(h.pendingLine[i], h.lastResponse, sizeof(h.lastResponse),
                 h.hasResponse);
  }
  h.pendingLine[0] = '\0';
}

void fakeTickReporter(uint32_t nowMs) {
  (void)nowMs;
  g_harness->reporterTicks++;
}

void LoopHarness::boot(const bool bootLockHigh[3]) {
  g_harness = this;
  deps.powerSource = &source;
  deps.manager = &manager;
  deps.telemetry = &telemetry;
  deps.adcMonitor = &adcMonitor;
  deps.lockMapper = &lockMapper;
  deps.lastMonitorMs = &lastMonitorMs;
  deps.parser = &parser;
  deps.now_ms_fn = fakeNowMs;
  deps.read_adc_fn = fakeReadAdc;
  deps.read_lock_fn = fakeReadLock;
  deps.write_req_fn = fakeWriteReq;
  deps.poll_parser_fn = fakePollParser;
  deps.tick_reporter_fn = fakeTickReporter;
  nowMs = 0;
  lastMonitorMs = 0;
  for (uint8_t i = 0; i < 3; i++) lockHigh[i] = bootLockHigh[i];
  initLoopBody(deps, bootLockHigh);
}

void LoopHarness::tick() {
  nowMs += POWER_MONITOR_INTERVAL_MS;
  runLoopTick(deps);
}

void LoopHarness::drive(uint32_t durationMs) {
  const uint32_t endMs = nowMs + durationMs;
  while (nowMs < endMs) {
    tick();
    if (verifyPinsEachTick) TEST_ASSERT_TRUE(pinsMatch());
  }
}

void LoopHarness::injectCommand(const char* line) {
  strncpy(pendingLine, line, sizeof(pendingLine) - 1);
  pendingLine[sizeof(pendingLine) - 1] = '\0';
  lastResponse[0] = '\0';
  hasResponse = false;
}

bool LoopHarness::pinsMatch() const {
  return reqPins[0] == telemetry.reqOn[0] &&
         reqPins[1] == telemetry.reqOn[1] &&
         reqPins[2] == telemetry.reqOn[2];
}

void bootWithPower(LoopHarness& h, int32_t availablePower_mW,
                   const bool bootLockHigh[3] = kNoBootLock) {
  h.source.setAvailablePower_mW(availablePower_mW);
  h.source.setBatteryStatus(true);
  h.source.setPowerDataValid(true);
  h.boot(bootLockHigh);
}

void assertReq(LoopHarness& h, bool p1, bool p2, bool p3) {
  TEST_ASSERT_EQUAL(p1, h.telemetry.reqOn[0]);
  TEST_ASSERT_EQUAL(p2, h.telemetry.reqOn[1]);
  TEST_ASSERT_EQUAL(p3, h.telemetry.reqOn[2]);
  TEST_ASSERT_EQUAL(p1, h.reqPins[0]);
  TEST_ASSERT_EQUAL(p2, h.reqPins[1]);
  TEST_ASSERT_EQUAL(p3, h.reqPins[2]);
}

uint8_t countEvent(const EventRing& ring, LockoutEventType type,
                   LoadIndex load, uint32_t& timestampMs) {
  uint8_t count = 0;
  timestampMs = 0;
  for (uint8_t i = 0; i < ring.count; i++) {
    if (ring.records[i].type == type && ring.records[i].load == load) {
      count++;
      timestampMs = ring.records[i].timestampMs;
    }
  }
  return count;
}

struct Section11Vector {
  int32_t availablePower_mW;
  bool batteryOk;
  bool powerDataValid;
  int8_t lockedLoad;
  bool expected[3];
};

const Section11Vector kSection11Vectors[7] = {
    {2000, true, true, -1, {true, true, true}},
    {1000, true, true, -1, {true, true, false}},
    {400, true, true, -1, {true, false, false}},
    {2000, false, true, -1, {false, false, false}},
    {2000, true, true, 0, {false, true, true}},
    {2000, true, true, 1, {true, false, true}},
    {2000, true, true, 2, {true, true, false}},
};

void assertSection11Vector(uint8_t index) {
  const Section11Vector& v = kSection11Vectors[index];
  LoopHarness h;
  h.source.setAvailablePower_mW(v.availablePower_mW);
  h.source.setBatteryStatus(v.batteryOk);
  h.source.setPowerDataValid(v.powerDataValid);
  bool bootLock[3] = {false, false, false};
  if (v.lockedLoad >= 0) bootLock[v.lockedLoad] = true;
  h.boot(bootLock);
  h.drive(3000);
  assertReq(h, v.expected[0], v.expected[1], v.expected[2]);
}

}

void test_boot_with_valid_power_all_loads_on(void) {
  LoopHarness h;
  bootWithPower(h, 2000);
  TEST_ASSERT_FALSE(h.reqPins[0]);
  TEST_ASSERT_FALSE(h.reqPins[1]);
  TEST_ASSERT_FALSE(h.reqPins[2]);

  for (uint32_t i = 0; i < 30; i++) {
    h.tick();
    TEST_ASSERT_TRUE(h.pinsMatch());
    if (h.nowMs < 2100) {
      TEST_ASSERT_FALSE(h.reqPins[0]);
      TEST_ASSERT_FALSE(h.reqPins[1]);
      TEST_ASSERT_FALSE(h.reqPins[2]);
    } else if (h.nowMs < 2300) {
      TEST_ASSERT_TRUE(h.reqPins[0]);
      TEST_ASSERT_FALSE(h.reqPins[1]);
      TEST_ASSERT_FALSE(h.reqPins[2]);
    } else if (h.nowMs < 2500) {
      TEST_ASSERT_TRUE(h.reqPins[0]);
      TEST_ASSERT_TRUE(h.reqPins[1]);
      TEST_ASSERT_FALSE(h.reqPins[2]);
    } else {
      TEST_ASSERT_TRUE(h.reqPins[0]);
      TEST_ASSERT_TRUE(h.reqPins[1]);
      TEST_ASSERT_TRUE(h.reqPins[2]);
    }
  }
  assertReq(h, true, true, true);
  TEST_ASSERT_EQUAL_UINT32(1, h.reqHighTransitions[0]);
  TEST_ASSERT_EQUAL_UINT32(1, h.reqHighTransitions[1]);
  TEST_ASSERT_EQUAL_UINT32(1, h.reqHighTransitions[2]);
  TEST_ASSERT_EQUAL_INT(h.pollCalls, h.reporterTicks);
}

void test_boot_with_battery_cutoff_all_loads_off(void) {
  LoopHarness h;
  h.source.setAvailablePower_mW(2000);
  h.source.setBatteryStatus(false);
  h.source.setPowerDataValid(true);
  h.boot();
  h.drive(5000);
  assertReq(h, false, false, false);
  for (uint8_t i = 0; i < 3; i++) {
    TEST_ASSERT_EQUAL(DisconnectReason::BATTERY_CUTOFF,
                      h.telemetry.disconnectReason[i]);
    TEST_ASSERT_EQUAL_UINT32(0, h.reqHighTransitions[i]);
  }
}

void test_boot_with_invalid_power_data_all_loads_off(void) {
  LoopHarness h;
  h.source.setAvailablePower_mW(2000);
  h.source.setBatteryStatus(true);
  h.source.setPowerDataValid(false);
  h.boot();
  h.drive(5000);
  assertReq(h, false, false, false);
  for (uint8_t i = 0; i < 3; i++) {
    TEST_ASSERT_EQUAL(DisconnectReason::INVALID_DATA,
                      h.telemetry.disconnectReason[i]);
    TEST_ASSERT_EQUAL_UINT32(0, h.reqHighTransitions[i]);
  }
}

void test_steady_state_1000mw_p1_p2_on_p3_off(void) {
  LoopHarness h;
  bootWithPower(h, 2000);
  h.drive(3000);
  assertReq(h, true, true, true);
  h.source.setAvailablePower_mW(1000);
  h.drive(3000);
  assertReq(h, true, true, false);
  TEST_ASSERT_EQUAL(DisconnectReason::POWER_SHORTAGE,
                    h.telemetry.disconnectReason[2]);
}

void test_serial_command_set_power_changes_state(void) {
  LoopHarness h;
  bootWithPower(h, 2000);
  h.drive(3000);
  assertReq(h, true, true, true);

  h.injectCommand("SET POWER 400\n");
  h.tick();
  TEST_ASSERT_TRUE(h.hasResponse);
  TEST_ASSERT_EQUAL_STRING("OK SET POWER 400", h.lastResponse);
  TEST_ASSERT_TRUE(h.pinsMatch());
  assertReq(h, true, false, false);
  TEST_ASSERT_EQUAL_INT32(400, h.telemetry.availablePower_mW);
  TEST_ASSERT_EQUAL(DisconnectReason::POWER_SHORTAGE,
                    h.telemetry.disconnectReason[1]);
  TEST_ASSERT_EQUAL(DisconnectReason::POWER_SHORTAGE,
                    h.telemetry.disconnectReason[2]);
}

void test_serial_command_manual_override_blocked_by_lockout(void) {
  LoopHarness h;
  bootWithPower(h, 2000);
  h.drive(3000);
  assertReq(h, true, true, true);

  h.lockHigh[0] = true;
  h.tick();
  TEST_ASSERT_FALSE(h.telemetry.reqOn[0]);
  TEST_ASSERT_FALSE(h.reqPins[0]);

  h.injectCommand("MANUAL P1 ON\n");
  h.tick();
  TEST_ASSERT_TRUE(h.hasResponse);
  TEST_ASSERT_TRUE_MESSAGE(strstr(h.lastResponse, "ERR MANUAL P1") != nullptr,
                           "expected lockout error response");
  TEST_ASSERT_FALSE(h.telemetry.reqOn[0]);
  TEST_ASSERT_FALSE(h.reqPins[0]);
  TEST_ASSERT_FALSE(h.parser.manualActive(0));
}

void test_serial_command_manual_override_works_when_gates_ok(void) {
  LoopHarness h;
  bootWithPower(h, 0);
  h.drive(3000);
  assertReq(h, false, false, false);

  h.source.setAvailablePower_mW(400);
  h.tick();
  assertReq(h, false, false, false);

  h.injectCommand("MANUAL P1 ON\n");
  h.tick();
  TEST_ASSERT_TRUE(h.hasResponse);
  TEST_ASSERT_EQUAL_STRING("OK MANUAL P1 ON", h.lastResponse);
  TEST_ASSERT_TRUE(h.pinsMatch());
  TEST_ASSERT_TRUE(h.telemetry.reqOn[0]);
  TEST_ASSERT_TRUE(h.reqPins[0]);
  TEST_ASSERT_EQUAL(DisconnectReason::NONE, h.telemetry.disconnectReason[0]);
}

void test_end_to_end_section_11_vector_1_2000_all_on(void) {
  assertSection11Vector(0);
}

void test_end_to_end_section_11_vector_2_1000_p1_p2_on(void) {
  assertSection11Vector(1);
}

void test_end_to_end_section_11_vector_3_400_p1_only(void) {
  assertSection11Vector(2);
}

void test_end_to_end_section_11_vector_4_battery_off(void) {
  assertSection11Vector(3);
}

void test_end_to_end_section_11_vector_5_p1_locked(void) {
  assertSection11Vector(4);
}

void test_end_to_end_section_11_vector_6_p2_locked(void) {
  assertSection11Vector(5);
}

void test_end_to_end_section_11_vector_7_p3_locked(void) {
  assertSection11Vector(6);
}

void test_end_to_end_section_11_table(void) {
  for (uint8_t i = 0; i < 7; i++) assertSection11Vector(i);
}

void test_fault_latched_event_reaches_snapshot(void) {
  LoopHarness h;
  bootWithPower(h, 2000);
  h.drive(3000);
  assertReq(h, true, true, true);

  h.lockHigh[0] = true;
  h.tick();
  const uint32_t faultAtMs = h.nowMs;
  TEST_ASSERT_EQUAL_UINT32(3100, faultAtMs);
  TEST_ASSERT_TRUE(h.pinsMatch());
  TEST_ASSERT_NOT_NULL(h.telemetry.eventHistory);

  uint32_t timestampMs = 0;
  uint8_t count = countEvent(*h.telemetry.eventHistory,
                             LockoutEventType::FAULT_LATCHED, LoadIndex::P1,
                             timestampMs);
  TEST_ASSERT_EQUAL_UINT8(1, count);
  TEST_ASSERT_EQUAL_UINT32(faultAtMs, timestampMs);
  assertReq(h, false, true, true);

  h.drive(300);
  count = countEvent(*h.telemetry.eventHistory,
                     LockoutEventType::FAULT_LATCHED, LoadIndex::P1,
                     timestampMs);
  TEST_ASSERT_EQUAL_UINT8(1, count);
  TEST_ASSERT_EQUAL_UINT32(faultAtMs, timestampMs);
}

void test_boot_lock_high_reports_startup_disarmed_reason(void) {
  LoopHarness h;
  const bool bootLock[3] = {true, false, false};
  bootWithPower(h, 2000, bootLock);
  h.drive(3000);
  assertReq(h, false, true, true);
  TEST_ASSERT_EQUAL(DisconnectReason::STARTUP_DISARMED,
                    h.telemetry.disconnectReason[0]);

  uint32_t timestampMs = 0;
  TEST_ASSERT_EQUAL_UINT8(1, countEvent(*h.telemetry.eventHistory,
                                        LockoutEventType::STARTUP_DISARMED,
                                        LoadIndex::P1, timestampMs));
  TEST_ASSERT_EQUAL_UINT8(0, countEvent(*h.telemetry.eventHistory,
                                        LockoutEventType::FAULT_LATCHED,
                                        LoadIndex::P1, timestampMs));
}

void test_boot_with_default_invalid_power_keeps_all_req_low(void) {
  LoopHarness h;
  h.boot();
  h.drive(3000);
  assertReq(h, false, false, false);
  TEST_ASSERT_EQUAL(OperatingMode::INVALID_POWER_DATA,
                    h.telemetry.operatingMode);
  for (uint8_t i = 0; i < 3; i++) {
    TEST_ASSERT_EQUAL(DisconnectReason::INVALID_DATA,
                      h.telemetry.disconnectReason[i]);
    TEST_ASSERT_EQUAL_UINT32(0, h.reqHighTransitions[i]);
  }
}

void test_rearm_after_runtime_lockout_restores_load_without_delay(void) {
  LoopHarness h;
  bootWithPower(h, 2000);
  h.drive(3000);
  assertReq(h, true, true, true);

  h.lockHigh[0] = true;
  h.drive(300);
  assertReq(h, false, true, true);

  h.lockHigh[0] = false;
  h.tick();
  TEST_ASSERT_TRUE(h.pinsMatch());
  assertReq(h, true, true, true);
}

void test_nonfinite_adc_reaches_snapshot_as_out_of_range(void) {
  LoopHarness h;
  bootWithPower(h, 2000);
  h.drive(3000);
  assertReq(h, true, true, true);

  h.adcMV[0] = std::numeric_limits<float>::quiet_NaN();
  h.adcMV[1] = std::numeric_limits<float>::infinity();
  h.tick();

  TEST_ASSERT_EQUAL(CURRENT_OUT_OF_RANGE, h.telemetry.currentStatus[0]);
  TEST_ASSERT_FALSE(h.telemetry.currentValid[0]);
  TEST_ASSERT_EQUAL(CURRENT_OUT_OF_RANGE, h.telemetry.currentStatus[1]);
  TEST_ASSERT_FALSE(h.telemetry.currentValid[1]);
  TEST_ASSERT_EQUAL(CURRENT_VALID, h.telemetry.currentStatus[2]);
  TEST_ASSERT_TRUE(h.telemetry.currentValid[2]);
  assertReq(h, true, true, true);
}

void test_loop_body_tolerates_null_optional_callbacks(void) {
  LoopHarness h;
  bootWithPower(h, 2000);
  h.deps.parser = nullptr;
  h.deps.poll_parser_fn = nullptr;
  h.deps.tick_reporter_fn = nullptr;
  h.deps.write_req_fn = nullptr;
  h.verifyPinsEachTick = false;
  h.drive(3000);
  TEST_ASSERT_TRUE(h.telemetry.reqOn[0]);
  TEST_ASSERT_TRUE(h.telemetry.reqOn[1]);
  TEST_ASSERT_TRUE(h.telemetry.reqOn[2]);
  for (uint8_t i = 0; i < 3; i++) {
    TEST_ASSERT_EQUAL(CURRENT_VALID, h.telemetry.currentStatus[i]);
  }
}

void test_live_comms_loss_sets_power_data_invalid(void) {
  LivePowerSource live;
  TEST_ASSERT_FALSE(live.validatePowerData());
  TEST_ASSERT_EQUAL_INT32(0, live.readAvailablePower_mW());
  TEST_ASSERT_FALSE(live.readBatteryStatus());

  LoopHarness h;
  bootWithPower(h, 2000);
  h.drive(3000);
  assertReq(h, true, true, true);

  h.source.setPowerDataValid(false);
  h.tick();
  TEST_ASSERT_TRUE(h.pinsMatch());
  assertReq(h, false, false, false);
  TEST_ASSERT_EQUAL(OperatingMode::INVALID_POWER_DATA,
                    h.telemetry.operatingMode);
  for (uint8_t i = 0; i < 3; i++) {
    TEST_ASSERT_EQUAL(DisconnectReason::INVALID_DATA,
                      h.telemetry.disconnectReason[i]);
  }
}

void test_battery_recovery_restores_loads(void) {
  LoopHarness h;
  bootWithPower(h, 2000);
  h.drive(3000);
  assertReq(h, true, true, true);

  h.source.setBatteryStatus(false);
  h.tick();
  TEST_ASSERT_TRUE(h.pinsMatch());
  assertReq(h, false, false, false);
  for (uint8_t i = 0; i < 3; i++) {
    TEST_ASSERT_EQUAL(DisconnectReason::BATTERY_CUTOFF,
                      h.telemetry.disconnectReason[i]);
  }

  h.source.setBatteryStatus(true);
  h.drive(500);
  TEST_ASSERT_TRUE(h.pinsMatch());
  assertReq(h, true, true, true);
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_boot_with_valid_power_all_loads_on);
  RUN_TEST(test_boot_with_battery_cutoff_all_loads_off);
  RUN_TEST(test_boot_with_invalid_power_data_all_loads_off);
  RUN_TEST(test_steady_state_1000mw_p1_p2_on_p3_off);
  RUN_TEST(test_serial_command_set_power_changes_state);
  RUN_TEST(test_serial_command_manual_override_blocked_by_lockout);
  RUN_TEST(test_serial_command_manual_override_works_when_gates_ok);
  RUN_TEST(test_end_to_end_section_11_vector_1_2000_all_on);
  RUN_TEST(test_end_to_end_section_11_vector_2_1000_p1_p2_on);
  RUN_TEST(test_end_to_end_section_11_vector_3_400_p1_only);
  RUN_TEST(test_end_to_end_section_11_vector_4_battery_off);
  RUN_TEST(test_end_to_end_section_11_vector_5_p1_locked);
  RUN_TEST(test_end_to_end_section_11_vector_6_p2_locked);
  RUN_TEST(test_end_to_end_section_11_vector_7_p3_locked);
  RUN_TEST(test_end_to_end_section_11_table);
  RUN_TEST(test_fault_latched_event_reaches_snapshot);
  RUN_TEST(test_boot_lock_high_reports_startup_disarmed_reason);
  RUN_TEST(test_boot_with_default_invalid_power_keeps_all_req_low);
  RUN_TEST(test_rearm_after_runtime_lockout_restores_load_without_delay);
  RUN_TEST(test_nonfinite_adc_reaches_snapshot_as_out_of_range);
  RUN_TEST(test_loop_body_tolerates_null_optional_callbacks);
  RUN_TEST(test_live_comms_loss_sets_power_data_invalid);
  RUN_TEST(test_battery_recovery_restores_loads);
  return UNITY_END();
}
