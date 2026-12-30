#include "loop_body.h"
#include "config.h"
#include "power_calc.h"
#include "startup_state.h"

void initLoopBody(LoopDeps& deps, const bool bootLockHigh[3]) {
  for (uint8_t i = 0; i < 3; i++) {
    if (deps.write_req_fn) deps.write_req_fn(i, false);
  }
  adcMonitorInit(*deps.adcMonitor);

  deps.telemetry->powerDataValid = deps.powerSource->validatePowerData();
  deps.telemetry->batteryOk = deps.powerSource->readBatteryStatus();
  deps.telemetry->availablePower_mW = deps.powerSource->readAvailablePower_mW();
  deps.telemetry->operatingMode = deriveOperatingMode(
      deps.telemetry->powerDataValid, deps.telemetry->batteryOk,
      deps.telemetry->availablePower_mW);
  deps.telemetry->uptimeMs = 0;
  deps.telemetry->eventHistory = &deps.manager->eventHistory();
  *deps.lastMonitorMs = 0;

  const StartupLockoutState startup =
      classifyStartupLockout(bootLockHigh[0], bootLockHigh[1], bootLockHigh[2]);
  for (uint8_t i = 0; i < 3; i++) {
    deps.telemetry->lockoutHigh[i] = startup.lockHigh[i];
    deps.telemetry->startupDisarmed[i] = startup.lockHigh[i];
    deps.telemetry->reqOn[i] = false;
    deps.telemetry->disconnectReason[i] = DisconnectReason::NONE;
    deps.telemetry->currentStatus[i] = CURRENT_OUT_OF_RANGE;
    deps.telemetry->currentValid[i] = false;
  }
  deps.manager->seedStartupLockout(0, startup.lockHigh);
  lockInputMapperInit(*deps.lockMapper, startup.lockHigh);
  if (deps.parser) {
    deps.parser->syncGates(0, deps.telemetry->batteryOk,
                           deps.telemetry->powerDataValid,
                           deps.telemetry->lockoutHigh);
  }
}

void runLoopTick(LoopDeps& deps) {
  const uint32_t now = deps.now_ms_fn();
  deps.telemetry->uptimeMs = now;
  if (deps.poll_parser_fn) deps.poll_parser_fn(deps.parser, now);

  if (timerElapsedMs(now, *deps.lastMonitorMs, POWER_MONITOR_INTERVAL_MS)) {
    deps.telemetry->powerDataValid = deps.powerSource->validatePowerData();
    deps.telemetry->batteryOk = deps.powerSource->readBatteryStatus();
    deps.telemetry->availablePower_mW = deps.powerSource->readAvailablePower_mW();
    deps.telemetry->operatingMode = deriveOperatingMode(
        deps.telemetry->powerDataValid, deps.telemetry->batteryOk,
        deps.telemetry->availablePower_mW);

    bool adcValid[3] = {false, false, false};
    for (uint8_t i = 0; i < 3; i++) {
      const float rawMV = deps.read_adc_fn ? deps.read_adc_fn(i) : 0.0f;
      const LoadAdcReading r = adcMonitorUpdate(*deps.adcMonitor, i, rawMV);
      deps.telemetry->adcMV[i] = r.adcMV;
      deps.telemetry->currentMA[i] = r.currentMA;
      deps.telemetry->currentValid[i] = r.valid;
      adcValid[i] = r.valid;
    }
    const PowerCalculation calc = calculateLoadPower(
        deps.telemetry->currentMA, deps.telemetry->availablePower_mW);
    for (uint8_t i = 0; i < 3; i++) {
      deps.telemetry->power_mW[i] = calc.loadPower_mW[i];
    }
    deps.telemetry->totalConsumedPower_mW = calc.totalPower_mW;
    deps.telemetry->remainingBudget_mW = calc.remainingBudget_mW;

    bool lockSample[3] = {false, false, false};
    for (uint8_t i = 0; i < 3; i++) {
      lockSample[i] = deps.read_lock_fn ? deps.read_lock_fn(i) : false;
    }
    bool startupDisarmed[3] = {false, false, false};
    bool mappedLockoutHigh[3] = {false, false, false};
    lockInputMapperUpdate(*deps.lockMapper, lockSample, startupDisarmed,
                          mappedLockoutHigh);
    for (uint8_t i = 0; i < 3; i++) {
      deps.telemetry->lockoutHigh[i] = lockSample[i];
      deps.telemetry->startupDisarmed[i] = startupDisarmed[i];
    }

    PriorityInput input{};
    input.now_ms = now;
    input.availablePower_mW = deps.telemetry->availablePower_mW;
    input.batteryOk = deps.telemetry->batteryOk;
    input.powerDataValid = deps.telemetry->powerDataValid;
    for (uint8_t i = 0; i < 3; i++) {
      input.lockoutHigh[i] = mappedLockoutHigh[i];
      input.startupDisarmed[i] = startupDisarmed[i];
    }
    const PriorityDecision decision = deps.manager->evaluate(input);
    if (deps.parser) {
      deps.parser->syncGates(now, deps.telemetry->batteryOk,
                             deps.telemetry->powerDataValid,
                             deps.telemetry->lockoutHigh);
    }
    deps.telemetry->operatingMode = decision.operatingMode;
    const float normalAdcMV[3] = {P1_NORMAL_ADC_MV, P2_NORMAL_ADC_MV,
                                  P3_NORMAL_ADC_MV};
    for (uint8_t i = 0; i < 3; i++) {
      deps.telemetry->reqOn[i] =
          deps.parser ? deps.parser->effectiveReqOn(i, decision.reqOn[i])
                      : decision.reqOn[i];
      deps.telemetry->disconnectReason[i] =
          (deps.parser && deps.parser->manualActive(i) &&
           deps.parser->manualReq(i))
              ? DisconnectReason::NONE
              : decision.disconnectReason[i];
      if (deps.write_req_fn) deps.write_req_fn(i, deps.telemetry->reqOn[i]);
      deps.telemetry->currentStatus[i] = adcValid[i]
          ? classifyCurrent(deps.telemetry->adcMV[i], deps.telemetry->reqOn[i],
                            normalAdcMV[i])
          : CURRENT_OUT_OF_RANGE;
      deps.telemetry->currentValid[i] =
          (deps.telemetry->currentStatus[i] == CURRENT_VALID);
    }
  }
  if (deps.tick_reporter_fn) deps.tick_reporter_fn(now);
}
