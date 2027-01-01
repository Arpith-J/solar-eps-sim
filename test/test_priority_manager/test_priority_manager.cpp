#include <unity.h>
#include "lock_input_mapper.h"
#include "priority_manager.h"

static PriorityInput makeInput(uint32_t t, float avail, bool batt = true,
                               bool valid = true, bool l0 = false,
                               bool l1 = false, bool l2 = false,
                               bool s0 = false, bool s1 = false,
                               bool s2 = false) {
  PriorityInput in{};
  in.now_ms = t;
  in.availablePower_mW = avail;
  in.batteryOk = batt;
  in.powerDataValid = valid;
  in.lockoutHigh[0] = l0;
  in.lockoutHigh[1] = l1;
  in.lockoutHigh[2] = l2;
  in.startupDisarmed[0] = s0;
  in.startupDisarmed[1] = s1;
  in.startupDisarmed[2] = s2;
  return in;
}

static PriorityDecision settle(PriorityManager& pm, float avail,
                               uint32_t startMs = 0, uint32_t durationMs = 3000,
                               bool batt = true, bool valid = true,
                               bool l0 = false, bool l1 = false,
                               bool l2 = false, bool s0 = false,
                               bool s1 = false, bool s2 = false) {
  PriorityDecision d{};
  for (uint32_t t = startMs; t <= startMs + durationMs; t += 100) {
    d = pm.evaluate(makeInput(t, avail, batt, valid, l0, l1, l2, s0, s1, s2));
  }
  return d;
}

static void assertReq(PriorityDecision d, bool p1, bool p2, bool p3) {
  TEST_ASSERT_EQUAL(p1, d.reqOn[0]);
  TEST_ASSERT_EQUAL(p2, d.reqOn[1]);
  TEST_ASSERT_EQUAL(p3, d.reqOn[2]);
}

static uint8_t countLockoutEvents(const EventRing& ring, LoadIndex load,
                                  LockoutEventType type) {
  uint8_t n = 0;
  for (uint8_t i = 0; i < ring.count; i++) {
    if (ring.records[i].load == load && ring.records[i].type == type) n++;
  }
  return n;
}

static uint8_t countSwitchingEvents(const EventRing& ring, LoadIndex load,
                                    SwitchingEvent sw) {
  uint8_t n = 0;
  for (uint8_t i = 0; i < ring.count; i++) {
    if (ring.records[i].load == load && ring.records[i].switching == sw) n++;
  }
  return n;
}

static uint32_t findLockoutEventTimestamp(const EventRing& ring, LoadIndex load,
                                          LockoutEventType type) {
  for (uint8_t i = 0; i < ring.count; i++) {
    if (ring.records[i].load == load && ring.records[i].type == type) {
      return ring.records[i].timestampMs;
    }
  }
  return 0xFFFFFFFFUL;
}

static PriorityDecision evaluateBoundary(PriorityManager& pm,
                                         LockInputMapper& mapper, uint32_t t,
                                         float avail, const bool lockSample[3]) {
  bool startupDisarmed[3] = {false, false, false};
  bool mappedLockoutHigh[3] = {false, false, false};
  lockInputMapperUpdate(mapper, lockSample, startupDisarmed, mappedLockoutHigh);
  return pm.evaluate(makeInput(t, avail, true, true,
                               mappedLockoutHigh[0], mappedLockoutHigh[1],
                               mappedLockoutHigh[2],
                               startupDisarmed[0], startupDisarmed[1],
                               startupDisarmed[2]));
}

void test_vector_2000_all_on(void) {
  PriorityManager pm;
  assertReq(settle(pm, 2000), true, true, true);
}

void test_vector_1000_p1_p2_on(void) {
  PriorityManager pm;
  assertReq(settle(pm, 1000), true, true, false);
}

void test_vector_400_p1_only(void) {
  PriorityManager pm;
  assertReq(settle(pm, 400), true, false, false);
}

void test_vector_2000_battery_off(void) {
  PriorityManager pm;
  assertReq(settle(pm, 2000, 0, 3000, false), false, false, false);
}

void test_vector_2000_p1_locked(void) {
  PriorityManager pm;
  assertReq(settle(pm, 2000, 0, 3000, true, true, true), false, true, true);
}

void test_vector_2000_p2_locked(void) {
  PriorityManager pm;
  assertReq(settle(pm, 2000, 0, 3000, true, true, false, true), true, false, true);
}

void test_vector_2000_p3_locked(void) {
  PriorityManager pm;
  assertReq(settle(pm, 2000, 0, 3000, true, true, false, false, true),
            true, true, false);
}

void test_avail_zero_all_off(void) {
  PriorityManager pm;
  PriorityDecision d = settle(pm, 0);
  assertReq(d, false, false, false);
  TEST_ASSERT_EQUAL(DisconnectReason::POWER_SHORTAGE, d.disconnectReason[0]);
}

void test_all_locked_all_off(void) {
  PriorityManager pm;
  assertReq(settle(pm, 2000, 0, 3000, true, true, true, true, true),
            false, false, false);
}

void test_p1_p2_locked_p3_only(void) {
  PriorityManager pm;
  assertReq(settle(pm, 2000, 0, 3000, true, true, true, true, false),
            false, false, true);
}

void test_p1_p3_locked_p2_only(void) {
  PriorityManager pm;
  assertReq(settle(pm, 2000, 0, 3000, true, true, true, false, true),
            false, true, false);
}

void test_p2_p3_locked_p1_only(void) {
  PriorityManager pm;
  assertReq(settle(pm, 2000, 0, 3000, true, true, false, true, true),
            true, false, false);
}

void test_startup_disarmed_p1(void) {
  PriorityManager pm;
  assertReq(settle(pm, 2000, 0, 3000, true, true, false, false, false,
                   true, false, false),
            false, true, true);
}

void test_fault_latched_event_on_lock_low_to_high(void) {
  PriorityManager pm;
  settle(pm, 2000);
  PriorityDecision d = pm.evaluate(makeInput(3100, 2000, true, true, false, true));
  assertReq(d, true, false, true);
  TEST_ASSERT_EQUAL(DisconnectReason::LOCKOUT, d.disconnectReason[1]);
  TEST_ASSERT_EQUAL_UINT8(1, countLockoutEvents(pm.eventHistory(),
                                                LoadIndex::P2,
                                                LockoutEventType::FAULT_LATCHED));
  const EventRing& ring = pm.eventHistory();
  bool found = false;
  for (uint8_t i = 0; i < ring.count; i++) {
    if (ring.records[i].load == LoadIndex::P2 &&
        ring.records[i].type == LockoutEventType::FAULT_LATCHED) {
      TEST_ASSERT_EQUAL_UINT32(3100, ring.records[i].timestampMs);
      found = true;
    }
  }
  TEST_ASSERT_TRUE(found);
  pm.evaluate(makeInput(3200, 2000, true, true, false, true));
  pm.evaluate(makeInput(3300, 2000, true, true, false, true));
  TEST_ASSERT_EQUAL_UINT8(1, countLockoutEvents(pm.eventHistory(),
                                                LoadIndex::P2,
                                                LockoutEventType::FAULT_LATCHED));
}

void test_startup_high_does_not_emit_fault_latched(void) {
  PriorityManager pm;
  bool bootLock[3] = {true, false, false};
  pm.seedStartupLockout(0, bootLock);
  assertReq(settle(pm, 2000, 0, 3000, true, true, true, false, false,
                   true, false, false),
            false, true, true);
  TEST_ASSERT_EQUAL_UINT8(1, countLockoutEvents(pm.eventHistory(),
                                                LoadIndex::P1,
                                                LockoutEventType::STARTUP_DISARMED));
  TEST_ASSERT_EQUAL_UINT8(0, countLockoutEvents(pm.eventHistory(),
                                                LoadIndex::P1,
                                                LockoutEventType::FAULT_LATCHED));
}

void test_avail_1000_steady_5s(void) {
  PriorityManager pm;
  assertReq(settle(pm, 1000, 0, 5000), true, true, false);
}

void test_avail_1000_500_1000_shed_and_restore(void) {
  PriorityManager pm;
  settle(pm, 1000, 0, 3000);
  assertReq(settle(pm, 500, 3100, 1000), true, false, false);
  PriorityDecision d = pm.evaluate(makeInput(4200, 1000));
  assertReq(d, true, false, false);
  d = pm.evaluate(makeInput(6199, 1000));
  assertReq(d, true, false, false);
  TEST_ASSERT_EQUAL(DisconnectReason::POWER_SHORTAGE, d.disconnectReason[1]);
  d = pm.evaluate(makeInput(6200, 1000));
  assertReq(d, true, true, false);
  TEST_ASSERT_EQUAL(DisconnectReason::NONE, d.disconnectReason[1]);
}

void test_oscillation_728_pm10_p2_no_chatter(void) {
  PriorityManager pm;
  settle(pm, 400, 0, 3000);
  for (uint32_t t = 3100; t <= 13100; t += 100) {
    float avail = ((t / 100) % 2 == 0) ? 738.0f : 718.0f;
    PriorityDecision d = pm.evaluate(makeInput(t, avail));
    assertReq(d, true, false, false);
  }
  TEST_ASSERT_EQUAL_UINT8(0, countSwitchingEvents(pm.eventHistory(),
                                                  LoadIndex::P2,
                                                  SwitchingEvent::RESTORE));
  TEST_ASSERT_EQUAL_UINT8(0, countSwitchingEvents(pm.eventHistory(),
                                                  LoadIndex::P2,
                                                  SwitchingEvent::SHED));
}

void test_oscillation_174_pm10_p1_no_chatter(void) {
  PriorityManager pm;
  pm.evaluate(makeInput(0, 0));
  for (uint32_t t = 100; t <= 10100; t += 100) {
    float avail = ((t / 100) % 2 == 0) ? 184.0f : 164.0f;
    PriorityDecision d = pm.evaluate(makeInput(t, avail));
    TEST_ASSERT_FALSE(d.reqOn[0]);
  }
  TEST_ASSERT_EQUAL_UINT8(0, countSwitchingEvents(pm.eventHistory(),
                                                  LoadIndex::P1,
                                                  SwitchingEvent::RESTORE));
}

void test_oscillation_1469_pm10_p3_no_chatter(void) {
  PriorityManager pm;
  settle(pm, 1000, 0, 3000);
  for (uint32_t t = 3100; t <= 13100; t += 100) {
    float avail = ((t / 100) % 2 == 0) ? 1479.0f : 1459.0f;
    PriorityDecision d = pm.evaluate(makeInput(t, avail));
    TEST_ASSERT_TRUE(d.reqOn[0]);
    TEST_ASSERT_TRUE(d.reqOn[1]);
    TEST_ASSERT_FALSE(d.reqOn[2]);
  }
  TEST_ASSERT_EQUAL_UINT8(0, countSwitchingEvents(pm.eventHistory(),
                                                  LoadIndex::P3,
                                                  SwitchingEvent::RESTORE));
  TEST_ASSERT_EQUAL_UINT8(0, countSwitchingEvents(pm.eventHistory(),
                                                  LoadIndex::P3,
                                                  SwitchingEvent::SHED));
}

void test_restore_delay_765_at_t0(void) {
  PriorityManager pm;
  settle(pm, 400, 0, 3000);
  PriorityDecision d = pm.evaluate(makeInput(3100, 765));
  assertReq(d, true, false, false);
  d = pm.evaluate(makeInput(5099, 765));
  assertReq(d, true, false, false);
  d = pm.evaluate(makeInput(5100, 765));
  assertReq(d, true, true, false);
}

void test_inter_load_gap_200ms(void) {
  PriorityManager pm;
  pm.evaluate(makeInput(0, 0));
  pm.evaluate(makeInput(100, 2000));
  PriorityDecision d = pm.evaluate(makeInput(2100, 2000));
  assertReq(d, true, false, false);
  d = pm.evaluate(makeInput(2299, 2000));
  assertReq(d, true, false, false);
  d = pm.evaluate(makeInput(2300, 2000));
  assertReq(d, true, true, false);
  d = pm.evaluate(makeInput(2499, 2000));
  assertReq(d, true, true, false);
  d = pm.evaluate(makeInput(2500, 2000));
  assertReq(d, true, true, true);
}

void test_battery_fault_bypass_same_tick(void) {
  PriorityManager pm;
  settle(pm, 2000);
  PriorityDecision d = pm.evaluate(makeInput(3100, 2000, false));
  assertReq(d, false, false, false);
  TEST_ASSERT_EQUAL(DisconnectReason::BATTERY_CUTOFF, d.disconnectReason[0]);
  TEST_ASSERT_EQUAL(DisconnectReason::BATTERY_CUTOFF, d.disconnectReason[2]);
  d = pm.evaluate(makeInput(3200, 2000, true));
  assertReq(d, true, false, false);
  d = pm.evaluate(makeInput(3400, 2000, true));
  assertReq(d, true, true, false);
  d = pm.evaluate(makeInput(3600, 2000, true));
  assertReq(d, true, true, true);
}

void test_invalid_data_bypass_same_tick(void) {
  PriorityManager pm;
  settle(pm, 2000);
  PriorityDecision d = pm.evaluate(makeInput(3100, 2000, true, false));
  assertReq(d, false, false, false);
  TEST_ASSERT_EQUAL(DisconnectReason::INVALID_DATA, d.disconnectReason[0]);
  d = pm.evaluate(makeInput(3200, 2000, false, false));
  assertReq(d, false, false, false);
  TEST_ASSERT_EQUAL(DisconnectReason::INVALID_DATA, d.disconnectReason[1]);
}

void test_lock_asserted_while_shed_reason_lockout(void) {
  PriorityManager pm;
  settle(pm, 400);
  PriorityDecision d = pm.evaluate(makeInput(3100, 400, true, true, true));
  assertReq(d, false, false, false);
  TEST_ASSERT_EQUAL(DisconnectReason::LOCKOUT, d.disconnectReason[0]);
  TEST_ASSERT_EQUAL(DisconnectReason::POWER_SHORTAGE, d.disconnectReason[1]);
}

void test_lockout_precedence_over_startup_disarmed(void) {
  PriorityManager pm;
  PriorityDecision d = settle(pm, 2000, 0, 3000, true, true, true, false,
                              false, true, false, false);
  assertReq(d, false, true, true);
  TEST_ASSERT_EQUAL(DisconnectReason::LOCKOUT, d.disconnectReason[0]);
}

void test_disconnect_reason_priority_ladder(void) {
  PriorityManager pm;
  PriorityDecision d = pm.evaluate(makeInput(0, 2000, false, false, true, false,
                                             false, true, false, false));
  TEST_ASSERT_EQUAL(DisconnectReason::INVALID_DATA, d.disconnectReason[0]);
  d = pm.evaluate(makeInput(100, 2000, false, true, true, false,
                            false, true, false, false));
  TEST_ASSERT_EQUAL(DisconnectReason::BATTERY_CUTOFF, d.disconnectReason[0]);
  d = pm.evaluate(makeInput(200, 2000, true, true, true, false,
                            false, true, false, false));
  TEST_ASSERT_EQUAL(DisconnectReason::LOCKOUT, d.disconnectReason[0]);
  d = pm.evaluate(makeInput(300, 2000, true, true, false, false,
                            false, true, false, false));
  TEST_ASSERT_EQUAL(DisconnectReason::STARTUP_DISARMED, d.disconnectReason[0]);
}

void test_hard_gate_recovery_uses_bypass_path(void) {
  PriorityManager pm;
  pm.evaluate(makeInput(0, 765));
  PriorityDecision d = pm.evaluate(makeInput(1000, 765, false));
  assertReq(d, false, false, false);
  TEST_ASSERT_EQUAL(ShedCause::HARD_GATE, pm.shedCause(0));
  d = pm.evaluate(makeInput(1100, 765));
  assertReq(d, true, false, false);
  d = pm.evaluate(makeInput(1299, 765));
  assertReq(d, true, false, false);
  d = pm.evaluate(makeInput(1300, 765));
  assertReq(d, true, true, false);
}

void test_rearm_bypasses_restoration_delay(void) {
  PriorityManager pm;
  settle(pm, 200);
  PriorityDecision d = pm.evaluate(makeInput(3100, 176));
  assertReq(d, true, false, false);
  d = pm.evaluate(makeInput(3200, 176, true, true, true));
  assertReq(d, false, false, false);
  TEST_ASSERT_EQUAL(ShedCause::LOCKOUT, pm.shedCause(0));
  d = pm.evaluate(makeInput(3300, 176));
  assertReq(d, true, false, false);
}

void test_rearm_still_gated_by_power(void) {
  PriorityManager pm;
  settle(pm, 200);
  pm.evaluate(makeInput(3100, 100));
  PriorityDecision d = pm.evaluate(makeInput(3200, 100, true, true, true));
  assertReq(d, false, false, false);
  d = pm.evaluate(makeInput(3300, 100));
  assertReq(d, false, false, false);
  TEST_ASSERT_EQUAL(ShedCause::POWER_SHORTAGE, pm.shedCause(0));
}

void test_rearm_respects_inter_load_gap(void) {
  PriorityManager pm;
  bool bootLock[3] = {true, true, true};
  pm.seedStartupLockout(0, bootLock);
  settle(pm, 1000, 0, 3000, true, true, true, true, true,
         true, true, true);
  PriorityDecision d = pm.evaluate(makeInput(3100, 1000, true, true,
                                             false, true, true,
                                             false, true, true));
  assertReq(d, true, false, false);
  d = pm.evaluate(makeInput(3299, 1000, true, true,
                            false, false, true,
                            false, false, true));
  assertReq(d, true, false, false);
  d = pm.evaluate(makeInput(3300, 1000, true, true,
                            false, false, true,
                            false, false, true));
  assertReq(d, true, true, false);
  d = pm.evaluate(makeInput(3499, 1600, true, true,
                            false, false, false,
                            false, false, false));
  assertReq(d, true, true, false);
  d = pm.evaluate(makeInput(3500, 1600, true, true,
                            false, false, false,
                            false, false, false));
  assertReq(d, true, true, true);
}

void test_cause_escalates_off_to_off(void) {
  PriorityManager pm;
  settle(pm, 100);
  PriorityDecision d = pm.evaluate(makeInput(3100, 100));
  assertReq(d, false, false, false);
  TEST_ASSERT_EQUAL(ShedCause::POWER_SHORTAGE, pm.shedCause(0));
  d = pm.evaluate(makeInput(3200, 100, true, true, true));
  assertReq(d, false, false, false);
  TEST_ASSERT_EQUAL(ShedCause::LOCKOUT, pm.shedCause(0));
  TEST_ASSERT_EQUAL(DisconnectReason::LOCKOUT, d.disconnectReason[0]);
  d = pm.evaluate(makeInput(3300, 176));
  assertReq(d, true, false, false);
}

void test_rearm_uses_shed_threshold_not_restore(void) {
  PriorityManager rearmPm;
  settle(rearmPm, 200);
  rearmPm.evaluate(makeInput(3100, 200, true, true, true));
  PriorityDecision rearm = rearmPm.evaluate(makeInput(3200, 180));
  assertReq(rearm, true, false, false);

  PriorityManager shedPm;
  settle(shedPm, 100);
  PriorityDecision shed = shedPm.evaluate(makeInput(3100, 180));
  assertReq(shed, false, false, false);
  shed = shedPm.evaluate(makeInput(5100, 180));
  assertReq(shed, false, false, false);
}

void test_p1_restore_at_183_after_184(void) {
  PriorityManager pm184;
  settle(pm184, 100);
  pm184.evaluate(makeInput(3100, 184));
  PriorityDecision d = pm184.evaluate(makeInput(3200, 183));
  TEST_ASSERT_FALSE(d.reqOn[0]);
  d = pm184.evaluate(makeInput(5099, 183));
  TEST_ASSERT_FALSE(d.reqOn[0]);
  d = pm184.evaluate(makeInput(5100, 183));
  TEST_ASSERT_TRUE(d.reqOn[0]);

  PriorityManager pm183;
  settle(pm183, 100);
  pm183.evaluate(makeInput(3100, 183));
  TEST_ASSERT_FALSE(pm183.evaluate(makeInput(5099, 183)).reqOn[0]);
  TEST_ASSERT_TRUE(pm183.evaluate(makeInput(5100, 183)).reqOn[0]);

  PriorityManager pm182;
  settle(pm182, 100);
  for (uint32_t t = 3100; t <= 5200; t += 100) {
    TEST_ASSERT_FALSE(pm182.evaluate(makeInput(t, 182)).reqOn[0]);
  }
}

void test_startup_disarm_reports_startup_disarmed_reason(void) {
  PriorityManager pm;
  LockInputMapper mapper;
  bool bootLock[3] = {true, false, false};
  bool high[3] = {true, false, false};
  pm.seedStartupLockout(0, bootLock);
  lockInputMapperInit(mapper, bootLock);
  PriorityDecision d = evaluateBoundary(pm, mapper, 100, 2000, high);
  TEST_ASSERT_EQUAL(DisconnectReason::STARTUP_DISARMED, d.disconnectReason[0]);
  TEST_ASSERT_EQUAL_UINT8(0, countLockoutEvents(pm.eventHistory(),
                                                LoadIndex::P1,
                                                LockoutEventType::FAULT_LATCHED));
  TEST_ASSERT_EQUAL_UINT8(1, countLockoutEvents(pm.eventHistory(),
                                                LoadIndex::P1,
                                                LockoutEventType::STARTUP_DISARMED));
}

void test_second_hardware_lock_after_rearm_classified_as_fault_latched(void) {
  PriorityManager pm;
  LockInputMapper mapper;
  bool bootLock[3] = {true, false, false};
  bool high[3] = {true, false, false};
  bool low[3] = {false, false, false};
  pm.seedStartupLockout(0, bootLock);
  lockInputMapperInit(mapper, bootLock);

  PriorityDecision d = evaluateBoundary(pm, mapper, 100, 2000, high);
  TEST_ASSERT_EQUAL(DisconnectReason::STARTUP_DISARMED, d.disconnectReason[0]);

  d = evaluateBoundary(pm, mapper, 200, 2000, low);
  TEST_ASSERT_EQUAL(DisconnectReason::NONE, d.disconnectReason[0]);

  d = evaluateBoundary(pm, mapper, 300, 2000, high);
  TEST_ASSERT_EQUAL(DisconnectReason::LOCKOUT, d.disconnectReason[0]);
  TEST_ASSERT_EQUAL_UINT8(1, countLockoutEvents(pm.eventHistory(),
                                                LoadIndex::P1,
                                                LockoutEventType::FAULT_LATCHED));
  TEST_ASSERT_EQUAL_UINT32(300, findLockoutEventTimestamp(
      pm.eventHistory(), LoadIndex::P1, LockoutEventType::FAULT_LATCHED));

  d = evaluateBoundary(pm, mapper, 400, 2000, low);
  TEST_ASSERT_EQUAL(DisconnectReason::NONE, d.disconnectReason[0]);
  TEST_ASSERT_EQUAL_UINT8(1, countLockoutEvents(pm.eventHistory(),
                                                LoadIndex::P1,
                                                LockoutEventType::STARTUP_DISARMED));
  TEST_ASSERT_EQUAL_UINT8(1, countLockoutEvents(pm.eventHistory(),
                                                LoadIndex::P1,
                                                LockoutEventType::FAULT_LATCHED));
}

void test_operating_mode_matches_section_11(void) {
  PriorityManager pm;
  TEST_ASSERT_EQUAL(OperatingMode::NORMAL,
                    pm.evaluate(makeInput(0, 2000)).operatingMode);
  TEST_ASSERT_EQUAL(OperatingMode::POWER_SHORTAGE_MODERATE,
                    pm.evaluate(makeInput(100, 1000)).operatingMode);
  TEST_ASSERT_EQUAL(OperatingMode::POWER_SHORTAGE_SEVERE,
                    pm.evaluate(makeInput(200, 400)).operatingMode);
  TEST_ASSERT_EQUAL(OperatingMode::INSUFFICIENT_POWER,
                    pm.evaluate(makeInput(300, 0)).operatingMode);
  TEST_ASSERT_EQUAL(OperatingMode::BATTERY_CUTOFF,
                    pm.evaluate(makeInput(400, 2000, false)).operatingMode);
  TEST_ASSERT_EQUAL(OperatingMode::INVALID_POWER_DATA,
                    pm.evaluate(makeInput(500, 2000, true, false)).operatingMode);
}

void test_single_tick_basic_decision_without_hysteresis(void) {
  const float avail[4] = {2000, 1000, 400, 0};
  const OperatingMode mode[4] = {
      OperatingMode::NORMAL,
      OperatingMode::POWER_SHORTAGE_MODERATE,
      OperatingMode::POWER_SHORTAGE_SEVERE,
      OperatingMode::INSUFFICIENT_POWER
  };
  for (uint8_t c = 0; c < 4; c++) {
    PriorityManager pm;
    PriorityDecision d = pm.evaluate(makeInput(0, avail[c]));
    TEST_ASSERT_EQUAL(mode[c], d.operatingMode);
    assertReq(d, false, false, false);
    TEST_ASSERT_EQUAL_UINT8(0, pm.eventHistory().count);
  }

  PriorityManager pm;
  settle(pm, 2000);
  PriorityDecision d = pm.evaluate(makeInput(3100, 1000));
  assertReq(d, true, true, false);
  TEST_ASSERT_EQUAL(DisconnectReason::POWER_SHORTAGE, d.disconnectReason[2]);

  d = pm.evaluate(makeInput(3200, 400));
  assertReq(d, true, false, false);
  TEST_ASSERT_EQUAL(DisconnectReason::POWER_SHORTAGE, d.disconnectReason[1]);

  d = pm.evaluate(makeInput(3300, 0));
  assertReq(d, false, false, false);

  d = pm.evaluate(makeInput(3400, 2000, false));
  TEST_ASSERT_EQUAL(OperatingMode::BATTERY_CUTOFF, d.operatingMode);
  for (uint8_t i = 0; i < 3; i++) {
    TEST_ASSERT_EQUAL(DisconnectReason::BATTERY_CUTOFF, d.disconnectReason[i]);
  }

  d = pm.evaluate(makeInput(3500, 2000, true, false));
  TEST_ASSERT_EQUAL(OperatingMode::INVALID_POWER_DATA, d.operatingMode);
  for (uint8_t i = 0; i < 3; i++) {
    TEST_ASSERT_EQUAL(DisconnectReason::INVALID_DATA, d.disconnectReason[i]);
  }
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_vector_2000_all_on);
  RUN_TEST(test_vector_1000_p1_p2_on);
  RUN_TEST(test_vector_400_p1_only);
  RUN_TEST(test_vector_2000_battery_off);
  RUN_TEST(test_vector_2000_p1_locked);
  RUN_TEST(test_vector_2000_p2_locked);
  RUN_TEST(test_vector_2000_p3_locked);
  RUN_TEST(test_avail_zero_all_off);
  RUN_TEST(test_all_locked_all_off);
  RUN_TEST(test_p1_p2_locked_p3_only);
  RUN_TEST(test_p1_p3_locked_p2_only);
  RUN_TEST(test_p2_p3_locked_p1_only);
  RUN_TEST(test_startup_disarmed_p1);
  RUN_TEST(test_fault_latched_event_on_lock_low_to_high);
  RUN_TEST(test_startup_high_does_not_emit_fault_latched);
  RUN_TEST(test_avail_1000_steady_5s);
  RUN_TEST(test_avail_1000_500_1000_shed_and_restore);
  RUN_TEST(test_oscillation_728_pm10_p2_no_chatter);
  RUN_TEST(test_oscillation_174_pm10_p1_no_chatter);
  RUN_TEST(test_oscillation_1469_pm10_p3_no_chatter);
  RUN_TEST(test_restore_delay_765_at_t0);
  RUN_TEST(test_inter_load_gap_200ms);
  RUN_TEST(test_battery_fault_bypass_same_tick);
  RUN_TEST(test_invalid_data_bypass_same_tick);
  RUN_TEST(test_lock_asserted_while_shed_reason_lockout);
  RUN_TEST(test_lockout_precedence_over_startup_disarmed);
  RUN_TEST(test_disconnect_reason_priority_ladder);
  RUN_TEST(test_hard_gate_recovery_uses_bypass_path);
  RUN_TEST(test_operating_mode_matches_section_11);
  RUN_TEST(test_rearm_bypasses_restoration_delay);
  RUN_TEST(test_rearm_still_gated_by_power);
  RUN_TEST(test_rearm_respects_inter_load_gap);
  RUN_TEST(test_cause_escalates_off_to_off);
  RUN_TEST(test_rearm_uses_shed_threshold_not_restore);
  RUN_TEST(test_p1_restore_at_183_after_184);
  RUN_TEST(test_startup_disarm_reports_startup_disarmed_reason);
  RUN_TEST(test_second_hardware_lock_after_rearm_classified_as_fault_latched);
  RUN_TEST(test_single_tick_basic_decision_without_hysteresis);
  return UNITY_END();
}
