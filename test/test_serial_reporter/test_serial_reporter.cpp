#include <unity.h>
#include <limits>
#include <stdio.h>
#include <string.h>
#include "config.h"
#include "reporter_format.h"
#include "serial_command_parser.h"
#include "priority_manager.h"

static void initSteadySnapshot(TelemetrySnapshot& snap) {
  memset(&snap, 0, sizeof(snap));
  snap.uptimeMs = 65000U;
  snap.availablePower_mW = 2000;
  snap.batteryOk = true;
  snap.powerDataValid = true;
  snap.operatingMode = OperatingMode::NORMAL;
  snap.adcMV[0] = P1_NORMAL_ADC_MV;
  snap.adcMV[1] = P2_NORMAL_ADC_MV;
  snap.adcMV[2] = P3_NORMAL_ADC_MV;
  snap.currentMA[0] = P1_NORMAL_CURRENT_MA;
  snap.currentMA[1] = P2_NORMAL_CURRENT_MA;
  snap.currentMA[2] = P3_NORMAL_CURRENT_MA;
  snap.power_mW[0] = P1_NOMINAL_POWER_MW;
  snap.power_mW[1] = P2_NOMINAL_POWER_MW;
  snap.power_mW[2] = P3_NOMINAL_POWER_MW;
  snap.reqOn[0] = true;
  snap.reqOn[1] = true;
  snap.reqOn[2] = true;
  snap.lockoutHigh[0] = false;
  snap.lockoutHigh[1] = false;
  snap.lockoutHigh[2] = false;
  snap.disconnectReason[0] = DisconnectReason::NONE;
  snap.disconnectReason[1] = DisconnectReason::NONE;
  snap.disconnectReason[2] = DisconnectReason::NONE;
  snap.totalConsumedPower_mW = TOTAL_LOAD_POWER_MW;
  snap.remainingBudget_mW =
      static_cast<float>(snap.availablePower_mW) - TOTAL_LOAD_POWER_MW;
}

static size_t findInOrder(const char* haystack, const char* needle,
                          size_t from) {
  const char* found = strstr(haystack + from, needle);
  return found ? static_cast<size_t>(found - haystack) : static_cast<size_t>(-1);
}

static void assertContains(const char* text, const char* needle) {
  TEST_ASSERT_TRUE_MESSAGE(strstr(text, needle) != nullptr, needle);
}

static void assertNotContains(const char* text, const char* needle) {
  TEST_ASSERT_TRUE_MESSAGE(strstr(text, needle) == nullptr, needle);
}

static void feedLine(SerialCommandParser& parser, const char* line,
                     char* response, size_t cap) {
  bool hasResponse = false;
  for (size_t i = 0; line[i] != '\0'; i++) {
    parser.feed(line[i], response, cap, hasResponse);
  }
  TEST_ASSERT_TRUE(hasResponse);
}

void test_format_steady_state_matches_s15_layout(void) {
  TelemetrySnapshot snap;
  initSteadySnapshot(snap);
  char out[REPORT_FORMAT_BUFFER_SIZE];
  RestoreTimerState timers[3] = {
      {false, 0, false, 0}, {false, 0, false, 0}, {false, 0, false, 0}
  };
  const int len =
      formatTelemetryReport(out, sizeof(out), snap, timers);
  TEST_ASSERT_GREATER_THAN(0, len);
  TEST_ASSERT_LESS_THAN(static_cast<int>(sizeof(out)), len);

  const char* fields[] = {
      "PRIORITY-BASED LOAD MANAGEMENT SYSTEM",
      "Available power:",
      "2.000 W",
      "Battery: HEALTHY",
      "Power data: VALID",
      "Mode: NORMAL",
      "Load",
      "P1 (High)",
      "P2 (Medium)",
      "P3 (Low)",
      "Voltage",
      "3.3 V",
      "5.0 V",
      "15.0 V",
      "ADC mV",
      "104.94 mV",
      "221.58 mV",
      "98.78 mV",
      "Request",
      "ON",
      "Current",
      "52.47 mA",
      "110.79 mA",
      "49.39 mA",
      "Power",
      "0.173 W",
      "0.554 W",
      "0.741 W",
      "Lockout",
      "NO",
      "Reason",
      "OK",
      "Total load power:",
      "1.468 W",
      "Remaining budget:",
      "0.532 W",
      "Uptime: 0:01:05"
  };
  size_t pos = 0;
  for (size_t i = 0; i < sizeof(fields) / sizeof(fields[0]); i++) {
    const size_t next = findInOrder(out, fields[i], pos);
    TEST_ASSERT_TRUE_MESSAGE(next != static_cast<size_t>(-1), fields[i]);
    pos = next + strlen(fields[i]);
  }
}

void test_reason_string_for_each_disconnect_state(void) {
  const DisconnectReason reasons[6] = {
      DisconnectReason::NONE,
      DisconnectReason::INVALID_DATA,
      DisconnectReason::BATTERY_CUTOFF,
      DisconnectReason::LOCKOUT,
      DisconnectReason::STARTUP_DISARMED,
      DisconnectReason::POWER_SHORTAGE
  };
  const char* expected[6] = {
      "OK",
      "INVALID_DATA",
      "BATTERY_CUTOFF",
      "LOCKOUT (rearm required)",
      "STARTUP_DISARMED (rearm required)",
      "POWER_SHORTAGE (avail < 174mW)"
  };
  char out[96];
  RestoreTimerState off{false, 0, false, 0};
  for (uint8_t i = 0; i < 6; i++) {
    formatDisconnectReason(out, sizeof(out), reasons[i], 0, 100, off);
    TEST_ASSERT_EQUAL_STRING(expected[i], out);
  }
}

void test_reason_string_power_shortage_timer_variants(void) {
  char out[96];
  RestoreTimerState off{false, 0, false, 0};
  RestoreTimerState hold{true, 1200, false, 0};
  RestoreTimerState gap{false, 0, true, 150};

  formatDisconnectReason(out, sizeof(out),
                         DisconnectReason::POWER_SHORTAGE, 0, 200, hold);
  TEST_ASSERT_EQUAL_STRING(
      "POWER_SHORTAGE (restore hold 1.2s / 1200ms remaining)", out);

  formatDisconnectReason(out, sizeof(out),
                         DisconnectReason::POWER_SHORTAGE, 0, 100, off);
  TEST_ASSERT_EQUAL_STRING("POWER_SHORTAGE (avail < 174mW)", out);

  formatDisconnectReason(out, sizeof(out),
                         DisconnectReason::POWER_SHORTAGE, 0, 180, off);
  TEST_ASSERT_EQUAL_STRING(
      "POWER_SHORTAGE (below restore margin 183mW)", out);

  formatDisconnectReason(out, sizeof(out),
                         DisconnectReason::POWER_SHORTAGE, 0, 200, gap);
  TEST_ASSERT_EQUAL_STRING("POWER_SHORTAGE (gap 150ms remaining)", out);

  formatDisconnectReason(out, sizeof(out),
                         DisconnectReason::POWER_SHORTAGE, 2, 400, off);
  TEST_ASSERT_EQUAL_STRING("POWER_SHORTAGE (avail < 1469mW)", out);
}

void test_remaining_budget_negative_shows_deficit(void) {
  TelemetrySnapshot snap;
  initSteadySnapshot(snap);
  snap.availablePower_mW = 400;
  snap.totalConsumedPower_mW = TOTAL_LOAD_POWER_MW;
  snap.remainingBudget_mW =
      static_cast<float>(snap.availablePower_mW) - TOTAL_LOAD_POWER_MW;
  char out[REPORT_FORMAT_BUFFER_SIZE];
  RestoreTimerState timers[3] = {
      {false, 0, false, 0}, {false, 0, false, 0}, {false, 0, false, 0}
  };
  formatTelemetryReport(out, sizeof(out), snap, timers);
  assertContains(out, "Remaining budget: -1.068 W (deficit)");
  assertNotContains(out, "0.000 W");
}

void test_format_uptime_and_operating_mode_names(void) {
  TEST_ASSERT_EQUAL_STRING("NORMAL", operatingModeName(OperatingMode::NORMAL));
  TEST_ASSERT_EQUAL_STRING("POWER_SHORTAGE_MODERATE",
                           operatingModeName(OperatingMode::POWER_SHORTAGE_MODERATE));
  TEST_ASSERT_EQUAL_STRING("POWER_SHORTAGE_SEVERE",
                           operatingModeName(OperatingMode::POWER_SHORTAGE_SEVERE));
  TEST_ASSERT_EQUAL_STRING("INSUFFICIENT_POWER",
                           operatingModeName(OperatingMode::INSUFFICIENT_POWER));
  TEST_ASSERT_EQUAL_STRING("BATTERY_CUTOFF",
                           operatingModeName(OperatingMode::BATTERY_CUTOFF));
  TEST_ASSERT_EQUAL_STRING("INVALID_POWER_DATA",
                           operatingModeName(OperatingMode::INVALID_POWER_DATA));

  TelemetrySnapshot snap;
  initSteadySnapshot(snap);
  snap.uptimeMs = 3723000U;
  snap.operatingMode = OperatingMode::POWER_SHORTAGE_MODERATE;
  char out[REPORT_FORMAT_BUFFER_SIZE];
  RestoreTimerState timers[3] = {
      {false, 0, false, 0}, {false, 0, false, 0}, {false, 0, false, 0}
  };
  formatTelemetryReport(out, sizeof(out), snap, timers);
  assertContains(out, "Mode: POWER_SHORTAGE_MODERATE");
  assertContains(out, "Uptime: 1:02:03");
}

void test_command_parser_set_power_valid(void) {
  SimulatedPowerSource sim;
  EventRing ring;
  eventRingInit(ring);
  SerialCommandParser parser(&sim, &ring, true);
  char resp[COMMAND_RESPONSE_BUFFER_SIZE];
  feedLine(parser, "SET POWER 1000\n", resp, sizeof(resp));
  TEST_ASSERT_EQUAL_STRING("OK SET POWER 1000", resp);
  TEST_ASSERT_EQUAL_INT32(1000, sim.readAvailablePower_mW());
  feedLine(parser, "  set power 2000  \r\n", resp, sizeof(resp));
  TEST_ASSERT_EQUAL_STRING("OK SET POWER 2000", resp);
  TEST_ASSERT_EQUAL_INT32(2000, sim.readAvailablePower_mW());
}

void test_command_parser_set_power_out_of_range(void) {
  SimulatedPowerSource sim;
  sim.setAvailablePower_mW(777);
  EventRing ring;
  eventRingInit(ring);
  SerialCommandParser parser(&sim, &ring, true);
  char resp[COMMAND_RESPONSE_BUFFER_SIZE];
  feedLine(parser, "SET POWER -1\n", resp, sizeof(resp));
  TEST_ASSERT_EQUAL_STRING("ERR SET POWER: out of range", resp);
  TEST_ASSERT_EQUAL_INT32(777, sim.readAvailablePower_mW());
  feedLine(parser, "SET POWER 999999\n", resp, sizeof(resp));
  TEST_ASSERT_EQUAL_STRING("ERR SET POWER: out of range", resp);
  TEST_ASSERT_EQUAL_INT32(777, sim.readAvailablePower_mW());
}

void test_command_parser_set_batt_valid(void) {
  SimulatedPowerSource sim;
  EventRing ring;
  eventRingInit(ring);
  SerialCommandParser parser(&sim, &ring, true);
  char resp[COMMAND_RESPONSE_BUFFER_SIZE];
  feedLine(parser, "SET BATT 0\n", resp, sizeof(resp));
  TEST_ASSERT_EQUAL_STRING("OK SET BATT 0", resp);
  TEST_ASSERT_FALSE(sim.readBatteryStatus());
  feedLine(parser, "SET BATT 1\n", resp, sizeof(resp));
  TEST_ASSERT_EQUAL_STRING("OK SET BATT 1", resp);
  TEST_ASSERT_TRUE(sim.readBatteryStatus());
  feedLine(parser, "SET BATT 2\n", resp, sizeof(resp));
  TEST_ASSERT_EQUAL_STRING("ERR SET BATT: expected 0 or 1", resp);
  TEST_ASSERT_TRUE(sim.readBatteryStatus());
}

void test_command_parser_set_valid_flag(void) {
  SimulatedPowerSource sim;
  EventRing ring;
  eventRingInit(ring);
  SerialCommandParser parser(&sim, &ring, true);
  char resp[COMMAND_RESPONSE_BUFFER_SIZE];
  feedLine(parser, "SET VALID 1\n", resp, sizeof(resp));
  TEST_ASSERT_EQUAL_STRING("OK SET VALID 1", resp);
  TEST_ASSERT_TRUE(sim.validatePowerData());
  feedLine(parser, "SET VALID 0\n", resp, sizeof(resp));
  TEST_ASSERT_EQUAL_STRING("OK SET VALID 0", resp);
  TEST_ASSERT_FALSE(sim.validatePowerData());
}

void test_command_parser_manual_p1_on_blocked_by_lockout(void) {
  SimulatedPowerSource sim;
  EventRing ring;
  eventRingInit(ring);
  SerialCommandParser parser(&sim, &ring, true);
  bool lock[3] = {true, false, false};
  parser.syncGates(0, true, true, lock);
  char resp[COMMAND_RESPONSE_BUFFER_SIZE];
  feedLine(parser, "MANUAL P1 ON\n", resp, sizeof(resp));
  TEST_ASSERT_EQUAL_STRING(
      "ERR MANUAL P1: hardware lockout (must rearm before manual ON)", resp);
  TEST_ASSERT_FALSE(parser.manualActive(0));
  TEST_ASSERT_FALSE(parser.effectiveReqOn(0, false));
}

void test_command_parser_manual_p1_on_blocked_by_battery(void) {
  SimulatedPowerSource sim;
  EventRing ring;
  eventRingInit(ring);
  SerialCommandParser parser(&sim, &ring, true);
  bool lock[3] = {false, false, false};
  parser.syncGates(0, false, true, lock);
  char resp[COMMAND_RESPONSE_BUFFER_SIZE];
  feedLine(parser, "MANUAL P1 ON\n", resp, sizeof(resp));
  TEST_ASSERT_EQUAL_STRING("ERR MANUAL P1: battery cutoff (Battery_OK=0)", resp);
  TEST_ASSERT_FALSE(parser.manualActive(0));
  TEST_ASSERT_FALSE(parser.effectiveReqOn(0, false));
}

void test_command_parser_manual_p1_on_allowed(void) {
  SimulatedPowerSource sim;
  EventRing ring;
  eventRingInit(ring);
  SerialCommandParser parser(&sim, &ring, true);
  bool lock[3] = {false, false, false};
  parser.syncGates(0, true, true, lock);
  char resp[COMMAND_RESPONSE_BUFFER_SIZE];
  feedLine(parser, "manual p1 on\n", resp, sizeof(resp));
  TEST_ASSERT_EQUAL_STRING("OK MANUAL P1 ON", resp);
  TEST_ASSERT_TRUE(parser.manualActive(0));
  TEST_ASSERT_TRUE(parser.effectiveReqOn(0, false));
  feedLine(parser, "MANUAL P1 OFF\n", resp, sizeof(resp));
  TEST_ASSERT_EQUAL_STRING("OK MANUAL P1 OFF", resp);
  TEST_ASSERT_FALSE(parser.effectiveReqOn(0, false));
  TEST_ASSERT_TRUE(parser.effectiveReqOn(0, true));
}

void test_command_parser_manual_override_auto_clears_on_hard_gate(void) {
  SimulatedPowerSource sim;
  EventRing ring;
  eventRingInit(ring);
  SerialCommandParser parser(&sim, &ring, true);
  bool lock[3] = {false, false, false};
  parser.syncGates(0, true, true, lock);
  char resp[COMMAND_RESPONSE_BUFFER_SIZE];
  feedLine(parser, "MANUAL P1 ON\n", resp, sizeof(resp));
  TEST_ASSERT_TRUE(parser.effectiveReqOn(0, false));

  parser.syncGates(100, false, true, lock);
  TEST_ASSERT_FALSE(parser.manualActive(0));
  TEST_ASSERT_FALSE(parser.effectiveReqOn(0, false));
  TEST_ASSERT_TRUE(parser.effectiveReqOn(0, true));
  TEST_ASSERT_EQUAL_UINT8(1, ring.count);
  TEST_ASSERT_EQUAL(LockoutEventType::MANUAL_CLEARED,
                    ring.records[0].type);
  TEST_ASSERT_EQUAL(ManualClearReason::HARD_GATE,
                    ring.records[0].manualClearReason);
  TEST_ASSERT_EQUAL_UINT32(100, ring.records[0].timestampMs);
}

void test_command_parser_manual_override_auto_clears_on_lockout(void) {
  SimulatedPowerSource sim;
  EventRing ring;
  eventRingInit(ring);
  SerialCommandParser parser(&sim, &ring, true);
  bool lock[3] = {false, false, false};
  parser.syncGates(0, true, true, lock);
  char resp[COMMAND_RESPONSE_BUFFER_SIZE];
  feedLine(parser, "MANUAL P2 ON\n", resp, sizeof(resp));
  TEST_ASSERT_TRUE(parser.effectiveReqOn(1, false));

  lock[1] = true;
  parser.syncGates(250, true, true, lock);
  TEST_ASSERT_FALSE(parser.manualActive(1));
  TEST_ASSERT_FALSE(parser.effectiveReqOn(1, false));
  TEST_ASSERT_TRUE(parser.effectiveReqOn(1, true));
  TEST_ASSERT_EQUAL_UINT8(1, ring.count);
  TEST_ASSERT_EQUAL(LockoutEventType::MANUAL_CLEARED, ring.records[0].type);
  TEST_ASSERT_EQUAL(ManualClearReason::LOCKOUT,
                    ring.records[0].manualClearReason);
}

void test_command_parser_unknown_command(void) {
  SimulatedPowerSource sim;
  sim.setAvailablePower_mW(500);
  EventRing ring;
  eventRingInit(ring);
  SerialCommandParser parser(&sim, &ring, true);
  char resp[COMMAND_RESPONSE_BUFFER_SIZE];
  feedLine(parser, "FOO BAR\n", resp, sizeof(resp));
  assertContains(resp, "ERR UNKNOWN COMMAND");
  TEST_ASSERT_EQUAL_INT32(500, sim.readAvailablePower_mW());
  TEST_ASSERT_EQUAL_UINT8(0, ring.count);
}

void test_command_parser_live_mode_rejects_set_commands(void) {
  EventRing ring;
  eventRingInit(ring);
  SerialCommandParser parser(nullptr, &ring, false);
  char resp[COMMAND_RESPONSE_BUFFER_SIZE];
  feedLine(parser, "SET POWER 1000\n", resp, sizeof(resp));
  TEST_ASSERT_EQUAL_STRING(
      "ERR: simulated inputs disabled (USE_SIMULATED_POWER_SOURCE=0)", resp);
  feedLine(parser, "SET BATT 1\n", resp, sizeof(resp));
  TEST_ASSERT_EQUAL_STRING(
      "ERR: simulated inputs disabled (USE_SIMULATED_POWER_SOURCE=0)", resp);
  feedLine(parser, "CLEAR\n", resp, sizeof(resp));
  TEST_ASSERT_EQUAL_STRING(
      "ERR CLEAR: simulated inputs disabled (USE_SIMULATED_POWER_SOURCE=0)",
      resp);
  bool lock[3] = {false, false, false};
  parser.syncGates(0, true, true, lock);
  feedLine(parser, "MANUAL P3 ON\n", resp, sizeof(resp));
  TEST_ASSERT_EQUAL_STRING("OK MANUAL P3 ON", resp);
  TEST_ASSERT_TRUE(parser.effectiveReqOn(2, false));
}

void test_command_parser_status_help_clear(void) {
  SimulatedPowerSource sim;
  EventRing ring;
  eventRingInit(ring);
  eventRingPush(ring, 10, LockoutEventType::FAULT_LATCHED, LoadIndex::P1);
  SerialCommandParser parser(&sim, &ring, true);
  char resp[COMMAND_RESPONSE_BUFFER_SIZE];
  feedLine(parser, "STATUS\n", resp, sizeof(resp));
  TEST_ASSERT_EQUAL_STRING("OK STATUS", resp);
  feedLine(parser, "HELP\n", resp, sizeof(resp));
  assertContains(resp, "SET POWER");
  assertContains(resp, "MANUAL P1|P2|P3 ON|OFF");
  TEST_ASSERT_EQUAL_UINT8(1, ring.count);
  feedLine(parser, "CLEAR\n", resp, sizeof(resp));
  TEST_ASSERT_EQUAL_STRING("OK CLEAR", resp);
  TEST_ASSERT_EQUAL_UINT8(0, ring.count);
}

void test_command_parser_line_terminator_and_trim(void) {
  SimulatedPowerSource sim;
  EventRing ring;
  eventRingInit(ring);
  SerialCommandParser parser(&sim, &ring, true);
  char resp[COMMAND_RESPONSE_BUFFER_SIZE];
  bool hasResponse = true;
  parser.feed('S', resp, sizeof(resp), hasResponse);
  TEST_ASSERT_FALSE(hasResponse);
  parser.feed('E', resp, sizeof(resp), hasResponse);
  TEST_ASSERT_FALSE(hasResponse);
  parser.feed('T', resp, sizeof(resp), hasResponse);
  TEST_ASSERT_FALSE(hasResponse);
  parser.feed(' ', resp, sizeof(resp), hasResponse);
  TEST_ASSERT_FALSE(hasResponse);
  parser.feed('V', resp, sizeof(resp), hasResponse);
  TEST_ASSERT_FALSE(hasResponse);
  parser.feed('A', resp, sizeof(resp), hasResponse);
  TEST_ASSERT_FALSE(hasResponse);
  parser.feed('L', resp, sizeof(resp), hasResponse);
  TEST_ASSERT_FALSE(hasResponse);
  parser.feed('I', resp, sizeof(resp), hasResponse);
  TEST_ASSERT_FALSE(hasResponse);
  parser.feed('D', resp, sizeof(resp), hasResponse);
  TEST_ASSERT_FALSE(hasResponse);
  parser.feed(' ', resp, sizeof(resp), hasResponse);
  TEST_ASSERT_FALSE(hasResponse);
  parser.feed('1', resp, sizeof(resp), hasResponse);
  TEST_ASSERT_FALSE(hasResponse);
  parser.feed('\r', resp, sizeof(resp), hasResponse);
  TEST_ASSERT_FALSE(hasResponse);
  parser.feed('\n', resp, sizeof(resp), hasResponse);
  TEST_ASSERT_TRUE(hasResponse);
  TEST_ASSERT_EQUAL_STRING("OK SET VALID 1", resp);
  TEST_ASSERT_TRUE(sim.validatePowerData());
}

void test_restore_timer_state_getter(void) {
  PriorityManager pm;
  PriorityInput in{};
  in.now_ms = 0;
  in.availablePower_mW = 2000;
  in.batteryOk = true;
  in.powerDataValid = true;
  pm.evaluate(in);
  RestoreTimerState initial = pm.restoreTimerState(0);
  TEST_ASSERT_TRUE(initial.holdActive);
  TEST_ASSERT_EQUAL_UINT32(LOAD_RESTORATION_DELAY_MS,
                           initial.holdRemainingMs);
  TEST_ASSERT_FALSE(initial.gapActive);
  TEST_ASSERT_EQUAL_UINT32(0, initial.gapRemainingMs);

  in.now_ms = 800;
  pm.evaluate(in);
  RestoreTimerState hold = pm.restoreTimerState(0);
  TEST_ASSERT_TRUE(hold.holdActive);
  TEST_ASSERT_EQUAL_UINT32(1200, hold.holdRemainingMs);

  in.now_ms = 2100;
  PriorityDecision d = pm.evaluate(in);
  TEST_ASSERT_TRUE(d.reqOn[0]);
  RestoreTimerState after = pm.restoreTimerState(0);
  TEST_ASSERT_FALSE(after.holdActive);

  in.now_ms = 2200;
  pm.evaluate(in);
  RestoreTimerState gap = pm.restoreTimerState(1);
  TEST_ASSERT_TRUE(gap.gapActive);
  TEST_ASSERT_EQUAL_UINT32(100, gap.gapRemainingMs);
}

void test_format_adc_mv_row_renders_nonfinite_as_invalid(void) {
  TelemetrySnapshot snap;
  initSteadySnapshot(snap);
  snap.adcMV[0] = std::numeric_limits<float>::quiet_NaN();
  snap.adcMV[1] = std::numeric_limits<float>::infinity();
  char out[REPORT_FORMAT_BUFFER_SIZE];
  RestoreTimerState timers[3] = {
      {false, 0, false, 0}, {false, 0, false, 0}, {false, 0, false, 0}
  };
  formatTelemetryReport(out, sizeof(out), snap, timers);
  const char* adcStart = strstr(out, "ADC mV");
  TEST_ASSERT_NOT_NULL(adcStart);
  assertContains(adcStart, "INVALID");
  assertContains(adcStart, "INVALID");
  assertContains(adcStart, "98.78 mV");
  assertNotContains(adcStart, "nan");
  assertNotContains(adcStart, "inf");
}

void test_format_event_history_displays_fault_and_switching_events(void) {
  TelemetrySnapshot snap;
  initSteadySnapshot(snap);
  EventRing ring;
  eventRingInit(ring);
  eventRingPush(ring, 3100, LockoutEventType::FAULT_LATCHED, LoadIndex::P1);
  eventRingPush(ring, 3200, LockoutEventType::NONE, LoadIndex::P2,
                SwitchingEvent::SHED);
  eventRingPush(ring, 3300, LockoutEventType::MANUAL_CLEARED, LoadIndex::P3,
                SwitchingEvent::NONE, ManualClearReason::LOCKOUT);
  snap.eventHistory = &ring;

  char out[REPORT_FORMAT_BUFFER_SIZE];
  RestoreTimerState timers[3] = {
      {false, 0, false, 0}, {false, 0, false, 0}, {false, 0, false, 0}
  };
  formatTelemetryReport(out, sizeof(out), snap, timers);
  assertContains(out, "Event history:");
  assertContains(out, "3100ms P1 FAULT_LATCHED NONE");
  assertContains(out, "3200ms P2 NONE SHED");
  assertContains(out, "3300ms P3 MANUAL_CLEARED NONE LOCKOUT");
}

void test_manual_all_eight_load_combinations(void) {
  const char* loadNames[3] = {"P1", "P2", "P3"};
  char resp[COMMAND_RESPONSE_BUFFER_SIZE];
  for (uint8_t mask = 0; mask < 8; mask++) {
    SimulatedPowerSource sim;
    EventRing ring;
    eventRingInit(ring);
    SerialCommandParser parser(&sim, &ring, true);
    const bool lock[3] = {false, false, false};
    parser.syncGates(0, true, true, lock);
    for (uint8_t i = 0; i < 3; i++) {
      const bool on = ((mask & (1U << i)) != 0);
      char line[32];
      snprintf(line, sizeof(line), "MANUAL %s %s\n", loadNames[i],
               on ? "ON" : "OFF");
      feedLine(parser, line, resp, sizeof(resp));
      char expected[32];
      snprintf(expected, sizeof(expected), "OK MANUAL %s %s", loadNames[i],
               on ? "ON" : "OFF");
      TEST_ASSERT_EQUAL_STRING(expected, resp);
      TEST_ASSERT_EQUAL(on, parser.effectiveReqOn(i, false));
      TEST_ASSERT_EQUAL(on, parser.manualReq(i));
    }
  }
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_format_steady_state_matches_s15_layout);
  RUN_TEST(test_format_adc_mv_row_renders_nonfinite_as_invalid);
  RUN_TEST(test_format_event_history_displays_fault_and_switching_events);
  RUN_TEST(test_reason_string_for_each_disconnect_state);
  RUN_TEST(test_reason_string_power_shortage_timer_variants);
  RUN_TEST(test_remaining_budget_negative_shows_deficit);
  RUN_TEST(test_format_uptime_and_operating_mode_names);
  RUN_TEST(test_manual_all_eight_load_combinations);
  RUN_TEST(test_command_parser_set_power_valid);
  RUN_TEST(test_command_parser_set_power_out_of_range);
  RUN_TEST(test_command_parser_set_batt_valid);
  RUN_TEST(test_command_parser_set_valid_flag);
  RUN_TEST(test_command_parser_manual_p1_on_blocked_by_lockout);
  RUN_TEST(test_command_parser_manual_p1_on_blocked_by_battery);
  RUN_TEST(test_command_parser_manual_p1_on_allowed);
  RUN_TEST(test_command_parser_manual_override_auto_clears_on_hard_gate);
  RUN_TEST(test_command_parser_manual_override_auto_clears_on_lockout);
  RUN_TEST(test_command_parser_unknown_command);
  RUN_TEST(test_command_parser_live_mode_rejects_set_commands);
  RUN_TEST(test_command_parser_status_help_clear);
  RUN_TEST(test_command_parser_line_terminator_and_trim);
  RUN_TEST(test_restore_timer_state_getter);
  return UNITY_END();
}
