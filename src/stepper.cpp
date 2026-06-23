// src/stepper.cpp
#include "stepper.h"
#include "config.h"
#include <Arduino.h>

// Half-step sequence for 28BYJ-48
// Each byte: bit0=IN1, bit1=IN2, bit2=IN3, bit3=IN4
static const uint8_t SEQUENCE[8] = {
    0b0001,  // step 0: IN1
    0b0011,  // step 1: IN1+IN2
    0b0010,  // step 2: IN2
    0b0110,  // step 3: IN2+IN3
    0b0100,  // step 4: IN3
    0b1100,  // step 5: IN3+IN4
    0b1000,  // step 6: IN4
    0b1001,  // step 7: IN4+IN1
};

static int      _stepIndex  = 7;
static uint32_t _stepCount  = 0;
static uint32_t _delayUs    = 0;
static uint32_t _lastStepUs = 0;

static void applyPattern(uint8_t pattern) {
    digitalWrite(PIN_IN1, (pattern >> 0) & 1);
    digitalWrite(PIN_IN2, (pattern >> 1) & 1);
    digitalWrite(PIN_IN3, (pattern >> 2) & 1);
    digitalWrite(PIN_IN4, (pattern >> 3) & 1);
}

void stepperInit() {
    pinMode(PIN_IN1, OUTPUT);
    pinMode(PIN_IN2, OUTPUT);
    pinMode(PIN_IN3, OUTPUT);
    pinMode(PIN_IN4, OUTPUT);
    stepperStop();
}

bool stepperStep() {
    uint32_t now = micros();
    if (now - _lastStepUs < _delayUs) return false;
    _lastStepUs = now;
    _stepIndex  = (_stepIndex + 1) % 8;
    applyPattern(SEQUENCE[_stepIndex]);
    _stepCount++;
    return true;
}

bool stepperStepReverse() {
    uint32_t now = micros();
    if (now - _lastStepUs < _delayUs) return false;
    _lastStepUs = now;
    _stepIndex  = (_stepIndex + 7) % 8;
    applyPattern(SEQUENCE[_stepIndex]);
    // _stepCount is intentionally not incremented — it tracks calibration distance (forward steps only)
    return true;
}

void stepperSetDelay(uint32_t us) {
    _delayUs = us;
}

void stepperStop() {
    applyPattern(0x00);
}

void stepperResetCount() {
    _stepCount  = 0;
    _stepIndex  = 7;
    _lastStepUs = 0;
    _delayUs    = 0;
}

uint32_t stepperGetCount() {
    return _stepCount;
}

int stepperSequenceLength() {
    return 8;
}

uint8_t stepperSequencePattern(int index) {
    if (index < 0 || index >= 8) return 0;
    return SEQUENCE[index];
}

int stepperGetIndex() {
    return _stepIndex;
}
