#include "startup_state.h"

StartupLockoutState classifyStartupLockout(bool lock1, bool lock2, bool lock3) {
  StartupLockoutState state{};
  state.lockHigh[0] = lock1;
  state.lockHigh[1] = lock2;
  state.lockHigh[2] = lock3;
  return state;
}
