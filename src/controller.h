// src/controller.h
#pragma once
#include "input.h"
#include <stdint.h>

enum DeviceMode     { MODE_IDLE, MODE_CALIBRATION, MODE_RUNNING, MODE_PAUSED };
enum DevicePosition { POS_UNKNOWN, POS_OPEN, POS_CLOSED };
enum CalSubState    { CAL_WAIT, CAL_RUNNING, CAL_DONE };

void           controllerInit();
void           controllerUpdate();
DeviceMode     controllerGetMode();
DevicePosition controllerGetPosition();
uint32_t       controllerGetStepsDone();
CalSubState    controllerGetCalSubState();

// Exposed for testing only
void controllerHandleCommand(Command cmd);
void controllerTestReset();
void controllerTestSetTotalSteps(uint32_t steps);
void controllerTestSetPosition(DevicePosition pos);
void controllerTestSetCalibrated(bool calibrated);
