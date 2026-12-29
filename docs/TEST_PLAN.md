# EPS Priority Load Management — Test Plan

Source of truth: `ESP32_Firmware_Requirements.pdf` (§06, §08, §11, §12, §14, §17, §19).
This file tracks every test that must pass before hardware bring-up. Update as items land.

---

## 1. Build gates (run after every change)

| Gate | Command | Pass criterion |
|---|---|---|
| Target build | `pio run -e esp32dev` | SUCCESS, 0 new warnings |
| Host unit tests | `pio test -e native` | all tests PASSED |

---

## 2. §11 steady-state decision vectors (Task 11)

These use the §13 shed thresholds (174 / 728 / 1469 mW). They must pass **with the
asymmetric restore margin in place** (183 / 765 / 1543 mW). If a vector fails only
at the restore boundary, the test needs avail driven above the restore threshold —
do **not** relax 183/765/1543 to 174/728/1469 to make a vector pass.

| # | Power (mW) | Battery OK | Lockout | P1 | P2 | P3 |
|---|---|---|---|---|---|---|
| 1 | 2000 | 1 | None | ON | ON | ON |
| 2 | 1000 | 1 | None | ON | ON | OFF |
| 3 | 400 | 1 | None | ON | OFF | OFF |
| 4 | 2000 | 0 | None | OFF | OFF | OFF |
| 5 | 2000 | 1 | P1=1 | OFF | ON | ON |
| 6 | 2000 | 1 | P2=1 | ON | OFF | ON |
| 7 | 2000 | 1 | P3=1 | ON | ON | OFF |

---

## 3. Additional decision tests (§11 "Additional tests", §17)

- [ ] Available power = 0 → all OFF.
- [ ] All three loads locked → all OFF.
- [ ] Multiple simultaneous lockouts (P1+P2, P1+P3, P2+P3) → matching §12 table.
- [ ] ESP32 restart → REQ stays LOW until valid + battery OK + avail ≥ threshold (§06.9).
- [ ] LOCK HIGH at boot → `STARTUP_DISARMED` event, not `FAULT_LATCHED`.
- [ ] LOCK LOW→HIGH after boot → `FAULT_LATCHED` with timestamp, other eligible loads continue.
- [ ] `Power_Data_Valid = 0` → all OFF, immediate (no restoration timer delay).
- [ ] `Battery_OK = 0` during operation → all OFF, immediate.
- [ ] Manual rearm (LOCK LOW via hardware button) → load re-eligible only after valid power + battery re-check.
- [ ] Oscillation: avail 728 ± 10 mW for 10 s → P2 must not chatter. Stays shed at 738 (below 765), restores only at ≥ 765 held for full 2000 ms.
- [ ] Same oscillation check at 174/183 (P1) and 1469/1543 (P3).
- [ ] Restoration delay: avail crosses restore threshold, load comes back only after 2000 ms.
- [ ] Inter-load startup gap: P1→P2 and P2→P3 restorations are ≥ 200 ms apart.
- [ ] Fault/battery/invalid shutdown bypasses restoration timers (immediate OFF).
- [x] Audit GAPs closed (docs/CONFORMANCE_1_7.md):
  - [x] `test_p1_p3_locked_p2_only` (P1+P3 locked → OFF ON OFF).
  - [x] `test_p2_p3_locked_p1_only` (P2+P3 locked → ON OFF OFF).
  - [x] `test_fault_latched_event_on_lock_low_to_high` asserts `timestampMs == 3100` at the exact edge tick.
  - [x] `test_p1_restore_at_183_after_184` (183 mW restore after 2000 ms hold; 182 mW stays OFF; 184→183 starts hold at first ≥ 183).
  - [x] `test_status_p1_req_on_zero_mv_inconsistent`, `test_status_p1_req_off_nominal_mv_inconsistent`.
  - [x] `test_status_p2_req_on_zero_mv_inconsistent`, `test_status_p2_req_off_nominal_mv_inconsistent`.
  - [x] `test_status_p3_req_on_zero_mv_inconsistent`, `test_status_p3_req_off_nominal_mv_inconsistent`.
- [x] D1 / D2 regression tests:
  - [x] `test_startup_disarm_reports_startup_disarmed_reason` (boot LOCK HIGH → `STARTUP_DISARMED` reason, 0 `FAULT_LATCHED`, 1 `STARTUP_DISARMED`).
  - [x] `test_second_hardware_lock_after_rearm_classified_as_fault_latched` (boot disarm → rearm → runtime lock → `FAULT_LATCHED` with timestamp → rearm).
  - [x] `test_adc_nonfinite_maps_to_out_of_range_status` (NaN, +Inf, -Inf on all 3 loads, both REQ states).
  - [x] `test_invalid_reading_never_reports_current_valid` (any `valid == false` ADC output must never classify as `CURRENT_VALID`).

### Design decision — D1 boot-disarm state and D2 non-finite ADC

D1: startup-disarm classification is a state that clears on first LOCK-LOW sample; not a persistent boot flag. Second LOCK-HIGH after rearm = FAULT_LATCHED.
D2: non-finite raw ADC → NaN → CURRENT_OUT_OF_RANGE, never CURRENT_VALID regardless of REQ state.

### Design decision — rearm bypass (§12.7 vs §14)

§12.7 ("Recheck available power and battery permission before restoring the load") is a gate re-check on a discrete human rearm action, not a 2 s stability hold. §14's 2000 ms hold + 5% margin exists to suppress chatter when available power fluctuates around a threshold. Restoration therefore depends on `ShedCause`:

| Cause | Restoration threshold | Hold time | Inter-load gap |
|---|---|---|---|
| `POWER_SHORTAGE` (and `NONE` before first shed) | 183 / 765 / 1543 mW (§14 5% margin) | 2000 ms (starts once avail ≥ restore threshold; resets if avail dips below) | 200 ms |
| `LOCKOUT`, `STARTUP_DISARMED`, `HARD_GATE` | 174 / 728 / 1469 mW (§13 exact) | 0 ms | 200 ms |

- The 200 ms inter-load gap applies to **all** restoration paths, including hardware rearm, because it is a hardware inrush/staggering requirement — not bypassed for any cause.
- Shutdown remains immediate for hard gates / LOCK (§14 last paragraph). `ShedCause` escalates on OFF→OFF as well as ON→OFF (e.g. LOCK asserting while already shed for `POWER_SHORTAGE` switches the cause to `LOCKOUT`); covered by `test_cause_escalates_off_to_off`.
- §19 bench test: "P1 rearmed with avail = 180 mW (between 174 and 183) → P1 comes ON within 1 tick, not after 2000 ms."

---

## 4. §08 current monitoring tests

| Scenario | REQ | ADC mV | Expected |
|---|---|---|---|
| P1 nominal | ON | 104.94 | `P1_current_mA ≈ 52.47`, `P1_power_mW ≈ 173.15` |
| P2 nominal | ON | 221.58 | `P2_current_mA ≈ 110.79`, `P2_power_mW ≈ 553.97` |
| P3 nominal | ON | 98.78 | `P3_current_mA ≈ 49.39`, `P3_power_mW ≈ 740.91` |
| **REQ ON, 0 mV** | ON | 0.00 | `P1_CURRENT_FAULT` event — **not** `P1_power_mW = 0` (disconnected load / sensor fault) |
| **REQ OFF, nominal mV** | OFF | 104.94 | `P1_CURRENT_FAULT` — load not actually off (relay/switch stuck closed) |
| Out-of-range high | any | > 950 | ADC hardware fault event |
| Out-of-range low | any | < 0 | ADC hardware fault event (single-supply, impossible) |

Invalid-reading detection (§08.7) must distinguish:
- **Out of ADC range** → sensor hardware fault.
- **In range but inconsistent with REQ state** → wiring / load / switch fault.

0 mV exact and nominal mV exact are now named tests (previously probe-confirmed): `test_status_p{1,2,3}_req_on_zero_mv_inconsistent` and `test_status_p{1,2,3}_req_off_nominal_mv_inconsistent`.

---

## 5. PowerSource abstraction tests (§10, §18)

- [ ] `SimulatedPowerSource` constructed with defaults → `availablePower_mW = 0`, `Battery_OK = 0`, `Power_Data_Valid = 0`. Fresh boot with no serial commands keeps all REQ LOW.
- [ ] `LivePowerSource` stub → `validatePowerData()` always returns false → all REQ LOW.
- [ ] Serial command namespaces are separate (§07 last paragraph):
  - `SET POWER <mW>` / `SET BATT <0|1>` / `SET VALID <0|1>` → simulated inputs.
  - `MANUAL P1|P2|P3 <ON|OFF>` → Task 2 LED test only; must still be gated by LOCK and Battery_OK.
- [ ] Manual override cannot bypass LOCK or Battery_OK.
- [ ] TODO(§18): staleness timeout — `Power_Data_Valid=1` held for N cycles without a fresh update. **Not tested yet; timeout value TBD with power-side team.** (`POWER_DATA_STALE_TIMEOUT_MS` placeholder in config.h, 0 = disabled.)

---

## 6. §19 final hardware integration checklist (deferred until PCB)

- [ ] Verify ESP32 pin connections (§04 GPIO map).
- [ ] Verify common ground.
- [ ] **Power-cycle test with loads connected** — REQ pins go LOW before ESP32 finishes booting. Confirm EPS board REQ inputs have pull-downs; flag to hardware team if not.
- [ ] Check individual hardware lockout signals.
- [ ] Verify manual arm buttons (SW101 = P1, SW1 = P2, SW201 = P3).
- [ ] Test each load independently.
- [ ] Measure ADC voltages with multimeter; calibrate per-channel `Px_CAL_GAIN` / `Px_CAL_OFFSET_MA` (§08.4, §19 step 8).
- [ ] Compare measured vs calculated currents (§19 step 9).
- [ ] Verify priority switching.
- [ ] Verify individual fault isolation.
- [ ] Verify automatic load shedding.
- [ ] Verify automatic load restoration.
- [ ] Verify battery cutoff.
- [ ] Verify communication failure handling.
- [ ] Full system test under all operating modes.

---

## 7. Deferred — Task 10 dashboard (§16)

Not implemented now. Architecture supports it via `TelemetrySnapshot` + sink pattern;
adding it later is a new sink + `server.handleClient()` in `loop()`, no control-logic
changes. Verify before adding:
- No `delay()` in `loop()` control path.
- Telemetry held in a shared snapshot, not locals.
- No `Serial` calls inside the decision function.