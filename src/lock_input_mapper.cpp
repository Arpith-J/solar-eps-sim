#include "lock_input_mapper.h"

void lockInputMapperInit(LockInputMapper& mapper, const bool bootLockHigh[3]) {
  for (uint8_t i = 0; i < 3; i++) {
    mapper.startupDisarmedState[i] = bootLockHigh[i];
  }
}

void lockInputMapperUpdate(LockInputMapper& mapper, const bool lockSample[3],
                           bool startupDisarmedOut[3], bool lockoutHighOut[3]) {
  for (uint8_t i = 0; i < 3; i++) {
    if (mapper.startupDisarmedState[i] && !lockSample[i]) {
      mapper.startupDisarmedState[i] = false;
    }
    startupDisarmedOut[i] = mapper.startupDisarmedState[i];
    lockoutHighOut[i] = lockSample[i] && !mapper.startupDisarmedState[i];
  }
}
