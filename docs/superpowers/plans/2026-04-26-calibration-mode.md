# Smart Blind Calibration Mode Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Implement single-button calibration mode that runs the stepper motor from closed to open, counts steps, and persists the result to NVS.

**Architecture:** Four isolated modules (stepper, button, led, calibration) each as a header/source pair. The calibration module owns the state machine and NVS persistence; it coordinates the other three. `main.cpp` just calls `init()` and `update()` for each module in order. Pure logic is tested via PlatformIO's native Unity environment; `extern` mock variables in `Arduino.h` let test files control hardware-facing calls across all compilation units.

**Tech Stack:** Arduino framework, ESP32-C3-DevKitC-02, PlatformIO, Arduino `Preferences` library (NVS), Unity (unit tests, native env)

---

## File Map

| File | Role |
|------|------|
| `src/config.h` | All pin and timing constants |
| `src/stepper.h` / `src/stepper.cpp` | Half-step sequence, step counter, de-energise |
| `src/button.h` / `src/button.cpp` | Debounce, short-press / long-press detection |
| `src/led.h` / `src/led.cpp` | LED mode management (off, solid, slow blink, fast blink) |
| `src/calibration.h` / `src/calibration.cpp` | State machine + NVS read/write |
| `src/main.cpp` | Setup and loop — excluded from native test builds |
| `test/mocks/Arduino.h` | Arduino mocks using `extern` globals shared across compilation units |
| `test/test_stepper/test_main.cpp` | Unity tests for half-step sequence and step counter |
| `test/test_button/test_main.cpp` | Unity tests for press classification |
| `test/test_calibration/test_main.cpp` | Unity tests for state machine transitions |

---

## Task 1: Add native test environment to platformio.ini

**Files:**
- Modify: `platformio.ini`

- [ ] **Step 1: Replace platformio.ini with both environments**

```ini
[env:esp32-c3-devkitc-02]
platform = espressif32
board = esp32-c3-devkitc-02
framework = arduino

[env:native]
platform = native
test_framework = unity
build_flags = -I test/mocks -D NATIVE
build_src_filter = +<*> -<main.cpp>
```

`NATIVE` flag guards out `Preferences.h` (ESP32-only) in calibration.cpp.
`build_src_filter` excludes `src/main.cpp` so its `setup()`/`loop()` don't conflict with Unity's own `main()`.

- [ ] **Step 2: Verify PlatformIO recognises both environments**

```bash
pio project config
```

Expected: two environments listed — `esp32-c3-devkitc-02` and `native`.

- [ ] **Step 3: Commit**

```bash
git add platformio.ini
git commit -m "build: add native test environment"
```

---

## Task 2: Create Arduino mocks for native tests

**Files:**
- Create: `test/mocks/Arduino.h`

The mock variables are `extern` so they are declared once but **defined** in each test's `test_main.cpp`. This lets all source files compiled into the test binary share the same controllable values.

- [ ] **Step 1: Create test/mocks/Arduino.h**

```cpp
// test/mocks/Arduino.h
#pragma once
#include <stdint.h>

// Defined in each test_main.cpp — shared across all compilation units in that test binary
extern uint32_t _mock_millis;
extern int      _mock_pin_state;

inline uint32_t millis()               { return _mock_millis; }
inline void     delay(uint32_t)        {}
inline void     digitalWrite(int, int) {}
inline int      digitalRead(int)       { return _mock_pin_state; }
inline void     pinMode(int, int)      {}

#define OUTPUT       1
#define INPUT_PULLUP 2
#define HIGH         1
#define LOW          0
```

- [ ] **Step 2: Commit**

```bash
git add test/mocks/Arduino.h
git commit -m "test: add Arduino mocks for native test env"
```

---

## Task 3: config.h — all constants

**Files:**
- Create: `src/config.h`

- [ ] **Step 1: Create src/config.h**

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
#define LED_SLOW_BLINK_MS  1000
#define LED_FAST_BLINK_MS  200
```

- [ ] **Step 2: Commit**

```bash
git add src/config.h
git commit -m "feat: add config.h with pin and timing constants"
```

---

## Task 4: Stepper module

**Files:**
- Create: `src/stepper.h`
- Create: `src/stepper.cpp`
- Create: `test/test_stepper/test_main.cpp`

- [ ] **Step 1: Write the failing test**

```cpp
// test/test_stepper/test_main.cpp
#include <Arduino.h>
#include <unity.h>
#include "../../src/config.h"
#include "../../src/stepper.h"

// Satisfy extern declarations in Arduino.h
uint32_t _mock_millis   = 0;
int      _mock_pin_state = HIGH;

void setUp()  { stepperResetCount(); }
void tearDown() {}

void test_half_step_sequence_has_eight_steps() {
    TEST_ASSERT_EQUAL(8, stepperSequenceLength());
}

void test_step_zero_energises_only_in1() {
    // bit 0=IN1, 1=IN2, 2=IN3, 3=IN4
    TEST_ASSERT_EQUAL(0b0001, stepperSequencePattern(0));
}

void test_step_one_energises_in1_and_in2() {
    TEST_ASSERT_EQUAL(0b0011, stepperSequencePattern(1));
}

void test_step_four_energises_only_in3() {
    TEST_ASSERT_EQUAL(0b0100, stepperSequencePattern(4));
}

void test_step_counter_increments() {
    stepperStep();
    stepperStep();
    TEST_ASSERT_EQUAL(2, stepperGetCount());
}

void test_reset_clears_count() {
    stepperStep();
    stepperResetCount();
    TEST_ASSERT_EQUAL(0, stepperGetCount());
}

int main(int argc, char **argv) {
    UNITY_BEGIN();
    RUN_TEST(test_half_step_sequence_has_eight_steps);
    RUN_TEST(test_step_zero_energises_only_in1);
    RUN_TEST(test_step_one_energises_in1_and_in2);
    RUN_TEST(test_step_four_energises_only_in3);
    RUN_TEST(test_step_counter_increments);
    RUN_TEST(test_reset_clears_count);
    return UNITY_END();
}
```

- [ ] **Step 2: Run test to verify it fails**

```bash
pio test -e native -f test_stepper
```

Expected: FAIL — `stepperSequenceLength` not defined.

- [ ] **Step 3: Create src/stepper.h**

```cpp
// src/stepper.h
#pragma once
#include <stdint.h>

void     stepperInit();
void     stepperStep();
void     stepperStop();
void     stepperResetCount();
uint32_t stepperGetCount();

// Exposed for testing only
int     stepperSequenceLength();
uint8_t stepperSequencePattern(int index);
```

- [ ] **Step 4: Create src/stepper.cpp**

```cpp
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

static int      _stepIndex = 0;
static uint32_t _stepCount = 0;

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

void stepperStep() {
    _stepIndex = (_stepIndex + 1) % 8;
    applyPattern(SEQUENCE[_stepIndex]);
    _stepCount++;
    delay(MOTOR_STEP_DELAY_MS);
}

void stepperStop() {
    applyPattern(0x00);
}

void stepperResetCount() {
    _stepCount = 0;
}

uint32_t stepperGetCount() {
    return _stepCount;
}

int stepperSequenceLength() {
    return 8;
}

uint8_t stepperSequencePattern(int index) {
    return SEQUENCE[index];
}
```

- [ ] **Step 5: Run tests to verify they pass**

```bash
pio test -e native -f test_stepper
```

Expected: 6 tests PASS.

- [ ] **Step 6: Commit**

```bash
git add src/stepper.h src/stepper.cpp test/test_stepper/test_main.cpp
git commit -m "feat: stepper module with half-step sequence and step counter"
```

---

## Task 5: Button module

**Files:**
- Create: `src/button.h`
- Create: `src/button.cpp`
- Create: `test/test_button/test_main.cpp`

- [ ] **Step 1: Write the failing test**

The test controls `_mock_pin_state` (shared via `extern` in Arduino.h) to simulate button presses. `_mock_millis` controls `millis()` return value.

```cpp
// test/test_button/test_main.cpp
#include <Arduino.h>
#include <unity.h>
#include "../../src/config.h"
#include "../../src/button.h"

// Satisfy extern declarations in Arduino.h
uint32_t _mock_millis    = 0;
int      _mock_pin_state = HIGH;

void setUp() {
    _mock_millis    = 0;
    _mock_pin_state = HIGH;
    buttonInit();
}

void tearDown() {}

void test_no_event_when_idle() {
    buttonUpdate();
    TEST_ASSERT_EQUAL(BTN_NONE, buttonGetEvent());
}

void test_short_press_detected_on_release() {
    _mock_pin_state = LOW;
    _mock_millis    = 0;
    buttonUpdate();
    TEST_ASSERT_EQUAL(BTN_NONE, buttonGetEvent());

    _mock_millis    = DEBOUNCE_MS + 1;
    buttonUpdate();                       // debounce clears

    _mock_millis    = DEBOUNCE_MS + 100;
    _mock_pin_state = HIGH;               // release
    buttonUpdate();
    TEST_ASSERT_EQUAL(BTN_SHORT, buttonGetEvent());
}

void test_long_press_fires_while_button_held() {
    _mock_pin_state = LOW;
    _mock_millis    = 0;
    buttonUpdate();

    _mock_millis = DEBOUNCE_MS + 1;
    buttonUpdate();

    _mock_millis = DEBOUNCE_MS + LONG_PRESS_MS + 1;
    buttonUpdate();
    TEST_ASSERT_EQUAL(BTN_LONG, buttonGetEvent());
}

void test_no_short_press_emitted_after_long_press() {
    _mock_pin_state = LOW;
    _mock_millis    = 0;
    buttonUpdate();

    _mock_millis = DEBOUNCE_MS + 1;
    buttonUpdate();

    _mock_millis = DEBOUNCE_MS + LONG_PRESS_MS + 1;
    buttonUpdate();
    buttonGetEvent();  // consume BTN_LONG

    _mock_pin_state = HIGH;
    _mock_millis   += 50;
    buttonUpdate();
    TEST_ASSERT_EQUAL(BTN_NONE, buttonGetEvent());
}

void test_event_consumed_after_get() {
    _mock_pin_state = LOW;
    _mock_millis    = 0;
    buttonUpdate();

    _mock_millis    = DEBOUNCE_MS + 1;
    buttonUpdate();

    _mock_millis   += 100;
    _mock_pin_state = HIGH;
    buttonUpdate();

    buttonGetEvent();  // consume
    TEST_ASSERT_EQUAL(BTN_NONE, buttonGetEvent());
}

int main(int argc, char **argv) {
    UNITY_BEGIN();
    RUN_TEST(test_no_event_when_idle);
    RUN_TEST(test_short_press_detected_on_release);
    RUN_TEST(test_long_press_fires_while_button_held);
    RUN_TEST(test_no_short_press_emitted_after_long_press);
    RUN_TEST(test_event_consumed_after_get);
    return UNITY_END();
}
```

- [ ] **Step 2: Run test to verify it fails**

```bash
pio test -e native -f test_button
```

Expected: FAIL — `BTN_NONE` not defined.

- [ ] **Step 3: Create src/button.h**

```cpp
// src/button.h
#pragma once

enum ButtonEvent { BTN_NONE, BTN_SHORT, BTN_LONG };

void        buttonInit();
void        buttonUpdate();
ButtonEvent buttonGetEvent();
```

- [ ] **Step 4: Create src/button.cpp**

```cpp
// src/button.cpp
#include "button.h"
#include "config.h"
#include <Arduino.h>

enum ButtonState { BS_IDLE, BS_PRESSED, BS_LONG_HELD };

static ButtonState _state      = BS_IDLE;
static uint32_t    _pressStart = 0;
static ButtonEvent _event      = BTN_NONE;
static uint32_t    _lastChange = 0;
static int         _lastRaw    = HIGH;

void buttonInit() {
    pinMode(PIN_BUTTON, INPUT_PULLUP);
    _state      = BS_IDLE;
    _event      = BTN_NONE;
    _lastRaw    = HIGH;
    _lastChange = 0;
    _pressStart = 0;
}

void buttonUpdate() {
    int      raw     = digitalRead(PIN_BUTTON);
    uint32_t now     = millis();

    if (raw != _lastRaw) {
        _lastChange = now;
        _lastRaw    = raw;
    }

    if (now - _lastChange < DEBOUNCE_MS) return;

    bool pressed = (raw == LOW);

    switch (_state) {
        case BS_IDLE:
            if (pressed) {
                _pressStart = now;
                _state      = BS_PRESSED;
            }
            break;

        case BS_PRESSED:
            if (!pressed) {
                _event = BTN_SHORT;
                _state = BS_IDLE;
            } else if (now - _pressStart >= LONG_PRESS_MS) {
                _event = BTN_LONG;
                _state = BS_LONG_HELD;
            }
            break;

        case BS_LONG_HELD:
            if (!pressed) {
                _state = BS_IDLE;
            }
            break;
    }
}

ButtonEvent buttonGetEvent() {
    ButtonEvent e = _event;
    _event = BTN_NONE;
    return e;
}
```

- [ ] **Step 5: Run tests to verify they pass**

```bash
pio test -e native -f test_button
```

Expected: 5 tests PASS.

- [ ] **Step 6: Commit**

```bash
git add src/button.h src/button.cpp test/test_button/test_main.cpp
git commit -m "feat: button module with debounce and short/long press detection"
```

---

## Task 6: LED module

**Files:**
- Create: `src/led.h`
- Create: `src/led.cpp`

LED behaviour is verified visually on hardware; no native unit tests.

- [ ] **Step 1: Create src/led.h**

```cpp
// src/led.h
#pragma once

enum LedMode { LED_OFF, LED_SOLID, LED_SLOW_BLINK, LED_FAST_BLINK };

void ledInit();
void ledSetMode(LedMode mode);
void ledUpdate();
```

- [ ] **Step 2: Create src/led.cpp**

```cpp
// src/led.cpp
#include "led.h"
#include "config.h"
#include <Arduino.h>

static LedMode  _mode       = LED_OFF;
static uint32_t _lastToggle = 0;
static int      _ledState   = LOW;

void ledInit() {
    pinMode(PIN_LED, OUTPUT);
    ledSetMode(LED_OFF);
}

void ledSetMode(LedMode mode) {
    _mode       = mode;
    _lastToggle = millis();

    if (mode == LED_OFF) {
        _ledState = LOW;
        digitalWrite(PIN_LED, LOW);
    } else if (mode == LED_SOLID) {
        _ledState = HIGH;
        digitalWrite(PIN_LED, HIGH);
    }
}

void ledUpdate() {
    if (_mode != LED_SLOW_BLINK && _mode != LED_FAST_BLINK) return;

    uint32_t period = (_mode == LED_SLOW_BLINK) ? LED_SLOW_BLINK_MS : LED_FAST_BLINK_MS;
    uint32_t now    = millis();

    if (now - _lastToggle >= period) {
        _lastToggle = now;
        _ledState   = (_ledState == LOW) ? HIGH : LOW;
        digitalWrite(PIN_LED, _ledState);
    }
}
```

- [ ] **Step 3: Commit**

```bash
git add src/led.h src/led.cpp
git commit -m "feat: LED module with off/solid/slow-blink/fast-blink modes"
```

---

## Task 7: Calibration module (state machine + NVS)

**Files:**
- Create: `src/calibration.h`
- Create: `src/calibration.cpp`
- Create: `test/test_calibration/test_main.cpp`

- [ ] **Step 1: Write the failing test**

The calibration state machine is tested via `calibrationHandleEvent()` — a pure logic function that bypasses GPIO and NVS. `calibrationTestReset()` resets internal state between tests.

```cpp
// test/test_calibration/test_main.cpp
#include <Arduino.h>
#include <unity.h>
#include "../../src/button.h"
#include "../../src/calibration.h"

// Satisfy extern declarations in Arduino.h
uint32_t _mock_millis    = 0;
int      _mock_pin_state = HIGH;

void setUp()    { calibrationTestReset(); }
void tearDown() {}

void test_initial_state_is_idle() {
    TEST_ASSERT_EQUAL(CAL_IDLE, calibrationGetState());
}

void test_long_press_in_idle_enters_cal_wait() {
    calibrationHandleEvent(BTN_LONG);
    TEST_ASSERT_EQUAL(CAL_WAIT, calibrationGetState());
}

void test_short_press_in_cal_wait_enters_cal_running() {
    calibrationHandleEvent(BTN_LONG);
    calibrationHandleEvent(BTN_SHORT);
    TEST_ASSERT_EQUAL(CAL_RUNNING, calibrationGetState());
}

void test_long_press_in_cal_wait_aborts_to_idle() {
    calibrationHandleEvent(BTN_LONG);
    calibrationHandleEvent(BTN_LONG);
    TEST_ASSERT_EQUAL(CAL_IDLE, calibrationGetState());
}

void test_short_press_in_cal_running_returns_to_idle() {
    calibrationHandleEvent(BTN_LONG);
    calibrationHandleEvent(BTN_SHORT);
    calibrationHandleEvent(BTN_SHORT);
    TEST_ASSERT_EQUAL(CAL_IDLE, calibrationGetState());
}

void test_long_press_in_cal_running_aborts_to_idle() {
    calibrationHandleEvent(BTN_LONG);
    calibrationHandleEvent(BTN_SHORT);
    calibrationHandleEvent(BTN_LONG);
    TEST_ASSERT_EQUAL(CAL_IDLE, calibrationGetState());
}

void test_no_event_leaves_state_unchanged() {
    calibrationHandleEvent(BTN_LONG);
    calibrationHandleEvent(BTN_NONE);
    TEST_ASSERT_EQUAL(CAL_WAIT, calibrationGetState());
}

int main(int argc, char **argv) {
    UNITY_BEGIN();
    RUN_TEST(test_initial_state_is_idle);
    RUN_TEST(test_long_press_in_idle_enters_cal_wait);
    RUN_TEST(test_short_press_in_cal_wait_enters_cal_running);
    RUN_TEST(test_long_press_in_cal_wait_aborts_to_idle);
    RUN_TEST(test_short_press_in_cal_running_returns_to_idle);
    RUN_TEST(test_long_press_in_cal_running_aborts_to_idle);
    RUN_TEST(test_no_event_leaves_state_unchanged);
    return UNITY_END();
}
```

- [ ] **Step 2: Run test to verify it fails**

```bash
pio test -e native -f test_calibration
```

Expected: FAIL — `CAL_IDLE` not defined.

- [ ] **Step 3: Create src/calibration.h**

```cpp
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
```

- [ ] **Step 4: Create src/calibration.cpp**

```cpp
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
}

void calibrationHandleEvent(ButtonEvent event) {
    switch (_state) {
        case CAL_IDLE:
            if (event == BTN_LONG) {
                _state = CAL_WAIT;
                stepperResetCount();
                ledSetMode(LED_FAST_BLINK);
            }
            break;

        case CAL_WAIT:
            if (event == BTN_SHORT) {
                _state = CAL_RUNNING;
                ledSetMode(LED_SOLID);
            } else if (event == BTN_LONG) {
                _state = CAL_IDLE;
                ledSetMode(_calibrated ? LED_OFF : LED_SLOW_BLINK);
            }
            break;

        case CAL_RUNNING:
            if (event == BTN_SHORT) {
                stepperStop();
                saveSteps(stepperGetCount());
                _state = CAL_IDLE;
                ledSetMode(LED_OFF);
            } else if (event == BTN_LONG) {
                stepperStop();
                _state = CAL_IDLE;
                ledSetMode(_calibrated ? LED_OFF : LED_SLOW_BLINK);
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
}
```

- [ ] **Step 5: Run tests to verify they pass**

```bash
pio test -e native -f test_calibration
```

Expected: 7 tests PASS.

- [ ] **Step 6: Commit**

```bash
git add src/calibration.h src/calibration.cpp test/test_calibration/test_main.cpp
git commit -m "feat: calibration state machine with NVS persistence"
```

---

## Task 8: Wire everything in main.cpp

**Files:**
- Modify: `src/main.cpp`

- [ ] **Step 1: Replace the empty main.cpp**

```cpp
// src/main.cpp
#include <Arduino.h>
#include "stepper.h"
#include "button.h"
#include "led.h"
#include "calibration.h"

void setup() {
    stepperInit();
    buttonInit();
    ledInit();
    calibrationInit();
}

void loop() {
    calibrationUpdate();
}
```

- [ ] **Step 2: Build for ESP32-C3 to confirm it compiles**

```bash
pio run -e esp32-c3-devkitc-02
```

Expected: `SUCCESS` with no errors or warnings.

- [ ] **Step 3: Run all native tests one final time**

```bash
pio test -e native
```

Expected: 18 tests PASS across test_stepper, test_button, test_calibration.

- [ ] **Step 4: Commit**

```bash
git add src/main.cpp
git commit -m "feat: wire calibration mode into main setup/loop"
```

---

## Hardware Verification Checklist

Flash with `pio run -e esp32-c3-devkitc-02 --target upload`, then verify:

- [ ] Power on with no prior calibration → LED slow-blinks (1 Hz)
- [ ] Long-press button (≥2s) → LED switches to fast-blink (5 Hz)
- [ ] Short-press button → motor starts turning, LED goes solid
- [ ] Motor shaft rotates continuously (confirm 28BYJ-48 is turning)
- [ ] Short-press button → motor stops, LED turns off
- [ ] Power cycle → LED stays off (step count persisted in NVS)
- [ ] Long-press → fast-blink → long-press again → slow-blink (aborted, uncalibrated state)
- [ ] Long-press → fast-blink → short-press → motor runs → long-press → motor stops, LED slow-blinks (abort during run, uncalibrated)