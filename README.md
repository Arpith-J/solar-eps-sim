# Repository guide

## Active project — EPS priority-based load management firmware

The active firmware lives in `src/` with configuration in `include/config.h` and host
unit tests in `test/`. It is built with PlatformIO:

```
pio run -e esp32dev
pio test -e native
```

Authoritative requirements: `ESP32_Firmware_Requirements.pdf` (Tasks 1–13).
Board: ESP32 DevKit V1 – 30 Pin. Serial monitor: 115200 baud.

## Historical project — study3/study4 validation harness (DO NOT MODIFY)

`esp32_full/`, `esp32_validation/`, `compare_esp32.py`, `dump_reference.py`,
`dump_3day.py`, `study3_energy_budgeting.py`, `study4_fault_response.py`,
`reference_trace.csv`, `comparison_report.csv`, and `results/` belong to a separate,
already-validated solar EPS *energy-budgeting* simulation (500 Wh battery, 5-state
margin FSM, seasonal forecaster). They are quarantined and excluded from the
PlatformIO build via `build_src_filter`. Do not modify, delete, or carry their
constants into the priority-load firmware.

See `docs/AUDIT.md` for the forensic audit and reconciliation plan.
