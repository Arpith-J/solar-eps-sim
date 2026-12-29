#ifndef EPS_STARTUP_STATE_H
#define EPS_STARTUP_STATE_H

#include <stdint.h>

struct StartupLockoutState {
  bool lockHigh[3];
};

StartupLockoutState classifyStartupLockout(bool lock1, bool lock2, bool lock3);

#endif // EPS_STARTUP_STATE_H
