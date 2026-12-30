#include <Arduino.h>
#include <string.h>
#include "serial_reporter.h"
#include "serial_command_parser.h"
#include "config.h"

SerialReporter::SerialReporter(const TelemetrySnapshot* snapshot,
                               const PriorityManager* priorityManager)
    : snapshot_(snapshot), manager_(priorityManager), lastSerialMs_(0) {
  buffer_[0] = '\0';
}

void SerialReporter::tick(uint32_t nowMs) {
  if (static_cast<uint32_t>(nowMs - lastSerialMs_) <
      SERIAL_DISPLAY_INTERVAL_MS) {
    return;
  }
  lastSerialMs_ = nowMs;
  printNow();
}

void SerialReporter::printNow() {
  if (!snapshot_) return;
  RestoreTimerState timers[3] = {
      {false, 0, false, 0}, {false, 0, false, 0}, {false, 0, false, 0}
  };
  if (manager_) {
    for (uint8_t i = 0; i < 3; i++) timers[i] = manager_->restoreTimerState(i);
  }
  const int len = formatTelemetryReport(buffer_, sizeof(buffer_), *snapshot_,
                                        timers);
  if (len > 0) Serial.print(buffer_);
}

void SerialCommandParser::poll(Stream& stream, void (*onStatus)()) {
  while (stream.available() > 0) {
    const int byte = stream.read();
    if (byte < 0) break;
    char response[COMMAND_RESPONSE_BUFFER_SIZE];
    bool hasResponse = false;
    feed(static_cast<char>(byte), response, sizeof(response), hasResponse);
    if (hasResponse) {
      stream.println(response);
      if (onStatus && strcmp(response, "OK STATUS") == 0) onStatus();
    }
  }
}
