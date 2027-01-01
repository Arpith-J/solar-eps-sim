# FINAL CONFORMANCE AUDIT — ESP32_Firmware_Requirements.pdf vs frozen firmware

Scope: read-only audit of `ESP32_Firmware_Requirements.pdf` (12 pages) against
`v1.0.0-software-frozen` (tag on `c02e693`) plus the post-freeze P3 oscillation test
(`3d79c16`, `24cd9ad`), followed by user-approved non-control-logic fixes D1–D5.
`platformio.ini` and control-logic files (`src/priority_manager.cpp`,
`src/power_calc.cpp`, `src/current_monitor.cpp`) were not modified.

Verification commands run:
- `pio test -e native` with MinGW on PATH: **127 test cases, 127 succeeded, 0 failed** (9 suites; 121 at freeze + 6 regression tests for D1/D2/D5).
- `pio run -e esp32dev`: **SUCCESS**, **0 warnings/errors** (RAM 8.0%, Flash 23.4%).
- PDF text extracted with `pypdf` (12 pages); all section citations below come from that extraction, not from prior audits.

---

## 1. Summary verdict

**PASS WITH DOCUMENTED DEFERRALS** — zero LOST IN SPLIT rows, zero DIVERGENT control-path
equations, zero hard-rule violations in the decision core. All 5 audit defects (D1–D5)
were resolved with approved non-control-logic changes; the remaining gaps are intentional
deferrals (§16 dashboard, §18 live power-side interface, §19 physical hardware checks)
plus the §11 "Stale power information" timeout value still TBD with the power-side team.

| Dimension | Count |
|---|---|
| PART 1 rows (13 tasks, all numbered sub-requirements) | 129 |
| OK | 107 |
| GAP-UNTESTED | 3 (static/hardware-only: §06.4 baud, §08.10 ADC accuracy, §10.7 no BUS-voltage assumption) |
| DIVERGENT | 0 (§15.7, §15.13 resolved by D1/D2) |
| ABSENT | 1 (§11 stale power information timeout logic; placeholder in `config.h:103`) |
| LOST IN SPLIT | 0 |
| DEFERRED (documented rationale) | 18 (§16 Task 10, §18 Task 12, §19 Task 13) |
| PART 2 seam checks | 8/8 verified (C7 audit rule updated by D4) |
| PART 4 constants | 39 referenced in src/, 17 orphan, 9 test-only (0 new orphans vs CONFORMANCE_1_7's 17) |
| PART 5 hard-rule greps | 10/10 PASS (C7 rule: one ring; PriorityManager + SerialCommandParser MANUAL_CLEARED/CLEAR) |
| Defects (D1–D5) | 5 found, 5 APPLIED |
| Intentional trade-offs registered | 15 |

---

## 2. Headline — nothing lost in split

**No requirement present in an earlier item was dropped by items 8–9.** Evidence from the git
diff trace of every multi-item file:

- `src/priority_manager.cpp`: created in `f72b0e2` (item 7), only **additive** change in
  `aa8c5c3` (item 8: `lastNowMs_`, `gapBlocked_`, `restoreTimerState()` for the reporter).
  Zero deleted lines. §13 shed thresholds (174/728/1469), restore thresholds (183/765/1543),
  2000 ms hold, 200 ms gap, FAULT_LATCHED/STARTUP_DISARMED/SHED/RESTORE events all intact.
- `src/main.cpp`: `c02e693` (item 9) moved `loop()` body verbatim into `src/loop_body.cpp`
  and `setup()` tail into `initLoopBody()`; the first three `setup()` statements
  (`pinMode/digitalWrite(REQ, LOW)` for all 3 loads) are untouched at `src/main.cpp:61-63`.
  All 14 §15 snapshot fields are still written on every tick (`src/loop_body.cpp:41-120`).
  `g_telemetry.eventHistory` assignment moved from `main.cpp` to `src/loop_body.cpp:19`.
- `include/config.h`: unchanged since `401b14d` (item 7 fix-up); all 4 §14 timer constants,
  all 9 §13 threshold constants, and `USE_SIMULATED_POWER_SOURCE` survive.
- `include/telemetry.h`: `lockoutEvent[3]` was intentionally dropped in `401b14d` (dead field,
  never written); replaced by the `EventRing` history pointer (`:82`). No §15 field lost.
- `src/current_monitor.cpp` / `src/power_calc.cpp` / `src/power_source.cpp`: untouched by
  items 8–9.
- `CONFORMANCE_1_7.md` PART A's 2 INLINE_LITERAL findings were **closed** before freeze:
  `CURRENT_DEADBAND_FRAC` (`config.h:124`, `src/current_monitor.cpp:10`) and
  `EVENT_RING_CAPACITY` (`include/telemetry.h:50`). No new control-path inline literals.
- `CONFORMANCE_1_7.md` 6 GAP-UNTESTED items and 2 defects (D1, D2) were closed by
  `87644a3`, `401b14d`, `3d79c16`; all 7 §11 vectors now run end-to-end via `runLoopTick`.

Status legend: **OK** = implemented + named test + matches PDF; **GAP-UNTESTED** = present in
code (or proxy-tested) but no named test for this exact obligation; **DIVERGENT** = code/text
contradicts a PDF display obligation; **ABSENT** = not implemented, not tested, not
mentioned in code; **LOST IN SPLIT** = present earlier, missing now (0 rows); **DEFERRED** =
intentionally deferred with documented rationale (`docs/TEST_PLAN.md` §6/§7/§8).

---

## 3. PART 1 — Requirement-by-requirement trace (13 tasks, 129 rows)

### Task 1 — §06 ESP32 initialization (9 rows)

| # | SPEC ITEM | CODE LOCATION | TEST NAME | STATUS | EVIDENCE |
|---|---|---|---|---|---|
| 1.1 | §06.1 configure 3 REQ GPIOs as outputs | `src/main.cpp:61-63`, `include/config.h:15,19,23` | `test_gpio_pins_match_section_04` | OK | GPIO25/26/27 `pinMode(..., OUTPUT)`; pin map asserted. |
| 1.2 | §06.2 configure 3 LOCK GPIOs as digital inputs | `src/hardware_init.cpp:4-8`, `include/config.h:17,21,25`, called `src/main.cpp:65` | `test_gpio_pins_match_section_04` | OK | GPIO18/19/23 `pinMode(..., INPUT)`; `sampleLockoutHigh` at `:10-16`. |
| 1.3 | §06.3 configure 3 IS GPIOs as ADC inputs | `src/hardware_init.cpp:19-23`, `src/adc_reader.cpp:5-17`, called `src/main.cpp:67-68` | `test_gpio_pins_match_section_04` | OK | GPIO32/33/34 `INPUT`; `analogReadMilliVolts`; `ADC_0db`. |
| 1.4 | §06.4 initialize Serial Monitor (115200) | `src/main.cpp:70`, `include/config.h:10` | none (static config, `main.cpp` excluded from native build) | GAP-UNTESTED | `SERIAL_BAUD_HZ=115200UL`; traced in `CONFORMANCE_1_7.md` PART A, no named runtime test. |
| 1.5 | §06.5 all REQ outputs LOW during startup | `src/main.cpp:61-63`, `src/loop_body.cpp:6-9` | `test_boot_with_default_invalid_power_keeps_all_req_low`, `test_boot_with_valid_power_all_loads_on` | OK | First three `setup()` statements set LOW; `initLoopBody` re-drives LOW; e2e asserts pins LOW until 2100/2300/2500 ms. |
| 1.6 | §06.6 init all variables, thresholds, timers | `src/main.cpp:25-37`, `src/loop_body.cpp:6-37`, `include/config.h` | `test_provisional_timers`, `test_simulated_defaults_are_invalid_and_safe` | OK | `AdcMonitorState`, `PriorityManager`, `LockInputMapper`, `SerialCommandParser`, `SerialReporter`, `g_lastMonitorMs=0`, defaults invalid/safe. |
| 1.7 | §06.7 check hardware lockout conditions | `src/main.cpp:66`, `src/loop_body.cpp:22-36`, `src/hardware_init.cpp:10-16` | `test_startup_disarmed_p1`, `test_boot_lock_high_reports_startup_disarmed_reason` | OK | Boot LOCK capture + `classifyStartupLockout` + `seedStartupLockout`. |
| 1.8 | §06.8 wait for valid available-power and battery info | `src/loop_body.cpp:11-13,47-50`, `src/priority_manager.cpp:10-11,107-114` | `test_boot_with_invalid_power_data_all_loads_off`, `test_boot_with_battery_cutoff_all_loads_off`, `test_invalid_data_bypass_same_tick` | OK | Defaults `valid=false, batt=false, avail=0`; hard gate immediate. |
| 1.9 | §06.9 unexpected resets do not auto-activate loads | `src/main.cpp:61-63`, `src/power_source.cpp:2-4`, `src/priority_manager.cpp:107-114` | `test_boot_with_valid_power_all_loads_on`, `test_simulated_defaults_are_invalid_and_safe`, `test_live_power_source_never_reports_valid` | OK | REQ LOW before `Serial.begin`; cold boot requires 2000 ms hold + 200 ms gap; physical power-cycle deferred to `TEST_PLAN.md` §6.3. |

### Task 2 — §07 Basic load switching (6 rows)

| # | SPEC ITEM | CODE LOCATION | TEST NAME | STATUS | EVIDENCE |
|---|---|---|---|---|---|
| 2.1 | §07 independent switching of 3 loads | `src/serial_command_parser.cpp:203-249`, `src/loop_body.cpp:105-112` | `test_command_parser_manual_p1_on_allowed`, `test_serial_command_manual_override_works_when_gates_ok` | OK | `MANUAL P1|P2|P3 ON|OFF` per-load override via `effectiveReqOn` (`:115-118`). |
| 2.2 | §07 all 8 ON/OFF combinations testable | `src/serial_command_parser.cpp:203-249` | `test_manual_all_eight_load_combinations` | OK | All 8 `MANUAL P1/P2/P3 ON|OFF` combinations asserted via `effectiveReqOn`/`manualReq`; physical LED bench test deferred (`TEST_PLAN.md` §6.6). |
| 2.3 | §07 manual testing through Serial Monitor | `src/serial_command_parser.cpp:35-52`, `src/serial_reporter.cpp:35-45` | `test_command_parser_manual_p1_on_allowed`, `test_serial_command_manual_override_works_when_gates_ok` | OK | `poll()` reads `Stream`, `feed()` parses lines, `STATUS` triggers `printNow()`. |
| 2.4 | §07 manual mode separate from auto mode | `src/main.cpp:30-36`, `src/serial_command_parser.cpp:115-118,159,203` | `test_command_parser_live_mode_rejects_set_commands`, `test_serial_command_manual_override_works_when_gates_ok` | OK | Separate `MANUAL` vs `SET` namespaces; `MANUAL` works even when `USE_SIMULATED_POWER_SOURCE=0`. |
| 2.5 | §07 manual commands must not bypass LOCK or battery protection | `src/serial_command_parser.cpp:91-112,231-241` | `test_command_parser_manual_p1_on_blocked_by_lockout`, `test_command_parser_manual_p1_on_blocked_by_battery`, `test_command_parser_manual_override_auto_clears_on_lockout`, `test_command_parser_manual_override_auto_clears_on_hard_gate`, `test_serial_command_manual_override_blocked_by_lockout` | OK | Rejects ON on LOCK HIGH or Battery_OK=0; auto-clears active manual on later LOCK/hard-gate. |
| 2.6 | §07 LED bench wiring GPIO25/26/27 before PCB | `include/config.h:15,19,23` | `docs/TEST_PLAN.md` §6.6 | DEFERRED | Physical LED test pending §19 hardware bring-up. |

### Task 3 — §08 Current monitoring (11 rows)

| # | SPEC ITEM | CODE LOCATION | TEST NAME | STATUS | EVIDENCE |
|---|---|---|---|---|---|
| 3.1 | §08.1 continuous ADC reading all 3 channels | `src/loop_body.cpp:46,54-60`, `src/adc_reader.cpp:10-17` | `test_normal_adc_mv_to_current_ma`, `test_loop_body_tolerates_null_optional_callbacks` | OK | Every `POWER_MONITOR_INTERVAL_MS` tick samples all 3 `read_adc_fn(i)`. |
| 3.2 | §08.2 conversion to calibrated millivolts | `src/current_monitor.cpp:74-82` | `test_normal_adc_mv_to_current_ma`, `test_zero_offset_correction`, `test_config_linear_fit_applied` | OK | `correctedMV = (filteredMV - zeroOffsetMV) * scale`. |
| 3.3 | §08.3 conversion mV to mA | `src/current_monitor.cpp:83`, `include/config.h:70` (`IS_MV_PER_MA=2.0f`) | `test_normal_adc_mv_to_current_ma`, `test_current_conversion_and_nominal_voltages` | OK | `measuredMA = correctedMV / IS_MV_PER_MA`; 104.94 mV → 52.47 mA, etc. |
| 3.4 | §08.4 ADC calibration using known reference currents | `src/current_monitor.cpp:58-66`, `include/config.h:128-135` | `test_calibration_from_reference_current` | OK | `adcMonitorCalibrateFromReference` + `P{1,2,3}_CAL_GAIN/OFFSET_MA`; identity defaults until §19.8 bench fit. |
| 3.5 | §08.5 moving average / suitable filtering | `src/current_monitor.cpp:16-33`, `include/config.h:114` (`ADC_FILTER_WINDOW=16`) | `test_moving_average_window` | OK | Running-sum circular average; window configurable. |
| 3.6 | §08.6 zero-offset correction | `src/current_monitor.cpp:47-50,76`, `include/config.h:117` | `test_zero_offset_correction` | OK | `adcMonitorSetZeroOffset()` + subtraction before scaling. |
| 3.7 | §08.7 detection of invalid or abnormal readings | `src/current_monitor.cpp:5-13,71-89`, `src/loop_body.cpp:113-116` | `test_invalid_readings_rejected`, `test_status_p{1,2,3}_out_of_range`, `test_status_p{1,2,3}_req_on_zero_mv_inconsistent`, `test_status_p{1,2,3}_req_off_nominal_mv_inconsistent`, `test_adc_nonfinite_maps_to_out_of_range_status`, `test_invalid_reading_never_reports_current_valid`, `test_nonfinite_adc_reaches_snapshot_as_out_of_range` | OK | Out-of-range / NaN / Inf → `CURRENT_OUT_OF_RANGE`, `currentValid=false`; REQ-state mismatch → `CURRENT_REQ_INCONSISTENT`. |
| 3.8 | §08.8 display individual load currents | `src/reporter_format.cpp:169-178` | `test_format_steady_state_matches_s15_layout` | OK | "Current" row prints 52.47 / 110.79 / 49.39 mA. |
| 3.9 | §08 expected normal ADC readings (104.94 / 221.58 / 98.78 mV) | `include/config.h:72-74` | `test_current_conversion_and_nominal_voltages`, `test_normal_adc_mv_to_current_ma` | OK | Doc values exact; 2 mV/mA relation asserted. |
| 3.10 | §08 accuracy near 100 mV / eFuse-calibrated ADC, not raw counts | `src/adc_reader.cpp:7,13-15`, `platformio.ini:5-10` | none (hardware layer excluded from native build) | GAP-UNTESTED | Static evidence only: `analogReadMilliVolts`, `ADC_0db`, pinned espressif32 9.0.0; §19.7 multimeter verification deferred. |
| 3.11 | §08 hardware protection independent of ADC/filtering | `src/loop_body.cpp:71-79`, `src/priority_manager.cpp:12`, grep C1 = 0 | `test_lock_asserted_while_shed_reason_lockout`, `test_fault_latched_event_reaches_snapshot` | OK | LOCK path is separate from ADC path; no soft OCP/OVP/UVP comparisons. |

### Task 4 — §09 Real-time power calculation (6 rows)

| # | SPEC ITEM | CODE LOCATION | TEST NAME | STATUS | EVIDENCE |
|---|---|---|---|---|---|
| 4.1 | §09 P1_power_mW = 3.3 × P1_current_mA | `src/power_calc.cpp:6-12`, `include/config.h:30` | `test_nominal_load_powers` | OK | 52.47 mA → 173.147 mW. |
| 4.2 | §09 P2_power_mW = 5.0 × P2_current_mA | `src/power_calc.cpp:6-12`, `include/config.h:31` | `test_nominal_load_powers` | OK | 110.79 mA → 553.974 mW. |
| 4.3 | §09 P3_power_mW = 15.0 × P3_current_mA | `src/power_calc.cpp:6-12`, `include/config.h:32` | `test_nominal_load_powers` | OK | 49.39 mA → 740.909 mW. |
| 4.4 | §09 Total_consumed_power_mW sum ≈ 1468.030 mW | `src/power_calc.cpp:11` | `test_nominal_load_powers` | OK | Sum asserted to `TOTAL_LOAD_POWER_MW`. |
| 4.5 | §09 display individual and total power consumption | `src/reporter_format.cpp:180-191,215-218` | `test_format_steady_state_matches_s15_layout` | OK | "Power" row + "Total load power: 1.468 W". |
| 4.6 | §09 nominal-voltage estimate note (no direct output voltage measurement) | `include/power_calc.h:11-16` | `test_nominal_load_powers` | OK | Comment documents estimate; no GPIO reads output voltage. |

### Task 5 — §10 Available power and battery inputs (7 rows)

| # | SPEC ITEM | CODE LOCATION | TEST NAME | STATUS | EVIDENCE |
|---|---|---|---|---|---|
| 5.1 | §10 `Available_Power_mW` variable | `include/power_source.h:9`, `src/power_source.cpp:6-8,18-20` | `test_simulated_setters_via_interface`, `test_command_parser_set_power_valid` | OK | Clamped ≥0; `SET POWER <0..100000>`. |
| 5.2 | §10 `Battery_OK` variable | `src/power_source.cpp:10-12,22-24` | `test_command_parser_set_batt_valid` | OK | `SET BATT <0\|1>`. |
| 5.3 | §10 `Power_Data_Valid` variable | `src/power_source.cpp:14-16,26-28` | `test_command_parser_set_valid_flag` | OK | `SET VALID <0\|1>`. |
| 5.4 | §10 allow changes through Serial Monitor | `src/serial_command_parser.cpp:159-198`, `src/serial_reporter.cpp:35-45` | `test_command_parser_set_power_valid`, `test_command_parser_set_batt_valid`, `test_command_parser_set_valid_flag`, `test_serial_command_set_power_changes_state` | OK | Strict unsigned parser, bounded range, echoes `OK SET ...`. |
| 5.5 | §10 four example (power, battery) rows | `test/test_loop_body/test_loop_body.cpp:148-155` | `test_end_to_end_section_11_vector_1_2000_all_on`, `_2_1000_p1_p2_on`, `_3_400_p1_only`, `_4_battery_off` | OK | 2000/1, 1000/1, 400/1, 2000/0 all driven through `runLoopTick`. |
| 5.6 | §10 keep simulated mode separate from live hardware mode | `src/main.cpp:17-23,30-36`, `include/config.h:102` | `test_live_power_source_never_reports_valid`, `test_command_parser_live_mode_rejects_set_commands` | OK | Single `USE_SIMULATED_POWER_SOURCE` flip gates source + `SET`/`CLEAR` acceptance. |
| 5.7 | §10 do not assume available power = measured load or BUS voltage alone | `include/config.h:96-101`, `include/power_source.h:24-30` | none (negative/absence requirement, static review) | GAP-UNTESTED | No BUS voltage reads in `src/`; `PowerSource` is abstract, `LivePowerSource` is a stub. |

### Task 6 — §11 Priority-based load management (10 rows)

| # | SPEC ITEM | CODE LOCATION | TEST NAME | STATUS | EVIDENCE |
|---|---|---|---|---|---|
| 6.1 | §11 priority order P1 > P2 > P3 | `src/priority_manager.cpp:81-85,169-186` | `test_inter_load_gap_200ms`, `test_vector_1000_p1_p2_on`, `test_vector_400_p1_only` | OK | Loop restores ascending index 0→1→2; shed thresholds increase with index. |
| 6.2 | §11 rounded-up thresholds 174 / 728 / 1469 mW | `include/config.h:84-86` | `test_priority_thresholds_match_section_11`, `test_vector_2000_all_on`, `test_vector_1000_p1_p2_on`, `test_vector_400_p1_only` | OK | Exact integer mW thresholds. |
| 6.3 | §11 condition 1: ≥1469 → ON ON ON | `src/power_calc.cpp:23`, `src/priority_manager.cpp:81-85` | `test_vector_2000_all_on`, `test_end_to_end_section_11_vector_1_2000_all_on` | OK | `deriveOperatingMode` NORMAL; all 3 REQ ON. |
| 6.4 | §11 condition 2: 728..<1469 → ON ON OFF | `src/power_calc.cpp:24` | `test_vector_1000_p1_p2_on`, `test_end_to_end_section_11_vector_2_1000_p1_p2_on` | OK | P3 shed (`POWER_SHORTAGE`). |
| 6.5 | §11 condition 3: 174..<728 → ON OFF OFF | `src/power_calc.cpp:25` | `test_vector_400_p1_only`, `test_end_to_end_section_11_vector_3_400_p1_only` | OK | P2/P3 shed. |
| 6.6 | §11 condition 4: <174 → OFF OFF OFF | `src/power_calc.cpp:26` | `test_avail_zero_all_off`, `test_end_to_end_section_11_table` | OK | `INSUFFICIENT_POWER`, all OFF. |
| 6.7 | §11 condition 5: Battery_OK=0 → OFF OFF OFF | `src/priority_manager.cpp:11,107-114` | `test_vector_2000_battery_off`, `test_battery_fault_bypass_same_tick`, `test_end_to_end_section_11_vector_4_battery_off` | OK | Hard gate, immediate OFF same tick. |
| 6.8 | §11 condition 6: Power_Data_Valid=0 → OFF OFF OFF | `src/priority_manager.cpp:10,107-114` | `test_invalid_data_bypass_same_tick`, `test_boot_with_default_invalid_power_keeps_all_req_low` | OK | Hard gate, immediate OFF. |
| 6.9 | §11 all ON conditions subject to individual hardware lockout | `src/priority_manager.cpp:12,119-136` | `test_end_to_end_section_11_vector_5_p1_locked`, `_6_p2_locked`, `_7_p3_locked` | OK | `disconnectReasonFor` checks `lockoutHigh[i]` before power sufficiency. |
| 6.10 | §11 use fixed cumulative power reservations (MATLAB simulation) | `include/config.h:80-86` | `test_priority_thresholds_match_section_11`, `test_restore_thresholds_are_ceil_of_5pct_margin` | OK | Rounded-up integers 174/728/1469; float cumulative values retained as doc reference. |

### Task 7 — §12 Fault monitoring and isolation + §13 final logic (16 rows)

| # | SPEC ITEM | CODE LOCATION | TEST NAME | STATUS | EVIDENCE |
|---|---|---|---|---|---|
| 7.1 | §12 continuously monitor GPIO18/19/23 | `src/hardware_init.cpp:4-16`, `src/loop_body.cpp:46,71-74` | `test_gpio_pins_match_section_04`, `test_fault_latched_event_reaches_snapshot` | OK | Sampled every 100 ms monitor tick. |
| 7.2 | §12.1 identify corresponding load on lockout | `src/priority_manager.cpp:94-96` (`LoadIndex(i)`), `src/loop_body.cpp:71-74` | `test_fault_latched_event_on_lock_low_to_high`, `test_fault_latched_event_reaches_snapshot` | OK | `EventRecord.load` records the load index. |
| 7.3 | §12.2 immediately withdraw its load request | `src/priority_manager.cpp:119-136` | `test_lock_asserted_while_shed_reason_lockout`, `test_rearm_bypasses_restoration_delay` | OK | Shed path has no hold/delay. |
| 7.4 | §12.3 allow other eligible loads to continue | `src/priority_manager.cpp:117-139` (per-load loop) | `test_vector_2000_p1_locked`, `_p2_locked`, `_p3_locked`, `test_fault_latched_event_reaches_snapshot` | OK | Lockout is per-index; P2/P3 stay ON on P1 fault. |
| 7.5 | §12.4 display corresponding lockout status | `src/reporter_format.cpp:96-100,194-200` | `test_format_steady_state_matches_s15_layout`, `test_reason_string_for_each_disconnect_state` | OK | "Lockout YES/NO" row + "LOCKOUT (rearm required)" reason. |
| 7.6 | §12.5 record time of lockout event | `src/priority_manager.cpp:95`, `src/telemetry.cpp:13-19` | `test_fault_latched_event_on_lock_low_to_high`, `test_fault_latched_event_reaches_snapshot` | OK | Asserts `timestampMs == 3100` at exact edge tick. |
| 7.7 | §12.6 wait for manual hardware rearming | `src/lock_input_mapper.cpp:9-16`, `src/priority_manager.cpp:21-22` | `test_rearm_bypasses_restoration_delay`, `test_second_hardware_lock_after_rearm_classified_as_fault_latched` | OK | No firmware LOCK-clear API; load stays OFF until LOCK reads LOW. |
| 7.8 | §12.7 recheck available power and battery permission before restoring | `src/priority_manager.cpp:18-24,115-168` | `test_rearm_still_gated_by_power`, `test_rearm_bypasses_restoration_delay`, `test_cause_escalates_off_to_off` | OK | Rearm re-evaluates gates at exact §13 thresholds, 0 ms hold. |
| 7.9 | §12 8 expected lockout combinations (all healthy; P1; P2; P3; P1+P2; P1+P3; P2+P3; all locked) | `src/priority_manager.cpp:117-139` | `test_vector_2000_all_on`, `test_vector_2000_p1_locked`, `_p2_locked`, `_p3_locked`, `test_all_locked_all_off`, `test_p1_p2_locked_p3_only`, `test_p1_p3_locked_p2_only`, `test_p2_p3_locked_p1_only` | OK | All 8 rows explicitly named-tested. |
| 7.10 | §12 firmware must not automatically clear a hardware fault latch | grep C2 = 0 clears; `src/lock_input_mapper.cpp:12` clears classification state only | `test_second_hardware_lock_after_rearm_classified_as_fault_latched` | OK | See PART 2.5; no `lockoutHigh= false` or clear-latch API anywhere. |
| 7.11 | §12 manual rearm pushbuttons SW101 / SW1 / SW201 | hardware only | `docs/TEST_PLAN.md` §6.5 | DEFERRED | Physical button actuation deferred to §19. |
| 7.12 | §12 display startup disarm separately from runtime lockout | `src/startup_state.cpp:3-8`, `src/lock_input_mapper.cpp:3-16`, `src/priority_manager.cpp:65-73`, `src/reporter_format.cpp:99-100` | `test_startup_disarm_reports_startup_disarmed_reason`, `test_startup_high_does_not_emit_fault_latched`, `test_boot_lock_high_reports_startup_disarmed_reason`, `test_second_hardware_lock_after_rearm_classified_as_fault_latched` | OK | D1 fixed; boot LOCK → `STARTUP_DISARMED`, post-rearm LOCK → `FAULT_LATCHED`. |
| 7.13 | §13 `P1_REQ = Valid AND Batt AND (Avail≥174) AND NOT P1_LOCK` | `src/priority_manager.cpp:8-16,81-85,119-132` | `test_vector_2000_all_on`, `test_vector_400_p1_only`, `test_end_to_end_section_11_vector_1_2000_all_on` | OK | Term-by-term match; see PART 2.1. |
| 7.14 | §13 `P2_REQ = ... (Avail≥728) AND NOT P2_LOCK` | same | `test_vector_1000_p1_p2_on`, `test_end_to_end_section_11_vector_2_1000_p1_p2_on` | OK | Term-by-term match. |
| 7.15 | §13 `P3_REQ = ... (Avail≥1469) AND NOT P3_LOCK` | same | `test_vector_2000_all_on`, `test_end_to_end_section_11_vector_7_p3_locked` | OK | Term-by-term match. |
| 7.16 | §13 apply recovery delays and hysteresis separately when restoring eligible loads | `src/priority_manager.cpp:142-168` | `test_oscillation_728_pm10_p2_no_chatter`, `test_restore_delay_765_at_t0`, `test_inter_load_gap_200ms` | OK | Restoration-only path; shed path remains immediate. |

### Task 8 — §14 Automatic load shedding and restoration (12 rows)

| # | SPEC ITEM | CODE LOCATION | TEST NAME | STATUS | EVIDENCE |
|---|---|---|---|---|---|
| 8.1 | §14 shed order: P3 first, P2 next, P1 last | `src/priority_manager.cpp:81-85,119-136` | `test_avail_1000_500_1000_shed_and_restore`, `test_serial_command_set_power_changes_state` | OK | Descending thresholds + immediate per-load shed. |
| 8.2 | §14 restore order: P1 first, P2 next, P3 last | `src/priority_manager.cpp:169-186` (ascending `i`, `break`) | `test_inter_load_gap_200ms`, `test_boot_with_valid_power_all_loads_on` | OK | One load per tick, ascending priority. |
| 8.3 | §14 hysteresis and recovery delays prevent rapid repeated switching | `src/priority_manager.cpp:144-168` | `test_oscillation_728_pm10_p2_no_chatter`, `test_oscillation_174_pm10_p1_no_chatter`, `test_oscillation_1469_pm10_p3_no_chatter` | OK | P3 1469±10 mW oscillation gap closed by post-freeze `3d79c16`. |
| 8.4 | §14 power monitoring interval 100 ms | `include/config.h:109`, `src/loop_body.cpp:46` | `test_provisional_timers`, `test_timer_elapsed_non_blocking` | OK | `timerElapsedMs(..., POWER_MONITOR_INTERVAL_MS)`. |
| 8.5 | §14 serial display interval 500 ms | `include/config.h:110`, `src/serial_reporter.cpp:13-20` | `test_provisional_timers`, `test_format_steady_state_matches_s15_layout` | OK | Previously orphan in CONFORMANCE_1_7, now consumed by `SerialReporter::tick`. |
| 8.6 | §14 load restoration delay 2000 ms | `include/config.h:111`, `src/priority_manager.cpp:48,50,156-159` | `test_restore_delay_765_at_t0`, `test_p1_restore_at_183_after_184`, `test_boot_with_valid_power_all_loads_on` | OK | Hold starts once avail ≥ restore threshold; resets on dip. |
| 8.7 | §14 restoration power margin 5% | `include/config.h:93-95,112` | `test_restore_thresholds_are_ceil_of_5pct_margin`, `test_p1_restore_at_183_after_184`, `test_rearm_uses_shed_threshold_not_restore` | OK | Asymmetric restore-up 183/765/1543 = ceil(1.05 × 174/728/1469). |
| 8.8 | §14 delay between load startups 200 ms | `include/config.h:113`, `src/priority_manager.cpp:57,59,172-177` | `test_inter_load_gap_200ms`, `test_rearm_respects_inter_load_gap` | OK | Applies to all restoration paths, incl. hardware rearm. |
| 8.9 | §14 use non-blocking timers | `src/telemetry.cpp:22-26`, grep C4 = 0 | `test_timer_elapsed_non_blocking` | OK | `timerElapsedMs` wraps uint32_t safely; no `delay()`. |
| 8.10 | §14 do not delay fault shutdown, battery cutoff or invalid-data shutdown | `src/priority_manager.cpp:107-114,119-136` | `test_battery_fault_bypass_same_tick`, `test_invalid_data_bypass_same_tick`, `test_lock_asserted_while_shed_reason_lockout` | OK | Hard gates and LOCK bypass all restoration timers. |
| 8.11 | §14 automatic restoration permitted for power-shortage sheds once conditions valid | `src/priority_manager.cpp:142-168` | `test_avail_1000_500_1000_shed_and_restore`, `test_restore_delay_765_at_t0`, `test_p1_restore_at_183_after_184` | OK | `ShedCause::POWER_SHORTAGE` path with 5% margin + 2000 ms hold. |
| 8.12 | §14 hardware faults require manual rearming | `src/lock_input_mapper.cpp:12-15`, `src/priority_manager.cpp:21-22` | `test_second_hardware_lock_after_rearm_classified_as_fault_latched`, `test_rearm_bypasses_restoration_delay` | OK | `ShedCause::LOCKOUT/STARTUP_DISARMED` cannot auto-restore. |

### Task 9 — §15 Serial Monitor and data logging (15 rows)

| # | SPEC ITEM | CODE LOCATION | TEST NAME | STATUS | EVIDENCE |
|---|---|---|---|---|---|
| 9.1 | §15.1 display available power | `src/reporter_format.cpp:168-170`, `src/loop_body.cpp:48` | `test_format_steady_state_matches_s15_layout` | OK | "Available power: 2.000 W". |
| 9.2 | §15.2 display battery permission | `src/reporter_format.cpp:171-172`, `src/loop_body.cpp:47` | `test_format_steady_state_matches_s15_layout` | OK | "Battery: HEALTHY"/"CUTOFF". |
| 9.3 | §15.3 display power data validity | `src/reporter_format.cpp:173-174`, `src/loop_body.cpp:45` | `test_format_steady_state_matches_s15_layout` | OK | "Power data: VALID"/"INVALID". |
| 9.4 | §15.4 display current operating mode | `src/reporter_format.cpp:13-22,175-176`, `src/loop_body.cpp:49` | `test_format_steady_state_matches_s15_layout`, `test_format_uptime_and_operating_mode_names` | OK | "Mode: NORMAL" etc. |
| 9.5 | §15.5 display individual load request status | `src/reporter_format.cpp:205-209`, `src/loop_body.cpp:108` | `test_format_steady_state_matches_s15_layout` | OK | "Request ON ON ON". |
| 9.6 | §15.6 display individual lockout status | `src/reporter_format.cpp:235-239`, `src/loop_body.cpp:79-81` | `test_format_steady_state_matches_s15_layout` | OK | "Lockout NO NO NO". |
| 9.7 | §15.7 display individual ADC voltage | `src/loop_body.cpp:58`, `src/reporter_format.cpp:189-203` | `test_format_steady_state_matches_s15_layout`, `test_format_adc_mv_row_renders_nonfinite_as_invalid` | OK | `"ADC mV"` row renders `104.94 / 221.58 / 98.78 mV` (non-finite → `"INVALID"`). Closed by D1. |
| 9.8 | §15.8 display individual load current | `src/reporter_format.cpp:211-220` | `test_format_steady_state_matches_s15_layout` | OK | "Current 52.47 mA 110.79 mA 49.39 mA". |
| 9.9 | §15.9 display individual estimated power consumption | `src/reporter_format.cpp:223-232` | `test_format_steady_state_matches_s15_layout` | OK | "Power 0.173 W 0.554 W 0.741 W". |
| 9.10 | §15.10 display total estimated load power consumption | `src/reporter_format.cpp:256-257` | `test_format_steady_state_matches_s15_layout` | OK | "Total load power: 1.468 W". |
| 9.11 | §15.11 display remaining usable power budget | `src/reporter_format.cpp:258-262` | `test_format_steady_state_matches_s15_layout`, `test_remaining_budget_negative_shows_deficit` | OK | "Remaining budget: 0.532 W" plus "(deficit)" when negative. |
| 9.12 | §15.12 display reason for each load disconnection | `src/reporter_format.cpp:106-159,241-254` | `test_reason_string_for_each_disconnect_state`, `test_reason_string_power_shortage_timer_variants` | OK | All 6 `DisconnectReason` values + hold/gap/margin detail. |
| 9.13 | §15.13 display fault and switching event history | `src/loop_body.cpp:19`, `src/main.cpp:53`, `src/reporter_format.cpp:276-306` | `test_format_event_history_displays_fault_and_switching_events` | OK | `"Event history:"` renders all ring records chronologically (`timestamp ms`, load, type, switching, manual-clear reason). Closed by D2. |
| 9.14 | §15.14 display system uptime | `src/reporter_format.cpp:264-274`, `src/loop_body.cpp:43` | `test_format_uptime_and_operating_mode_names` | OK | "Uptime: 0:01:05". |
| 9.15 | §15 clearly distinguish requested load vs confirmed current consumption | `include/current_monitor.h:19-23`, `src/loop_body.cpp:105-117`, `src/reporter_format.cpp:205-220` | `test_status_p1_req_on_zero_mv_inconsistent`, `test_status_p1_req_off_nominal_mv_inconsistent`, `test_invalid_reading_never_reports_current_valid` | OK | Separate "Request" and "Current" rows + `CurrentStatus` fault classification; ADC mV row now renders measured voltage. |

### Task 10 — §16 Web-based monitoring dashboard (6 grouped rows; 12 numbered items + 2 paragraphs)

| # | SPEC ITEM | CODE LOCATION | TEST NAME | STATUS | EVIDENCE |
|---|---|---|---|---|---|
| 10.1 | §16.1–16.3 (3 numbered): available power indication, battery status, individual load status cards | no dashboard sink; `TelemetrySnapshot` is the single read struct (`include/telemetry.h:68-83`) | none | DEFERRED | Approved Phase 1 deferral (`TEST_PLAN.md` §7, §8). Architecture verified PART 3.1. |
| 10.2 | §16.4–16.6 (3 numbered): real-time current readings, individual power consumption, total power consumption | `src/loop_body.cpp:58-69` populates `currentMA`, `power_mW`, `totalConsumedPower_mW` | none | DEFERRED | All required data present in snapshot. |
| 10.3 | §16.7–16.9 (3 numbered): green/red status indications, active lockout warnings, current operating mode | `snap.reqOn`, `snap.lockoutHigh`, `snap.operatingMode`, `snap.disconnectReason` (`include/telemetry.h:75,76,70,79`) | none | DEFERRED | All required data present in snapshot. |
| 10.4 | §16.10–16.12 (3 numbered): historical power graphs, timestamped fault history, shedding/restoration events | `snap.eventHistory` includes `timestampMs`, `type`, `switching`, `load`; no historical power ring | none | DEFERRED | Event ring exists; historical power series not stored (but snapshot sink can be added). |
| 10.5 | §16 display solar power, battery voltage, SOC once available from power-side | `include/power_source.h:24-30` (no solar/SOC fields yet) | none | DEFERRED | Blocked on §18 interface agreement. |
| 10.6 | §16 loss of Wi-Fi or dashboard connectivity must not interrupt load management | `src/loop_body.cpp:41-120` has no network dependency | none | DEFERRED | Verified architecturally: control path independent of sinks. |

### Task 11 — §17 Software testing (20 rows)

| # | SPEC ITEM | CODE LOCATION | TEST NAME | STATUS | EVIDENCE |
|---|---|---|---|---|---|
| 11.1 | §17 vector 1: 2000 / batt 1 / none → ON ON ON | `test/test_loop_body/test_loop_body.cpp:148-155` | `test_end_to_end_section_11_vector_1_2000_all_on` (+ `test_vector_2000_all_on`) | OK | End-to-end via `runLoopTick` + unit. |
| 11.2 | §17 vector 2: 1000 / 1 / none → ON ON OFF | same | `test_end_to_end_section_11_vector_2_1000_p1_p2_on` (+ `test_vector_1000_p1_p2_on`) | OK | End-to-end + unit. |
| 11.3 | §17 vector 3: 400 / 1 / none → ON OFF OFF | same | `test_end_to_end_section_11_vector_3_400_p1_only` (+ `test_vector_400_p1_only`) | OK | End-to-end + unit. |
| 11.4 | §17 vector 4: 2000 / 0 / none → OFF OFF OFF | same | `test_end_to_end_section_11_vector_4_battery_off` (+ `test_vector_2000_battery_off`) | OK | End-to-end + unit. |
| 11.5 | §17 vector 5: 2000 / 1 / P1=1 → OFF ON ON | same | `test_end_to_end_section_11_vector_5_p1_locked` (+ `test_vector_2000_p1_locked`) | OK | End-to-end + unit (boot-lock STARTUP_DISARMED). |
| 11.6 | §17 vector 6: 2000 / 1 / P2=1 → ON OFF ON | same | `test_end_to_end_section_11_vector_6_p2_locked` (+ `test_vector_2000_p2_locked`) | OK | End-to-end + unit. |
| 11.7 | §17 vector 7: 2000 / 1 / P3=1 → ON ON OFF | same | `test_end_to_end_section_11_vector_7_p3_locked` (+ `test_vector_2000_p3_locked`) | OK | End-to-end + unit. |
| 11.8 | §17 additional: all three loads locked | `src/priority_manager.cpp:117-139` | `test_all_locked_all_off` | OK | All REQ OFF. |
| 11.9 | §17 additional: available power equal to zero | `src/power_calc.cpp:26` | `test_avail_zero_all_off`, `test_serial_command_manual_override_works_when_gates_ok` (0 mW phase) | OK | All REQ OFF. |
| 11.10 | §17 additional: ESP32 restart | `src/main.cpp:58-70`, `src/loop_body.cpp:6-37` | `test_boot_with_default_invalid_power_keeps_all_req_low`, `test_boot_with_valid_power_all_loads_on`, `test_invalid_data_bypass_same_tick`, `test_simulated_defaults_are_invalid_and_safe` | OK | REQ LOW until valid+batt+hold; physical power-cycle in §6.3. |
| 11.11 | §17 additional: loss of power-side communication | `src/power_source.cpp:38-45`, `src/priority_manager.cpp:107-114` | `test_live_comms_loss_sets_power_data_invalid`, `test_invalid_data_bypass_same_tick`, `test_live_power_source_never_reports_valid` | OK | Live stub fails safe; named end-to-end test drops `Power_Data_Valid`→0 and asserts immediate all-OFF + `INVALID_DATA`. Closed by D5. |
| 11.12 | §17 additional: manual fault recovery | `src/priority_manager.cpp:18-24,115-168` | `test_rearm_bypasses_restoration_delay`, `test_rearm_after_runtime_lockout_restores_load_without_delay`, `test_rearm_still_gated_by_power`, `test_cause_escalates_off_to_off` | OK | Unit + end-to-end rearm after LOCK LOW. |
| 11.13 | §17 additional: battery cutoff during operation | `src/priority_manager.cpp:11,107-114` | `test_battery_fault_bypass_same_tick`, `test_end_to_end_section_11_vector_4_battery_off` | OK | Immediate OFF same tick. |
| 11.14 | §17 additional: multiple simultaneous lockouts | `src/priority_manager.cpp:117-139` | `test_p1_p2_locked_p3_only`, `test_p1_p3_locked_p2_only`, `test_p2_p3_locked_p1_only` | OK | All 3 pair combinations named-tested. |
| 11.15 | §17 additional: power fluctuations around thresholds | `src/priority_manager.cpp:144-168` | `test_oscillation_728_pm10_p2_no_chatter`, `test_oscillation_174_pm10_p1_no_chatter`, `test_oscillation_1469_pm10_p3_no_chatter`, `test_restore_delay_765_at_t0`, `test_p1_restore_at_183_after_184` | OK | All 3 load boundaries covered incl. post-freeze P3. |
| 11.16 | §17 additional: invalid ADC readings | `src/current_monitor.cpp:5-13,71-89`, `src/loop_body.cpp:113-116` | `test_invalid_readings_rejected`, `test_status_p{1,2,3}_out_of_range`, `test_adc_nonfinite_maps_to_out_of_range_status`, `test_invalid_reading_never_reports_current_valid`, `test_nonfinite_adc_reaches_snapshot_as_out_of_range` | OK | Out-of-range, NaN, Inf, 0 mV/nominal inconsistency. |
| 11.17 | §17 additional: stale power information | `include/config.h:103` (`POWER_DATA_STALE_TIMEOUT_MS 0`); no timeout logic | `test_config.cpp` `test_provisional_timers` asserts placeholder `0`; `docs/TEST_PLAN.md:118` TODO open | **ABSENT** | Placeholder added by D3 (0 = disabled, TBD with §18 team); staleness detection remains intentionally unimplemented until power-side interface agreement. |
| 11.18 | §17 additional: automatic restoration after power shortage | `src/priority_manager.cpp:142-168` | `test_avail_1000_500_1000_shed_and_restore`, `test_restore_delay_765_at_t0`, `test_p1_restore_at_183_after_184`, `test_inter_load_gap_200ms` | OK | Hysteresis + 2000 ms hold + 200 ms gap. |
| 11.19 | §17 additional: power restoration after battery permission returns | `src/priority_manager.cpp:20,107-114,163-166` | `test_battery_recovery_restores_loads`, `test_hard_gate_recovery_uses_bypass_path` | OK | Battery_OK 0→1 during operation restores all loads via hard-gate bypass (200 ms inter-load gap, no 2000 ms hold). Closed by D5. |
| 11.20 | §17 test basic decision logic independently before enabling hysteresis and timing | `src/power_calc.cpp:19-27`, `src/priority_manager.cpp:8-16` | `test_single_tick_basic_decision_without_hysteresis`, `test_operating_mode_matches_section_11`, `test_disconnect_reason_priority_ladder` | OK | Named single-tick test asserts §11 mode ladder with no timers, then immediate shed decisions with hysteresis bypassed (`prevReqOn_=true`). Closed by D5. |

### Task 12 — §18 Power-side team integration (6 grouped rows; 13 numbered items + 2 paragraphs)

| # | SPEC ITEM | CODE LOCATION | TEST NAME | STATUS | EVIDENCE |
|---|---|---|---|---|---|
| 12.1 | §18.1–18.3 (3 numbered): nominal BUS V, min/max BUS V, solar V/I measurement | none (`LivePowerSource` stub) | none | DEFERRED | Interface not yet agreed (`TEST_PLAN.md` §8; `power_source.h:24-28`). |
| 12.2 | §18.4–18.6 (3 numbered): battery V/I, SOC, max permitted discharge power | none | none | DEFERRED | Same; no fields in `PowerSource`. |
| 12.3 | §18.7–18.9 (3 numbered): battery cutoff/recovery conditions, available-power calculation method, comms protocol | `src/power_source.cpp:30-45` (`LivePowerSource` returns 0 / false / false) | `test_live_power_source_never_reports_valid` | DEFERRED (stub verified) | Stub fails safe: `validatePowerData()==false` → all REQ LOW. |
| 12.4 | §18.10–18.13 (4 numbered): required GPIOs, comms voltage levels, data update frequency, comms timeout conditions | `include/config.h:96-102` (`USE_SIMULATED_POWER_SOURCE`, stale timeout TODO in docs only) | none | DEFERRED (stub verified) | No power-side GPIOs assigned; single flip point in `config.h`. See D3 for stale-timeout placeholder mismatch. |
| 12.5 | §18 finalize how ESP32 receives Available_Power_mW, Battery_OK, Power_Data_Valid | `include/power_source.h:5-12`, `src/main.cpp:17-23` | `test_live_power_source_never_reports_valid`, `test_simulated_setters_via_interface` | DEFERRED | Abstract interface agreed internally; external transport pending. |
| 12.6 | §18 do not assign additional GPIOs or connect external power-side signals | grep: only §04 GPIOs in `include/config.h:15-25` | `test_gpio_pins_match_section_04` | OK | 9 GPIOs only, all load-side; no power-side GPIOs. |

### Task 13 — §19 Final hardware integration (5 grouped rows; 16 numbered items + 1 paragraph)

| # | SPEC ITEM | CODE LOCATION | TEST NAME | STATUS | EVIDENCE |
|---|---|---|---|---|---|
| 13.1 | §19.1–19.4 (4 numbered): verify ESP32 pin connections, common ground, REQ LOW during startup, individual lockout signals | `docs/TEST_PLAN.md` §6 items 1–4 | none (physical) | DEFERRED | All 16 §19 items enumerated in §6; item 3 flagged for power-cycle + pull-down check. |
| 13.2 | §19.5–19.8 (4 numbered): manual arm buttons, test each load independently, measure ADC voltages with multimeter, calibrate current measurements | `docs/TEST_PLAN.md` §6 items 5–8; `include/config.h:128-135` | none (physical) | DEFERRED | `Px_CAL_GAIN`/`Px_CAL_OFFSET_MA` ready for two-point fit. |
| 13.3 | §19.9–19.12 (4 numbered): compare measured/calculated currents, priority switching, individual fault isolation, automatic shedding | `docs/TEST_PLAN.md` §6 items 9–12 | none (physical) | DEFERRED | Firmware behavior covered by unit/e2e tests. |
| 13.4 | §19.13–19.16 (4 numbered): automatic restoration, battery cutoff, communication failure handling, complete system under all modes | `docs/TEST_PLAN.md` §6 items 13–16 | none (physical) | DEFERRED | Firmware behavior covered by unit/e2e tests. |
| 13.5 | §19 fault testing with hardware team using controlled test equipment and current-limited supplies | `docs/TEST_PLAN.md` §6 | none (physical) | DEFERRED | Bench procedure pending PCB fabrication. |

**PART 1 row count: 129** (9+6+11+6+7+10+16+12+15+6+20+6+5 = 129; grouped rows in Tasks 10/12/13 explicitly enumerate every numbered PDF item).

---

## 4. PART 2 — Cross-item interaction checks

### 2.1 §13 equations preserved after item 7 D1/D2 and items 8/9 refactors — PASS

Current shed path (`src/priority_manager.cpp:8-16,81-85,119-136`):

```
reason = !powerDataValid ? INVALID_DATA
       : !batteryOk      ? BATTERY_CUTOFF
       : lockoutHigh[i]  ? LOCKOUT
       : startupDisarmed[i] ? STARTUP_DISARMED
       : availablePower_mW < shedThreshold[i] ? POWER_SHORTAGE : NONE
// prevReqOn_[i] == true:  decision.reqOn[i] = (reason == NONE)
```

Term-by-term vs §13:

| §13 term | Present | Location |
|---|---|---|
| `Power_Data_Valid` | YES | `src/priority_manager.cpp:10` |
| `Battery_OK` | YES | `:11` |
| `Available_Power_mW >= 174 / 728 / 1469` | YES | `:14` (`<` → `POWER_SHORTAGE`), thresholds `:81-85`, `config.h:84-86` |
| `NOT P1_LOCK / P2_LOCK / P3_LOCK` | YES | `:12` (`mappedLockoutHigh[i]`, `src/loop_body.cpp:76-93`) |
| extra `NOT startupDisarmed[i]` (D1) | YES | `:13` (boot disarm only, `src/lock_input_mapper.cpp:12-15`) |

No term dropped or changed since `f72b0e2`; item 8 (`aa8c5c3`) only added
`lastNowMs_`, `gapBlocked_`, `restoreTimerState()`. Restore margin (183/765/1543) and
2000 ms hold apply **only** when `prevReqOn_[i] == false` and `ShedCause::POWER_SHORTAGE`
(`src/priority_manager.cpp:143-168`); the shed path (`:119-136`) is immediate with no
margin. Cold-boot first start also takes the restoration path (`ShedCause::NONE` →
`POWER_SHORTAGE` at `:143-144`), documented in `CONFORMANCE_1_7.md` B.8 and `TEST_PLAN.md` §3.

### 2.2 §14 timers preserved after `loop_body` refactor — PASS

All four constants are defined in `include/config.h` and referenced in `src/`:

| Constant | Definition | `src/` usages |
|---|---|---|
| `POWER_MONITOR_INTERVAL_MS` | `config.h:109` (100) | `src/loop_body.cpp:46` |
| `SERIAL_DISPLAY_INTERVAL_MS` | `config.h:110` (500) | `src/serial_reporter.cpp:15` |
| `LOAD_RESTORATION_DELAY_MS` | `config.h:111` (2000) | `src/priority_manager.cpp:48,50,157` |
| `INTER_LOAD_STARTUP_GAP_MS` | `config.h:113` (200) | `src/priority_manager.cpp:57,59,174` |

Zero newly orphaned timer constants. `SERIAL_DISPLAY_INTERVAL_MS` was orphan at item 7 and is
now consumed (item 8) — an improvement, not a loss.

### 2.3 §15 snapshot fields after items 7/8/9 — PASS (14/14 populated every tick, 14/14 rendered)

| §15 item | Field (`include/telemetry.h`) | Writer (`src/loop_body.cpp`) |
|---|---|---|
| 1 Available power | `availablePower_mW` (`:67`) | `:12,48` |
| 2 Battery permission | `batteryOk` (`:68`) | `:11,47` |
| 3 Power data validity | `powerDataValid` (`:69`) | `:10,45` |
| 4 Current operating mode | `operatingMode` (`:70`) | `:13,49,95` |
| 5 Individual load request status | `reqOn[3]` (`:76`) | `:108` |
| 6 Individual lockout status | `lockoutHigh[3]` (`:77`) | `:24,79` |
| 7 Individual ADC voltage | `adcMV[3]` (`:71`) | `:58` |
| 8 Individual load current | `currentMA[3]` (`:72`) | `:59` |
| 9 Individual estimated power | `power_mW[3]` (`:75`) | `:66` |
| 10 Total estimated load power | `totalConsumedPower_mW` (`:80`) | `:68` |
| 11 Remaining usable budget | `remainingBudget_mW` (`:81`) | `:69` |
| 12 Reason for each disconnection | `disconnectReason[3]` (`:79`) | `:27,109-110` |
| 13 Fault/switching event history | `eventHistory` (`:82`) | `:19` (`initLoopBody`, pointer to `PriorityManager::events_`, live-refreshed by ring pushes) |
| 14 System uptime | `uptimeMs` (`:66`) | `:14,43` |

Extra fields in `include/telemetry.h:65-83`: `currentValid[3]` (`:73`), `currentStatus[3]` (`:74`),
`startupDisarmed[3]` (`:78`). All 14 §15 fields are written on every
`POWER_MONITOR_INTERVAL_MS` tick; `eventHistory` is a pointer to the live ring so it is
always current. Dead field `lockoutEvent[3]` (CONFORMANCE_1_7 note) was removed in `401b14d`.
D1/D2 closed the last two rendering gaps: `src/reporter_format.cpp` now renders both
`adcMV[3]` ("ADC mV" row) and `eventHistory` ("Event history:" section).

### 2.4 §10 simulated vs live separation — PASS

- `USE_SIMULATED_POWER_SOURCE` gates `PowerSource` selection at `src/main.cpp:17-23` AND
  `SerialCommandParser` construction (`simulatedEnabled=true` vs `false`, `src/main.cpp:30-36`).
- `SET POWER/BATT/VALID` and `CLEAR` are rejected when `simulatedEnabled_==false`
  (`src/serial_command_parser.cpp:160-163,268-271`); proved by
  `test_command_parser_live_mode_rejects_set_commands`.
- `MANUAL P1|P2|P3 ON|OFF` is a separate namespace (`:203-249`) gated by `lockoutHigh_[load]`
  (`:231-235`) and `batteryOk_` (`:237-241`), plus `syncGates` auto-clear on hard gate or
  LOCK (`:91-112`); proved by `test_command_parser_manual_p1_on_blocked_by_lockout`,
  `_blocked_by_battery`, `_auto_clears_on_hard_gate`, `_auto_clears_on_lockout`.
- Note: MANUAL ON does not check `powerDataValid_`; §07 explicitly requires gating by LOCK and
  battery protection ("must not bypass hardware lockout or battery protection"), which is met.

### 2.5 §12 manual rearm only — PASS (0 lock-clear APIs)

- Strict grep `(lockoutHigh|startupDisarmed)[...] = false` in `src/`: **0 matches**.
- Looser grep `(lockoutHigh|startupDisarmed).*= false` in `src/`: **1 match** —
  `src/lock_input_mapper.cpp:13` (`mapper.startupDisarmedState[i] = false;`), which clears
  **D1 classification state** on the first LOCK LOW sample, not a LOCK-derived latch and not
  a hardware fault clear; `lockoutHighOut[i] = lockSample[i] && !startupDisarmedState[i]`
  simply reports the raw pin.
- `src/serial_command_parser.cpp:106-107,247-248` clear `manualActive_`/`manualReq_` (the
  serial override), never LOCK. No function or method sets a LOCK-derived latch to false.
  Verified by `test_second_hardware_lock_after_rearm_classified_as_fault_latched`.

### 2.6 §03 hardware independence — PASS

- Grep `OVERCURRENT_TRIP|UNDERVOLTAGE_TRIP|OVERVOLTAGE_TRIP` in `src/`: **0 hits**
  (definitions only in `include/config.h:52-62`).
- No PWM generation code in `src/` (no `ledc*`, `analogWrite`, or timer PWM calls).
- `analogRead(` in `src/`: comment-only (`src/adc_reader.cpp:11`); all reads use
  `analogReadMilliVolts` (`src/adc_reader.cpp:13-15`).

### 2.7 §06.5/§06.9 `setup()` ordering after item 9 refactor — PASS

`src/main.cpp:58-70`, first three executable statements of `setup()`:
```
61: pinMode(P1_REQ_PIN, OUTPUT); digitalWrite(P1_REQ_PIN, LOW);
62: pinMode(P2_REQ_PIN, OUTPUT); digitalWrite(P2_REQ_PIN, LOW);
63: pinMode(P3_REQ_PIN, OUTPUT); digitalWrite(P3_REQ_PIN, LOW);
```
Next statement is `initLockoutInputs()` at `:65`; `Serial.begin(SERIAL_BAUD_HZ)` is at `:70`.
REQ LOW precedes all other `pinMode` calls and serial init. `initLoopBody` re-drives REQ LOW
at `src/loop_body.cpp:6-9`.

### 2.8 §20 function organization — PASS (15 mapped, 1 intentionally deferred)

| §20 name | Current location | Note |
|---|---|---|
| `initializeGPIO()` | `src/main.cpp:61-63,65,67`, `src/hardware_init.cpp:4,19` | REQ, LOCK, IS pin setup split across `setup()`/`initLockoutInputs()`/`initAdcInputs()` |
| `initializeADC()` | `src/adc_reader.cpp:5` (`initAdcHardware`), `src/current_monitor.cpp:35` (`adcMonitorInit`) | Name evolved; 2 functions |
| `initializeCommunication()` | `src/main.cpp:70` (`Serial.begin`), `src/serial_reporter.cpp:8`, `src/serial_command_parser.cpp:40` | Name evolved |
| `readAvailablePower()` | `src/power_source.cpp:6,30`, called `src/loop_body.cpp:48` | Exact method name |
| `readBatteryStatus()` | `src/power_source.cpp:10,34`, called `src/loop_body.cpp:47` | Exact method name |
| `validatePowerData()` | `src/power_source.cpp:14,38`, called `src/loop_body.cpp:45` | Exact method name |
| `readLoadCurrents()` | `src/adc_reader.cpp:10`, `src/current_monitor.cpp:69`, called `src/loop_body.cpp:56-60` | Name evolved: `readRawAdcMilliVolts` + `adcMonitorUpdate` |
| `calculateLoadPower()` | `src/power_calc.cpp:3` | Exact name |
| `readLockoutStatus()` | `src/hardware_init.cpp:10` (`sampleLockoutHigh`), `src/lock_input_mapper.cpp:9` | Name evolved |
| `determineOperatingMode()` | `src/power_calc.cpp:19` (`deriveOperatingMode`) | Name evolved |
| `manageLoadPriority()` | `src/priority_manager.cpp:78` (`PriorityManager::evaluate`) | Name evolved |
| `controlLoadRequests()` | `src/loop_body.cpp:105-112`, `src/main.cpp:47-49`, `src/serial_command_parser.cpp:115` | No standalone function; in `runLoopTick` |
| `handleLoadRestoration()` | `src/priority_manager.cpp:115-186` (inside `evaluate`), `:41` (`restoreTimerState`) | No standalone function; restoration path in `evaluate` |
| `logFaultEvents()` | `src/telemetry.cpp:13` (`eventRingPush`), `src/priority_manager.cpp:71,95,184,191`, `src/serial_command_parser.cpp:109` | Name evolved; ring helper |
| `updateSerialMonitor()` | `src/serial_reporter.cpp:13` (`tick`), `:22` (`printNow`), `src/reporter_format.cpp:135` (`formatTelemetryReport`) | Name evolved |
| `updateDashboard()` | **ABSENT** | Intentionally deferred §16 Task 10 (`TEST_PLAN.md` §7) |

---

## 5. PART 3 — Document sections items 1–7 didn't audit

### 3.1 §16 Task 10 — web dashboard: **DEFERRED (approved) + architectural readiness verified**

- `TelemetrySnapshot` is the single struct any sink can read: **YES** (`include/telemetry.h:67-84`;
  `src/main.cpp:28`, `src/loop_body.cpp:10-120`).
- `delay(` in `src/`: **0 matches** → no starvation of a future `server.handleClient()`.
- `Serial.print` in `src/priority_manager.cpp src/power_calc.cpp src/current_monitor.cpp src/loop_body.cpp`: **0 matches** → decision core is sink-free.
- A future `DashboardReporter` can be added as a new sink without touching
  `PriorityManager`/`PowerCalc`/`CurrentMonitor`: **YES** — `LoopDeps` (`include/loop_body.h:6-23`)
  already carries optional callback pointers (`poll_parser_fn`, `tick_reporter_fn`), so a new
  reporter is wired via `src/main.cpp` + `LoopDeps` alone. `docs/TEST_PLAN.md` §7, §8 record the deferral.

### 3.2 §18 Task 12 — power-side integration: **DEFERRED (interface pending) + stub verified**

- `PowerSource` abstract interface with `readAvailablePower_mW()`, `readBatteryStatus()`,
  `validatePowerData()`: **YES** (`include/power_source.h:5-12`).
- `SimulatedPowerSource` implements it: **YES** (`src/power_source.cpp:3-28`).
- `LivePowerSource` stub returns `validatePowerData() == false`: **YES**
  (`src/power_source.cpp:38-45`; `test_live_power_source_never_reports_valid`).
- No GPIOs assigned to power-side signals: **YES** (only §04's 9 GPIOs in `config.h:15-25`).
- `POWER_DATA_STALE_TIMEOUT_MS` placeholder in `config.h` (0 = TBD): **YES** — added as
  `#define POWER_DATA_STALE_TIMEOUT_MS 0` at `include/config.h:103` (D3); matches
  `docs/TEST_PLAN.md:118,162` and asserted by `test_provisional_timers`. Staleness logic
  remains deferred until §18 timeout value is agreed.
- `USE_SIMULATED_POWER_SOURCE` single flip point: **YES** (`include/config.h:102`, used at
  `src/main.cpp:17,30` and `src/serial_command_parser.cpp` gating via constructor arg).

### 3.3 §19 Task 13 `docs/TEST_PLAN.md` §6 — all 16 numbered items present

| §19 item | TEST_PLAN §6 line |
|---|---|
| 1 Verify ESP32 pin connections | line 126 |
| 2 Verify common ground | line 127 |
| 3 Verify all request outputs remain LOW during startup | line 128 |
| 4 Check individual hardware lockout signals | line 129 |
| 5 Verify manual arm buttons (SW101/SW1/SW201) | line 130 |
| 6 Test each load independently | line 131 |
| 7 Measure ADC voltages using multimeter | line 132 |
| 8 Calibrate current measurements | line 133 |
| 9 Compare measured and calculated currents | line 134 |
| 10 Verify priority switching | line 135 |
| 11 Verify individual fault isolation | line 136 |
| 12 Verify automatic load shedding | line 137 |
| 13 Verify automatic load restoration | line 138 |
| 14 Verify battery cutoff | line 139 |
| 15 Verify communication failure handling | line 140 |
| 16 Test complete system under all operating modes | line 141 |

None dropped.

### 3.4 §11 "Additional tests" checklist (page 9, 12 bullets)

| Bullet | Named test(s) | Status |
|---|---|---|
| All three loads locked | `test_all_locked_all_off` | OK |
| Available power equal to zero | `test_avail_zero_all_off`, `test_serial_command_manual_override_works_when_gates_ok` | OK |
| ESP32 restart | `test_boot_with_default_invalid_power_keeps_all_req_low`, `test_boot_with_valid_power_all_loads_on`, `test_simulated_defaults_are_invalid_and_safe` | OK |
| Loss of power-side communication | `test_live_comms_loss_sets_power_data_invalid`, `test_invalid_data_bypass_same_tick`, `test_live_power_source_never_reports_valid` | OK |
| Manual fault recovery | `test_rearm_bypasses_restoration_delay`, `test_rearm_after_runtime_lockout_restores_load_without_delay`, `test_rearm_still_gated_by_power` | OK |
| Battery cutoff during operation | `test_battery_fault_bypass_same_tick`, `test_end_to_end_section_11_vector_4_battery_off` | OK |
| Multiple simultaneous lockouts | `test_p1_p2_locked_p3_only`, `test_p1_p3_locked_p2_only`, `test_p2_p3_locked_p1_only` | OK |
| Power fluctuations around thresholds | `test_oscillation_728_pm10_p2_no_chatter`, `test_oscillation_174_pm10_p1_no_chatter`, `test_oscillation_1469_pm10_p3_no_chatter` | OK |
| Invalid ADC readings | `test_invalid_readings_rejected`, `test_status_p{1,2,3}_out_of_range`, `test_adc_nonfinite_maps_to_out_of_range_status`, `test_nonfinite_adc_reaches_snapshot_as_out_of_range` | OK |
| Stale power information | none; `POWER_DATA_STALE_TIMEOUT_MS 0` placeholder in `include/config.h:103`, `docs/TEST_PLAN.md:118` TODO | **ABSENT** |
| Automatic restoration after power shortage | `test_avail_1000_500_1000_shed_and_restore`, `test_restore_delay_765_at_t0`, `test_p1_restore_at_183_after_184` | OK |
| Power restoration after battery permission returns | `test_battery_recovery_restores_loads`, `test_hard_gate_recovery_uses_bypass_path` | OK |

### 3.5 §11 test vector table (page 9, 7 rows) — end-to-end via `runLoopTick`

| # | Vector | Named end-to-end test (`test/test_loop_body/`) |
|---|---|---|
| 1 | 2000 / 1 / none → ON ON ON | `test_end_to_end_section_11_vector_1_2000_all_on` |
| 2 | 1000 / 1 / none → ON ON OFF | `test_end_to_end_section_11_vector_2_1000_p1_p2_on` |
| 3 | 400 / 1 / none → ON OFF OFF | `test_end_to_end_section_11_vector_3_400_p1_only` |
| 4 | 2000 / 0 / none → OFF OFF OFF | `test_end_to_end_section_11_vector_4_battery_off` |
| 5 | 2000 / 1 / P1=1 → OFF ON ON | `test_end_to_end_section_11_vector_5_p1_locked` |
| 6 | 2000 / 1 / P2=1 → ON OFF ON | `test_end_to_end_section_11_vector_6_p2_locked` |
| 7 | 2000 / 1 / P3=1 → ON ON OFF | `test_end_to_end_section_11_vector_7_p3_locked` |

Umbrella `test_end_to_end_section_11_table` runs all 7. Each uses
`initLoopBody()` + `runLoopTick()` (`assertSection11Vector` at
`test/test_loop_body/test_loop_body.cpp:161-173`). All pass.

---

## 6. PART 4 — Configuration and constants currency

### 4.1 Referenced constants (`include/config.h` → `src/`)

| Constant | `src/` usage locations |
|---|---|
| `SERIAL_BAUD_HZ` | `src/main.cpp:70` |
| `P1/P2/P3_REQ_PIN` | `src/main.cpp:61,62,63,47` |
| `P1/P2/P3_LOCK_PIN` | `src/hardware_init.cpp:5,6,7,12,13,14` |
| `P1/P2/P3_IS_PIN` | `src/hardware_init.cpp:20,21,22`, `src/adc_reader.cpp:13,14,15` |
| `P1/P2/P3_NOMINAL_VOLTAGE_MV` | `src/power_calc.cpp:7,8,9` |
| `IS_MV_PER_MA` | `src/current_monitor.cpp:64,83` |
| `P1/P2/P3_NORMAL_ADC_MV` | `src/loop_body.cpp:100` |
| `P1_AVAIL_THRESHOLD_MW` | `src/priority_manager.cpp:82`, `src/power_calc.cpp:25`, `src/reporter_format.cpp:4` |
| `P2_AVAIL_THRESHOLD_MW` | `src/priority_manager.cpp:83`, `src/power_calc.cpp:24`, `src/reporter_format.cpp:4` |
| `P3_AVAIL_THRESHOLD_MW` | `src/priority_manager.cpp:84`, `src/power_calc.cpp:23`, `src/reporter_format.cpp:4` |
| `P1/P2/P3_RESTORE_THRESHOLD_MW` | `src/priority_manager.cpp:87,88,89`, `src/reporter_format.cpp:7` |
| `USE_SIMULATED_POWER_SOURCE` | `src/main.cpp:17,20,30,33` |
| `POWER_MONITOR_INTERVAL_MS` | `src/loop_body.cpp:46` |
| `SERIAL_DISPLAY_INTERVAL_MS` | `src/serial_reporter.cpp:15` |
| `LOAD_RESTORATION_DELAY_MS` | `src/priority_manager.cpp:48,50,157` |
| `INTER_LOAD_STARTUP_GAP_MS` | `src/priority_manager.cpp:57,59,174` |
| `ADC_FILTER_WINDOW` | `include/current_monitor.h:8`, `src/current_monitor.cpp:24,28,35` |
| `CURRENT_DEADBAND_FRAC` | `src/current_monitor.cpp:10` |
| `ADC_ZERO_OFFSET_MV` | `src/current_monitor.cpp:46` |
| `ADC_MIN_VALID_MV` | `src/current_monitor.cpp:7,79` |
| `ADC_MAX_VALID_MV` | `src/current_monitor.cpp:8,80` |
| `P1/P2/P3_CAL_GAIN`, `P1/P2/P3_CAL_OFFSET_MA` | `src/current_monitor.cpp:36,37` |

Also test-only (referenced in `test/`, not `src/`): `P1/P2/P3_NORMAL_CURRENT_MA`,
`P1/P2/P3_NOMINAL_POWER_MW`, `TOTAL_LOAD_POWER_MW`, `RESTORATION_POWER_MARGIN_PCT`,
`POWER_DATA_STALE_TIMEOUT_MS` (added by D3 as placeholder `0`, asserted in
`test/test_config/test_config.cpp:46`).

### 4.2 Orphan constants (defined in `config.h`, not referenced in `src/` or `test/`)

`CONFORMANCE_1_7.md` listed **17** orphans. Current orphan count = **17** (excluding the
`EPS_CONFIG_H` include guard): 8 §02/§08/§11 documentation-reference constants + 9 §02
hardware-trip reference constants. Table below enumerates all 17:

| # | Orphan constant | Why it's there / should stay |
|---|---|---|
| 1 | `P1_LOAD_RESISTANCE_OHM` | §02 doc reference; stay (hardware spec record). |
| 2 | `P2_LOAD_RESISTANCE_OHM` | §02 doc reference; stay. |
| 3 | `P3_LOAD_RESISTANCE_OHM` | §02 doc reference; stay. |
| 4 | `IS_SHUNT_RESISTANCE_OHM` | §08 derivation (0.1 Ω); stay. |
| 5 | `IS_AMPLIFIER_GAIN_V_PER_V` | §08 derivation (20 V/V); stay. |
| 6 | `P1_CUMULATIVE_POWER_MW` | §11 cumulative doc value (173.147 mW); stay. |
| 7 | `P1_P2_CUMULATIVE_POWER_MW` | §11 cumulative doc value (727.121 mW); stay. |
| 8 | `ALL_LOADS_CUMULATIVE_POWER_MW` | §11 cumulative doc value (1468.030 mW); stay. |
| 9 | `P1_OVERCURRENT_TRIP_MA` | §02 hardware trip reference (§03); stay, never use in `src/`. |
| 10 | `P2_OVERCURRENT_TRIP_MA` | Same. |
| 11 | `P3_OVERCURRENT_TRIP_MA` | Same. |
| 12 | `P1_UNDERVOLTAGE_TRIP_MV` | Same. |
| 13 | `P2_UNDERVOLTAGE_TRIP_MV` | Same. |
| 14 | `P3_UNDERVOLTAGE_TRIP_MV` | Same. |
| 15 | `P1_OVERVOLTAGE_TRIP_MV` | Same. |
| 16 | `P2_OVERVOLTAGE_TRIP_MV` | Same. |
| 17 | `P3_OVERVOLTAGE_TRIP_MV` | Same. |

The 17 rows above reproduce CONFORMANCE_1_7's exact 17 ORPHAN rows (0 new orphans).
**Previously orphan `SERIAL_DISPLAY_INTERVAL_MS` is now used** in
`src/serial_reporter.cpp:15`; `RESTORATION_POWER_MARGIN_PCT` remains test-only
(`test_config.cpp:45`) because restore thresholds are precomputed literals in `config.h:93-95`.
**No new orphans created by items 8–9; no previously-used constant became orphan.**

### 4.3 INLINE_LITERAL audit (items 8–9)

- CONFORMANCE_1_7's two INLINE_LITERALs (`0.1f` deadband, `16` ring capacity) were **closed**:
  `CURRENT_DEADBAND_FRAC` (`config.h:124`), `EVENT_RING_CAPACITY` (`include/telemetry.h:50`).
- New literals in items 8–9 files are **non-control-path** formatting/parsing constants only:
  `serial_command_parser.cpp` (`100000UL` SET POWER upper bound `:171`, `1UL` flag max `:181,191`,
  `40` error echo truncation `:282`, `COMMAND_LINE_BUFFER_SIZE=128`,
  `COMMAND_RESPONSE_BUFFER_SIZE=192` in header); `reporter_format.cpp` (`1000.0f` W/mW scaling,
  `0.5f` rounding, `3600U/60U/1000U` uptime conversion, column widths `11/18/15`,
  `REPORT_FORMAT_BUFFER_SIZE=1024` in header); `loop_body.cpp` (`normalAdcMV[3]` built from
  `P{1,2,3}_NORMAL_ADC_MV`, `0.0f` null-callback fallback).
- D1/D2 formatting additions (`isfinite`, `2` decimals, `7` width, `"ADC mV"`, `"Event history:"`,
  `REPORT_FORMAT_BUFFER_SIZE 2048`) are likewise non-control-path presentation constants.
- **Zero new control-path INLINE_LITERALs.**

---

## 7. PART 5 — Hard-rule greps (verbatim results)

PowerShell `Select-String`, paths relative to `F:\Projects\solar-eps-sim`.

**1.** `OVERCURRENT_TRIP|UNDERVOLTAGE_TRIP|OVERVOLTAGE_TRIP` in `src/`
```
(0 matches)
```
PASS — definitions only in `include/config.h:52-62`.

**2.** `(lockoutHigh|startupDisarmed)[...] = false` in `src/`
```
(0 matches)
```
PASS — no firmware clear of a LOCK-derived latch. Looser pattern
`(lockoutHigh|startupDisarmed).*= false`:
```
src\lock_input_mapper.cpp:13: mapper.startupDisarmedState[i] = false;
```
Confirmed D1 classification-state clear on first LOCK LOW (`src/lock_input_mapper.cpp:12-15`),
not LOCK clear.

**3.** `analogRead\s*\(` in `src/`
```
src\adc_reader.cpp:11:  // §08: calibrated millivolts from eFuse-calibrated ADC, never raw analogRead() counts.
```
PASS (comment only). `analogReadMilliVolts`:
```
src\adc_reader.cpp:13:    case 0: return static_cast<float>(analogReadMilliVolts(P1_IS_PIN));
src\adc_reader.cpp:14:    case 1: return static_cast<float>(analogReadMilliVolts(P2_IS_PIN));
src\adc_reader.cpp:15:    case 2: return static_cast<float>(analogReadMilliVolts(P3_IS_PIN));
```

**4.** `delay\s*\(` in `src/`
```
(0 matches)
```
PASS.

**5.** `Serial.print` in `src/priority_manager.cpp src/power_calc.cpp src/current_monitor.cpp src/loop_body.cpp`
```
(0 matches)
```
PASS.

**6.** `STARTUP_DISARMED` emission — expected only `priority_manager.cpp`
```
src\priority_manager.cpp:4:// §12: LOCK HIGH at boot is classified as STARTUP_DISARMED, not a runtime fault.
src\priority_manager.cpp:13:  if (input.startupDisarmed[i]) return DisconnectReason::STARTUP_DISARMED;
src\priority_manager.cpp:22:  if (input.startupDisarmed[i]) return ShedCause::STARTUP_DISARMED;
src\priority_manager.cpp:70:      shedCause_[i] = ShedCause::STARTUP_DISARMED;
src\priority_manager.cpp:71:      eventRingPush(events_, timestampMs, LockoutEventType::STARTUP_DISARMED,
src\reporter_format.cpp:99:    case DisconnectReason::STARTUP_DISARMED:
src\reporter_format.cpp:100:      appendText(out, pos, cap, "STARTUP_DISARMED (rearm required)");
include\priority_manager.h:11:  STARTUP_DISARMED,
include\telemetry.h:12:  STARTUP_DISARMED,
include\telemetry.h:40:  STARTUP_DISARMED
```
PASS — emission (`eventRingPush`) only at `src/priority_manager.cpp:71`; other hits are enum
definitions and report label.

**7.** `EventRing` producers
```
src\priority_manager.cpp:38:  eventRingInit(events_);
src\priority_manager.cpp:71:      eventRingPush(events_, timestampMs, LockoutEventType::STARTUP_DISARMED,
src\priority_manager.cpp:95:        eventRingPush(events_, input.now_ms, LockoutEventType::FAULT_LATCHED,
src\priority_manager.cpp:184:    eventRingPush(events_, input.now_ms, LockoutEventType::NONE,
src\priority_manager.cpp:191:      eventRingPush(events_, input.now_ms, LockoutEventType::NONE,
src\serial_command_parser.cpp:109:      eventRingPush(*events_, nowMs, LockoutEventType::MANUAL_CLEARED,
src\serial_command_parser.cpp:277:    eventRingInit(*events_);
src\telemetry.cpp:3:void eventRingInit(EventRing& ring) {
src\telemetry.cpp:13:void eventRingPush(EventRing& ring, uint32_t timestampMs,
```
**PASS — updated C7 audit rule (D4):** exactly **one** `EventRing` exists
(`PriorityManager::events_`, `include/priority_manager.h:52`); `src/main.cpp:32,35,53` pass
its address to `SerialCommandParser` and `TelemetrySnapshot`. Active rule: pushes allowed
from `PriorityManager` (startup disarm, fault latch, shed, restore) plus
`SerialCommandParser::syncGates` (`MANUAL_CLEARED` on manual-override auto-clear);
`eventRingInit` allowed in `PriorityManager` constructor and `SerialCommandParser::CLEAR`.
Neither is a second ring nor a LOCK clear. `CONFORMANCE_1_7.md` C7 remains historically
accurate for items 1–7.

**8. NEW** — `Serial.(print|println|printf|begin|available|read)` outside allowed files
```
ALLOWED: src\main.cpp:60
ALLOWED: src\main.cpp:70
ALLOWED: src\serial_reporter.cpp:32
```
(plus `Serial.begin` at `src/main.cpp:70` and `stream.available()/read()` in
`src/serial_reporter.cpp:36-37`.) **0 unexpected hits.**

**9. NEW** — manual override bypassing LOCK or Battery_OK
```
src\serial_command_parser.cpp:231:       if (lockoutHigh_[load]) {
src\serial_command_parser.cpp:237:       if (!batteryOk_) {
src\serial_command_parser.cpp:100: if (!batteryOk_ || !powerDataValid_) {
src\serial_command_parser.cpp:102: } else if (lockoutHigh_[i]) {
src\serial_command_parser.cpp:106: manualActive_[i] = false;
src\serial_command_parser.cpp:115: bool SerialCommandParser::effectiveReqOn(uint8_t load, bool priorityReq) const {
```
PASS — gated on MANUAL ON entry and auto-cleared on subsequent LOCK/hard-gate.

**10. NEW** — `(fprintf|printf|snprintf)\s*\([^;]*%[0-9.]*f` in `src/`
```
(0 matches)
```
PASS — 10 `snprintf` calls in `src/serial_command_parser.cpp` use `%lu`, `%s`, `%.*s` only.

---

## 8. Defect list (D1–D5 found and APPLIED)

### D1 — §15.7 individual ADC voltage captured but never displayed — APPLIED
- **Symptom:** Serial Monitor report had no ADC-voltage readout; it printed nominal load
  voltages (`3.3 V`, `5.0 V`, `15.0 V`) instead of the measured `adcMV[3]` values
  (104.94 / 221.58 / 98.78 mV at nominal).
- **Spec:** §15 item 7 ("Individual ADC voltage"); §08.2/§08.8.
- **Fix:** added `"ADC mV"` row in `formatTelemetryReport()` (`src/reporter_format.cpp:189-203`)
  rendering `snap.adcMV[i]` via `appendFixed(..., 2, ...)`; non-finite values render `"INVALID"`.
- **Regression tests:** `test_format_steady_state_matches_s15_layout` (asserts all three mV
  values in order) and `test_format_adc_mv_row_renders_nonfinite_as_invalid`.

### D2 — §15.13 fault and switching event history captured but never displayed — APPLIED
- **Symptom:** `EventRing` recorded STARTUP_DISARMED / FAULT_LATCHED / SHED / RESTORE /
  MANUAL_CLEARED with timestamps, but no sink read `snap.eventHistory`.
- **Spec:** §15 item 13 ("Fault and switching event history"); §12.4/§12.5.
- **Fix:** `formatTelemetryReport()` now renders `"Event history:"` with all ring records in
  chronological order (`timestamp ms`, load, type, switching, manual-clear reason) at
  `src/reporter_format.cpp:276-306`; `REPORT_FORMAT_BUFFER_SIZE` raised `1024 → 2048`
  (`include/reporter_format.h:9`) to fit the full 16-event ring.
- **Regression test:** `test_format_event_history_displays_fault_and_switching_events`
  populates `FAULT_LATCHED`, `SHED`, and `MANUAL_CLEARED` records and asserts their strings.

### D3 — `POWER_DATA_STALE_TIMEOUT_MS` documented as existing in `config.h` but absent — APPLIED
- **Symptom:** `docs/TEST_PLAN.md:118,162` claimed a `POWER_DATA_STALE_TIMEOUT_MS` placeholder
  in `config.h` (0 = disabled), but `include/config.h` defined no such constant.
- **Spec:** §18.13, §17 "Stale power information", §10 `Power_Data_Valid` "sufficiently recent".
- **Fix:** added `#define POWER_DATA_STALE_TIMEOUT_MS 0` at `include/config.h:103`;
  `docs/TEST_PLAN.md` §5 TODO stays open until §18 timeout is agreed.
- **Regression test:** `test_provisional_timers` asserts `TEST_ASSERT_EQUAL_INT(0, POWER_DATA_STALE_TIMEOUT_MS)`.

### D4 — Hard-rule C7 producer expectation outdated (audit-rule update, no code change) — APPLIED
- **Symptom:** `EventRing::eventRingPush` is called from `src/serial_command_parser.cpp:109`
  and `eventRingInit` from `:277`, whereas CONFORMANCE_1_7 C7 expected pushes "only from
  `priority_manager.cpp`".
- **Spec:** §12 fault history / §15.13; `CONFORMANCE_1_7.md` PART C7 rule.
- **Fix:** active C7 rule updated in §7 grep 7 above to "one ring; pushes from PriorityManager
  plus SerialCommandParser (`MANUAL_CLEARED`), `eventRingInit` in PriorityManager constructor
  and `CLEAR` command". `CONFORMANCE_1_7.md` C7 remains historically accurate for items 1–7.
- **Regression tests:** `test_command_parser_manual_override_auto_clears_on_lockout` and
  `test_command_parser_status_help_clear` pin this behavior.

### D5 — Named-test gaps in §07/§11 not closed at freeze — APPLIED
- **Symptom:** four obligations had no exact named test at freeze:
  (a) §07 all 8 manual ON/OFF combinations;
  (b) §17 "Loss of power-side communication";
  (c) §17 "Power restoration after battery permission returns";
  (d) §17 "Test the basic decision logic independently before enabling hysteresis and timing".
- **Fix:** added the four named tests:
  `test_manual_all_eight_load_combinations` (`test/test_serial_reporter/test_serial_reporter.cpp`),
  `test_live_comms_loss_sets_power_data_invalid` and `test_battery_recovery_restores_loads`
  (`test/test_loop_body/test_loop_body.cpp`), and
  `test_single_tick_basic_decision_without_hysteresis` (`test/test_priority_manager/test_priority_manager.cpp`).
  Native test count rose `121 → 127` (all passing).

---

## 9. Trade-off register (all 15 intentional trade-offs during items 1–9)

| # | Trade-off | Decision location | Documented in |
|---|---|---|---|
| 1 | Asymmetric 5% restore-up margin 183/765/1543 (restore-only; shed uses exact 174/728/1469) | `include/config.h:87-95`, `src/priority_manager.cpp:143-168` | `config.h` comment, `CONFORMANCE_1_7.md` B.8, `TEST_PLAN.md` §2/§3 |
| 2 | D1 boot-disarm classification state approach (`LockInputMapper` clears on first LOCK LOW; boot LOCK → `STARTUP_DISARMED`, later LOCK → `FAULT_LATCHED`) | `src/lock_input_mapper.cpp`, `src/priority_manager.cpp:65-73`, commit `401b14d` | `TEST_PLAN.md` §3 "Design decision — D1", `CONFORMANCE_1_7.md` §5 D1 |
| 3 | D2 non-finite ADC → NaN → `CURRENT_OUT_OF_RANGE`, `currentValid=false` via `adcValid` guard | `src/current_monitor.cpp:71-89`, `src/loop_body.cpp:113-116`, commit `401b14d` | `TEST_PLAN.md` §3 "Design decision — D2", `CONFORMANCE_1_7.md` §5 D2 |
| 4 | Rearm bypass (§12.7 vs §14): `ShedCause`-dependent restoration — `LOCKOUT/STARTUP_DISARMED/HARD_GATE` re-check at exact §13 thresholds with 0 ms hold | `src/priority_manager.cpp:18-24,142-168`, commit `f72b0e2` | `TEST_PLAN.md` §3 "Design decision — rearm bypass" table |
| 5 | 200 ms inter-load startup gap applies to **all** restoration paths incl. hardware rearm | `src/priority_manager.cpp:172-177` | `TEST_PLAN.md` §3 "Design decision — rearm bypass" |
| 6 | Cold-boot first start takes the restoration path (2000 ms hold + 5% margin) because `prevReqOn_` starts false | `src/priority_manager.cpp:29,143-144` | `CONFORMANCE_1_7.md` B.8 caveat, `TEST_PLAN.md` §3 |
| 7 | Signed `remainingBudget_mW` (available − total, no clamp) | `src/power_calc.cpp:15`, `include/power_calc.h:14-17` | `include/power_calc.h` comment, `test_negative_remaining_budget_signed` |
| 8 | §02 V/R vs stated currents discrepancy: stated currents treated as authoritative | `include/config.h:122-127` | `config.h` "DOC DISCREPANCY" note, commit `c2b8207`, `docs/AUDIT.md` |
| 9 | Task 10 dashboard deferred (Phase 1 approval); architecture ready via `TelemetrySnapshot` + `LoopDeps` callbacks | `docs/TEST_PLAN.md` §7, §8 | `TEST_PLAN.md` §7/§8, `CONFORMANCE_FINAL.md` PART 3.1 |
| 10 | §18 live power-side interface deferred; `LivePowerSource` stub returns `validatePowerData()==false`; `USE_SIMULATED_POWER_SOURCE=1` | `include/power_source.h:24-30`, `src/power_source.cpp:30-45`, `include/config.h:102` | `TEST_PLAN.md` §5/§8, commit `0e6d6bb` |
| 11 | Manual override (§07) separate from simulated inputs (§10), gated by LOCK + Battery_OK, auto-cleared on hard gate/LOCK | `src/serial_command_parser.cpp:91-112,203-249` | `TEST_PLAN.md` §5, commit `aa8c5c3` |
| 12 | `CURRENT_DEADBAND_FRAC=0.1f` provisional REQ-consistency threshold (§08.8 silent on percentage) | `include/config.h:124`, `src/current_monitor.cpp:10` | `config.h` comment, commit `401b14d` |
| 13 | `ADC_FILTER_WINDOW=16`, `ADC_MAX_VALID_MV=950.0f` provisional (doc silent) | `include/config.h:114,119` | `config.h` comments, `CONFORMANCE_1_7.md` PART A |
| 14 | `EventRing` capacity 16 with `MANUAL_CLEARED` producer and `CLEAR` command | `include/telemetry.h:50`, `src/serial_command_parser.cpp:109,277` | commit `aa8c5c3`, `TEST_PLAN.md` §5, this report D4 |
| 15 | §19 physical hardware checks deferred until PCB fabrication and power-side interface agreement | `docs/TEST_PLAN.md` §6, §8 | `TEST_PLAN.md` §6/§8, tag `v1.0.0-software-frozen` |

Every trade-off is documented in `TEST_PLAN.md`, `CONFORMANCE_1_7.md`, `config.h`, or a commit message.

---

## 10. Final verdict + recommendation

**Verdict: PASS WITH DOCUMENTED DEFERRALS.**

Nothing was lost while splitting the work into 9 items: 0 LOST IN SPLIT rows, all four §14
timers referenced, all 14 §15 snapshot fields populated every tick and now rendered, all §13
shed terms intact with the 183/765/1543 margin confined to the restoration path, first-three
`setup()` statements intact (`src/main.cpp:61-63`), 0 soft hardware trips, 0 LOCK-clear APIs,
127/127 native tests, 0 esp32dev warnings.

**Freeze holds** for the control logic (`PriorityManager`, `PowerCalc`, `CurrentMonitor`) —
D1–D5 touched only the serial report, `config.h` placeholder, named tests, and audit-rule
wording; no REQ decision changed.

All 5 approved non-control-logic fixes are applied:
1. D1 — `"ADC mV"` row in `formatTelemetryReport()` (§15.7).
2. D2 — `"Event history:"` section rendering `snap.eventHistory` (§15.13).
3. D3 — `POWER_DATA_STALE_TIMEOUT_MS 0` in `include/config.h:103`.
4. D5 — 4 named scenario tests (§07/§17); native count 127/127.
5. D4 — active C7 rule updated to allow the single-ring `MANUAL_CLEARED` producer.

Remaining open items are the documented deferrals: §16 dashboard, §18 live power-side
interface (incl. staleness timeout value TBD), and §19 physical hardware checks.
