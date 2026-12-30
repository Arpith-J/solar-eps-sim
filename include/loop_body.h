#ifndef EPS_LOOP_BODY_H
#define EPS_LOOP_BODY_H

#include <stdint.h>
#include "power_source.h"
#include "priority_manager.h"
#include "telemetry.h"
#include "current_monitor.h"
#include "lock_input_mapper.h"
#include "serial_command_parser.h"

struct LoopDeps {
  PowerSource* powerSource;
  PriorityManager* manager;
  TelemetrySnapshot* telemetry;
  AdcMonitorState* adcMonitor;
  LockInputMapper* lockMapper;
  uint32_t* lastMonitorMs;
  SerialCommandParser* parser;
  uint32_t (*now_ms_fn)();
  float (*read_adc_fn)(uint8_t load);
  bool (*read_lock_fn)(uint8_t load);
  void (*write_req_fn)(uint8_t load, bool on);
  void (*poll_parser_fn)(SerialCommandParser* parser, uint32_t nowMs);
  void (*tick_reporter_fn)(uint32_t nowMs);
};

void initLoopBody(LoopDeps& deps, const bool bootLockHigh[3]);
void runLoopTick(LoopDeps& deps);

#endif // EPS_LOOP_BODY_H
