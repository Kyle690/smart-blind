# Reset Button Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Introduce a dedicated RESET button for calibration, replacing long-press gestures, by refactoring the button module to a struct-based two-instance API and updating the input and controller layers.

**Architecture:** Three sequential tasks — (1) refactor button module to struct API and simplify to short-press only, (2) update input to drive two button instances and rename commands, (3) update controller to use CMD_RUN/CMD_RESET and handle PAUSED→CAL. Each task leaves all tests green before the next begins.

**Tech Stack:** Arduino/ESP32-C3, PlatformIO, Unity (native tests)

---

## File Map

| File | Change |
|------|--------|
| `test/mocks/Arduino.h` | `_mock_pin_state` → `_mock_pin_states[32]` array |
| `src/button.h` | Struct-based API; remove `BTN_LONG` |
| `src/button.cpp` | Implement struct API; remove long-press state |
| `test/test_button/test_main.cpp` | New struct API; pin-indexed mock; drop long-press tests |
| `src/input.h` | Remove `CMD_LONG`; rename `CMD_SHORT`→`CMD_RUN`; add `CMD_RESET` |
| `src/input.cpp` | Two `ButtonHandle` instances; updated serial commands |
| `test/test_input/test_main.cpp` | Two buttons; new command names |
| `src/controller.cpp` | `CMD_SHORT`→`CMD_RUN`, `CMD_LONG`→`CMD_RESET`; PAUSED→CAL; boot msg |
| `test/test_controller/test_main.cpp` | Rename commands; add PAUSED→CAL and RUNNING+RESET tests |

---

## Task 1: Refactor button module to struct-based API

**Files:**
- Modify: `test/mocks/Arduino.h`
- Modify: `src/button.h`
- Modify: `src/button.cpp`
- Modify: `test/test_button/test_main.cpp`

- [ ] **Step 1: Replace test/mocks/Arduino.h**

Replace the file in full:

```cpp
// test/mocks/Arduino.h
#pragma once
#include <stdint.h>
#include <string.h>

extern uint32_t _mock_millis;
extern int      _mock_pin_states[32];

inline uint32_t millis()                 { return _mock_millis; }
inline void     delay(uint32_t)          {}
inline void     digitalWrite(int, int)   {}
inline int      digitalRead(int pin)     { return _mock_pin_states[pin]; }
inline void     pinMode(int, int)        {}

#define OUTPUT       1
#define INPUT        0
#define INPUT_PULLUP 2
#define HIGH         1
#define LOW          0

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

- [ ] **Step 2: Replace test/test_button/test_main.cpp**

Remove long-press tests; adopt struct API; use `RUN_BUTTON` pin for the handle under test:

```cpp
// test/test_button/test_main.cpp
#include <Arduino.h>
#include <unity.h>
#include "../../src/config.h"
#include "../../src/button.h"

uint32_t _mock_millis        = 0;
int      _mock_pin_states[32] = {};

static ButtonHandle _btn;

void setUp() {
    _mock_millis = 0;
    for (int i = 0; i < 32; i++) _mock_pin_states[i] = HIGH;
    buttonInit(&_btn, RUN_BUTTON);
}

void tearDown() {}

void test_no_event_when_idle() {
    buttonUpdate(&_btn);
    TEST_ASSERT_EQUAL(BTN_NONE, buttonGetEvent(&_btn));
}

void test_short_press_detected_on_release() {
    _mock_pin_states[RUN_BUTTON] = LOW;
    _mock_millis = 0;
    buttonUpdate(&_btn);
    TEST_ASSERT_EQUAL(BTN_NONE, buttonGetEvent(&_btn));

    _mock_millis = DEBOUNCE_MS + 1;
    buttonUpdate(&_btn);

    _mock_millis = DEBOUNCE_MS + 100;
    _mock_pin_states[RUN_BUTTON] = HIGH;
    buttonUpdate(&_btn);
    TEST_ASSERT_EQUAL(BTN_SHORT, buttonGetEvent(&_btn));
}

void test_no_event_before_debounce_clears() {
    _mock_pin_states[RUN_BUTTON] = LOW;
    _mock_millis = 0;
    buttonUpdate(&_btn);

    _mock_millis = DEBOUNCE_MS - 1;
    _mock_pin_states[RUN_BUTTON] = HIGH;
    buttonUpdate(&_btn);
    TEST_ASSERT_EQUAL(BTN_NONE, buttonGetEvent(&_btn));
}

void test_event_consumed_after_get() {
    _mock_pin_states[RUN_BUTTON] = LOW;
    _mock_millis = 0;
    buttonUpdate(&_btn);
    _mock_millis = DEBOUNCE_MS + 1;
    buttonUpdate(&_btn);
    _mock_millis += 100;
    _mock_pin_states[RUN_BUTTON] = HIGH;
    buttonUpdate(&_btn);
    buttonGetEvent(&_btn);
    TEST_ASSERT_EQUAL(BTN_NONE, buttonGetEvent(&_btn));
}

int main(int argc, char **argv) {
    UNITY_BEGIN();
    RUN_TEST(test_no_event_when_idle);
    RUN_TEST(test_short_press_detected_on_release);
    RUN_TEST(test_no_event_before_debounce_clears);
    RUN_TEST(test_event_consumed_after_get);
    return UNITY_END();
}
```

- [ ] **Step 3: Run test_button — expect FAIL**

```bash
pio test -e native -f test_button
```

Expected: compilation error — `buttonInit` signature mismatch, `BTN_LONG` undefined.

- [ ] **Step 4: Replace src/button.h**

```cpp
// src/button.h
#pragma once
#include <stdint.h>

enum ButtonEvent { BTN_NONE, BTN_SHORT };

struct ButtonHandle {
    int         pin;
    int         _state;
    uint32_t    _pressStart;
    uint32_t    _lastChange;
    int         _lastRaw;
    ButtonEvent _event;
};

void        buttonInit(ButtonHandle* btn, int pin);
void        buttonUpdate(ButtonHandle* btn);
ButtonEvent buttonGetEvent(ButtonHandle* btn);
```

- [ ] **Step 5: Replace src/button.cpp**

Two-state machine only — no long-press:

```cpp
// src/button.cpp
#include "button.h"
#include "config.h"
#include <Arduino.h>

enum _BtnState { BS_IDLE, BS_PRESSED };

void buttonInit(ButtonHandle* btn, int pin) {
    btn->pin         = pin;
    btn->_state      = BS_IDLE;
    btn->_pressStart = 0;
    btn->_lastChange = 0;
    btn->_lastRaw    = HIGH;
    btn->_event      = BTN_NONE;
    pinMode(pin, INPUT_PULLUP);
}

void buttonUpdate(ButtonHandle* btn) {
    int      raw = digitalRead(btn->pin);
    uint32_t now = millis();

    if (raw != btn->_lastRaw) {
        btn->_lastChange = now;
        btn->_lastRaw    = raw;
    }

    bool pressed = (raw == LOW);

    switch ((_BtnState)btn->_state) {
        case BS_IDLE:
            if (pressed && (now - btn->_lastChange >= DEBOUNCE_MS)) {
                btn->_pressStart = now;
                btn->_state      = BS_PRESSED;
            }
            break;

        case BS_PRESSED:
            if (!pressed) {
                btn->_pressStart = 0;
                btn->_event      = BTN_SHORT;
                btn->_state      = BS_IDLE;
            }
            break;
    }
}

ButtonEvent buttonGetEvent(ButtonHandle* btn) {
    ButtonEvent e = btn->_event;
    btn->_event   = BTN_NONE;
    return e;
}
```

- [ ] **Step 6: Run test_button — expect PASS**

```bash
pio test -e native -f test_button
```

Expected: 4 tests PASS.

- [ ] **Step 7: Commit**

```bash
git add test/mocks/Arduino.h src/button.h src/button.cpp test/test_button/test_main.cpp
git commit -m "refactor: button module to struct-based API, remove long-press"
```

---

## Task 2: Update input module

**Files:**
- Modify: `src/input.h`
- Modify: `src/input.cpp`
- Modify: `test/test_input/test_main.cpp`

- [ ] **Step 1: Replace test/test_input/test_main.cpp**

Two buttons, new command names, pin-indexed mock:

```cpp
// test/test_input/test_main.cpp
#include <Arduino.h>
#include <unity.h>
#include "../../src/config.h"
#include "../../src/input.h"

uint32_t _mock_millis        = 0;
int      _mock_pin_states[32] = {};

void setUp() {
    _mock_millis = 0;
    for (int i = 0; i < 32; i++) _mock_pin_states[i] = HIGH;
    inputInit();
}

void tearDown() {}

// --- parseSerialLine ---

void test_parse_run_returns_cmd_run() {
    TEST_ASSERT_EQUAL(CMD_RUN, parseSerialLine("run"));
}

void test_parse_reset_returns_cmd_reset() {
    TEST_ASSERT_EQUAL(CMD_RESET, parseSerialLine("reset"));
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

// --- Button → Command helpers ---

static void simulateShortPress(int pin) {
    _mock_pin_states[pin] = LOW;
    _mock_millis = 0;
    inputUpdate();
    _mock_millis = DEBOUNCE_MS + 1;
    inputUpdate();
    _mock_millis += 100;
    _mock_pin_states[pin] = HIGH;
    inputUpdate();
}

// --- Tests ---

void test_run_button_produces_cmd_run() {
    simulateShortPress(RUN_BUTTON);
    TEST_ASSERT_EQUAL(CMD_RUN, inputGetCommand());
}

void test_reset_button_produces_cmd_reset() {
    simulateShortPress(RESET_BUTTON);
    TEST_ASSERT_EQUAL(CMD_RESET, inputGetCommand());
}

void test_command_consumed_after_get() {
    simulateShortPress(RUN_BUTTON);
    inputGetCommand();
    TEST_ASSERT_EQUAL(CMD_NONE, inputGetCommand());
}

int main(int argc, char **argv) {
    UNITY_BEGIN();
    RUN_TEST(test_parse_run_returns_cmd_run);
    RUN_TEST(test_parse_reset_returns_cmd_reset);
    RUN_TEST(test_parse_status_returns_cmd_status);
    RUN_TEST(test_parse_unknown_returns_cmd_none);
    RUN_TEST(test_parse_empty_returns_cmd_none);
    RUN_TEST(test_run_button_produces_cmd_run);
    RUN_TEST(test_reset_button_produces_cmd_reset);
    RUN_TEST(test_command_consumed_after_get);
    return UNITY_END();
}
```

- [ ] **Step 2: Run test_input — expect FAIL**

```bash
pio test -e native -f test_input
```

Expected: compilation error — `CMD_RUN`, `CMD_RESET` not defined.

- [ ] **Step 3: Replace src/input.h**

```cpp
// src/input.h
#pragma once

enum Command { CMD_NONE, CMD_RUN, CMD_RESET, CMD_STATUS };

void    inputInit();
void    inputUpdate();
Command inputGetCommand();

// Exposed for testing only
Command parseSerialLine(const char* line);
```

- [ ] **Step 4: Replace src/input.cpp**

Two `ButtonHandle` instances; run button has priority:

```cpp
// src/input.cpp
#include "input.h"
#include "button.h"
#include "config.h"
#include <Arduino.h>
#include <string.h>

static Command      _command  = CMD_NONE;
static ButtonHandle _runBtn;
static ButtonHandle _resetBtn;

void inputInit() {
    buttonInit(&_runBtn,   RUN_BUTTON);
    buttonInit(&_resetBtn, RESET_BUTTON);
    _command = CMD_NONE;
}

Command parseSerialLine(const char* line) {
    if (strcmp(line, "run")    == 0) return CMD_RUN;
    if (strcmp(line, "reset")  == 0) return CMD_RESET;
    if (strcmp(line, "status") == 0) return CMD_STATUS;
    return CMD_NONE;
}

void inputUpdate() {
    buttonUpdate(&_runBtn);
    buttonUpdate(&_resetBtn);

    if (_command != CMD_NONE) return;

    if (buttonGetEvent(&_runBtn)   == BTN_SHORT) { _command = CMD_RUN;   return; }
    if (buttonGetEvent(&_resetBtn) == BTN_SHORT) { _command = CMD_RESET; return; }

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

- [ ] **Step 5: Run test_input — expect PASS**

```bash
pio test -e native -f test_input
```

Expected: 8 tests PASS.

- [ ] **Step 6: Run test_button to confirm no regression**

```bash
pio test -e native -f test_button
```

Expected: 4 tests PASS.

- [ ] **Step 7: Commit**

```bash
git add src/input.h src/input.cpp test/test_input/test_main.cpp
git commit -m "feat: input module — two buttons, CMD_RUN/CMD_RESET, drop CMD_LONG"
```

---

## Task 3: Update controller module

**Files:**
- Modify: `src/controller.cpp`
- Modify: `test/test_controller/test_main.cpp`

- [ ] **Step 1: Replace test/test_controller/test_main.cpp**

Rename all `CMD_SHORT`→`CMD_RUN` and `CMD_LONG`→`CMD_RESET`. Add two new tests: RESET ignored while RUNNING, and RESET from PAUSED enters calibration.

```cpp
// test/test_controller/test_main.cpp
#include <Arduino.h>
#include <unity.h>
#include "../../src/config.h"
#include "../../src/input.h"
#include "../../src/controller.h"

uint32_t _mock_millis        = 0;
int      _mock_pin_states[32] = {};

void setUp() {
    _mock_millis = 0;
    for (int i = 0; i < 32; i++) _mock_pin_states[i] = HIGH;
    controllerTestReset();
}

void tearDown() {}

// --- IDLE transitions ---

void test_initial_state_is_idle_pos_unknown() {
    TEST_ASSERT_EQUAL(MODE_IDLE,   controllerGetMode());
    TEST_ASSERT_EQUAL(POS_UNKNOWN, controllerGetPosition());
}

void test_cmd_reset_in_idle_enters_calibration() {
    controllerHandleCommand(CMD_RESET);
    TEST_ASSERT_EQUAL(MODE_CALIBRATION, controllerGetMode());
    TEST_ASSERT_EQUAL(CAL_WAIT,         controllerGetCalSubState());
}

void test_cmd_run_in_idle_with_unknown_pos_stays_idle() {
    controllerHandleCommand(CMD_RUN);
    TEST_ASSERT_EQUAL(MODE_IDLE, controllerGetMode());
}

void test_cmd_run_in_idle_with_known_pos_enters_running() {
    controllerTestSetPosition(POS_CLOSED);
    controllerTestSetTotalSteps(100);
    controllerTestSetCalibrated(true);
    controllerHandleCommand(CMD_RUN);
    TEST_ASSERT_EQUAL(MODE_RUNNING, controllerGetMode());
}

// --- Calibration transitions ---

void test_cmd_run_in_cal_wait_enters_cal_running() {
    controllerHandleCommand(CMD_RESET);  // → CAL_WAIT
    controllerHandleCommand(CMD_RUN);    // → CAL_RUNNING
    TEST_ASSERT_EQUAL(CAL_RUNNING, controllerGetCalSubState());
}

void test_cmd_reset_in_cal_wait_aborts_to_idle() {
    controllerHandleCommand(CMD_RESET);  // → CAL_WAIT
    controllerHandleCommand(CMD_RESET);  // abort → IDLE
    TEST_ASSERT_EQUAL(MODE_IDLE, controllerGetMode());
}

void test_cmd_run_in_cal_running_enters_cal_done() {
    controllerHandleCommand(CMD_RESET);  // → CAL_WAIT
    controllerHandleCommand(CMD_RUN);    // → CAL_RUNNING
    controllerHandleCommand(CMD_RUN);    // → CAL_DONE
    TEST_ASSERT_EQUAL(CAL_DONE, controllerGetCalSubState());
}

void test_cmd_reset_in_cal_done_exits_to_idle_pos_open() {
    controllerHandleCommand(CMD_RESET);  // → CAL_WAIT
    controllerHandleCommand(CMD_RUN);    // → CAL_RUNNING
    controllerHandleCommand(CMD_RUN);    // → CAL_DONE
    controllerHandleCommand(CMD_RESET);  // → IDLE
    TEST_ASSERT_EQUAL(MODE_IDLE, controllerGetMode());
    TEST_ASSERT_EQUAL(POS_OPEN,  controllerGetPosition());
}

// --- Running / Paused transitions ---

void test_cmd_run_in_running_enters_paused() {
    controllerTestSetPosition(POS_CLOSED);
    controllerTestSetTotalSteps(100);
    controllerTestSetCalibrated(true);
    controllerHandleCommand(CMD_RUN);  // → RUNNING
    controllerHandleCommand(CMD_RUN);  // → PAUSED
    TEST_ASSERT_EQUAL(MODE_PAUSED, controllerGetMode());
}

void test_cmd_reset_in_running_is_ignored() {
    controllerTestSetPosition(POS_CLOSED);
    controllerTestSetTotalSteps(100);
    controllerTestSetCalibrated(true);
    controllerHandleCommand(CMD_RUN);    // → RUNNING
    controllerHandleCommand(CMD_RESET);  // ignored
    TEST_ASSERT_EQUAL(MODE_RUNNING, controllerGetMode());
}

void test_cmd_run_in_paused_resumes_as_running() {
    controllerTestSetPosition(POS_CLOSED);
    controllerTestSetTotalSteps(100);
    controllerTestSetCalibrated(true);
    controllerHandleCommand(CMD_RUN);  // → RUNNING
    controllerHandleCommand(CMD_RUN);  // → PAUSED
    controllerHandleCommand(CMD_RUN);  // → RUNNING (returning)
    TEST_ASSERT_EQUAL(MODE_RUNNING, controllerGetMode());
}

void test_cmd_reset_in_paused_enters_calibration() {
    controllerTestSetPosition(POS_CLOSED);
    controllerTestSetTotalSteps(100);
    controllerTestSetCalibrated(true);
    controllerHandleCommand(CMD_RUN);    // → RUNNING
    controllerHandleCommand(CMD_RUN);    // → PAUSED
    controllerHandleCommand(CMD_RESET);  // → CALIBRATION / CAL_WAIT
    TEST_ASSERT_EQUAL(MODE_CALIBRATION, controllerGetMode());
    TEST_ASSERT_EQUAL(CAL_WAIT,         controllerGetCalSubState());
}

// --- Motor completion via controllerUpdate ---

void test_running_to_completion_flips_position_to_open() {
    controllerTestSetPosition(POS_CLOSED);
    controllerTestSetTotalSteps(3);
    controllerTestSetCalibrated(true);
    controllerHandleCommand(CMD_RUN);  // → RUNNING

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
    controllerHandleCommand(CMD_RUN);  // → RUNNING (close direction)

    controllerUpdate();
    controllerUpdate();
    controllerUpdate();

    TEST_ASSERT_EQUAL(MODE_IDLE,  controllerGetMode());
    TEST_ASSERT_EQUAL(POS_CLOSED, controllerGetPosition());
}

void test_paused_then_returned_stays_at_original_position() {
    controllerTestSetPosition(POS_CLOSED);
    controllerTestSetTotalSteps(6);
    controllerTestSetCalibrated(true);
    controllerHandleCommand(CMD_RUN);  // → RUNNING

    controllerUpdate();  // step 1
    controllerUpdate();  // step 2
    controllerUpdate();  // step 3

    controllerHandleCommand(CMD_RUN);  // → PAUSED (at step 3)
    controllerHandleCommand(CMD_RUN);  // → RUNNING (returning)

    controllerUpdate();  // step 2
    controllerUpdate();  // step 1
    controllerUpdate();  // step 0 → IDLE

    TEST_ASSERT_EQUAL(MODE_IDLE,  controllerGetMode());
    TEST_ASSERT_EQUAL(POS_CLOSED, controllerGetPosition());  // unchanged
}

// --- Watchdog ---

void test_watchdog_expires_and_returns_to_idle() {
    controllerHandleCommand(CMD_RESET);  // → CALIBRATION
    TEST_ASSERT_EQUAL(MODE_CALIBRATION, controllerGetMode());

    _mock_millis = CAL_WATCHDOG_MS + 1;
    controllerUpdate();

    TEST_ASSERT_EQUAL(MODE_IDLE, controllerGetMode());
}

void test_watchdog_resets_on_command() {
    controllerHandleCommand(CMD_RESET);       // → CALIBRATION, watchdog starts at 0
    _mock_millis = CAL_WATCHDOG_MS - 100;
    controllerHandleCommand(CMD_RUN);         // resets watchdog, → CAL_RUNNING

    _mock_millis = CAL_WATCHDOG_MS + 1;       // past original start, not past reset
    controllerUpdate();
    TEST_ASSERT_EQUAL(MODE_CALIBRATION, controllerGetMode());
}

int main(int argc, char **argv) {
    UNITY_BEGIN();
    RUN_TEST(test_initial_state_is_idle_pos_unknown);
    RUN_TEST(test_cmd_reset_in_idle_enters_calibration);
    RUN_TEST(test_cmd_run_in_idle_with_unknown_pos_stays_idle);
    RUN_TEST(test_cmd_run_in_idle_with_known_pos_enters_running);
    RUN_TEST(test_cmd_run_in_cal_wait_enters_cal_running);
    RUN_TEST(test_cmd_reset_in_cal_wait_aborts_to_idle);
    RUN_TEST(test_cmd_run_in_cal_running_enters_cal_done);
    RUN_TEST(test_cmd_reset_in_cal_done_exits_to_idle_pos_open);
    RUN_TEST(test_cmd_run_in_running_enters_paused);
    RUN_TEST(test_cmd_reset_in_running_is_ignored);
    RUN_TEST(test_cmd_run_in_paused_resumes_as_running);
    RUN_TEST(test_cmd_reset_in_paused_enters_calibration);
    RUN_TEST(test_running_to_completion_flips_position_to_open);
    RUN_TEST(test_running_to_completion_flips_position_to_closed);
    RUN_TEST(test_paused_then_returned_stays_at_original_position);
    RUN_TEST(test_watchdog_expires_and_returns_to_idle);
    RUN_TEST(test_watchdog_resets_on_command);
    return UNITY_END();
}
```

- [ ] **Step 2: Run test_controller — expect FAIL**

```bash
pio test -e native -f test_controller
```

Expected: compilation error — `CMD_RUN`, `CMD_RESET` not defined (controller.cpp still references old enum values).

- [ ] **Step 3: Replace src/controller.cpp**

Replace `CMD_SHORT`→`CMD_RUN`, `CMD_LONG`→`CMD_RESET` throughout. Add PAUSED+CMD_RESET→CAL. Add RUNNING+CMD_RESET ignored. Remove CAL_DONE+CMD_RUN redo path. Update boot message.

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

enum RunDir { RUN_DIR_OPEN, RUN_DIR_CLOSE };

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
    _totalSteps = _prefs.getUInt("total_steps", 0);
    uint8_t p   = _prefs.getUChar("position", 0);
    _position   = (DevicePosition)p;
    _prefs.end();
#else
    _totalSteps = 0;
    _position   = POS_UNKNOWN;
#endif
    _calibrated = (_totalSteps > 0);
}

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

void controllerHandleCommand(Command cmd) {
    if (cmd == CMD_NONE) return;

    if (cmd == CMD_STATUS) {
        printStatus();
        return;
    }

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
            // CMD_RESET ignored — motor is running
            break;

        case MODE_PAUSED:
            if (cmd == CMD_RUN) {
                _returning = true;
                _mode      = MODE_RUNNING;
                ledSetMode(LED_MEDIUM_BLINK);
                Serial.println("[RUN] Reversing to start");
            } else if (cmd == CMD_RESET) {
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

static void checkWatchdog() {
    if (_mode != MODE_CALIBRATION) return;
    if (millis() - _watchdogStart >= CAL_WATCHDOG_MS) {
        stepperStop();
        _mode = MODE_IDLE;
        ledSetMode(_calibrated ? LED_OFF : LED_SLOW_BLINK);
        Serial.println("[WARN] Calibration watchdog expired — returning to IDLE");
    }
}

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

DeviceMode     controllerGetMode()        { return _mode; }
DevicePosition controllerGetPosition()    { return _position; }
uint32_t       controllerGetStepsDone()   { return _stepsDone; }
CalSubState    controllerGetCalSubState() { return _calSub; }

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
```

- [ ] **Step 4: Run test_controller — expect PASS**

```bash
pio test -e native -f test_controller
```

Expected: 17 tests PASS.

- [ ] **Step 5: Run all native tests — expect PASS**

```bash
pio test -e native
```

Expected: test_button (4) + test_input (8) + test_controller (17) + test_stepper (existing) = all PASS.

- [ ] **Step 6: Build for ESP32-C3**

```bash
pio run -e esp32-c3-devkitc-02
```

Expected: `SUCCESS` — no errors.

- [ ] **Step 7: Commit**

```bash
git add src/controller.cpp test/test_controller/test_main.cpp
git commit -m "feat: controller uses CMD_RUN/CMD_RESET, PAUSED can enter calibration"
```

---

## Hardware Verification Checklist

Flash and open serial monitor at 115200 baud:

```bash
pio run -e esp32-c3-devkitc-02 --target upload && pio device monitor
```

- [ ] Boot prints `(press reset button to calibrate)` when uncalibrated
- [ ] Uncalibrated: LED slow-blinks
- [ ] Press RESET → LED fast-blinks; serial shows `[CAL] Entered calibration mode`
- [ ] Press RUN in CAL → motor starts; LED solid; steps counter climbs
- [ ] Press RUN again → motor stops; LED fast-blinks; `[CAL] Saved N steps — position=OPEN`
- [ ] Press RESET → LED off; `[CAL] Exited calibration — mode=IDLE`
- [ ] Press RESET in CAL_WAIT (before pressing RUN) → `[CAL] Aborted — returning to IDLE`
- [ ] Power cycle → boot shows calibrated=yes, correct step count, position=OPEN
- [ ] Press RUN from IDLE → motor runs; steps counter climbs
- [ ] Press RUN during run → motor pauses; `[RUN] Paused at step N`
- [ ] Press RESET during run → ignored; motor keeps running
- [ ] Press RESET while paused → enters calibration; LED fast-blinks
- [ ] Press RUN while paused → reverses to start; returns to IDLE
- [ ] Serial `run` → same as RUN button press
- [ ] Serial `reset` → same as RESET button press
- [ ] Serial `status` → immediate status print
- [ ] Calibration watchdog: enter CAL, leave idle 5 min → auto-returns to IDLE