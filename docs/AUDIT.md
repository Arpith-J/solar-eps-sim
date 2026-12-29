# ESP32 Firmware Forensic Audit — Priority-Based Load Management System

**Source of truth:** `ESP32_Firmware_Requirements.pdf` (12 pages, "PRIORITY-BASED LOAD MANAGEMENT SYSTEM / ESP32 FIRMWARE DEVELOPMENT", Tasks 1–13).
**Scope:** Phase 0–1 (read-only). No firmware edited. Only this report is created.
**Headline finding:** The repository contains **zero firmware for the handoff document**. Both existing `.ino` files are a port/validation harness of a *different* Python model (`study3_energy_budgeting.py`, a 500 Wh battery energy-budgeting FSM with seasonal solar forecasting). No GPIO, ADC, current/power conversion, priority threshold, lockout, hysteresis, or dashboard code for P1/P2/P3 exists anywhere in the repo. All decisions encoded by the existing ESP32 code come from the Python study — undocumented provenance relative to this handoff document — and must not be carried over.

---

## 0.1 Repo & build

### Full tree (`find . -maxdepth 4 -not -path '*/.git/*'` equivalent)

Note: on win32 / PowerShell 5.1 the literal `find` command resolves to Windows `find.exe` and fails (`FIND: Parameter format not correct`); the equivalent PowerShell recursive enumeration below is used. `venv/`, `__pycache__/`, `data/`, `results/`, and the PDF are gitignored (`.gitignore:1-31`); `venv` is excluded from the listing for readability.

```
.git/
.gitignore
__pycache__/
  compare_esp32.cpython-312.pyc
  dump_reference.cpython-312.pyc
  study3_energy_budgeting.cpython-312.pyc
compare_esp32.py
comparison_report.csv
data/nasa_battery/5. Battery Data Set/*.zip   (7 NASA battery dataset archives)
dump_3day.py
dump_reference.py
ESP32_Firmware_Requirements.pdf               (12-page handoff document; gitignored)
esp32_full/
  esp32_full.ino                              (35,097 bytes, 788 lines)
esp32_validation/
  esp32_validation.ino                        (6,515 bytes, 182 lines)
reference_trace.csv
results/                                      (metrics CSVs + 11 PNG plots)
study3_energy_budgeting.py                    (1,888 lines, Python reference model)
study4_fault_response.py                      (354 lines, Python fault model)
temp_ino.txt                                  (151-line scratch excerpt of esp32_full.ino)
venv/                                         (Python 3.12 venv: numpy, matplotlib, pyserial, pillow)
```

### Build system

**Neither PlatformIO nor a configured Arduino build exists.** There is no `platformio.ini`, no `sketch.json`, no `library.properties`, no `*.h`/`*.cpp`, no CI config, and no `platform`, `board`, `framework`, `monitor_speed`, or `lib_deps` declarations anywhere in the repo. `pio`, `platformio`, and `arduino-cli` are not on PATH.

- Two standalone Arduino IDE sketches, folder-named like the `.ino` file: `esp32_full/esp32_full.ino` and `esp32_validation/esp32_validation.ino`.
- Includes: `#include <math.h>`, `#include <stdlib.h>`, `#include <string.h>` (`esp32_full.ino:57-59`); `esp32_validation.ino` has no includes at all (relies on Arduino core auto-include for `Serial`, `atof`, `atol`).
- Serial baud: `static const unsigned long SERIAL_BAUD = 115200;` (`esp32_full.ino:113`, `esp32_validation.ino:21`), `Serial.begin(SERIAL_BAUD)` (`esp32_full.ino:732`, `esp32_validation.ino:156`).
- Board family: comments at `esp32_full.ino:733` / `esp32_validation.ino:157` mention "ESP32-S2/S3/C3" USB CDC enumeration, but no board is pinned. Host harness `compare_esp32.py:14-16,241-246` uses `pyserial` on e.g. `COM3` at 115200 baud with DTR/RTS hard reset (`compare_esp32.py:82`).
- **No build or test command exists** (`pio run` / `arduino-cli` must be introduced as part of Phase 1 since Phase 2 requires building).

### Entry points and setup()/loop() structure

| Sketch | `setup()` | `loop()` |
|---|---|---|
| `esp32_full/esp32_full.ino:731-748` | `Serial.begin(115200)`; `delay(100)` (USB CDC); `fcInit(&g_fc)`; compute `PEND_OFF[]`; print `READY,soc_wh=350.0,capacity_wh=500.0` | `while (Serial.available() > 0)` char-by-char line collect into `g_line[128]`, resync pending rings on timestamp jumps, `processLine()` → `stepManager(ts, harvestW)` (`esp32_full.ino:750-788`) |
| `esp32_validation/esp32_validation.ino:155-182` | `Serial.begin(115200)`; `delay(100)`; print `READY,soc_wh=350.0,capacity_wh=500.0` | `while (Serial.available() > 0)` line collect → `processLine()` → SoC integrate + `evaluateFsm()` + CSV print (`esp32_validation.ino:166-182`) |

Neither sketch contains `pinMode`, `digitalWrite`, `digitalRead`, `analogRead`, `analogReadMilliVolts`, `WiFi`, timers, ISRs, or any load-control state machine.

### Git log summary

- **8 commits**, **1 author**: Arpith Joseph `<arpithjoseph2005@gmail.com>`.
- Date range: 2026-10-08 → 2026-12-29 (last commit `ce72e28`, 2026-12-29 20:43:08 +0530).
- Current branch `main`, ahead of `origin/main` by 1 commit (`ce72e28`); working tree clean.

| Commit | Date | Message | What was written |
|---|---|---|---|
| `29f08fa` | 2026-10-08 | Initial commit: study3 and study4 simulation scripts | `study3_energy_budgeting.py`, `study4_fault_response.py`, `.gitignore` |
| `f75257b` | 2026-10-09 | study3: add 180-day extended simulation with orbital mechanics | `study3_energy_budgeting.py` (+727 lines) |
| `bc32489` | 2026-10-09 | study 3: reinstate clouds | `study3_energy_budgeting.py` |
| `55c5e2d` | 2026-10-18 | add ESP32 hardware-in-the-loop validation: 0 FSM mismatches, max SoC error 0.0014 Wh | `esp32_validation/esp32_validation.ino`, `compare_esp32.py`, `dump_reference.py` |
| `2961d52` | 2026-10-19 | validate full ESP32 firmware: 0 FSM mismatches, 0.0005 Wh SoC error | `esp32_full/esp32_full.ino` (790 lines), `dump_reference.py` |
| `f5aadd1` | 2026-10-28 | 3 day simulation code check | `dump_3day.py` |
| `d0fae89` | 2026-10-28 | feat: latched SAFE_MODE + RECOVERY path validated on ESP32 (0 mismatches, 4320 steps) | `esp32_full/esp32_full.ino`, `dump_reference.py` |
| `ce72e28` | 2026-12-29 | Ignore PDF files | `.gitignore` (`*.pdf`) — the handoff PDF was added locally and ignored |

All commits belong to the *study3/study4 energy-budgeting* project. **No commit in history implements any part of the handoff document.**

---

## 0.2 What the existing code implements — per handoff Task

| Task | Status | Evidence |
|---|---|---|
| **1 — ESP32 initialization** (§06) | **ABSENT** | No `pinMode`, no GPIO 25/26/27/32/33/34/18/19/23, no REQ output init, no lockout check, no valid-power wait. `setup()` only starts Serial and the forecaster (`esp32_full.ino:731-748`, `esp32_validation.ino:155-164`). |
| **2 — Basic load switching** (§07) | **ABSENT** | No `digitalWrite`, no LED switching, no manual/serial command mode for loads. |
| **3 — Current monitoring** (§08) | **ABSENT** | No ADC code, no `analogRead`/`analogReadMilliVolts`, no INA301A1/shunt/gain math, no calibration, no filter. |
| **4 — Real-time power calculation** (§09) | **ABSENT** | No `P*_power_mW = V × I` with 3.3/5.0/15.0; code integrates **Wh** of 20/15/30 W tiers (`esp32_full.ino:670-678`, `esp32_validation.ino:130-136`). |
| **5 — Available power and battery inputs** (§10) | **DIVERGENT** | Simulated inputs exist but are the *wrong* signals: serial CSV `timestamp,harvest_w,load_c,load_e,load_d` (`esp32_full.ino:698,716-724`; `esp32_validation.ino:103,121-125`). No `Available_Power_mW`, `Battery_OK`, or `Power_Data_Valid`; no serial commands to alter them; `harvestW` is solar harvest, not usable available power. |
| **6 — Priority-based load management** (§11) | **ABSENT** | No P1>P2>P3 ladder, no 174/728/1469 mW, no 173.147/727.121/1468.030 mW cumulative reservation thresholds. Replaced by a 5-state energy-margin FSM over a 500 Wh battery (`esp32_full.ino:199-205`, `605-631`, `640-656`). |
| **7 — Fault monitoring and isolation** (§12) | **ABSENT** | No GPIO18/19/23 reads; `g_hwTrip` (`esp32_full.ino:461-464`) is a software-only flag "not exercised by this validation harness" and is not per-load, not sticky-locked from hardware, and cannot be rearmed by SW101/SW1/SW201. |
| **8 — Automatic shedding & restoration** (§14) | **ABSENT** | No 100 ms monitor interval, 500 ms display interval, 2000 ms restoration delay, 5% margin, 200 ms startup gap. Has unrelated study3 minute-scale debounce/dwell/recovery (`esp32_full.ino:150-157`, `487-506`, `519-547`). |
| **9 — Serial Monitor and data logging** (§15) | **DIVERGENT** | Output is machine CSV `{timestamp},{soc_wh},{fsm_state},{payload_on}` (`esp32_full.ino:24,684-690`; `esp32_validation.ino:12,142-148`), emitted per input line, not a 500 ms §15 human-readable table; no currents, ADC mV, lockout, budget, disconnect reason, or event history. |
| **10 — Web-based monitoring dashboard** (§16) | **ABSENT** | No Wi-Fi, WebServer, AsyncWebServer, HTTP, or network includes/calls. |
| **11 — Software testing** (§17) | **DIVERGENT** | `compare_esp32.py` + `dump_reference.py` validate study3 parity (`0 FSM mismatches`, `4320 steps`), not the §11 seven MATLAB test vectors or the Phase 2 test list. |
| **12 — Power-side team integration** (§18) | **ABSENT** | No `PowerSource` abstraction, no `readAvailablePower()/readBatteryStatus()/validatePowerData()`, no protocol/timeout handling. |
| **13 — Final hardware integration** (§19) | **ABSENT** | No pin verification aids, calibration routine, or hardware test hooks. |

### Specific forensic hunts (explicit answers)

- **GPIO configuration:** `REQ` 25/26/27, `ADC` 32/33/34, `LOCK` 18/19/23 — **none appear anywhere** (grep for `GPIO25|25|26|27|32|33|34|18|19|23` in a pin-mode context yields no matches; the only `25`/`100` etc. are unrelated numeric constants). **Task 1.5 "all REQ driven LOW before anything else": NOT implemented** — no REQ pins are touched at all, so the outputs float in this codebase.
- **ADC method (loud flag):** **NO `analogRead()` AND NO `analogReadMilliVolts()` exist.** §08 explicitly requires calibrated mV, not raw counts; the existing code has neither, so it does not commit the raw-counts bug, but it is completely missing. Current conversion `I(mA) = V_adc(mV)/2` — **absent** (no factor of 2, 0.1 Ω shunt, or gain 20 anywhere; `study4_fault_response.py:53-56` deals with comparator delays only, not ADC conversion).
- **Filtering:** none (no moving average, no EMA over samples). The only EWMAs are in the seasonal solar forecaster (`esp32_full.ino:82-107,369-440`), operating on clearness/harvest in W, not ADC samples.
- **Power calc / nominal voltages 3.3 / 5.0 / 15.0:** **absent.** Load tiers are `W_CRITICAL = 20.0f`, `W_ESSENTIAL = 15.0f`, `W_DEFERRABLE = 30.0f` [W] (`esp32_full.ino:131-134`); `esp32_validation.ino` takes load powers from CSV fields 2–4 (`esp32_validation.ino:123-125`).
- **Priority thresholds:** no comparison against 174 / 728 / 1469 mW, nor against raw floats 173.147 / 727.121 / 1468.030. **Every numeric literal used in any margin/state comparison in the existing code:**
  - `esp32_full.ino:141-143`: `MARGIN_SHED_DEFER_WH = 0.0f`, `MARGIN_SHED_ESS_WH = -50.0f`, `MARGIN_CRITICAL_WH = -100.0f` (compared at `:625`, `:627`, `:623`).
  - `esp32_full.ino:125`: `DEEP_DISCH_SOC = 0.10f` (`:623`); `:609`: `socf >= 0.20 && margin >= 0.0` (SAFE_MODE reset, 15 consecutive steps at `:611`).
  - `esp32_full.ino:154-157`: `FSM_SAFE_SOC_CLEAR = 0.30f`, `REC_SOC_ESS = 0.30f`, `REC_SOC_PAYLOAD = 0.55f`, `REC_HOLD_MIN = 15.0f`.
  - `esp32_full.ino:146-147`: `PAYLOAD_GATE_LEAD_MIN = 30.0f`, `PAYLOAD_GATE_HOLD_MIN = 45.0f`.
  - `esp32_full.ino:150-151`: `FSM_DEBOUNCE_MIN = 3`, `FSM_MIN_DWELL_MIN = 10`.
  - `esp32_full.ino:137-138`: `RESERVE_BASE_FRAC = 0.20f`, `RESERVE_LOW_FRAC = 0.30f`.
  - `esp32_validation.ino:26-29`: `SOC_CRITICAL_WH = 50.0f`, `SOC_DEGRADED_WH = 100.0f`, `SOC_SAFE_MODE_WH = 25.0f`, `SOC_RECOVERY_EXIT_WH = 100.0f` (compared at `:75-91`).
  - **Diff vs doc:** all of these are in **Wh / SoC fraction / minutes**, none in **mW**, none equal to 174/728/1469 or 173/727/1468. Total domain mismatch.
- **Request equations (§13):** **no boolean expressions for `P1_REQ`, `P2_REQ`, `P3_REQ` exist.** Nearest analogue is `bool eOn = true, dOn = false; switch (g_state)` (`esp32_full.ino:640-656`) which maps FSM state to 3 tier enables, plus `g_prevDOn` payload gate (`:661-664`); no `valid`, `batt_ok`, or `NOT LOCK_x` terms.
- **Hysteresis / recovery:** No 5% restoration margin, no 2000 ms restoration delay, no 200 ms inter-load startup gap, no `millis()` timers. Unrelated study3 constants: `FSM_DEBOUNCE_MIN = 3` **minutes** (`esp32_full.ino:150`), `FSM_MIN_DWELL_MIN = 10` **minutes** (`:151`), `REC_HOLD_MIN = 15.0` **minutes** (`:157`), `PAYLOAD_GATE_HOLD_MIN = 45.0` **minutes** (`:147`), `FSM_HYST_WH = 15.0` **Wh** (Python `study3_energy_budgeting.py:202`, not even ported to the `.ino`), `g_safeResetTimer >= 15` **steps** (`:611`). Code path for recovery is `recoveryTarget()` (`esp32_full.ino:519-547`) + `fsmDebounced()` (`:487-506`) + `stepManager()` (`:607-632`).
- **Timing:** No `millis()`-based non-blocking timers at all; execution is event-driven by incoming serial lines (one "step" per line, nominally 1 simulated minute). **Every `delay()`:**
  - `esp32_full.ino:733` — `delay(100);` in `setup()` (USB CDC enumeration; not in control path).
  - `esp32_validation.ino:157` — `delay(100);` in `setup()` (same).
  - None in `loop()` or any control function.
- **Startup behaviour (§06.9):** No load can auto-enable because no GPIO is configured — the requirement is satisfied only vacuously by absence of hardware control, not by an implemented gating sequence. `setup()` order (`esp32_full.ino:731-748`): `Serial.begin` → `delay(100)` → `fcInit` → `PEND_OFF` init → `Serial.print("READY,...")`. There is no "wait for valid power/battery" step and no `g_state = ST_NOMINAL` gating against valid data (`:446` starts in `ST_NOMINAL`).
- **Lockout handling (§12):** LOCK pins 18/19/23 are not polled. There is no sticky latch, no startup-disarmed vs runtime-fault distinction, and no event timestamp. `g_hwTrip` (`esp32_full.ino:461`) is a single global software flag, documented as "not exercised by this validation harness"; `setHardwareTrip(bool)` (`:464`) can also clear it in software — **violates the hard rule "never auto-clear a hardware fault latch"** if it were ever wired to hardware.
- **Simulated vs live power inputs:** Simulation is a host-fed CSV stream parsed in `processLine()` (`esp32_full.ino:697-725`; `esp32_validation.ino:102-149`), driven by `compare_esp32.py` from `reference_trace.csv` / `dump_reference.py`. It is thoroughly **tangled** with the control logic: `stepManager()` reads `harvestW` and immediately `Serial.print`s CSV (`:684-690`); there is no `PowerSource` interface, no separation between input acquisition and decision, and no live-power stub.
- **Serial monitor:** `READY,soc_wh=350.0,capacity_wh=500.0` banner then `{t},{soc_wh},{state},{payload_on}` CSV per line. Cadence = one line per serial input line, **not** the 500 ms §15 table. Elements 1–14 of §15 are all absent.
- **Dashboard / Wi-Fi:** none; nothing in the control path blocks on a network.

---

## 0.3 Decision ledger — "why the code does what it does"

Every non-obvious decision encoded by the existing ESP32 sketches (all inherited from `study3_energy_budgeting.py` / `study4_fault_response.py`, **not** from the handoff PDF or a MATLAB priority simulation). Doc sections cited are the authoritative handoff sections.

| # | DECISION | VALUE IN CODE | VALUE IN DOC | VERDICT |
|---|---|---|---|---|
| 1 | Control model | 5-state margin FSM (`NOMINAL/DEGRADED/CRITICAL/SAFE_MODE/RECOVERY`, `esp32_full.ino:199-205,607-631`) | 3 priority loads with independent REQ equations (§13) | **conflict** |
| 2 | Energy domain | 500 Wh battery, SoC, 155 W solar panel (`esp32_full.ino:121-125,160`) | 3 low-power loads 173/554/741 mW (§02, §09) | **conflict** |
| 3 | Load tiers | 20 W critical, 15 W essential, 30 W deferrable (`esp32_full.ino:131-134`) | P1 3.3 V/68 Ω/52.47 mA/0.173 W; P2 5 V/47 Ω/110.79 mA/0.554 W; P3 15 V/330 Ω/49.39 mA/0.741 W (§02) | **conflict** |
| 4 | Decision cadence | 1 step per incoming serial line = 1 simulated minute (`DT_MIN = 1.0`, `esp32_full.ino:128`) | 100 ms power monitoring interval, 500 ms display interval (§14) | **conflict** |
| 5 | Simulation interface | CSV `ts,harvest_w,load_c,load_e,load_d` (`esp32_full.ino:698-724`) | `Available_Power_mW`, `Battery_OK`, `Power_Data_Valid` via Serial Monitor (§10) | **conflict** |
| 6 | Battery permission | `g_soc` / `DEEP_DISCH_SOC = 0.10` + 20%/30% reserve (`:125,137-138,600-602`) | Boolean `Battery_OK` (§10, §13) | **conflict** |
| 7 | Data validity | none (no staleness/validity flag) | `Power_Data_Valid` gate; all REQ OFF when 0 (§10, §11, §13) | **conflict** |
| 8 | Threshold rounding (known divergence #1) | **neither** 174/728/1469 **nor** 173/727/1468; no mW thresholds at all. Margin comparators are `0.0f`, `-50.0f`, `-100.0f` Wh (`:141-143`) | 174 / 728 / 1469 mW rounded-up ints from 173.147 / 727.121 / 1468.030 mW (§11, §13) | **conflict** (doc values absent) |
| 9 | Total-power reservation method (known divergence #2) | `reserve = BAT_CAPACITY_WH * ((BAND_LOW) ? 0.30f : 0.20f)` (`:600-602`) plus `fLoadWh` over a fixed 90-min horizon (`:588,595-597`) plus `g_prevDOn` commitment (`:664`) and `payloadGate()` surplus/hold (`:559-569`) | "Use fixed cumulative power reservations as implemented in our MATLAB simulation" with cumulative thresholds 173.147 / 727.121 / 1468.030 mW → 174 / 728 / 1469 mW (§11). MATLAB file **not present** in repo. | **conflict** |
| 10 | Reservation arithmetic not described in doc (known divergence #5) | Verbatim `esp32_full.ino:595-603`: `float fLoadWh = (W_CRITICAL + W_ESSENTIAL + (g_prevDOn ? W_DEFERRABLE : 0.0f)) * ((float)HORIZON_MIN / 60.0f); ... float reserve = BAT_CAPACITY_WH * ((g_fc.band == BAND_LOW) ? RESERVE_LOW_FRAC : RESERVE_BASE_FRAC); double margin = (double)socPrev + fHarvestWh - (double)fLoadWh - (double)reserve;` and `:600` band based on forecast MAE `CONF_HIGH_MAE = 0.12`, `CONF_MED_MAE = 0.28` (`:166-167`) | No forecast, no horizon, no confidence band, no Wh reserve in doc | **conflict / undocumented provenance** |
| 11 | Hysteresis margin & direction (known divergence #3) | `FSM_HYST_WH = 15.0` Wh in Python (`study3_energy_budgeting.py:202`, *not* ported); in `.ino`: severity-ordered debounce `FSM_DEBOUNCE_MIN = 3` min, `FSM_MIN_DWELL_MIN = 10` min (`:150-151,487-506`), escalation immediate, relaxation debounced | 5% restoration power margin, applied to restoring eligible loads (§14, §13 last line). Direction of 5% (restore-up threshold ×1.05 vs shed-down ×0.95) is **not explicitly fixed** in doc — see Open Questions. | **conflict / doc under-specified** |
| 12 | Restoration delay & startup gap | `REC_HOLD_MIN = 15.0f` minutes (`:157`, `:531-545`); `g_safeResetTimer >= 15` steps (`:611`); no inter-load startup gap | 2000 ms load restoration delay, 200 ms delay between load startups (§14) | **conflict** |
| 13 | Shedding ladder vs per-load evaluation (known divergence #4) | Whole-FSM-state evaluation → tier set `eOn, dOn` (`:640-656`); `fsmDebounced` compares severity `FSM_SEVERITY[5] = {0,2,3,4,1}` (`:209`) | §13 per-load independent equations `P1_REQ = valid AND batt_ok AND avail >= 174 AND NOT lock1`, etc.; §14 shedding order P3→P2→P1, restore order P1→P2→P3 | **conflict** |
| 14 | Fault latch | `static volatile bool g_hwTrip`; `setHardwareTrip(bool)` can clear (`:461-464`); `ST_SAFE_MODE` latched until `socf >= 0.20 && margin >= 0` for 15 steps (`:607-620`) | LOCK HIGH means disarmed or fault latched; REQ must be LOW; hardware manual rearm only; FW must NEVER clear a latch (§05, §12) | **conflict** |
| 15 | Startup-disarmed vs runtime fault | no distinction; no LOCK sampling at boot | §12 last paragraph: display startup disarm separately from runtime lockout event | **conflict** |
| 16 | Fault event logging | none; no timestamped history | §12 item 5 "record time of lockout event"; §15 item 13 "fault and switching event history" | **absent** |
| 17 | Operating mode label | `stateName()` returns `NOMINAL/DEGRADED/CRITICAL/SAFE_MODE/RECOVERY` (`:211-220`) | `NORMAL` in §15 example output | **conflict** |
| 18 | Remaining budget | none (Wh reserve instead) | `Remaining usable power budget` = available − total consumed (§15) | **absent** |
| 19 | ADC calibration / zero-offset | none | calibrated mV, known reference currents, moving average, zero-offset correction (§08.2-6) | **absent** |
| 20 | `delay(100)` in `setup()` | present (`esp32_full.ino:733`, `esp32_validation.ino:157`) | doc silent; acceptable startup-only (not control path) | **doc silent** |
| 21 | Fixed 90-minute horizon | `HORIZON_MIN = 90` (`esp32_full.ino:170`), replacing Python dynamic 480 min | doc silent (no horizon concept) | **doc silent / conflict by domain** |
| 22 | Fixed ephemeris eclipse start | `ECLIPSE_START_MIN = 360.0f` (`esp32_full.ino:182`), midpoint of Python random range | doc silent | **doc silent** |
| 23 | Forecaster state (7.6 KB static, 8 leads, `PEND_SLOTS = 839`) | `struct Forecaster` (`esp32_full.ino:82-107`), `USE_RESIDUAL = true` (`:193`), `Z_BY_BAND = {0.50,1.00,1.50}` (`:189`) | doc silent | **doc silent** |
| 24 | SoC integration efficiency | `ETA_CHG = 0.95f`, `ETA_DIS = 0.95f` (`:123-124`, `:672-676`) | doc silent | **doc silent** |
| 25 | Serial CSV protocol + `READY` banner | `READY,soc_wh=...,capacity_wh=...`, `{t},{soc},{state},{payload_on}` (`:744-747,684-690`) | §15 printable table, §10 serial commands to change simulated inputs | **conflict** |
| 26 | Direct `Serial.print` in decision function | `stepManager()` prints output at `:684-690` | §20 modular functions; §16 dashboard must not interrupt control | **conflict / reusability hazard** |

### Undocumented provenance (explicit call-out)

The constants in `esp32_full.ino` are **not** from the missing MATLAB priority simulation. They are a direct port of `study3_energy_budgeting.py` (line map documented by the original author at `esp32_full.ino:27-37`: constants 109–239, `clear_sky_shape` 255–272, `SeasonalForecaster` 838–1075, `PredictiveFSM` 1242–1511), validated against `dump_reference.py` / `compare_esp32.py`. There is **no MATLAB model file** in this repo. Per the hard rules, these values are reported as **undocumented provenance** and must not be adopted into the new firmware.

---

## 0.4 Reusability hazards for the deferred dashboard (Task 10)

Task 10 is deferred but must not be architecturally blocked. Findings on the **existing** code:

1. **No shared telemetry struct / snapshot interface.** All state lives in scattered globals of the wrong model (`g_state`, `g_stateT`, `g_cand`, `g_recStage`, `g_soc`, `g_fc`, `g_hwTrip`, `g_prevDOn` at `esp32_full.ino:289,446-461`); `harvestW` is a local parameter to `stepManager()` (`:579`). No `TelemetrySnapshot` exists that a dashboard handler could read safely.
2. **Control logic writes `Serial` directly inside the decision path** (`stepManager()` at `esp32_full.ino:684-690`), so output format is welded to the algorithm; adding HTTP/JSON output requires editing the control function. No sink abstraction.
3. **Input acquisition is welded to the decision path** (`processLine()` → `stepManager()`, `:697-725`): serial CSV parsing, forecast ring resync, and control decisions are in one call chain; no `PowerSource` interface.
4. **Blocking-style serial read loop in `loop()`**: `while (Serial.available() > 0)` drains an entire line synchronously (`esp32_full.ino:759-787`, `esp32_validation.ino:169-181`). No `delay()` in `loop()`, so a future `server.handleClient()` would not be starved by a timer, but a long burst of serial lines would monopolize `loop()`.
5. **`delay(100)` in `setup()` only** (`esp32_full.ino:733`, `esp32_validation.ino:157`) — acceptable, not a dashboard blocker.
6. **No event history buffer** for §15 item 13 / §16 items 11–12; would require a ring buffer shared with the dashboard.
7. **No Wi-Fi/network code whatsoever** — no conflict, but nothing reusable either.

**Minimal refactor recommendation (NOW):**
- **Do not build on `esp32_full/` or `esp32_validation/`.** Leave them untouched as the historical study3 validation harness (they are not part of the handoff deliverable).
- Create a new clean PlatformIO project with a single `config.h`, a `PowerSource` interface (`readAvailablePower_mW()`, `readBatteryStatus()`, `validatePowerData()`) with `SimulatedPowerSource` now / `LivePowerSource` stub later, a plain `TelemetrySnapshot` struct produced each control cycle, a pure `PriorityManager::evaluate(snapshot)` returning per-load REQ + reason, and separate non-blocking `SerialReporter` (later `DashboardReporter`) sinks consuming the snapshot. All output via snapshot, never inside the decision function; all timing via `millis()`. That lets Task 10 drop in as a new sink + `server.handleClient()` in `loop()` with zero changes to the control logic.

---

# PHASE 1 — PROPOSED RECONCILIATION PLAN (no edits yet)

Numbered work plan. Every item is **ADD / FIX / REFACTOR / KEEP AS-IS**; since no handoff-compliant code exists, nearly everything is ADD.

1. **ADD — PlatformIO project scaffold** (`platformio.ini`, `src/main.cpp`, `include/config.h`).
   - `platform = espressif32`, `board = esp32dev` (ESP32 DevKit V1 30-pin), `framework = arduino`, `monitor_speed = 115200`, `build_flags = -Wall -Wextra`, `lib_deps =` (none required for simulated mode; note ESP32 Arduino core `WiFi`/`WebServer` built-ins reserved for Task 10).
   - Risk: low. Doc: §01, §21 item 9, §20 (modular, well commented). Establishes `pio run` for Phase 2 build gate.

2. **ADD — `include/config.h` single source of truth for ALL doc values**, with unit-bearing names (§02, §04, §08, §09, §11, §14). Include values the old code hard-coded inline elsewhere; nothing numeric in the control path outside this header.
   - GPIOs: `P1_REQ_PIN 25`, `P2_REQ_PIN 26`, `P3_REQ_PIN 27`, `P1_IS_PIN 32`, `P2_IS_PIN 33`, `P3_IS_PIN 34`, `P1_LOCK_PIN 18`, `P2_LOCK_PIN 19`, `P3_LOCK_PIN 23`.
   - Nominal voltages & loads (§02, §09): `P1_NOMINAL_V_MV 3300`, `P2_NOMINAL_V_MV 5000`, `P3_NOMINAL_V_MV 15000`; `P1_LOAD_R_OHM 68.0`, `P2_LOAD_R_OHM 47.0`, `P3_LOAD_R_OHM 330.0`; `P1_NORMAL_CURRENT_MA 52.47`, `P2_NORMAL_CURRENT_MA 110.79`, `P3_NORMAL_CURRENT_MA 49.39`; `P1_NOMINAL_POWER_MW 173.147`, `P2_NOMINAL_POWER_MW 553.974`, `P3_NOMINAL_POWER_MW 740.909`, `TOTAL_LOAD_POWER_MW 1468.030`.
   - Hardware trip values as configurable constants (§02, doc says "Keep all thresholds configurable"): OCP `149.6/300/149.6 mA`, UVP `2.971/4.503/13.490 V`, OVP `3.630/5.502/16.482 V` — **documented as hardware-only reference, never enforced in FW** (§03, §05).
   - Current conversion (§08): `SHUNT_RESISTANCE_OHM 0.1f`, `INA301_GAIN_V_PER_V 20.0f`, `ADC_MV_PER_MA 2.0f` (`I_mA = V_adc_mV / 2`).
   - Priority thresholds (§11, §13): `P1_AVAIL_THRESHOLD_MW 174`, `P2_AVAIL_THRESHOLD_MW 728`, `P3_AVAIL_THRESHOLD_MW 1469` (rounded-up integer mW). Raw cumulative floats retained as documentation constants `P1_CUMULATIVE_MW 173.147f`, `P1_P2_CUMULATIVE_MW 727.121f`, `ALL_CUMULATIVE_MW 1468.030f`. **No 173/727/1468 raw floats anywhere in comparisons.**
   - Provisional MATLAB-derived/tunable block (see item 8(c)): `POWER_MONITOR_INTERVAL_MS 100`, `SERIAL_DISPLAY_INTERVAL_MS 500`, `LOAD_RESTORATION_DELAY_MS 2000`, `RESTORATION_POWER_MARGIN_PCT 5.0f`, `INTER_LOAD_STARTUP_GAP_MS 200`, `ADC_FILTER_WINDOW 16` (provisional; doc says "moving average or suitable digital filtering" without window size).
   - Risk: low. Doc: §02, §11, §14.

3. **ADD — Task 1 GPIO init & fail-safe startup** (`src/main.cpp` `initializeGPIO()`, `setup()`): drive `P1_REQ_PIN/P2_REQ_PIN/P3_REQ_PIN` LOW **before** any other init (`pinMode(OUTPUT)` + `digitalWrite(LOW)` first three statements of `setup()`), then LOCK inputs, then ADC inputs, then `Serial.begin(115200)`, then vars/timers. Gate all REQ on `Power_Data_Valid && Battery_OK`; no auto-enable on reset (§06.5, §06.9). Risk: medium (hardware safety); verify first-power-on oscilloscope/multimeter check in §19.

4. **FIX (doc wins) — discard the study3 FSM & reserve arithmetic** from the new control path: no `Battery_CAPACITY_WH`, no `RESERVE_BASE_FRAC/LOW_FRAC`, no `HORIZON_MIN`, no seasonal forecaster, no Wh margin comparators. Replace with §13 exact boolean equations (§11, §13, §17). Risk: high conceptually (different algorithm), low practically (greenfield). Doc: §11, §13.

5. **ADD — PowerSource abstraction** (`include/power_source.h`, `src/simulated_power_source.cpp`, `src/live_power_source_stub.cpp`): interface `readAvailablePower_mW()`, `readBatteryStatus()`, `validatePowerData()`; `SimulatedPowerSource` accepts serial commands to set `Available_Power_mW`, `Battery_OK`, `Power_Data_Valid` (§10); `LivePowerSource` stub returns `valid = false` until §18 interface is agreed. Cleanly separable from control logic (§10, §18). Risk: low. Doc: §10, §18.

6. **ADD — ADC current monitoring + calibrated mV + filtering** (`src/current_monitor.cpp`): `analogReadMilliVolts()` on 32/33/34 (§08.2 — **never raw `analogRead()` counts**), moving average with configurable window, zero-offset correction, calibration hook using known reference currents (§08.4, §08.6), invalid/abnormal reading detection (§08.7); `I_mA = V_mV / 2` (§08). Risk: medium (ADC accuracy near 100 mV on P1/P3; ESP32 `analogReadMilliVolts` attenuation/calibration must be set for ~100 mV range, e.g. `ADC_0db` + `analogSetAttenuation` / eFuse calibration). Doc: §08.

7. **ADD — Power calculation + telemetry snapshot** (`src/telemetry.h`): per-load `P*_power_mW = nominal_V × I_mA` (3.3/5.0/15.0), `Total_consumed_power_mW`, `Remaining_usable_power_budget_mW = Available_Power_mW − Total_consumed_power_mW`, per-load disconnect reason, uptime, event history ring. Single `TelemetrySnapshot` struct shared by serial reporter and future dashboard (§04 of audit, §09, §15, §16). Risk: low.

8. **ADD — Priority decision, lockout isolation, shedding/restoration** (`src/priority_manager.cpp`):
   - Exact §13 equations with per-load `NOT LOCKx`, immediate REQ withdrawal on LOCK HIGH, other eligible loads continue (§12).
   - Shed order P3 → P2 → P1; restore order P1 → P2 → P3 (§14).
   - Req LOW when `Power_Data_Valid == 0`, `Battery_OK == 0`, or `avail < 174` (§11).
   - Lockout is **sticky**: FW only observes LOCK, never clears/overrides; no soft OCP/OVP/UVP tripping (§03, §05, §12).
   - Startup-disarmed (LOCK HIGH at boot) displayed separately from runtime lockout event with timestamp (§12 last paragraph).
   - Non-blocking `millis()` timers: 100 ms monitor, 500 ms serial display, 2000 ms restoration delay, 200 ms inter-load startup gap; restoration margin 5%. Fault shutdown, battery cutoff, invalid-data shutdown bypass restoration timers (§14).
   - Risk: medium-high (correctness of hysteresis/timers). Doc: §11–§14. Verify with §11/Phase 2 test vectors.

9. **ADD — Serial Monitor reporter + command parser** (`src/serial_reporter.cpp`): §15 table at 500 ms (available power, battery status, validity, operating mode, REQ, LOCK, ADC mV, currents, powers, total power, remaining budget, disconnect reasons, event history, uptime); distinguish REQ from confirmed current; commands for simulated inputs kept separate from auto mode and never bypass LOCK/battery protection (§07, §10, §15). Risk: low.

10. **ADD — §11 / Phase 2 test harness** (`test/test_priority/test_main.cpp` via PlatformIO Unit Testing native env, plus optional host Python serial driver): encode all 7 §11 vectors and the extra cases (avail=0, all-locked, multiple simultaneous locks, reset-does-not-auto-enable, LOCK HIGH at boot = STARTUP_DISARMED vs later = FAULT_LATCHED, ±10 mW oscillation around 728 for 10 s → no chatter). Risk: medium (hysteresis must not break §11 vectors — test basic decision logic independently before enabling hysteresis, per §17 last line). Doc: §11, §17.

11. **KEEP AS-IS — historical study3 sketches** (`esp32_full/esp32_full.ino`, `esp32_validation/esp32_validation.ino`, `compare_esp32.py`, `dump_reference.py`, `dump_3day.py`, Python studies). Do not modify; they belong to a separate validated model and provide no handoff functionality. Risk: none (quarantine by directory; exclude from PlatformIO `src/`).

### Three things the doc leaves open — must stay swappable

**(a) Live power-side interface (§18):** `readAvailablePower_mW()`, `readBatteryStatus()`, `validatePowerData()` behind a `PowerSource` abstract base with `SimulatedPowerSource` now and `LivePowerSource` stub later. No GPIOs assigned to power-side signals until agreed (§18); `LivePowerSource` reports `Power_Data_Valid = false` so all REQ stay LOW.

**(b) Hardware LOCK rearm is manual-only (§12):** SW101 / SW1 / SW201. FW must NEVER clear, mask, or override a latched LOCK (`digitalWrite(REQ, LOW)` whenever LOCK HIGH; no `setHardwareTrip(false)`-style API, unlike `esp32_full.ino:464`).

**(c) MATLAB-derived hysteresis / reservation constants (missing file):** keep all provisional tuning constants in a single clearly marked block in `config.h` with a comment stating **the handoff document is authoritative and these are provisional**; no fabricated MATLAB model. Provisional values are the §14 "Suggested initial configurable parameters": 100 ms, 500 ms, 2000 ms, 5%, 200 ms, plus ADC filter window = 16 (provisional, doc silent on window size).

### Open questions — STOP for approval / clarification

1. **5% restoration margin direction (§14):** should a shed load restore only when `avail >= threshold × 1.05` (restore-up margin), or is the 5% applied as a shed-down band `avail < threshold × 0.95`? §14 says "Apply recovery delays and hysteresis separately when restoring eligible loads" and "Restoration power margin 5%", which suggests restore-up = `threshold × 1.05`, but the doc does not state it explicitly. Proposed: restore-up `avail >= threshold + 5%` (i.e. 183 / 764 / 1542 mW), while shedding uses the exact §13 thresholds (174 / 728 / 1469 mW), so LOCK/battery/invalid shutdown remain immediate. **Confirm before Phase 2.**
2. **Build system:** confirm PlatformIO (`platform = espressif32`, `board = esp32dev`) as the target since none exists today; Phase 2 verification requires `pio run`.
3. **Disposition of `esp32_full/` and `esp32_validation/`:** proposed KEEP AS-IS (untouched historical harness) — confirm they should not be deleted or refactored.

**STOP — awaiting Phase 1 approval before any code edits.**
