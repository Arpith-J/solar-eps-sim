#ifndef EPS_REPORTER_FORMAT_H
#define EPS_REPORTER_FORMAT_H

#include <stddef.h>
#include <stdint.h>
#include "telemetry.h"
#include "priority_manager.h"

#define REPORT_FORMAT_BUFFER_SIZE 2048

const char* operatingModeName(OperatingMode mode);
void formatDisconnectReason(char* out, size_t cap, DisconnectReason reason,
                            uint8_t load, int32_t availablePower_mW,
                            const RestoreTimerState& timer);
int formatTelemetryReport(char* out, size_t cap, const TelemetrySnapshot& snap,
                          const RestoreTimerState timers[3]);

#endif
