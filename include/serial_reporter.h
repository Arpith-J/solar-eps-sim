#ifndef EPS_SERIAL_REPORTER_H
#define EPS_SERIAL_REPORTER_H

#include <stdint.h>
#include "telemetry.h"
#include "priority_manager.h"
#include "reporter_format.h"

class SerialReporter {
 public:
  SerialReporter(const TelemetrySnapshot* snapshot,
                 const PriorityManager* priorityManager);
  void tick(uint32_t nowMs);
  void printNow();

 private:
  const TelemetrySnapshot* snapshot_;
  const PriorityManager* manager_;
  uint32_t lastSerialMs_;
  char buffer_[REPORT_FORMAT_BUFFER_SIZE];
};

#endif
