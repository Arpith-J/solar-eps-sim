#include "reporter_format.h"
#include "config.h"
#include <math.h>

static const int32_t kShedThreshold_mW[3] = {
    P1_AVAIL_THRESHOLD_MW, P2_AVAIL_THRESHOLD_MW, P3_AVAIL_THRESHOLD_MW
};
static const int32_t kRestoreThreshold_mW[3] = {
    P1_RESTORE_THRESHOLD_MW, P2_RESTORE_THRESHOLD_MW, P3_RESTORE_THRESHOLD_MW
};

static const char* kLoadLabel[3] = {"P1 (High)", "P2 (Medium)", "P3 (Low)"};
static const char* kShortLoadLabel[3] = {"P1", "P2", "P3"};

static const char* eventTypeName(LockoutEventType type) {
  switch (type) {
    case LockoutEventType::STARTUP_DISARMED: return "STARTUP_DISARMED";
    case LockoutEventType::FAULT_LATCHED: return "FAULT_LATCHED";
    case LockoutEventType::MANUAL_CLEARED: return "MANUAL_CLEARED";
    default: return "NONE";
  }
}

static const char* switchingName(SwitchingEvent sw) {
  switch (sw) {
    case SwitchingEvent::SHED: return "SHED";
    case SwitchingEvent::RESTORE: return "RESTORE";
    default: return "NONE";
  }
}

static const char* manualClearReasonName(ManualClearReason reason) {
  switch (reason) {
    case ManualClearReason::HARD_GATE: return "HARD_GATE";
    case ManualClearReason::LOCKOUT: return "LOCKOUT";
    default: return "NONE";
  }
}

const char* operatingModeName(OperatingMode mode) {
  switch (mode) {
    case OperatingMode::NORMAL: return "NORMAL";
    case OperatingMode::POWER_SHORTAGE_MODERATE: return "POWER_SHORTAGE_MODERATE";
    case OperatingMode::POWER_SHORTAGE_SEVERE: return "POWER_SHORTAGE_SEVERE";
    case OperatingMode::INSUFFICIENT_POWER: return "INSUFFICIENT_POWER";
    case OperatingMode::BATTERY_CUTOFF: return "BATTERY_CUTOFF";
    case OperatingMode::INVALID_POWER_DATA: return "INVALID_POWER_DATA";
    default: return "UNKNOWN";
  }
}

static void appendText(char* out, size_t& pos, size_t cap, const char* text) {
  if (!out || cap == 0) return;
  for (size_t i = 0; text[i] != '\0' && pos + 1 < cap; i++) {
    out[pos++] = text[i];
  }
}

static void appendPadded(char* out, size_t& pos, size_t cap, const char* text,
                         size_t width) {
  size_t len = 0;
  while (text[len] != '\0') len++;
  appendText(out, pos, cap, text);
  for (size_t i = len; i < width && pos + 1 < cap; i++) out[pos++] = ' ';
}

static void appendUint(char* out, size_t& pos, size_t cap, uint32_t value,
                       uint8_t minDigits = 1) {
  char rev[12];
  uint8_t rlen = 0;
  do {
    rev[rlen++] = static_cast<char>('0' + (value % 10U));
    value /= 10U;
  } while (value > 0U);
  for (uint8_t i = rlen; i < minDigits && pos + 1 < cap; i++) out[pos++] = '0';
  for (int i = static_cast<int>(rlen) - 1; i >= 0 && pos + 1 < cap; i--) {
    out[pos++] = rev[i];
  }
}

static void appendFixed(char* out, size_t& pos, size_t cap, float value,
                        uint8_t decimals, uint8_t width) {
  int32_t scale = 1;
  for (uint8_t i = 0; i < decimals; i++) scale *= 10;
  const bool neg = value < 0.0f;
  const float absVal = neg ? -value : value;
  int64_t scaled = static_cast<int64_t>(absVal * static_cast<float>(scale) + 0.5f);
  char rev[24];
  uint8_t rlen = 0;
  for (uint8_t i = 0; i < decimals; i++) {
    rev[rlen++] = static_cast<char>('0' + (scaled % 10));
    scaled /= 10;
  }
  if (decimals > 0) rev[rlen++] = '.';
  do {
    rev[rlen++] = static_cast<char>('0' + (scaled % 10));
    scaled /= 10;
  } while (scaled > 0);
  if (neg) rev[rlen++] = '-';
  for (uint8_t i = rlen; i < width && pos + 1 < cap; i++) out[pos++] = ' ';
  for (int i = static_cast<int>(rlen) - 1; i >= 0 && pos + 1 < cap; i--) {
    out[pos++] = rev[i];
  }
}

void formatDisconnectReason(char* out, size_t cap, DisconnectReason reason,
                            uint8_t load, int32_t availablePower_mW,
                            const RestoreTimerState& timer) {
  if (!out || cap == 0) return;
  size_t pos = 0;
  out[0] = '\0';
  const uint8_t idx = (load < 3) ? load : 0U;
  switch (reason) {
    case DisconnectReason::NONE:
      appendText(out, pos, cap, "OK");
      break;
    case DisconnectReason::INVALID_DATA:
      appendText(out, pos, cap, "INVALID_DATA");
      break;
    case DisconnectReason::BATTERY_CUTOFF:
      appendText(out, pos, cap, "BATTERY_CUTOFF");
      break;
    case DisconnectReason::LOCKOUT:
      appendText(out, pos, cap, "LOCKOUT (rearm required)");
      break;
    case DisconnectReason::STARTUP_DISARMED:
      appendText(out, pos, cap, "STARTUP_DISARMED (rearm required)");
      break;
    case DisconnectReason::POWER_SHORTAGE:
      appendText(out, pos, cap, "POWER_SHORTAGE");
      if (timer.holdActive) {
        appendText(out, pos, cap, " (restore hold ");
        appendFixed(out, pos, cap,
                    static_cast<float>(timer.holdRemainingMs) / 1000.0f, 1, 0);
        appendText(out, pos, cap, "s / ");
        appendUint(out, pos, cap, timer.holdRemainingMs);
        appendText(out, pos, cap, "ms remaining)");
      } else if (availablePower_mW < kShedThreshold_mW[idx]) {
        appendText(out, pos, cap, " (avail < ");
        appendUint(out, pos, cap,
                   static_cast<uint32_t>(kShedThreshold_mW[idx]));
        appendText(out, pos, cap, "mW)");
      } else if (availablePower_mW < kRestoreThreshold_mW[idx]) {
        appendText(out, pos, cap, " (below restore margin ");
        appendUint(out, pos, cap,
                   static_cast<uint32_t>(kRestoreThreshold_mW[idx]));
        appendText(out, pos, cap, "mW)");
      } else if (timer.gapActive) {
        appendText(out, pos, cap, " (gap ");
        appendUint(out, pos, cap, timer.gapRemainingMs);
        appendText(out, pos, cap, "ms remaining)");
      }
      break;
    default:
      appendText(out, pos, cap, "UNKNOWN");
      break;
  }
  if (pos < cap) out[pos] = '\0';
}

int formatTelemetryReport(char* out, size_t cap, const TelemetrySnapshot& snap,
                          const RestoreTimerState timers[3]) {
  if (!out || cap == 0) return 0;
  size_t pos = 0;
  out[0] = '\0';

  appendText(out, pos, cap, "PRIORITY-BASED LOAD MANAGEMENT SYSTEM\n");
  appendText(out, pos, cap, "Available power: ");
  appendFixed(out, pos, cap, static_cast<float>(snap.availablePower_mW) / 1000.0f,
              3, 0);
  appendText(out, pos, cap, " W   Battery: ");
  appendText(out, pos, cap, snap.batteryOk ? "HEALTHY" : "CUTOFF");
  appendText(out, pos, cap, "   Power data: ");
  appendText(out, pos, cap, snap.powerDataValid ? "VALID" : "INVALID");
  appendText(out, pos, cap, "   Mode: ");
  appendText(out, pos, cap, operatingModeName(snap.operatingMode));
  appendText(out, pos, cap, "\n\n");

  appendPadded(out, pos, cap, "Load", 11);
  for (uint8_t i = 0; i < 3; i++) appendPadded(out, pos, cap, kLoadLabel[i], 18);
  appendText(out, pos, cap, "\n");

  appendPadded(out, pos, cap, "Voltage", 11);
  appendPadded(out, pos, cap, "3.3 V", 18);
  appendPadded(out, pos, cap, "5.0 V", 18);
  appendPadded(out, pos, cap, "15.0 V", 18);
  appendText(out, pos, cap, "\n");

  appendPadded(out, pos, cap, "ADC mV", 11);
  for (uint8_t i = 0; i < 3; i++) {
    char field[24];
    size_t fpos = 0;
    field[0] = '\0';
    if (isfinite(snap.adcMV[i])) {
      appendFixed(field, fpos, sizeof(field), snap.adcMV[i], 2, 7);
      appendText(field, fpos, sizeof(field), " mV");
    } else {
      appendText(field, fpos, sizeof(field), "INVALID");
    }
    if (fpos < sizeof(field)) field[fpos] = '\0';
    appendPadded(out, pos, cap, field, 18);
  }
  appendText(out, pos, cap, "\n");

  appendPadded(out, pos, cap, "Request", 11);
  for (uint8_t i = 0; i < 3; i++) {
    appendPadded(out, pos, cap, snap.reqOn[i] ? "ON" : "OFF", 18);
  }
  appendText(out, pos, cap, "\n");

  appendPadded(out, pos, cap, "Current", 11);
  for (uint8_t i = 0; i < 3; i++) {
    char field[24];
    size_t fpos = 0;
    field[0] = '\0';
    appendFixed(field, fpos, sizeof(field), snap.currentMA[i], 2, 7);
    appendText(field, fpos, sizeof(field), " mA");
    if (fpos < sizeof(field)) field[fpos] = '\0';
    appendPadded(out, pos, cap, field, 18);
  }
  appendText(out, pos, cap, "\n");

  appendPadded(out, pos, cap, "Power", 11);
  for (uint8_t i = 0; i < 3; i++) {
    char field[24];
    size_t fpos = 0;
    field[0] = '\0';
    appendFixed(field, fpos, sizeof(field), snap.power_mW[i] / 1000.0f, 3, 7);
    appendText(field, fpos, sizeof(field), " W");
    if (fpos < sizeof(field)) field[fpos] = '\0';
    appendPadded(out, pos, cap, field, 18);
  }
  appendText(out, pos, cap, "\n");

  appendPadded(out, pos, cap, "Lockout", 11);
  for (uint8_t i = 0; i < 3; i++) {
    appendPadded(out, pos, cap, snap.lockoutHigh[i] ? "YES" : "NO", 18);
  }
  appendText(out, pos, cap, "\n");

  appendPadded(out, pos, cap, "Reason", 11);
  for (uint8_t i = 0; i < 3; i++) {
    char reason[96];
    size_t rpos = 0;
    reason[0] = '\0';
    RestoreTimerState state{false, 0, false, 0};
    if (timers) state = timers[i];
    formatDisconnectReason(reason, sizeof(reason), snap.disconnectReason[i], i,
                           snap.availablePower_mW, state);
    while (reason[rpos] != '\0') rpos++;
    appendPadded(out, pos, cap, reason, 15);
    if (i < 2) appendText(out, pos, cap, "   ");
  }
  appendText(out, pos, cap, "\n\n");

  appendText(out, pos, cap, "Total load power: ");
  appendFixed(out, pos, cap, snap.totalConsumedPower_mW / 1000.0f, 3, 0);
  appendText(out, pos, cap, " W   Remaining budget: ");
  appendFixed(out, pos, cap, snap.remainingBudget_mW / 1000.0f, 3, 0);
  appendText(out, pos, cap, " W");
  if (snap.remainingBudget_mW < 0.0f) appendText(out, pos, cap, " (deficit)");
  appendText(out, pos, cap, "\n");

  const uint32_t totalSeconds = snap.uptimeMs / 1000U;
  const uint32_t hours = totalSeconds / 3600U;
  const uint32_t minutes = (totalSeconds / 60U) % 60U;
  const uint32_t seconds = totalSeconds % 60U;
  appendText(out, pos, cap, "Uptime: ");
  appendUint(out, pos, cap, hours);
  appendText(out, pos, cap, ":");
  appendUint(out, pos, cap, minutes, 2);
  appendText(out, pos, cap, ":");
  appendUint(out, pos, cap, seconds, 2);
  appendText(out, pos, cap, "\n\n");

  const EventRing* ring = snap.eventHistory;
  appendText(out, pos, cap, "Event history:");
  if (ring && ring->count > 0) {
    appendText(out, pos, cap, "\n");
    const uint8_t count = (ring->count < EVENT_RING_CAPACITY)
                              ? ring->count : EVENT_RING_CAPACITY;
    for (uint8_t k = 0; k < count; k++) {
      const uint8_t idx = static_cast<uint8_t>(
          (ring->head + EVENT_RING_CAPACITY - count + k) % EVENT_RING_CAPACITY);
      const EventRecord& rec = ring->records[idx];
      const uint8_t load = (static_cast<uint8_t>(rec.load) < 3)
                               ? static_cast<uint8_t>(rec.load) : 0U;
      appendText(out, pos, cap, "  ");
      appendUint(out, pos, cap, rec.timestampMs);
      appendText(out, pos, cap, "ms ");
      appendText(out, pos, cap, kShortLoadLabel[load]);
      appendText(out, pos, cap, " ");
      appendText(out, pos, cap, eventTypeName(rec.type));
      appendText(out, pos, cap, " ");
      appendText(out, pos, cap, switchingName(rec.switching));
      if (rec.type == LockoutEventType::MANUAL_CLEARED) {
        appendText(out, pos, cap, " ");
        appendText(out, pos, cap, manualClearReasonName(rec.manualClearReason));
      }
      appendText(out, pos, cap, "\n");
    }
  } else {
    appendText(out, pos, cap, " (none)\n");
  }

  if (pos < cap) out[pos] = '\0';
  return static_cast<int>(pos);
}
