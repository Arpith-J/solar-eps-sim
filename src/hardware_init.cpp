#include <Arduino.h>
#include "hardware_init.h"

void initLockoutInputs() {
  pinMode(P1_LOCK_PIN, INPUT);
  pinMode(P2_LOCK_PIN, INPUT);
  pinMode(P3_LOCK_PIN, INPUT);
}

bool sampleLockoutHigh(uint8_t loadIndex) {
  switch (loadIndex) {
    case 0: return digitalRead(P1_LOCK_PIN) == HIGH;
    case 1: return digitalRead(P2_LOCK_PIN) == HIGH;
    case 2: return digitalRead(P3_LOCK_PIN) == HIGH;
    default: return true;
  }
}

void initAdcInputs() {
  pinMode(P1_IS_PIN, INPUT);
  pinMode(P2_IS_PIN, INPUT);
  pinMode(P3_IS_PIN, INPUT);
}
