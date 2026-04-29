// src/calibration.cpp
#include "calibration.h"
#include "stepper.h"
#include "led.h"
#include "button.h"
#include "config.h"
#include <Arduino.h>

#ifndef NATIVE
#include <Preferences.h>
static Preferences _prefs;
#endif

static CalState _state      = CAL_IDLE;
static bool     _calibrated = false;

static void saveSteps(uint32_t steps) {
#ifndef NATIVE
    _prefs.begin("blind", false);
    _prefs.putUInt("total_steps", steps);
    _prefs.end();
#endif
    _calibrated = (steps > 0);
}

static uint32_t loadSteps() {
#ifndef NATIVE
    _prefs.begin("blind", true);
    uint32_t s = _prefs.getUInt("total_steps", 0);
    _prefs.end();
    return s;
#else
    return 0;
#endif
}

void calibrationInit() {
    uint32_t saved = loadSteps();
    _calibrated    = (saved > 0);
    _state         = CAL_IDLE;
    ledSetMode(_calibrated ? LED_OFF : LED_SLOW_BLINK);
#ifndef NATIVE
    if (_calibrated) {
        Serial.print("[CAL] Calibrated, total steps: ");
        Serial.println(saved);
    } else {
        Serial.println("[CAL] Not calibrated");
    }
#endif
}

void calibrationHandleEvent(ButtonEvent event) {
    switch (_state) {
        case CAL_IDLE:
            if (event == BTN_LONG) {
                _state = CAL_WAIT;
                stepperResetCount();
                ledSetMode(LED_FAST_BLINK);
#ifndef NATIVE
                Serial.println("[CAL] Entered calibration mode — set blind to CLOSED then short-press");
#endif
            }
            break;

        case CAL_WAIT:
            if (event == BTN_SHORT) {
                _state = CAL_RUNNING;
                ledSetMode(LED_SOLID);
#ifndef NATIVE
                Serial.println("[CAL] Motor running — open blinds then short-press to save");
#endif
            } else if (event == BTN_LONG) {
                _state = CAL_IDLE;
                ledSetMode(_calibrated ? LED_OFF : LED_SLOW_BLINK);
#ifndef NATIVE
                Serial.println("[CAL] Aborted (CAL_WAIT)");
#endif
            }
            break;

        case CAL_RUNNING:
            if (event == BTN_SHORT) {
                stepperStop();
                uint32_t steps = stepperGetCount();
                saveSteps(steps);
                _state = CAL_IDLE;
                ledSetMode(LED_OFF);
#ifndef NATIVE
                Serial.print("[CAL] Saved total steps: ");
                Serial.println(steps);
#endif
            } else if (event == BTN_LONG) {
                stepperStop();
                _state = CAL_IDLE;
                ledSetMode(_calibrated ? LED_OFF : LED_SLOW_BLINK);
#ifndef NATIVE
                Serial.println("[CAL] Aborted (CAL_RUNNING) — steps discarded");
#endif
            }
            break;
    }
}

void calibrationUpdate() {
    buttonUpdate();
    ButtonEvent event = buttonGetEvent();
    calibrationHandleEvent(event);

    if (_state == CAL_RUNNING) {
        stepperStep();
    }

    ledUpdate();

#ifndef NATIVE
    static uint32_t _lastStatus = 0;
    uint32_t now = millis();
    if (now - _lastStatus >= 500) {
        _lastStatus = now;
        const char* stateStr = (_state == CAL_IDLE)    ? "IDLE"
                             : (_state == CAL_WAIT)    ? "CAL_WAIT"
                                                       : "CAL_RUNNING";
        Serial.print("[STATUS] state=");
        Serial.print(stateStr);
        Serial.print(" calibrated=");
        Serial.print(_calibrated ? "yes" : "no");
        if (_state == CAL_RUNNING) {
            Serial.print(" steps=");
            Serial.print(stepperGetCount());
        }
        Serial.println();
    }
#endif
}

CalState calibrationGetState() {
    return _state;
}

bool calibrationIsCalibrated() {
    return _calibrated;
}

void calibrationTestReset() {
    _state      = CAL_IDLE;
    _calibrated = false;
    stepperResetCount();
}