// src/calibration.h
#pragma once
#include "button.h"

enum CalState { CAL_IDLE, CAL_WAIT, CAL_RUNNING };

void      calibrationInit();
void      calibrationUpdate();
CalState  calibrationGetState();
bool      calibrationIsCalibrated();

// Exposed for testing only
void calibrationHandleEvent(ButtonEvent event);
void calibrationTestReset();
