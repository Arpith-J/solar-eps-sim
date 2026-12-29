#ifndef EPS_LOCK_INPUT_MAPPER_H
#define EPS_LOCK_INPUT_MAPPER_H

#include <stdint.h>

struct LockInputMapper {
  bool startupDisarmedState[3];
};

void lockInputMapperInit(LockInputMapper& mapper, const bool bootLockHigh[3]);
void lockInputMapperUpdate(LockInputMapper& mapper, const bool lockSample[3],
                           bool startupDisarmedOut[3], bool lockoutHighOut[3]);

#endif // EPS_LOCK_INPUT_MAPPER_H
