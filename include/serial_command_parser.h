#ifndef EPS_SERIAL_COMMAND_PARSER_H
#define EPS_SERIAL_COMMAND_PARSER_H

#include <stddef.h>
#include <stdint.h>
#include "power_source.h"
#include "telemetry.h"

class Stream;

#define COMMAND_LINE_BUFFER_SIZE 128
#define COMMAND_RESPONSE_BUFFER_SIZE 192

class SerialCommandParser {
 public:
  SerialCommandParser(SimulatedPowerSource* simulatedSource,
                      EventRing* eventRing, bool simulatedEnabled);

  void feed(char c, char* response, size_t cap, bool& hasResponse);
  void execute(const char* line, char* response, size_t cap);
  void syncGates(uint32_t nowMs, bool batteryOk, bool powerDataValid,
                 const bool lockoutHigh[3]);
  bool effectiveReqOn(uint8_t load, bool priorityReq) const;
  bool manualActive(uint8_t load) const;
  bool manualReq(uint8_t load) const;
  void poll(Stream& stream, void (*onStatus)() = nullptr);

 private:
  SimulatedPowerSource* simulated_;
  EventRing* events_;
  bool simulatedEnabled_;
  char line_[COMMAND_LINE_BUFFER_SIZE];
  size_t lineLen_;
  bool overflow_;
  bool manualActive_[3];
  bool manualReq_[3];
  bool batteryOk_;
  bool powerDataValid_;
  bool lockoutHigh_[3];
};

#endif
