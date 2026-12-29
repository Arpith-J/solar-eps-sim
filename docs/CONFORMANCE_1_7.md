# Conformance audit — items 1–7 vs `ESP32_Firmware_Requirements.pdf`

Scope: read-only static trace + `pio test -e native -v` (67/67 passed, 7 suites) + temporary scenario probe (deleted).
No `src/`, `include/`, `test/`, `config.h`, or `platformio.ini` files were modified by this audit.

## 1. Summary verdict

**PASS WITH GAPS** — no FAIL rows in PART B, but 6 named-test GAPs and 2 code defects found.

| Dimension | Count |
|---|---|
| PART A doc-value rows traced | 52 rows, 0 MISMATCH (17 ORPHAN constants, 2 INLINE_LITERAL categories) |
| PART B behavioral rows | 39: **33 PASS / 6 GAP / 0 FAIL** |
| PART C hard-rule greps | 7: **6 PASS / 1 PASS-with-notes** (C3a comment-only hit; C7 single ring, 4 push sites in one manager) |
| Code defects (proposed fixes, not applied) | **2** (D1, D2) |
| Hardware-trip reference constants | 9 present in `config.h`, 0 used in `src/` (intentional, §03) |

`pio test -e native -v`: 67 test cases, 67 succeeded, 0 failed (`test_config` 5, `test_current_monitor` 18,
`test_event_ring` 3, `test_power_calc` 4, `test_power_source` 3, `test_priority_manager` 31, `test_startup_state` 3).

---

## 2. PART A — doc value → `config.h` → code usage trace

All line numbers are `file:line`. `config.h` lines are absolute; `USED IN` lines are in `src/` unless marked.

| DOC SECTION | DOC VALUE | config.h NAME | config.h VALUE | USED IN (file:line) | MATCH? |
|---|---|---|---|---|---|
| §04 | P1_REQ GPIO25 | `P1_REQ_PIN` | 25 (`config.h:15`) | `src/main.cpp:25,34` | PASS |
| §04 | P1_IS GPIO32 | `P1_IS_PIN` | 32 (`config.h:16`) | `src/adc_reader.cpp:13`, `src/hardware_init.cpp:20` | PASS |
| §04 | P1_LOCK GPIO18 | `P1_LOCK_PIN` | 18 (`config.h:17`) | `src/hardware_init.cpp:5,12` | PASS |
| §04 | P2_REQ GPIO26 | `P2_REQ_PIN` | 26 (`config.h:19`) | `src/main.cpp:25,35` | PASS |
| §04 | P2_IS GPIO33 | `P2_IS_PIN` | 33 (`config.h:20`) | `src/adc_reader.cpp:14`, `src/hardware_init.cpp:21` | PASS |
| §04 | P2_LOCK GPIO19 | `P2_LOCK_PIN` | 19 (`config.h:21`) | `src/hardware_init.cpp:6,13` | PASS |
| §04 | P3_REQ GPIO27 | `P3_REQ_PIN` | 27 (`config.h:23`) | `src/main.cpp:25,36` | PASS |
| §04 | P3_IS GPIO34 | `P3_IS_PIN` | 34 (`config.h:24`) | `src/adc_reader.cpp:15`, `src/hardware_init.cpp:22` | PASS |
| §04 | P3_LOCK GPIO23 | `P3_LOCK_PIN` | 23 (`config.h:25`) | `src/hardware_init.cpp:7,14` | PASS |
| §06.4 | serial baud 115200 | `SERIAL_BAUD_HZ` | 115200UL (`config.h:10`) | `src/main.cpp:44` | PASS |
| §02 | P1 3.3 V | `P1_NOMINAL_VOLTAGE_MV` | 3300 (`config.h:30`) | `src/power_calc.cpp:7` | PASS |
| §02 | P2 5.0 V | `P2_NOMINAL_VOLTAGE_MV` | 5000 (`config.h:31`) | `src/power_calc.cpp:8` | PASS |
| §02 | P3 15.0 V | `P3_NOMINAL_VOLTAGE_MV` | 15000 (`config.h:32`) | `src/power_calc.cpp:9` | PASS |
| §02 | P1 68 Ω | `P1_LOAD_RESISTANCE_OHM` | 68.0f (`config.h:34`) | none in `src/` | **ORPHAN** |
| §02 | P2 47 Ω | `P2_LOAD_RESISTANCE_OHM` | 47.0f (`config.h:35`) | none in `src/` | **ORPHAN** |
| §02 | P3 330 Ω | `P3_LOAD_RESISTANCE_OHM` | 330.0f (`config.h:36`) | none in `src/` | **ORPHAN** |
| §02 | P1 52.47 mA | `P1_NORMAL_CURRENT_MA` | 52.47f (`config.h:38`) | none in `src/` (tests `test_config.cpp:33`, `test_power_calc.cpp:5`) | **ORPHAN** |
| §02 | P2 110.79 mA | `P2_NORMAL_CURRENT_MA` | 110.79f (`config.h:39`) | none in `src/` (tests `test_config.cpp:35`, `test_power_calc.cpp:5`) | **ORPHAN** |
| §02 | P3 49.39 mA | `P3_NORMAL_CURRENT_MA` | 49.39f (`config.h:40`) | none in `src/` (tests `test_config.cpp:36`, `test_power_calc.cpp:5`) | **ORPHAN** |
| §09 | P1 173.147 mW | `P1_NOMINAL_POWER_MW` | 173.147f (`config.h:42`) | none in `src/` (`test_power_calc.cpp:7`) | **ORPHAN** |
| §09 | P2 553.974 mW | `P2_NOMINAL_POWER_MW` | 553.974f (`config.h:43`) | none in `src/` (`test_power_calc.cpp:8`) | **ORPHAN** |
| §09 | P3 740.909 mW | `P3_NOMINAL_POWER_MW` | 740.909f (`config.h:44`) | none in `src/` (`test_power_calc.cpp:9`) | **ORPHAN** |
| §09 | total 1468.030 mW | `TOTAL_LOAD_POWER_MW` | 1468.030f (`config.h:45`) | none in `src/` (`test_power_calc.cpp:10`) | **ORPHAN** |
| §02 hw ref | OCP 149.6/300/149.6 mA | `P1/P2/P3_OVERCURRENT_TRIP_MA` | 149.6f/300.0f/149.6f (`config.h:52-54`) | none in `src/` (intentional, §03) | PASS (ref only) |
| §02 hw ref | UVP 2971/4503/13490 mV | `P1/P2/P3_UNDERVOLTAGE_TRIP_MV` | 2971/4503/13490 (`config.h:56-58`) | none in `src/` (intentional, §03) | PASS (ref only) |
| §02 hw ref | OVP 3630/5502/16482 mV | `P1/P2/P3_OVERVOLTAGE_TRIP_MV` | 3630/5502/16482 (`config.h:60-62`) | none in `src/` (intentional, §03) | PASS (ref only) |
| §08 | shunt 0.1 Ω | `IS_SHUNT_RESISTANCE_OHM` | 0.1f (`config.h:68`) | none in `src/` (derivation comment `config.h:66` only) | **ORPHAN** |
| §08 | gain 20 V/V | `IS_AMPLIFIER_GAIN_V_PER_V` | 20.0f (`config.h:69`) | none in `src/` (derivation comment `config.h:66` only) | **ORPHAN** |
| §08 | I_mA = V_mV / 2 | `IS_MV_PER_MA` | 2.0f (`config.h:70`) | `src/current_monitor.cpp:63,81` | PASS |
| §08 | P1 normal ADC 104.94 mV | `P1_NORMAL_ADC_MV` | 104.94f (`config.h:72`) | `src/main.cpp:26` | PASS |
| §08 | P2 normal ADC 221.58 mV | `P2_NORMAL_ADC_MV` | 221.58f (`config.h:73`) | `src/main.cpp:27` | PASS |
| §08 | P3 normal ADC 98.78 mV | `P3_NORMAL_ADC_MV` | 98.78f (`config.h:74`) | `src/main.cpp:27` | PASS |
| §11/§13 | P1 shed ≥174 mW | `P1_AVAIL_THRESHOLD_MW` | 174 (`config.h:84`) | `src/priority_manager.cpp:55`, `src/power_calc.cpp:25` | PASS |
| §11/§13 | P2 shed ≥728 mW | `P2_AVAIL_THRESHOLD_MW` | 728 (`config.h:85`) | `src/priority_manager.cpp:56`, `src/power_calc.cpp:24` | PASS |
| §11/§13 | P3 shed ≥1469 mW | `P3_AVAIL_THRESHOLD_MW` | 1469 (`config.h:86`) | `src/priority_manager.cpp:57`, `src/power_calc.cpp:23` | PASS |
| §14 derived | P1 restore ceil(174×1.05)=183 | `P1_RESTORE_THRESHOLD_MW` | 183 (`config.h:93`) | `src/priority_manager.cpp:60` | PASS |
| §14 derived | P2 restore ceil(728×1.05)=765 | `P2_RESTORE_THRESHOLD_MW` | 765 (`config.h:94`) | `src/priority_manager.cpp:61` | PASS |
| §14 derived | P3 restore ceil(1469×1.05)=1543 | `P3_RESTORE_THRESHOLD_MW` | 1543 (`config.h:95`) | `src/priority_manager.cpp:62` | PASS |
| §11 cumulative | 173.147 / 727.121 / 1468.030 mW | `P1_CUMULATIVE_POWER_MW`, `P1_P2_CUMULATIVE_POWER_MW`, `ALL_LOADS_CUMULATIVE_POWER_MW` | 173.147f / 727.121f / 1468.030f (`config.h:80-82`) | none in `src/` | **ORPHAN** (×3) |
| §10/§18 | simulated vs live source | `USE_SIMULATED_POWER_SOURCE` | 1 (`config.h:102`) | `src/main.cpp:12` | PASS |
| §14 | monitor interval 100 ms | `POWER_MONITOR_INTERVAL_MS` | 100 (`config.h:109`) | `src/main.cpp:73` | PASS |
| §14 | display interval 500 ms | `SERIAL_DISPLAY_INTERVAL_MS` | 500 (`config.h:110`) | none in `src/` (`g_lastDisplayMs` set `src/main.cpp:29,55`, unused; item 8) | **ORPHAN** |
| §14 | restoration delay 2000 ms | `LOAD_RESTORATION_DELAY_MS` | 2000 (`config.h:111`) | `src/priority_manager.cpp:130` | PASS |
| §14 | restoration margin 5% | `RESTORATION_POWER_MARGIN_PCT` | 5.0f (`config.h:112`) | none in `src/` (baked into `config.h:93-95`; `test_config.cpp:45`) | **ORPHAN** |
| §14 | inter-load startup gap 200 ms | `INTER_LOAD_STARTUP_GAP_MS` | 200 (`config.h:113`) | `src/priority_manager.cpp:146` | PASS |
| §08.5 | moving-average window (doc silent) | `ADC_FILTER_WINDOW` | 16 (`config.h:114`) | `include/current_monitor.h:8`, `src/current_monitor.cpp:19,23,30` | PASS |
| §08.6 | zero offset / validity limits | `ADC_ZERO_OFFSET_MV`, `ADC_MIN_VALID_MV`, `ADC_MAX_VALID_MV` | 0.0f / 0.0f / 950.0f (`config.h:117-119`) | `src/current_monitor.cpp:6,39,78` | PASS |
| §08.4 | calibration gains/offsets | `P{1,2,3}_CAL_GAIN`, `P{1,2,3}_CAL_OFFSET_MA` | 1.0f / 0.0f (`config.h:130-135`) | `src/current_monitor.cpp:35,36` | PASS |
| §11 table | rows 1–6 → `OperatingMode` | `include/telemetry.h:17-24` (`NORMAL`, `POWER_SHORTAGE_MODERATE`, `POWER_SHORTAGE_SEVERE`, `INSUFFICIENT_POWER`, `BATTERY_CUTOFF`, `INVALID_POWER_DATA`) | enum 0..5 | `src/power_calc.cpp:19-27`: row1 `:23`, row2 `:24`, row3 `:25`, row4 `:26`, row5 `:22`, row6 `:21` | PASS |
| §12 | disconnectReason precedence | `include/telemetry.h:27-34` (`DisconnectReason`) | enum 0..5 | `src/priority_manager.cpp:8-16`: `INVALID_DATA > BATTERY_CUTOFF > LOCKOUT > STARTUP_DISARMED > POWER_SHORTAGE > NONE` | PASS (see D1) |
| §13 | exact boolean equations | `P{1,2,3}_AVAIL_THRESHOLD_MW` | 174/728/1469 | `src/priority_manager.cpp:8-16,54-58,90-112` (see B.8) | PASS |
| §15 | snapshot fields 1–14 | `TelemetrySnapshot` (`include/telemetry.h:55-74`) | 14 fields | `src/main.cpp:47-67,72,74-117` (see B.7) | PASS |

**ORPHAN summary (17, excluding the 9 intentionally-unused hardware trip reference constants):**
`P{1,2,3}_LOAD_RESISTANCE_OHM`, `P{1,2,3}_NORMAL_CURRENT_MA`, `P{1,2,3}_NOMINAL_POWER_MW`,
`TOTAL_LOAD_POWER_MW`, `IS_SHUNT_RESISTANCE_OHM`, `IS_AMPLIFIER_GAIN_V_PER_V`,
`P1_CUMULATIVE_POWER_MW`, `P1_P2_CUMULATIVE_POWER_MW`, `ALL_LOADS_CUMULATIVE_POWER_MW`,
`SERIAL_DISPLAY_INTERVAL_MS`, `RESTORATION_POWER_MARGIN_PCT`.
Most are reference/derivation constants or consumed by tests rather than `src/`; the two operational orphans are
`SERIAL_DISPLAY_INTERVAL_MS` (item 8) and `RESTORATION_POWER_MARGIN_PCT` (restore thresholds are literal in `config.h`).

**INLINE_LITERAL audit (all numeric literals in `src/`):** loop counters/array sizes (`0,1,2,3,16`), zero-init (`0`, `0.0f`),
identity (`1.0f`), and unit conversion `1000.0f` (`src/power_calc.cpp:7-9`) are excluded per rules. Remaining:

| Literal | Location | Assessment |
|---|---|---|
| `0.1f * normal_mV` | `src/current_monitor.cpp:9` | **INLINE_LITERAL** — 10% REQ-inconsistency threshold, not in `config.h` (violates `config.h:5` "No control-path literal outside this header"); §08.8 does not specify a percentage. |
| `16` (ring capacity) | `src/telemetry.cpp:6,16,17` and `include/telemetry.h:50` | **INLINE_LITERAL** — array size duplicated in 4 places with no named constant. |

No other control-path numeric literals exist in `src/` (verified by full literal scan of all 9 `.cpp` files).

---

## 3. PART B — behavioral verification

Test names below are verbatim from `pio test -e native -v` (all PASS). Claims with no named test are **GAP**.
Where a temporary probe (`test/_audit_tmp/`, since deleted) confirmed correct code behavior, that is noted under GAP.

### B.1 — §11 steady-state table (7 vectors)

| Vector | Expected | Verdict | Proving test |
|---|---|---|---|
| 2000 / 1 / none | ON ON ON | PASS | `test_vector_2000_all_on` |
| 1000 / 1 / none | ON ON OFF | PASS | `test_vector_1000_p1_p2_on` |
| 400 / 1 / none | ON OFF OFF | PASS | `test_vector_400_p1_only` |
| 2000 / 0 / none | OFF OFF OFF | PASS | `test_vector_2000_battery_off` |
| 2000 / 1 / P1=1 | OFF ON ON | PASS | `test_vector_2000_p1_locked` |
| 2000 / 1 / P2=1 | ON OFF ON | PASS | `test_vector_2000_p2_locked` |
| 2000 / 1 / P3=1 | ON ON OFF | PASS | `test_vector_2000_p3_locked` |

### B.2 — §11 additional

| Claim | Verdict | Proving test / note |
|---|---|---|
| avail=0 → all OFF | PASS | `test_avail_zero_all_off` |
| all three locked → all OFF | PASS | `test_all_locked_all_off` |
| P1+P2 locked → OFF OFF ON | PASS | `test_p1_p2_locked_p3_only` |
| P1+P3 locked → OFF ON OFF | **GAP** | No named test. Temp probe confirmed `0 1 0`. |
| P2+P3 locked → ON OFF OFF | **GAP** | No named test. Temp probe confirmed `1 0 0`. |
| `Power_Data_Valid=0` → all OFF, immediate (no timer) | PASS | `test_invalid_data_bypass_same_tick` |
| `Battery_OK=0` → all OFF, immediate (no timer) | PASS | `test_battery_fault_bypass_same_tick` |
| reset with no valid power data → REQ stays LOW (§06.9) | PASS | `test_invalid_data_bypass_same_tick` (from t=0, valid=false) + `test_live_power_source_never_reports_valid` + `test_simulated_defaults_are_invalid_and_safe`. No single end-to-end test wiring `main.cpp:setup()` to `PriorityManager`. |
| LOCK HIGH at boot → `STARTUP_DISARMED`, not `FAULT_LATCHED` | PASS | `test_startup_high_does_not_emit_fault_latched` (also `test_startup_disarmed_p1`) |
| LOCK LOW→HIGH after boot → `FAULT_LATCHED` with timestamp | **GAP** | `test_fault_latched_event_on_lock_low_to_high` asserts 1 `FAULT_LATCHED` event and no repeats, but never asserts `timestampMs`. Temp probe confirmed `timestampMs=3100` (`input.now_ms`). |

### B.3 — §14 timers and hysteresis

| Claim | Verdict | Proving test / note |
|---|---|---|
| POWER_SHORTAGE restore: crosses 765 (P2), held 2000 ms → ON at exactly t=2000 ms | PASS | `test_restore_delay_765_at_t0` (t=5099 OFF, t=5100 ON) |
| 5% margin direction: 180 (<183) no P1 restore; 183 restores after hold | **GAP** | 180 half: `test_rearm_uses_shed_threshold_not_restore`; 183-after-hold half has no named test. Temp probe confirmed OFF at 5099, ON at 5100. |
| oscillation 728 ± 10 mW for 10 s → P2 never ON | PASS | `test_oscillation_728_pm10_p2_no_chatter` |
| oscillation 174 ± 10 mW for 10 s → P1 never ON | PASS | `test_oscillation_174_pm10_p1_no_chatter` |
| inter-load gap 0→2000: P1/P2/P3 ≥200 ms apart | PASS | `test_inter_load_gap_200ms` |
| hard-gate bypass: battery OK→not-OK while P1 ON → OFF same tick | PASS | `test_battery_fault_bypass_same_tick` |
| lockout bypass: LOCK asserts while P1 ON → OFF same tick | PASS | `test_rearm_bypasses_restoration_delay`, `test_fault_latched_event_on_lock_low_to_high` |
| rearm bypass (§12.7): P1 LOCKOUT, avail=176 → ON within 1 tick after LOCK clears | PASS | `test_rearm_bypasses_restoration_delay` |
| rearm still gated: avail=100, P1 LOCKOUT, LOCK clears → stays OFF | PASS | `test_rearm_still_gated_by_power` |
| cause escalation: POWER_SHORTAGE → LOCK asserts OFF→OFF → LOCK clears, avail=176 → ON immediate | PASS | `test_cause_escalates_off_to_off` |
| rearm gap: rearm-start respects 200 ms gap from prior load start | PASS | `test_rearm_respects_inter_load_gap` |
| rearm shed-threshold-not-restore: avail=180, LOCKOUT→ON; POWER_SHORTAGE→OFF | PASS | `test_rearm_uses_shed_threshold_not_restore` |

### B.4 — §08.7 invalid-reading detection

| Claim | Verdict | Proving test / note |
|---|---|---|
| P1 REQ ON + ADC 0 mV → `CURRENT_REQ_INCONSISTENT` | **GAP** | `test_status_p1_req_on_inconsistent` uses `0.05f * P1_NORMAL_ADC_MV` (5.247 mV), not exact 0.0f. Temp probe confirmed `classifyCurrent(0.0f, true, P1_NORMAL_ADC_MV) == CURRENT_REQ_INCONSISTENT`. |
| P1 REQ OFF + ADC 104.94 mV → `CURRENT_REQ_INCONSISTENT` | **GAP** | `test_status_p1_req_off_inconsistent` uses `0.5f * P1_NORMAL_ADC_MV` (52.47 mV), not exact 104.94f. Temp probe confirmed `CURRENT_REQ_INCONSISTENT`. |
| ADC > `ADC_MAX_VALID_MV` → `CURRENT_OUT_OF_RANGE` | PASS | `test_status_p1_out_of_range`, `test_status_p2_out_of_range`, `test_status_p3_out_of_range` (`ADC_MAX_VALID_MV + 1.0f`) |
| ADC < `ADC_MIN_VALID_MV` (0.0f) → `CURRENT_OUT_OF_RANGE` | PASS | `test_status_p1_out_of_range`, `test_status_p2_out_of_range`, `test_status_p3_out_of_range` (`-1.0f`) |
| NaN ADC → out of range / invalid | PASS | `test_invalid_readings_rejected` (`adcMonitorUpdate` returns `valid=false`, `currentMA=0`). `classifyCurrent(NaN, ...)` itself has no direct test; see **D2** for main.cpp propagation defect. |
| For all 3 loads | PASS | `test_status_p{1,2,3}_valid`, `_out_of_range`, `_req_on_inconsistent`, `_req_off_inconsistent`, `test_normal_adc_mv_to_current_ma` (NaN/invalid `adcMonitorUpdate` tested on load 0 only in `test_invalid_readings_rejected`). |

### B.5 — §12 disconnectReason precedence

| Claim | Verdict | Proving test / note |
|---|---|---|
| `INVALID_DATA > BATTERY_CUTOFF > LOCKOUT > STARTUP_DISARMED > POWER_SHORTAGE > NONE` | PASS | `test_disconnect_reason_priority_ladder` asserts the first four levels in one sequence; `test_avail_zero_all_off` asserts `POWER_SHORTAGE` at avail=0; `test_vector_2000_all_on` implies `NONE`. Implemented in `src/priority_manager.cpp:8-16`. See **D1**. |

### B.6 — §06.9 startup ordering

| Claim | Verdict | Evidence |
|---|---|---|
| First three `setup()` statements are `pinMode(REQ, OUTPUT); digitalWrite(REQ, LOW)` for all 3 loads, before `Serial.begin()` and all other init | PASS (static) | `src/main.cpp:34` (P1), `src/main.cpp:35` (P2), `src/main.cpp:36` (P3); next statement `initLockoutInputs()` at `:38`, `Serial.begin(SERIAL_BAUD_HZ)` at `:44`. Not unit-tested (native excludes `main.cpp`). |

### B.7 — §15 snapshot completeness

| §15 item | `TelemetrySnapshot` field (`include/telemetry.h`) | Filled in `src/main.cpp` |
|---|---|---|
| 1. Available power | `availablePower_mW` (`:57`) | `:49,76` |
| 2. Battery permission | `batteryOk` (`:58`) | `:48,75` |
| 3. Power data validity | `powerDataValid` (`:59`) | `:47,74` |
| 4. Current operating mode | `operatingMode` (`:60`) | `:50,77,108` |
| 5. Individual load request status | `reqOn[3]` (`:66`) | `:62,110` |
| 6. Individual lockout status | `lockoutHigh[3]` (`:67`) | `:60,94` |
| 7. Individual ADC voltage | `adcMV[3]` (`:61`) | `:81` |
| 8. Individual load current | `currentMA[3]` (`:62`) | `:82` |
| 9. Individual estimated power consumption | `power_mW[3]` (`:65`) | `:87` |
| 10. Total estimated load power consumption | `totalConsumedPower_mW` (`:71`) | `:88` |
| 11. Remaining usable power budget | `remainingBudget_mW` (`:72`) | `:89` |
| 12. Reason for each load disconnection | `disconnectReason[3]` (`:70`) | `:63,111` (see D1) |
| 13. Fault and switching event history | `eventHistory` (`const EventRing*`, `:73`) | `:53` |
| 14. System uptime | `uptimeMs` (`:56`) | `:52,72` |

Verdict: **PASS** — all 14 present. Extra fields `startupDisarmed[3]` (`:68`, filled `:61,95`), `currentValid[3]` (`:63`, filled `:65,83,115`), `currentStatus[3]` (`:64`, filled `:64,113`). Note `lockoutEvent[3]` (`:69`) is an unused leftover field (never written in `src/`).

### B.8 — §13 exact equations

Implemented shed path (`src/priority_manager.cpp:8-16,54-58,90-104`):

```
reason = !powerDataValid ? INVALID_DATA
       : !batteryOk      ? BATTERY_CUTOFF
       : lockoutHigh[i]  ? LOCKOUT
       : startupDisarmed[i] ? STARTUP_DISARMED
       : availablePower_mW < shedThreshold[i] ? POWER_SHORTAGE : NONE

prevReqOn_[i] == true:  decision.reqOn[i] = (reason == NONE)
                        <=> valid AND batt_ok AND avail >= {174,728,1469}[i]
                            AND NOT lockoutHigh[i] AND NOT startupDisarmed[i]
```

Term-by-term vs §13:

| §13 term | Present in shed path? | Note |
|---|---|---|
| `Power_Data_Valid` | YES | `:10` |
| `Battery_OK` | YES | `:11` |
| `Available_Power_mW >= 174 / 728 / 1469` | YES | `:14` (`<` → POWER_SHORTAGE), thresholds `:55-57` |
| `NOT P1_LOCK / P2_LOCK / P3_LOCK` | YES | `:12` |
| extra `NOT startupDisarmed[i]` | YES (`:13`) | §12 boot-disarm; in `main.cpp:95` `startupDisarmed` implies `lockSample[i]` HIGH, so redundant on real pins but distinct in `PriorityInput` |

Additional terms (restore-up thresholds `restoreThreshold[i]` = 183/765/1543 at `:59-63`, 2000 ms hold at `:123-135`,
`ShedCause`-based bypass at `:115-139`, 200 ms inter-load gap at `:142-158`, `eventRingPush` RESTORE/SHED at `:155,162`)
apply **only to the restoration path** (`prevReqOn_[i] == false`), not the shed path (`:92-104`, immediate).
Caveat: because `prevReqOn_` starts `{false,false,false}`, the first-ever start after boot also takes the restoration path
(POWER_SHORTAGE default cause at `:116`, so 183/765/1543 + 2000 ms hold on a cold boot with valid power).

Verdict: **PASS** (with the noted extra `startupDisarmed` term and restoration-only timing terms).

---

## 4. PART C — hard-rule greps (verbatim results)

Paths normalized relative to repo root; `grep -rn` emulated with PowerShell `Select-String` (no `rg`/`grep.exe` on PATH).

**C1.** `OVERCURRENT_TRIP|UNDERVOLTAGE_TRIP|OVERVOLTAGE_TRIP` in `src/`
```
(0 matches)
```
Verdict: **PASS** — only definitions in `config.h:52-62`, no control-path comparisons.

**C2.** `lockoutHigh.*=\s*false|startupDisarmed.*=\s*false` in `src/`
```
(0 matches)
```
Verdict: **PASS** — no firmware clear of a LOCK-derived flag; `main.cpp:95` assigns `g_bootLockHigh[i] && lockSample[i]` (derived, not a clear).

**C3a.** `analogRead\s*\(` in `src/`
```
src\adc_reader.cpp:11:  // §08: calibrated millivolts from eFuse-calibrated ADC, never raw analogRead() counts.
```
**C3b.** `analogReadMilliVolts` in `src/`
```
src\adc_reader.cpp:13:    case 0: return static_cast<float>(analogReadMilliVolts(P1_IS_PIN));
src\adc_reader.cpp:14:    case 1: return static_cast<float>(analogReadMilliVolts(P2_IS_PIN));
src\adc_reader.cpp:15:    case 2: return static_cast<float>(analogReadMilliVolts(P3_IS_PIN));
```
Verdict: **PASS** — C3a is a comment only; all ADC reads are `analogReadMilliVolts` in `adc_reader.cpp`.

**C4.** `delay\s*\(` in `src/`
```
(0 matches)
```
Verdict: **PASS** — no blocking delay anywhere in `setup()` or `loop()`.

**C5.** `Serial.print` in `src/priority_manager.cpp src/power_calc.cpp src/current_monitor.cpp`
```
(0 matches)
```
Verdict: **PASS**.

**C6.** `STARTUP_DISARMED` in `src/`
```
src\priority_manager.cpp:4:// §12: LOCK HIGH at boot is classified as STARTUP_DISARMED, not a runtime fault.
src\priority_manager.cpp:13:  if (input.startupDisarmed[i]) return DisconnectReason::STARTUP_DISARMED;
src\priority_manager.cpp:22:  if (input.startupDisarmed[i]) return ShedCause::STARTUP_DISARMED;
src\priority_manager.cpp:44:      shedCause_[i] = ShedCause::STARTUP_DISARMED;
src\priority_manager.cpp:45:      eventRingPush(events_, timestampMs, LockoutEventType::STARTUP_DISARMED,
```
Verdict: **PASS** — sole producer is `priority_manager.cpp`; no `main.cpp` or `startup_state.cpp` hits.

**C7.** `EventRecord|eventRingPush|eventHistory` in `src/ include/`
```
src\main.cpp:53:  g_telemetry.eventHistory = &g_priorityManager.eventHistory();
src\priority_manager.cpp:45:      eventRingPush(events_, timestampMs, LockoutEventType::STARTUP_DISARMED,
src\priority_manager.cpp:68:        eventRingPush(events_, input.now_ms, LockoutEventType::FAULT_LATCHED,
src\priority_manager.cpp:155:    eventRingPush(events_, input.now_ms, LockoutEventType::NONE,
src\priority_manager.cpp:162:      eventRingPush(events_, input.now_ms, LockoutEventType::NONE,
src\telemetry.cpp:7:    ring.records[i] = EventRecord{0, LockoutEventType::NONE,
src\telemetry.cpp:12:void eventRingPush(EventRing& ring, uint32_t timestampMs,
src\telemetry.cpp:15:  ring.records[ring.head] = EventRecord{timestampMs, type, switching, load};
include\priority_manager.h:35:  const EventRing& eventHistory() const { return events_; }
include\telemetry.h:42:struct EventRecord {
include\telemetry.h:50:  EventRecord records[16];
include\telemetry.h:73:  const EventRing* eventHistory;
include\telemetry.h:77:void eventRingPush(EventRing& ring, uint32_t timestampMs,
```
Verdict: **PASS** — exactly one ring (`PriorityManager::events_`, `include/priority_manager.h:49`), initialized by `eventRingInit` (`src/priority_manager.cpp:36`), pushed only from `priority_manager.cpp` (4 sites: startup disarm, fault latch, restore, shed), exposed by one pointer in `main.cpp:53`. `src/telemetry.cpp` only defines the ring helpers.

---

## 5. Defect list

### D1 — `DisconnectReason::STARTUP_DISARMED` unreachable in production firmware

- **Symptom:** A load with LOCK HIGH at boot displays `DisconnectReason::LOCKOUT` (2), never `STARTUP_DISARMED` (5), even though the event ring correctly records `STARTUP_DISARMED` and no `FAULT_LATCHED`. Violates §12 ("Display startup disarm separately from a lockout event detected during operation") and weakens §15 item 12.
- **File:line:** `src/main.cpp:95` (`g_telemetry.startupDisarmed[i] = g_bootLockHigh[i] && lockSample[i];`), `src/main.cpp:104-105`, `src/priority_manager.cpp:12-13`.
- **Root cause:** `startupDisarmed[i]` is true only when `lockSample[i]` is HIGH, so `input.lockoutHigh[i]` is also true; `disconnectReasonFor` checks `lockoutHigh` before `startupDisarmed` (intentional precedence, `test_lockout_precedence_over_startup_disarmed`). Temp probe: `startupDisarmed=true, lockoutHigh=true → disconnectReason=2 (LOCKOUT)`.
- **Minimal fix (proposed, NOT applied):** in `src/main.cpp:104-105`, classify the two hardware states as mutually exclusive inputs to the manager while keeping `g_telemetry.lockoutHigh[i] = lockSample[i]` raw for display:
  `input.startupDisarmed[i] = g_bootLockHigh[i] && lockSample[i];`
  `input.lockoutHigh[i] = lockSample[i] && !g_bootLockHigh[i];`
  `seedStartupLockout(0, g_bootLockHigh)` already sets `prevLockoutHigh_=true` for boot-locked loads, so no spurious `FAULT_LATCHED` is emitted; a subsequent rearm then a fresh LOCK LOW→HIGH still emits `FAULT_LATCHED`. Alternative: swap precedence in `disconnectReasonFor` (and update `test_lockout_precedence_over_startup_disarmed`).
- **Test to prevent regression:** `test_startup_disarm_reports_startup_disarmed_reason` — seed boot lock HIGH and assert `DisconnectReason::STARTUP_DISARMED` on the disarmed load with 0 `FAULT_LATCHED` events; plus a test of `main.cpp`'s input mapping (or a native-testable helper) so production wiring cannot regress.

### D2 — NaN/Inf raw ADC is masked to 0 mV and can be reported as `CURRENT_VALID`

- **Symptom:** With `adc_mV = NaN` (or `inf`) and REQ OFF, `g_telemetry.currentStatus[i]` becomes `CURRENT_VALID` and `currentValid[i] = true`; with REQ ON it becomes `CURRENT_REQ_INCONSISTENT` instead of `CURRENT_OUT_OF_RANGE`. Violates §08.7 ("Detection of invalid or abnormal readings") and §15 item 8/12 accuracy.
- **File:line:** `src/current_monitor.cpp:70-71` (`LoadAdcReading reading{0.0f, 0.0f, false}; if (... || !std::isfinite(rawMV)) return reading;`), `src/main.cpp:81` (`g_telemetry.adcMV[i] = r.adcMV;`), `src/main.cpp:113-116` (`classifyCurrent` called without checking `r.valid`).
- **Root cause:** `adcMonitorUpdate` signals invalid input by setting `valid=false` but leaves `adcMV=0.0f`; `main.cpp` overwrites `currentValid` from `classifyCurrent` alone, discarding `r.valid`, and `0.0f` is a legal ADC value when REQ is OFF. Temp probe: `adcMonitorUpdate(NaN)` → `adcMV=0.000000, valid=0`, `classifyCurrent(0,false,P1)=0 (CURRENT_VALID)`.
- **Minimal fix (proposed, NOT applied):** in `src/main.cpp:79-84`, capture `bool adcValid = r.valid;` and at `:113` set `g_telemetry.currentStatus[i] = adcValid ? classifyCurrent(g_telemetry.adcMV[i], g_telemetry.reqOn[i], g_normalAdcMV[i]) : CURRENT_OUT_OF_RANGE;`. (Equivalently, have `adcMonitorUpdate` return NaN in `reading.adcMV` for non-finite input so `classifyCurrent`'s `std::isfinite` guard catches it.)
- **Test to prevent regression:** `test_adc_nonfinite_maps_to_out_of_range_status` — feed NaN/Inf through `adcMonitorUpdate` and assert the resulting `classifyCurrent` / main-style status is `CURRENT_OUT_OF_RANGE` and `currentValid=false` for both `reqOn=false` and `reqOn=true`, on all 3 loads.

**Non-defect observations (no fix proposed):**
- `include/telemetry.h:69` `LockoutEventType lockoutEvent[3]` is never populated in `src/` (leftover from pre-event-ring design).
- `src/current_monitor.cpp:9` `0.1f` REQ-consistency threshold and the duplicated ring capacity `16` are inline literals (see PART A).
- 17 ORPHAN `config.h` constants (see PART A); `SERIAL_DISPLAY_INTERVAL_MS` will be consumed by item 8.

---

## 6. Item 8 freeze statement

No FAIL rows in PART B — items 1–7 satisfy the no-FAIL criterion for item 8 freeze. However, 2 code defects (D1, D2) and 6 named-test GAPs are open; I recommend resolving D1 and D2 before signing off the freeze. **No fixes have been applied — awaiting approval.**
