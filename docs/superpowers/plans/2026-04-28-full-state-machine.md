# Smart Blind Full State Machine Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Replace the calibration-only state machine with a full device controller covering IDLE, CALIBRATION, RUNNING, and PAUSED modes, driven by an abstracted command layer that supports button and serial input (with BLE reserved for later).

**Architecture:** A new `input` module aggregates button and serial into a `Command` enum. A new `controller` module owns all device state (MODE + POSITION + calibration sub-state) and consumes Commands. The existing `calibration` module is deleted. `stepper`, `button`, and `led` modules are unchanged except stepper gains a reverse-step function.

**Tech Stack:** Arduino framework, ESP32-C3-DevKitC-02, PlatformIO, Arduino Preferences (NVS), Unity (native unit tests)

---

## File Map

| File | Change |
|------|--------|
| `src/config.h` | Add `LED_MEDIUM_BLINK_MS`, `CAL_WATCHDOG_MS` |
| `test/mocks/Arduino.h` | Add `SerialMock` struct |
| `src/stepper.h` | Add `stepperStepReverse()`, `stepperGetIndex()` |
| `src/stepper.cpp` | Implement `stepperStepReverse()`, `stepperGetIndex()` |
| `test/test_stepper/test_main.cpp` | Add reverse tests |
| `src/input.h` | New — `Command` enum, `inputInit/Update/GetCommand`, `parseSerialLine` |
| `src/input.cpp` | New — button + serial → Command |
| `test/test_input/test_main.cpp` | New — serial parsing + button mapping tests |
| `src/controller.h` | New — `DeviceMode`, `DevicePosition`, `CalSubState`, full API |
| `src/controller.cpp` | New — full state machine, NVS, serial output |
| `test/test_controller/test_main.cpp` | New — all state transition + watchdog tests |
| `src/calibration.h` | **Delete** |
| `src/calibration.cpp` | **Delete** |
| `test/test_calibration/` | **Delete** |
| `src/main.cpp` | Update — use input + controller |

---

## Task 1: Update config.h and Arduino mock

**Files:**
- Modify: `src/config.h`
- Modify: `test/mocks/Arduino.h`

- [ ] **Step 1: Add new constants to config.h**

Append to the bottom of `src/config.h`:

```cpp
// LED blink periods (ms)
#define LED_SLOW_BLINK_MS    1000
#define LED_FAST_BLINK_MS    200
#define LED_MEDIUM_BLINK_MS  500

// Calibration watchdog (5 minutes in ms)
#define CAL_WATCHDOG_MS  300000
```

(Replace the existing `LED_SLOW_BLINK_MS` and `LED_FAST_BLINK_MS` lines — add `LED_MEDIUM_BLINK_MS` and `CAL_WATCHDOG_MS` alongside them.)

Full updated file:

```cpp
// src/config.h
#pragma once

// Stepper coil pins (ULN2003 IN1–IN4)
#define PIN_IN1  0
#define PIN_IN2  1
#define PIN_IN3  2
#define PIN_IN4  3

// Button and LED
#define PIN_BUTTON  5
#define PIN_LED     6

// Button timing
#define DEBOUNCE_MS    50
#define LONG_PRESS_MS  2000

// Motor
#define MOTOR_STEP_DELAY_MS  2

// LED blink periods (ms)
#define LED_SLOW_BLINK_MS    1000
#define LED_FAST_BLINK_MS    200
#define LED_MEDIUM_BLINK_MS  500

// Calibration watchdog (5 minutes in ms)
#define CAL_WATCHDOG_MS  300000
```

- [ ] **Step 2: Add SerialMock to Arduino.h**

Replace `test/mocks/Arduino.h` entirely:

```cpp
// test/mocks/Arduino.h
#pragma once
#include <stdint.h>
#include <string.h>

// Defined in each test_main.cpp — shared across all compilation units in that test binary
extern uint32_t _mock_millis;
extern int      _mock_pin_state;

inline uint32_t millis()               { return _mock_millis; }
inline void     delay(uint32_t)        {}
inline void     digitalWrite(int, int) {}
inline int      digitalRead(int)       { return _mock_pin_state; }
inline void     pinMode(int, int)      {}

#define OUTPUT       1
#define INPUT        0
#define INPUT_PULLUP 2
#define HIGH         1
#define LOW          0

// Serial mock — all calls are no-ops; each TU gets its own static instance
struct _SerialMock {
    void begin(long) {}
    explicit operator bool() const { return true; }
    template<typename T> void print(T)   {}
    template<typename T> void println(T) {}
    void println() {}
    int  available() { return 0; }
};
static _SerialMock Serial;
```

- [ ] **Step 3: Verify existing tests still pass**

```bash
pio test -e native
```

Expected: 18 tests pass (test_stepper, test_button, test_calibration).

- [ ] **Step 4: Commit**

```bash
git add src/config.h test/mocks/Arduino.h
git commit -m "feat: add LED_MEDIUM_BLINK_MS, CAL_WATCHDOG_MS, Serial mock"
```

---

## Task 2: Extend stepper with reverse step

**Files:**
- Modify: `src/stepper.h`
- Modify: `src/stepper.cpp`
- Modify: `test/test_stepper/test_main.cpp`

- [ ] **Step 1: Write the failing tests**

Add to the bottom of `test/test_stepper/test_main.cpp` (before `int main`):

```cpp
void test_step_reverse_decrements_index() {
    stepperResetCount();        // index resets to 7
    stepperStep();              // index → 0
    TEST_ASSERT_EQUAL(0, stepperGetIndex());
    stepperStepReverse();       // index → 7
    TEST_ASSERT_EQUAL(7, stepperGetIndex());
}

void test_step_reverse_wraps_below_zero() {
    stepperResetCount();        // index = 7
    stepperStepReverse();       // index → 6 (7-1)
    TEST_ASSERT_EQUAL(6, stepperGetIndex());
}

void test_step_reverse_full_cycle_returns_to_start() {
    stepperResetCount();        // index = 7
    for (int i = 0; i < 8; i++) stepperStep();
    TEST_ASSERT_EQUAL(7, stepperGetIndex());  // back to 7 after 8 steps
    for (int i = 0; i < 8; i++) stepperStepReverse();
    TEST_ASSERT_EQUAL(7, stepperGetIndex());  // back to 7 after 8 reverse steps
}
```

Add the three new tests to `int main(...)`:

```cpp
int main(int argc, char **argv) {
    UNITY_BEGIN();
    RUN_TEST(test_half_step_sequence_has_eight_steps);
    RUN_TEST(test_step_zero_energises_only_in1);
    RUN_TEST(test_step_one_energises_in1_and_in2);
    RUN_TEST(test_step_four_energises_only_in3);
    RUN_TEST(test_step_counter_increments);
    RUN_TEST(test_reset_clears_count);
    RUN_TEST(test_step_reverse_decrements_index);
    RUN_TEST(test_step_reverse_wraps_below_zero);
    RUN_TEST(test_step_reverse_full_cycle_returns_to_start);
    return UNITY_END();
}
```

- [ ] **Step 2: Run tests to verify they fail**

```bash
pio test -e native -f test_stepper
```

Expected: FAIL — `stepperStepReverse` and `stepperGetIndex` not defined.

- [ ] **Step 3: Add declarations to stepper.h**

Replace `src/stepper.h`:

```cpp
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
```

- [ ] **Step 4: Implement in stepper.cpp**

Add after `stepperStep()`:

```cpp
void stepperStepReverse() {
    _stepIndex = (_stepIndex + 7) % 8;  // -1 mod 8, always positive
    applyPattern(SEQUENCE[_stepIndex]);
    delay(MOTOR_STEP_DELAY_MS);
}
```

Add after `stepperSequencePattern()`:

```cpp
int stepperGetIndex() {
    return _stepIndex;
}
```

- [ ] **Step 5: Run tests to verify they pass**

```bash
pio test -e native -f test_stepper
```

Expected: 9 tests PASS.

- [ ] **Step 6: Commit**

```bash
git add src/stepper.h src/stepper.cpp test/test_stepper/test_main.cpp
git commit -m "feat: add stepperStepReverse and stepperGetIndex"
```

---

## Task 3: Create input module

**Files:**
- Create: `src/input.h`
- Create: `src/input.cpp`
- Create: `test/test_input/test_main.cpp`

- [ ] **Step 1: Write the failing tests**

```cpp
// test/test_input/test_main.cpp
#include <Arduino.h>
#include <unity.h>
#include "../../src/config.h"
#include "../../src/input.h"

uint32_t _mock_millis    = 0;
int      _mock_pin_state = HIGH;

void setUp() {
    _mock_millis    = 0;
    _mock_pin_state = HIGH;
    inputInit();
}

void tearDown() {}

// --- parseSerialLine tests ---

void test_parse_short_returns_cmd_short() {
    TEST_ASSERT_EQUAL(CMD_SHORT, parseSerialLine("short"));
}

void test_parse_long_returns_cmd_long() {
    TEST_ASSERT_EQUAL(CMD_LONG, parseSerialLine("long"));
}

void test_parse_status_returns_cmd_status() {
    TEST_ASSERT_EQUAL(CMD_STATUS, parseSerialLine("status"));
}

void test_parse_unknown_returns_cmd_none() {
    TEST_ASSERT_EQUAL(CMD_NONE, parseSerialLine("blah"));
}

void test_parse_empty_returns_cmd_none() {
    TEST_ASSERT_EQUAL(CMD_NONE, parseSerialLine(""));
}

// --- Button → Command mapping ---

void test_button_short_press_produces_cmd_short() {
    _mock_pin_state = LOW;
    _mock_millis    = 0;
    inputUpdate();

    _mock_millis    = DEBOUNCE_MS + 1;
    inputUpdate();

    _mock_millis   += 100;
    _mock_pin_state = HIGH;
    inputUpdate();

    TEST_ASSERT_EQUAL(CMD_SHORT, inputGetCommand());
}

void test_button_long_press_produces_cmd_long() {
    _mock_pin_state = LOW;
    _mock_millis    = 0;
    inputUpdate();

    _mock_millis = DEBOUNCE_MS + 1;
    inputUpdate();

    _mock_millis = DEBOUNCE_MS + LONG_PRESS_MS + 1;
    inputUpdate();

    TEST_ASSERT_EQUAL(CMD_LONG, inputGetCommand());
}

void test_command_consumed_after_get() {
    _mock_pin_state = LOW;
    _mock_millis    = 0;
    inputUpdate();
    _mock_millis    = DEBOUNCE_MS + 1;
    inputUpdate();
    _mock_millis   += 100;
    _mock_pin_state = HIGH;
    inputUpdate();
    inputGetCommand();
    TEST_ASSERT_EQUAL(CMD_NONE, inputGetCommand());
}

int main(int argc, char **argv) {
    UNITY_BEGIN();
    RUN_TEST(test_parse_short_returns_cmd_short);
    RUN_TEST(test_parse_long_returns_cmd_long);
    RUN_TEST(test_parse_status_returns_cmd_status);
    RUN_TEST(test_parse_unknown_returns_cmd_none);
    RUN_TEST(test_parse_empty_returns_cmd_none);
    RUN_TEST(test_button_short_press_produces_cmd_short);
    RUN_TEST(test_button_long_press_produces_cmd_long);
    RUN_TEST(test_command_consumed_after_get);
    return UNITY_END();
}
```

- [ ] **Step 2: Run tests to verify they fail**

```bash
pio test -e native -f test_input
```

Expected: FAIL — `CMD_SHORT` not defined.

- [ ] **Step 3: Create src/input.h**

```cpp
// src/input.h
#pragma once

enum Command { CMD_NONE, CMD_SHORT, CMD_LONG, CMD_STATUS };

void    inputInit();
void    inputUpdate();
Command inputGetCommand();

// Exposed for testing only
Command parseSerialLine(const char* line);
```

- [ ] **Step 4: Create src/input.cpp**

```cpp
// src/input.cpp
#include "input.h"
#include "button.h"
#include "config.h"
#include <Arduino.h>
#include <string.h>

static Command _command = CMD_NONE;

void inputInit() {
    buttonInit();
    _command = CMD_NONE;
}

Command parseSerialLine(const char* line) {
    if (strcmp(line, "short")  == 0) return CMD_SHORT;
    if (strcmp(line, "long")   == 0) return CMD_LONG;
    if (strcmp(line, "status") == 0) return CMD_STATUS;
    return CMD_NONE;
}

void inputUpdate() {
    // Button
    buttonUpdate();
    ButtonEvent ev = buttonGetEvent();
    if (ev == BTN_SHORT) { _command = CMD_SHORT; return; }
    if (ev == BTN_LONG)  { _command = CMD_LONG;  return; }

    // Serial (hardware only)
#ifndef NATIVE
    if (Serial.available()) {
        String line = Serial.readStringUntil('\n');
        line.trim();
        Command c = parseSerialLine(line.c_str());
        if (c != CMD_NONE) _command = c;
    }
#endif
}

Command inputGetCommand() {
    Command c = _command;
    _command  = CMD_NONE;
    return c;
}
```

- [ ] **Step 5: Run tests to verify they pass**

```bash
pio test -e native -f test_input
```

Expected: 8 tests PASS.

- [ ] **Step 6: Commit**

```bash
git add src/input.h src/input.cpp test/test_input/test_main.cpp
git commit -m "feat: input module aggregating button and serial into Command"
```

---

## Task 4: Create controller module

**Files:**
- Create: `src/controller.h`
- Create: `src/controller.cpp`
- Create: `test/test_controller/test_main.cpp`

- [ ] **Step 1: Write the failing tests**

```cpp
// test/test_controller/test_main.cpp
#include <Arduino.h>
#include <unity.h>
#include "../../src/config.h"
#include "../../src/input.h"
#include "../../src/controller.h"

uint32_t _mock_millis    = 0;
int      _mock_pin_state = HIGH;

void setUp() {
    _mock_millis    = 0;
    _mock_pin_state = HIGH;
    controllerTestReset();
}

void tearDown() {}

// --- IDLE transitions ---

void test_initial_state_is_idle_pos_unknown() {
    TEST_ASSERT_EQUAL(MODE_IDLE,    controllerGetMode());
    TEST_ASSERT_EQUAL(POS_UNKNOWN,  controllerGetPosition());
}

void test_cmd_long_in_idle_enters_calibration() {
    controllerHandleCommand(CMD_LONG);
    TEST_ASSERT_EQUAL(MODE_CALIBRATION, controllerGetMode());
    TEST_ASSERT_EQUAL(CAL_WAIT,         controllerGetCalSubState());
}

void test_cmd_short_in_idle_with_unknown_pos_stays_idle() {
    controllerHandleCommand(CMD_SHORT);
    TEST_ASSERT_EQUAL(MODE_IDLE, controllerGetMode());
}

void test_cmd_short_in_idle_with_known_pos_enters_running() {
    controllerTestSetPosition(POS_CLOSED);
    controllerTestSetTotalSteps(100);
    controllerTestSetCalibrated(true);
    controllerHandleCommand(CMD_SHORT);
    TEST_ASSERT_EQUAL(MODE_RUNNING, controllerGetMode());
}

// --- Calibration transitions ---

void test_cmd_short_in_cal_wait_enters_cal_running() {
    controllerHandleCommand(CMD_LONG);
    controllerHandleCommand(CMD_SHORT);
    TEST_ASSERT_EQUAL(CAL_RUNNING, controllerGetCalSubState());
}

void test_cmd_long_in_cal_wait_aborts_to_idle() {
    controllerHandleCommand(CMD_LONG);   // IDLE → CAL_WAIT
    controllerHandleCommand(CMD_LONG);   // CAL_WAIT → IDLE
    TEST_ASSERT_EQUAL(MODE_IDLE, controllerGetMode());
}

void test_cmd_short_in_cal_running_enters_cal_done() {
    controllerHandleCommand(CMD_LONG);
    controllerHandleCommand(CMD_SHORT);  // → CAL_RUNNING
    controllerHandleCommand(CMD_SHORT);  // → CAL_DONE
    TEST_ASSERT_EQUAL(CAL_DONE, controllerGetCalSubState());
}

void test_cmd_long_in_cal_done_exits_to_idle_pos_open() {
    controllerHandleCommand(CMD_LONG);
    controllerHandleCommand(CMD_SHORT);
    controllerHandleCommand(CMD_SHORT);  // → CAL_DONE
    controllerHandleCommand(CMD_LONG);   // → IDLE
    TEST_ASSERT_EQUAL(MODE_IDLE, controllerGetMode());
    TEST_ASSERT_EQUAL(POS_OPEN,  controllerGetPosition());
}

void test_cmd_short_in_cal_done_restarts_to_cal_wait() {
    controllerHandleCommand(CMD_LONG);
    controllerHandleCommand(CMD_SHORT);
    controllerHandleCommand(CMD_SHORT);  // → CAL_DONE
    controllerHandleCommand(CMD_SHORT);  // → CAL_WAIT (redo)
    TEST_ASSERT_EQUAL(CAL_WAIT, controllerGetCalSubState());
}

// --- Running / Paused transitions ---

void test_cmd_short_in_running_enters_paused() {
    controllerTestSetPosition(POS_CLOSED);
    controllerTestSetTotalSteps(100);
    controllerTestSetCalibrated(true);
    controllerHandleCommand(CMD_SHORT);  // → RUNNING
    controllerHandleCommand(CMD_SHORT);  // → PAUSED
    TEST_ASSERT_EQUAL(MODE_PAUSED, controllerGetMode());
}

void test_cmd_short_in_paused_resumes_as_running() {
    controllerTestSetPosition(POS_CLOSED);
    controllerTestSetTotalSteps(100);
    controllerTestSetCalibrated(true);
    controllerHandleCommand(CMD_SHORT);  // → RUNNING
    controllerHandleCommand(CMD_SHORT);  // → PAUSED
    controllerHandleCommand(CMD_SHORT);  // → RUNNING (returning)
    TEST_ASSERT_EQUAL(MODE_RUNNING, controllerGetMode());
}

// --- Motor completion via controllerUpdate ---

void test_running_to_completion_flips_position_to_open() {
    controllerTestSetPosition(POS_CLOSED);
    controllerTestSetTotalSteps(3);
    controllerTestSetCalibrated(true);
    controllerHandleCommand(CMD_SHORT);  // → RUNNING

    controllerUpdate();  // step 1
    controllerUpdate();  // step 2
    controllerUpdate();  // step 3 → completion

    TEST_ASSERT_EQUAL(MODE_IDLE, controllerGetMode());
    TEST_ASSERT_EQUAL(POS_OPEN,  controllerGetPosition());
}

void test_running_to_completion_flips_position_to_closed() {
    controllerTestSetPosition(POS_OPEN);
    controllerTestSetTotalSteps(3);
    controllerTestSetCalibrated(true);
    controllerHandleCommand(CMD_SHORT);  // → RUNNING (close direction)

    controllerUpdate();
    controllerUpdate();
    controllerUpdate();

    TEST_ASSERT_EQUAL(MODE_IDLE,   controllerGetMode());
    TEST_ASSERT_EQUAL(POS_CLOSED,  controllerGetPosition());
}

void test_paused_then_returned_stays_at_original_position() {
    controllerTestSetPosition(POS_CLOSED);
    controllerTestSetTotalSteps(6);
    controllerTestSetCalibrated(true);
    controllerHandleCommand(CMD_SHORT);  // → RUNNING

    controllerUpdate();  // step 1
    controllerUpdate();  // step 2
    controllerUpdate();  // step 3

    controllerHandleCommand(CMD_SHORT);  // → PAUSED (at step 3)
    controllerHandleCommand(CMD_SHORT);  // → RUNNING (returning)

    controllerUpdate();  // step 2
    controllerUpdate();  // step 1
    controllerUpdate();  // step 0 → IDLE

    TEST_ASSERT_EQUAL(MODE_IDLE,   controllerGetMode());
    TEST_ASSERT_EQUAL(POS_CLOSED,  controllerGetPosition());  // unchanged
}

// --- Watchdog ---

void test_watchdog_expires_and_returns_to_idle() {
    controllerHandleCommand(CMD_LONG);  // → CALIBRATION
    TEST_ASSERT_EQUAL(MODE_CALIBRATION, controllerGetMode());

    _mock_millis = CAL_WATCHDOG_MS + 1;
    controllerUpdate();  // watchdog check fires

    TEST_ASSERT_EQUAL(MODE_IDLE, controllerGetMode());
}

void test_watchdog_resets_on_command() {
    controllerHandleCommand(CMD_LONG);  // → CALIBRATION, watchdog starts at millis()=0
    _mock_millis = CAL_WATCHDOG_MS - 100;
    controllerHandleCommand(CMD_SHORT); // any command resets watchdog

    _mock_millis = CAL_WATCHDOG_MS + 1; // past original start but not past reset time
    controllerUpdate();
    // Should still be in CALIBRATION (watchdog reset at CAL_WATCHDOG_MS-100)
    TEST_ASSERT_EQUAL(MODE_CALIBRATION, controllerGetMode());
}

int main(int argc, char **argv) {
    UNITY_BEGIN();
    RUN_TEST(test_initial_state_is_idle_pos_unknown);
    RUN_TEST(test_cmd_long_in_idle_enters_calibration);
    RUN_TEST(test_cmd_short_in_idle_with_unknown_pos_stays_idle);
    RUN_TEST(test_cmd_short_in_idle_with_known_pos_enters_running);
    RUN_TEST(test_cmd_short_in_cal_wait_enters_cal_running);
    RUN_TEST(test_cmd_long_in_cal_wait_aborts_to_idle);
    RUN_TEST(test_cmd_short_in_cal_running_enters_cal_done);
    RUN_TEST(test_cmd_long_in_cal_done_exits_to_idle_pos_open);
    RUN_TEST(test_cmd_short_in_cal_done_restarts_to_cal_wait);
    RUN_TEST(test_cmd_short_in_running_enters_paused);
    RUN_TEST(test_cmd_short_in_paused_resumes_as_running);
    RUN_TEST(test_running_to_completion_flips_position_to_open);
    RUN_TEST(test_running_to_completion_flips_position_to_closed);
    RUN_TEST(test_paused_then_returned_stays_at_original_position);
    RUN_TEST(test_watchdog_expires_and_returns_to_idle);
    RUN_TEST(test_watchdog_resets_on_command);
    return UNITY_END();
}
```

- [ ] **Step 2: Run tests to verify they fail**

```bash
pio test -e native -f test_controller
```

Expected: FAIL — `MODE_IDLE` not defined.

- [ ] **Step 3: Create src/controller.h**

```cpp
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
```

- [ ] **Step 4: Create src/controller.cpp**

```cpp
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
        Serial.println("[BOOT] (long-press button to calibrate)");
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

    // Reset watchdog on any command while in calibration
    if (_mode == MODE_CALIBRATION) {
        _watchdogStart = millis();
    }

    switch (_mode) {
        case MODE_IDLE:
            if (cmd == CMD_LONG) {
                _mode          = MODE_CALIBRATION;
                _calSub        = CAL_WAIT;
                _watchdogStart = millis();
                stepperResetCount();
                ledSetMode(LED_FAST_BLINK);
                Serial.println("[CAL] Entered calibration mode");
            } else if (cmd == CMD_SHORT) {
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
                    if (cmd == CMD_SHORT) {
                        _calSub = CAL_RUNNING;
                        ledSetMode(LED_SOLID);
                        Serial.println("[CAL] Motor started");
                    } else if (cmd == CMD_LONG) {
                        _mode = MODE_IDLE;
                        ledSetMode(_calibrated ? LED_OFF : LED_SLOW_BLINK);
                        Serial.println("[CAL] Aborted — returning to IDLE");
                    }
                    break;

                case CAL_RUNNING:
                    if (cmd == CMD_SHORT) {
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
                        Serial.println("[CAL] Calibration complete — long-press to exit or short-press to redo");
                    }
                    break;

                case CAL_DONE:
                    if (cmd == CMD_SHORT) {
                        _calSub = CAL_WAIT;
                        stepperResetCount();
                        ledSetMode(LED_FAST_BLINK);
                        Serial.println("[CAL] Restarting calibration");
                    } else if (cmd == CMD_LONG) {
                        _position = POS_OPEN;
                        _mode     = MODE_IDLE;
                        ledSetMode(_calibrated ? LED_OFF : LED_SLOW_BLINK);
                        Serial.println("[CAL] Exited calibration — mode=IDLE");
                    }
                    break;
            }
            break;

        case MODE_RUNNING:
            if (cmd == CMD_SHORT) {
                stepperStop();
                _mode = MODE_PAUSED;
                ledSetMode(LED_SLOW_BLINK);
                Serial.print("[RUN] Paused at step ");
                Serial.println(_stepsDone);
            }
            break;

        case MODE_PAUSED:
            if (cmd == CMD_SHORT) {
                _returning = true;
                _mode      = MODE_RUNNING;
                ledSetMode(LED_MEDIUM_BLINK);
                Serial.println("[RUN] Reversing to start");
            }
            break;
    }
}

// --- Motor tick ---
static void tickMotor() {
    if (!_returning) {
        (_runDir == RUN_DIR_OPEN) ? stepperStep() : stepperStepReverse();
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
    } else {
        (_runDir == RUN_DIR_OPEN) ? stepperStepReverse() : stepperStep();
        if (_stepsDone > 0) _stepsDone--;
        if (_stepsDone == 0) {
            stepperStop();
            _mode = MODE_IDLE;
            ledSetMode(_calibrated ? LED_OFF : LED_SLOW_BLINK);
            Serial.println("[RUN] Returned to start");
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
    buttonInit();
}

void controllerTestSetTotalSteps(uint32_t steps) { _totalSteps = steps; }
void controllerTestSetPosition(DevicePosition p)  { _position   = p; }
void controllerTestSetCalibrated(bool c)           { _calibrated = c; }
```

- [ ] **Step 5: Run tests to verify they pass**

```bash
pio test -e native -f test_controller
```

Expected: 16 tests PASS.

- [ ] **Step 6: Commit**

```bash
git add src/controller.h src/controller.cpp test/test_controller/test_main.cpp
git commit -m "feat: controller module with full state machine"
```

---

## Task 5: Remove calibration module and wire main.cpp

**Files:**
- Delete: `src/calibration.h`, `src/calibration.cpp`
- Delete: `test/test_calibration/` (entire directory)
- Modify: `src/main.cpp`

- [ ] **Step 1: Delete calibration files**

```bash
git rm src/calibration.h src/calibration.cpp
git rm -r test/test_calibration
```

- [ ] **Step 2: Replace main.cpp**

```cpp
// src/main.cpp
#include <Arduino.h>
#include "stepper.h"
#include "input.h"
#include "led.h"
#include "controller.h"

void setup() {
    Serial.begin(115200);
    while (!Serial) {}
    stepperInit();
    inputInit();
    ledInit();
    controllerInit();
}

void loop() {
    controllerUpdate();
}
```

- [ ] **Step 3: Build for ESP32-C3**

```bash
pio run -e esp32-c3-devkitc-02
```

Expected: `SUCCESS` — no errors.

- [ ] **Step 4: Run all native tests**

```bash
pio test -e native
```

Expected: test_stepper (9), test_input (8), test_controller (16) — 33 tests PASS. `test_calibration` no longer exists.

- [ ] **Step 5: Commit**

```bash
git add src/main.cpp
git commit -m "feat: wire controller into main, remove calibration module"
```

---

## Hardware Verification Checklist

Flash with `pio run -e esp32-c3-devkitc-02 --target upload`, open serial monitor at 115200 baud (`pio device monitor`), then verify:

- [ ] Boot sequence prints version, calibration status, position, mode
- [ ] Uncalibrated: LED slow-blinks; serial shows `[STATUS] mode=IDLE position=UNKNOWN`
- [ ] Long-press → LED fast-blinks; serial shows `[CAL] Entered calibration mode`
- [ ] Short-press → motor starts; LED solid; `[CAL] Motor started`; `steps=` counter climbs
- [ ] Short-press → motor stops; LED fast-blinks; `[CAL] Saved N steps — position=OPEN`
- [ ] Long-press → LED off; `[CAL] Exited calibration — mode=IDLE`
- [ ] Power cycle → boot shows calibrated=yes, correct step count, position=OPEN
- [ ] Short-press from IDLE → motor runs; `[RUN] Opening blind / Closing blind`; steps counter
- [ ] Short-press during run → motor stops; `[RUN] Paused at step N`
- [ ] Short-press while paused → motor reverses; steps count down; returns to IDLE
- [ ] Serial command `short` → same as button short-press
- [ ] Serial command `long` → same as button long-press
- [ ] Serial command `status` → immediate status print
- [ ] Calibration watchdog: enter CAL, leave idle 5 min → auto-returns to IDLE
