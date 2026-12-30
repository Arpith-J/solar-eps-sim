#include "serial_command_parser.h"
#include "config.h"
#include <stdio.h>
#include <string.h>

static void copyResponse(char* out, size_t cap, const char* src) {
  if (!out || cap == 0) return;
  size_t i = 0;
  for (; src[i] != '\0' && i + 1 < cap; i++) out[i] = src[i];
  out[i] = '\0';
}

static bool equalsIgnoreCase(const char* token, size_t len, const char* literal) {
  size_t i = 0;
  for (; i < len && literal[i] != '\0'; i++) {
    char a = token[i];
    char b = literal[i];
    if (a >= 'A' && a <= 'Z') a = static_cast<char>(a - 'A' + 'a');
    if (b >= 'A' && b <= 'Z') b = static_cast<char>(b - 'A' + 'a');
    if (a != b) return false;
  }
  return i == len && literal[i] == '\0';
}

static bool parseStrictUint(const char* token, size_t len, uint32_t& value) {
  if (len == 0) return false;
  uint32_t acc = 0;
  for (size_t i = 0; i < len; i++) {
    if (token[i] < '0' || token[i] > '9') return false;
    const uint32_t digit = static_cast<uint32_t>(token[i] - '0');
    if (acc > (0xFFFFFFFFUL - digit) / 10U) return false;
    acc = acc * 10U + digit;
  }
  value = acc;
  return true;
}

SerialCommandParser::SerialCommandParser(SimulatedPowerSource* simulatedSource,
                                         EventRing* eventRing,
                                         bool simulatedEnabled)
    : simulated_(simulatedSource),
      events_(eventRing),
      simulatedEnabled_(simulatedEnabled),
      lineLen_(0),
      overflow_(false),
      manualActive_{false, false, false},
      manualReq_{false, false, false},
      batteryOk_(false),
      powerDataValid_(false),
      lockoutHigh_{false, false, false} {
  line_[0] = '\0';
}

void SerialCommandParser::feed(char c, char* response, size_t cap,
                               bool& hasResponse) {
  hasResponse = false;
  if (c == '\r') return;
  if (c == '\n') {
    if (overflow_) {
      copyResponse(response, cap, "ERR: command too long");
      hasResponse = true;
    } else if (lineLen_ > 0) {
      bool nonWhitespace = false;
      for (size_t j = 0; j < lineLen_; j++) {
        if (line_[j] != ' ' && line_[j] != '\t') {
          nonWhitespace = true;
          break;
        }
      }
      if (nonWhitespace) {
        execute(line_, response, cap);
        hasResponse = true;
      }
    }
    lineLen_ = 0;
    line_[0] = '\0';
    overflow_ = false;
    return;
  }
  if (overflow_) return;
  if (lineLen_ + 1 >= COMMAND_LINE_BUFFER_SIZE) {
    overflow_ = true;
    lineLen_ = 0;
    line_[0] = '\0';
    return;
  }
  line_[lineLen_++] = c;
  line_[lineLen_] = '\0';
}

void SerialCommandParser::syncGates(uint32_t nowMs, bool batteryOk,
                                    bool powerDataValid,
                                    const bool lockoutHigh[3]) {
  batteryOk_ = batteryOk;
  powerDataValid_ = powerDataValid;
  for (uint8_t i = 0; i < 3; i++) lockoutHigh_[i] = lockoutHigh[i];
  for (uint8_t i = 0; i < 3; i++) {
    if (!manualActive_[i]) continue;
    ManualClearReason reason = ManualClearReason::NONE;
    if (!batteryOk_ || !powerDataValid_) {
      reason = ManualClearReason::HARD_GATE;
    } else if (lockoutHigh_[i]) {
      reason = ManualClearReason::LOCKOUT;
    }
    if (reason == ManualClearReason::NONE) continue;
    manualActive_[i] = false;
    manualReq_[i] = false;
    if (events_) {
      eventRingPush(*events_, nowMs, LockoutEventType::MANUAL_CLEARED,
                    static_cast<LoadIndex>(i), SwitchingEvent::NONE, reason);
    }
  }
}

bool SerialCommandParser::effectiveReqOn(uint8_t load, bool priorityReq) const {
  if (load < 3 && manualActive_[load]) return manualReq_[load];
  return priorityReq;
}

bool SerialCommandParser::manualActive(uint8_t load) const {
  return (load < 3) ? manualActive_[load] : false;
}

bool SerialCommandParser::manualReq(uint8_t load) const {
  return (load < 3) ? manualReq_[load] : false;
}

void SerialCommandParser::execute(const char* line, char* response, size_t cap) {
  if (!line || !response || cap == 0) return;
  const char* trimmed = line;
  while (*trimmed == ' ' || *trimmed == '\t' || *trimmed == '\n' ||
         *trimmed == '\r') {
    trimmed++;
  }
  size_t len = strlen(trimmed);
  while (len > 0 && (trimmed[len - 1] == ' ' || trimmed[len - 1] == '\t' ||
                     trimmed[len - 1] == '\r' || trimmed[len - 1] == '\n')) {
    len--;
  }

  const char* tokens[4] = {nullptr, nullptr, nullptr, nullptr};
  size_t tokenLen[4] = {0, 0, 0, 0};
  uint8_t nTok = 0;
  size_t i = 0;
  while (i < len && nTok < 4) {
    while (i < len && (trimmed[i] == ' ' || trimmed[i] == '\t')) i++;
    if (i >= len) break;
    const size_t start = i;
    while (i < len && trimmed[i] != ' ' && trimmed[i] != '\t') i++;
    tokens[nTok] = trimmed + start;
    tokenLen[nTok] = i - start;
    nTok++;
  }
  if (nTok == 0) {
    copyResponse(response, cap, "ERR UNKNOWN COMMAND");
    return;
  }

  if (equalsIgnoreCase(tokens[0], tokenLen[0], "SET")) {
    if (!simulatedEnabled_ || !simulated_) {
      copyResponse(response, cap,
                   "ERR: simulated inputs disabled (USE_SIMULATED_POWER_SOURCE=0)");
      return;
    }
    if (nTok < 3) {
      copyResponse(response, cap, "ERR SET: expected SET POWER|BATT|VALID <value>");
      return;
    }
    if (equalsIgnoreCase(tokens[1], tokenLen[1], "POWER")) {
      uint32_t value = 0;
      if (!parseStrictUint(tokens[2], tokenLen[2], value) || value > 100000UL) {
        copyResponse(response, cap, "ERR SET POWER: out of range");
        return;
      }
      simulated_->setAvailablePower_mW(static_cast<int32_t>(value));
      snprintf(response, cap, "OK SET POWER %lu", static_cast<unsigned long>(value));
      return;
    }
    if (equalsIgnoreCase(tokens[1], tokenLen[1], "BATT")) {
      uint32_t value = 0;
      if (!parseStrictUint(tokens[2], tokenLen[2], value) || value > 1UL) {
        copyResponse(response, cap, "ERR SET BATT: expected 0 or 1");
        return;
      }
      simulated_->setBatteryStatus(value == 1UL);
      snprintf(response, cap, "OK SET BATT %lu", static_cast<unsigned long>(value));
      return;
    }
    if (equalsIgnoreCase(tokens[1], tokenLen[1], "VALID")) {
      uint32_t value = 0;
      if (!parseStrictUint(tokens[2], tokenLen[2], value) || value > 1UL) {
        copyResponse(response, cap, "ERR SET VALID: expected 0 or 1");
        return;
      }
      simulated_->setPowerDataValid(value == 1UL);
      snprintf(response, cap, "OK SET VALID %lu", static_cast<unsigned long>(value));
      return;
    }
    copyResponse(response, cap, "ERR SET: expected POWER|BATT|VALID");
    return;
  }

  if (equalsIgnoreCase(tokens[0], tokenLen[0], "MANUAL")) {
    if (nTok < 3) {
      copyResponse(response, cap, "ERR MANUAL: expected MANUAL P1|P2|P3 ON|OFF");
      return;
    }
    uint8_t load = 3;
    const char* loadName = nullptr;
    if (equalsIgnoreCase(tokens[1], tokenLen[1], "P1")) {
      load = 0;
      loadName = "P1";
    } else if (equalsIgnoreCase(tokens[1], tokenLen[1], "P2")) {
      load = 1;
      loadName = "P2";
    } else if (equalsIgnoreCase(tokens[1], tokenLen[1], "P3")) {
      load = 2;
      loadName = "P3";
    }
    if (!loadName) {
      copyResponse(response, cap, "ERR MANUAL: expected P1|P2|P3");
      return;
    }
    const bool on = equalsIgnoreCase(tokens[2], tokenLen[2], "ON");
    const bool off = equalsIgnoreCase(tokens[2], tokenLen[2], "OFF");
    if (!on && !off) {
      snprintf(response, cap, "ERR MANUAL %s: expected ON or OFF", loadName);
      return;
    }
    if (on) {
      if (lockoutHigh_[load]) {
        snprintf(response, cap,
                 "ERR MANUAL %s: hardware lockout (must rearm before manual ON)",
                 loadName);
        return;
      }
      if (!batteryOk_) {
        snprintf(response, cap,
                 "ERR MANUAL %s: battery cutoff (Battery_OK=0)", loadName);
        return;
      }
      manualActive_[load] = true;
      manualReq_[load] = true;
      snprintf(response, cap, "OK MANUAL %s ON", loadName);
      return;
    }
    manualActive_[load] = false;
    manualReq_[load] = false;
    snprintf(response, cap, "OK MANUAL %s OFF", loadName);
    return;
  }

  if (equalsIgnoreCase(tokens[0], tokenLen[0], "STATUS")) {
    copyResponse(response, cap, "OK STATUS");
    return;
  }

  if (equalsIgnoreCase(tokens[0], tokenLen[0], "HELP")) {
    copyResponse(response, cap,
                 "OK HELP\n"
                 "SET POWER <0..100000> | SET BATT <0|1> | SET VALID <0|1>\n"
                 "MANUAL P1|P2|P3 ON|OFF\n"
                 "STATUS | HELP | CLEAR");
    return;
  }

  if (equalsIgnoreCase(tokens[0], tokenLen[0], "CLEAR")) {
    if (!simulatedEnabled_) {
      copyResponse(response, cap,
                   "ERR CLEAR: simulated inputs disabled (USE_SIMULATED_POWER_SOURCE=0)");
      return;
    }
    if (!events_) {
      copyResponse(response, cap, "ERR CLEAR: event ring unavailable");
      return;
    }
    eventRingInit(*events_);
    copyResponse(response, cap, "OK CLEAR");
    return;
  }

  snprintf(response, cap, "ERR UNKNOWN COMMAND: %.*s",
           static_cast<int>(len > 40 ? 40 : len), trimmed);
}
