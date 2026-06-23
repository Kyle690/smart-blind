// src/controller.cpp
#include "controller.h"
#include "input.h"
#include "stepper.h"
#include "led.h"
#include "config.h"
#include <Arduino.h>

#ifndef NATIVE
#include <Preferences.h>
static Preferences _prefs;
#endif

// Run direction — internal only
enum RunDir { RUN_DIR_OPEN, RUN_DIR_CLOSE };

// --- State ---
static DeviceMode     _mode          = MODE_IDLE;
static DevicePosition _position      = POS_UNKNOWN;
static CalSubState    _calSub        = CAL_WAIT;
static uint32_t       _stepsDone     = 0;
static uint32_t       _totalSteps    = 0;
static bool           _calibrated    = false;
static bool           _returning     = false;
static RunDir         _runDir        = RUN_DIR_OPEN;
static uint32_t       _watchdogStart = 0;
static uint32_t       _lastStatus    = 0;

// --- NVS ---
static void saveToNVS() {
#ifndef NATIVE
    _prefs.begin("blind", false);
    _prefs.putUInt("total_steps", _totalSteps);
    _prefs.putUChar("position", (uint8_t)_position);
    _prefs.end();
#endif
}

static void loadFromNVS() {
#ifndef NATIVE
    _prefs.begin("blind", true);
    _totalSteps       = _prefs.getUInt("total_steps", 0);
    uint8_t p         = _prefs.getUChar("position", 0);
    _position         = (DevicePosition)p;
    _prefs.end();
#else
    _totalSteps = 0;
    _position   = POS_UNKNOWN;
#endif
    _calibrated = (_totalSteps > 0);
}

// --- String helpers ---
static const char* modeStr() {
    switch (_mode) {
        case MODE_IDLE:        return "IDLE";
        case MODE_CALIBRATION: return "CALIBRATION";
        case MODE_RUNNING:     return "RUNNING";
        case MODE_PAUSED:      return "PAUSED";
    }
    return "?";
}

static const char* posStr() {
    switch (_position) {
        case POS_UNKNOWN: return "UNKNOWN";
        case POS_OPEN:    return "OPEN";
        case POS_CLOSED:  return "CLOSED";
    }
    return "?";
}

static const char* calSubStr() {
    switch (_calSub) {
        case CAL_WAIT:    return "CAL_WAIT";
        case CAL_RUNNING: return "CAL_RUNNING";
        case CAL_DONE:    return "CAL_DONE";
    }
    return "?";
}

// --- Status print ---
static void printStatus() {
    Serial.print("[STATUS] mode=");
    if (_mode == MODE_CALIBRATION) {
        Serial.print("CALIBRATION(");
        Serial.print(calSubStr());
        Serial.print(")");
    } else {
        Serial.print(modeStr());
    }
    Serial.print(" position=");
    Serial.print(posStr());
    if (_mode == MODE_RUNNING || _mode == MODE_PAUSED) {
        Serial.print(" steps=");
        Serial.print(_stepsDone);
        Serial.print("/");
        Serial.print(_totalSteps);
    } else if (_mode == MODE_CALIBRATION && _calSub == CAL_RUNNING) {
        Serial.print(" steps=");
        Serial.print(stepperGetCount());
    } else {
        Serial.print(" steps=-");
    }
    Serial.println();
}

// --- Boot sequence ---
void controllerInit() {
    loadFromNVS();
    _mode   = MODE_IDLE;
    _calSub = CAL_WAIT;
    ledSetMode(_calibrated ? LED_OFF : LED_SLOW_BLINK);

    Serial.println("================================");
    Serial.println("  Smart Blind Controller v1.0  ");
    Serial.println("================================");
    Serial.print("[BOOT] Calibrated:  ");
    Serial.println(_calibrated ? "yes" : "no");
    if (_calibrated) {
        Serial.print("[BOOT] Total steps: ");
        Serial.println(_totalSteps);
    } else {
        Serial.println("[BOOT] (press reset button to calibrate)");
    }
    Serial.print("[BOOT] Position:    ");
    Serial.println(posStr());
    Serial.print("[BOOT] Mode:        ");
    Serial.println(modeStr());
    Serial.println("[BOOT] Ready.");
    Serial.println("================================");
}

// --- Pure state machine ---
void controllerHandleCommand(Command cmd) {
    if (cmd == CMD_NONE) return;

    if (cmd == CMD_STATUS) {
        printStatus();
        return;
    }

    // Reset watchdog on any non-status command while in calibration
    if (_mode == MODE_CALIBRATION) {
        _watchdogStart = millis();
    }

    switch (_mode) {
        case MODE_IDLE:
            if (cmd == CMD_RESET) {
                _mode          = MODE_CALIBRATION;
                _calSub        = CAL_WAIT;
                _watchdogStart = millis();
                stepperResetCount();
                ledSetMode(LED_FAST_BLINK);
                Serial.println("[CAL] Entered calibration mode");
            } else if (cmd == CMD_RUN) {
                if (_position == POS_UNKNOWN) {
                    Serial.println("[WARN] Cannot run — position unknown, calibrate first");
                } else {
                    _mode      = MODE_RUNNING;
                    _stepsDone = 0;
                    _returning = false;
                    _runDir    = (_position == POS_CLOSED) ? RUN_DIR_OPEN : RUN_DIR_CLOSE;
                    ledSetMode(LED_MEDIUM_BLINK);
                    if (_runDir == RUN_DIR_OPEN) {
                        Serial.print("[RUN] Opening blind (");
                    } else {
                        Serial.print("[RUN] Closing blind (");
                    }
                    Serial.print(_totalSteps);
                    Serial.println(" steps)");
                }
            }
            break;

        case MODE_CALIBRATION:
            switch (_calSub) {
                case CAL_WAIT:
                    if (cmd == CMD_RUN) {
                        _calSub = CAL_RUNNING;
                        ledSetMode(LED_SOLID);
#ifndef NATIVE
                        stepperSetDelay(MOTOR_STEP_MIN_DELAY_US);
#endif
                        Serial.println("[CAL] Motor started");
                    } else if (cmd == CMD_RESET) {
                        _mode = MODE_IDLE;
                        ledSetMode(_calibrated ? LED_OFF : LED_SLOW_BLINK);
                        Serial.println("[CAL] Aborted — returning to IDLE");
                    }
                    break;

                case CAL_RUNNING:
                    if (cmd == CMD_RUN) {
                        stepperStop();
                        _totalSteps = stepperGetCount();
                        _calibrated = (_totalSteps > 0);
                        _position   = POS_OPEN;
                        saveToNVS();
                        _calSub = CAL_DONE;
                        ledSetMode(LED_FAST_BLINK);
                        Serial.print("[CAL] Saved ");
                        Serial.print(_totalSteps);
                        Serial.println(" steps — position=OPEN");
                        Serial.println("[CAL] Calibration complete — press reset to exit");
                    }
                    break;

                case CAL_DONE:
                    if (cmd == CMD_RESET) {
                        _position = POS_OPEN;
                        _mode     = MODE_IDLE;
                        ledSetMode(_calibrated ? LED_OFF : LED_SLOW_BLINK);
                        Serial.println("[CAL] Exited calibration — mode=IDLE");
                    }
                    break;
            }
            break;

        case MODE_RUNNING:
            if (cmd == CMD_RUN) {
                stepperStop();
                _mode = MODE_PAUSED;
                ledSetMode(LED_SLOW_BLINK);
                Serial.print("[RUN] Paused at step ");
                Serial.println(_stepsDone);
            }
            break;

        case MODE_PAUSED:
            if (cmd == CMD_RUN) {
                _returning = true;
                _mode      = MODE_RUNNING;
                ledSetMode(LED_MEDIUM_BLINK);
                Serial.println("[RUN] Reversing to start");
            } else if (cmd == CMD_RESET) {
                _stepsDone     = 0;
                _returning     = false;
                _mode          = MODE_CALIBRATION;
                _calSub        = CAL_WAIT;
                _watchdogStart = millis();
                stepperResetCount();
                ledSetMode(LED_FAST_BLINK);
                Serial.println("[CAL] Entered calibration mode (from PAUSED)");
            }
            break;
    }
}

// --- Step delay ramp ---
#ifndef NATIVE
static uint32_t computeStepDelay(uint32_t stepsDone, uint32_t totalSteps) {
    const uint32_t ramp = MOTOR_RAMP_STEPS;
    const uint32_t minD = MOTOR_STEP_MIN_DELAY_US;
    const uint32_t maxD = MOTOR_STEP_MAX_DELAY_US;

    if (totalSteps < 2 * ramp)          return maxD;
    if (stepsDone < ramp)               return maxD - (maxD - minD) * stepsDone / ramp;
    if (stepsDone >= totalSteps - ramp) return maxD - (maxD - minD) * (totalSteps - stepsDone) / ramp;
    return minD;
}
#endif

// --- Motor tick ---
static void tickMotor() {
#ifndef NATIVE
    stepperSetDelay(computeStepDelay(_stepsDone, _totalSteps));
#endif
    bool stepped;
    if (!_returning) {
        stepped = (_runDir == RUN_DIR_OPEN) ? stepperStep() : stepperStepReverse();
        if (stepped) {
            _stepsDone++;
            if (_stepsDone >= _totalSteps) {
                stepperStop();
                _position = (_runDir == RUN_DIR_OPEN) ? POS_OPEN : POS_CLOSED;
                saveToNVS();
                _mode = MODE_IDLE;
                ledSetMode(LED_OFF);
                Serial.print("[RUN] Reached target — position=");
                Serial.println(posStr());
            }
        }
    } else {
        stepped = (_runDir == RUN_DIR_OPEN) ? stepperStepReverse() : stepperStep();
        if (stepped) {
            if (_stepsDone > 0) _stepsDone--;
            if (_stepsDone == 0) {
                stepperStop();
                _mode = MODE_IDLE;
                ledSetMode(_calibrated ? LED_OFF : LED_SLOW_BLINK);
                Serial.println("[RUN] Returned to start");
            }
        }
    }
}

// --- Watchdog ---
static void checkWatchdog() {
    if (_mode != MODE_CALIBRATION) return;
    if (millis() - _watchdogStart >= CAL_WATCHDOG_MS) {
        stepperStop();
        _mode = MODE_IDLE;
        ledSetMode(_calibrated ? LED_OFF : LED_SLOW_BLINK);
        Serial.println("[WARN] Calibration watchdog expired — returning to IDLE");
    }
}

// --- Status stream ---
static void streamStatus() {
    uint32_t now  = millis();
    bool     fast = (_mode == MODE_RUNNING) ||
                    (_mode == MODE_CALIBRATION && _calSub == CAL_RUNNING);
    uint32_t period = fast ? 250 : 500;
    if (now - _lastStatus >= period) {
        _lastStatus = now;
        printStatus();
    }
}

// --- Main update ---
void controllerUpdate() {
    inputUpdate();
    controllerHandleCommand(inputGetCommand());

    if (_mode == MODE_RUNNING) {
        tickMotor();
    }

    if (_mode == MODE_CALIBRATION && _calSub == CAL_RUNNING) {
        stepperStep();
    }

    checkWatchdog();
    ledUpdate();

#ifndef NATIVE
    streamStatus();
#endif
}

// --- Getters ---
DeviceMode     controllerGetMode()         { return _mode; }
DevicePosition controllerGetPosition()     { return _position; }
uint32_t       controllerGetStepsDone()    { return _stepsDone; }
CalSubState    controllerGetCalSubState()  { return _calSub; }

// --- Test helpers ---
void controllerTestReset() {
    _mode          = MODE_IDLE;
    _position      = POS_UNKNOWN;
    _calSub        = CAL_WAIT;
    _stepsDone     = 0;
    _totalSteps    = 0;
    _calibrated    = false;
    _returning     = false;
    _runDir        = RUN_DIR_OPEN;
    _watchdogStart = 0;
    _lastStatus    = 0;
    stepperResetCount();
    inputInit();
}

void controllerTestSetTotalSteps(uint32_t steps) { _totalSteps = steps; }
void controllerTestSetPosition(DevicePosition p)  { _position   = p; }
void controllerTestSetCalibrated(bool c)           { _calibrated = c; }
