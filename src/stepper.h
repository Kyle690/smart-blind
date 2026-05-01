// src/stepper.h
#pragma once
#include <stdint.h>

void     stepperInit();
void     stepperStep();
void     stepperStepReverse();
void     stepperStop();
void     stepperResetCount();
uint32_t stepperGetCount();

// Exposed for testing only
int     stepperSequenceLength();
uint8_t stepperSequencePattern(int index);
int     stepperGetIndex();

