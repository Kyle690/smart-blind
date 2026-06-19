# BLE and Motor Acceleration Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Add 3× motor speed with 100-step acceleration/deceleration ramps, then add a BLE GATT interface so a phone can read device status and trigger open/pause/close.

**Architecture:** Task 1 refactors the stepper to non-blocking micros-based timing and adds `stepperSetDelay()`. Task 2 wires ramp computation into `tickMotor()` in the controller. Task 3 creates a self-contained `ble.cpp` module polled from `controllerUpdate()`. All BLE and ramp code is `#ifndef NATIVE` guarded so the 40 existing native tests are unaffected.

**Tech Stack:** Arduino/ESP32-C3, PlatformIO, Unity (native tests), ESP32 Arduino BLE (`BLEDevice.h`, included with `platform = espressif32`)

---

## File Map

| File | Change |
|------|--------|
| `test/mocks/Arduino.h` | Add `_mock_micros` + `micros()` |
| `src/config.h` | Replace `MOTOR_STEP_DELAY_MS` with three new constants |
| `src/stepper.h` | `stepperStep`/`stepperStepReverse` return `bool`; add `stepperSetDelay` |
| `src/stepper.cpp` | Non-blocking micros-based timing; `_delayUs` state; remove `delay()` |
| `test/test_stepper/test_main.cpp` | Add `_mock_micros`; `stepperSetDelay(0)` in setUp; add timing tests |
| `test/test_button/test_main.cpp` | Add `_mock_micros = 0` definition |
| `test/test_input/test_main.cpp` | Add `_mock_micros = 0` definition |
| `test/test_controller/test_main.cpp` | Add `_mock_micros = 0` definition |
| `src/controller.h` | Add `controllerGetTotalSteps()` |
| `src/controller.cpp` | Ramp in `tickMotor()`; calibration speed; BLE calls in `controllerUpdate()` |
| `src/ble.h` | New — BLE module API |
| `src/ble.cpp` | New — full BLE implementation, entirely `#ifndef NATIVE` guarded |
| `src/main.cpp` | Add `bleInit()` call in `setup()` |

---

## Task 1: Non-blocking stepper + config

**Files:**
- Modify: `test/mocks/Arduino.h`
- Modify: `src/config.h`
- Modify: `src/stepper.h`
- Modify: `src/stepper.cpp`
- Modify: `test/test_stepper/test_main.cpp`
- Modify: `test/test_button/test_main.cpp`
- Modify: `test/test_input/test_main.cpp`
- Modify: `test/test_controller/test_main.cpp`

- [ ] **Step 1: Update test/mocks/Arduino.h**

Add `_mock_micros` extern and `micros()` inline:

```cpp
// test/mocks/Arduino.h
#pragma once
#include <stdint.h>
#include <string.h>

extern uint32_t _mock_millis;
extern uint32_t _mock_micros;
extern int      _mock_pin_states[32];

inline uint32_t millis()                 { return _mock_millis; }
inline uint32_t micros()                 { return _mock_micros; }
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

- [ ] **Step 2: Add `_mock_micros` definition to the three non-stepper test files**

In `test/test_button/test_main.cpp`, change the mock definitions at the top from:
```cpp
uint32_t _mock_millis        = 0;
int      _mock_pin_states[32] = {};
```
to:
```cpp
uint32_t _mock_millis        = 0;
uint32_t _mock_micros        = 0;
int      _mock_pin_states[32] = {};
```

Make the same two-line change (add `uint32_t _mock_micros = 0;`) in:
- `test/test_input/test_main.cpp`
- `test/test_controller/test_main.cpp`

Also add `_mock_micros = 0;` to the `setUp()` function in each of those three files, alongside the existing `_mock_millis = 0;` reset.

- [ ] **Step 3: Update src/config.h**

Replace `#define MOTOR_STEP_DELAY_MS  2` with:

```cpp
// Motor speed (microseconds per half-step)
#define MOTOR_STEP_MIN_DELAY_US  667   // full speed (~3× previous 2 ms)
#define MOTOR_STEP_MAX_DELAY_US  3000  // ramp start / end
#define MOTOR_RAMP_STEPS         100   // steps to reach full speed / slow back down
```

Full updated `src/config.h`:

```cpp
// src/config.h
#pragma once

// Stepper coil pins (ULN2003 IN1–IN4)
#define PIN_IN1  1
#define PIN_IN2  2
#define PIN_IN3  3
#define PIN_IN4  4

// Button and LED
#define RUN_BUTTON   6
#define PIN_LED      5
#define RESET_BUTTON 7

// Button timing
#define DEBOUNCE_MS    50

// Motor speed (microseconds per half-step)
#define MOTOR_STEP_MIN_DELAY_US  667
#define MOTOR_STEP_MAX_DELAY_US  3000
#define MOTOR_RAMP_STEPS         100

// LED blink periods (ms)
#define LED_SLOW_BLINK_MS    1000
#define LED_FAST_BLINK_MS    200
#define LED_MEDIUM_BLINK_MS  500

// Calibration watchdog (5 minutes in ms)
#define CAL_WATCHDOG_MS  300000
```

- [ ] **Step 4: Write the failing stepper tests**

Replace `test/test_stepper/test_main.cpp` in full:

```cpp
// test/test_stepper/test_main.cpp
#include <Arduino.h>
#include <unity.h>
#include "../../src/config.h"
#include "../../src/stepper.h"

uint32_t _mock_millis        = 0;
uint32_t _mock_micros        = 0;
int      _mock_pin_states[32] = {};

void setUp() {
    _mock_millis = 0;
    _mock_micros = 0;
    for (int i = 0; i < 32; i++) _mock_pin_states[i] = HIGH;
    stepperResetCount();
    stepperSetDelay(0);  // delay=0: always step immediately in tests
}

void tearDown() {}

// --- Sequence / pattern tests (unchanged behaviour) ---

void test_half_step_sequence_has_eight_steps() {
    TEST_ASSERT_EQUAL(8, stepperSequenceLength());
}

void test_step_zero_energises_only_in1() {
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
    stepperSetDelay(0);
    TEST_ASSERT_EQUAL(0, stepperGetCount());
}

void test_step_reverse_decrements_index() {
    stepperResetCount();
    stepperSetDelay(0);
    stepperStep();
    TEST_ASSERT_EQUAL(0, stepperGetIndex());
    stepperStepReverse();
    TEST_ASSERT_EQUAL(7, stepperGetIndex());
}

void test_step_reverse_wraps_below_zero() {
    stepperResetCount();
    stepperSetDelay(0);
    stepperStepReverse();
    TEST_ASSERT_EQUAL(6, stepperGetIndex());
}

void test_step_reverse_full_cycle_returns_to_start() {
    stepperResetCount();
    stepperSetDelay(0);
    for (int i = 0; i < 8; i++) stepperStep();
    TEST_ASSERT_EQUAL(7, stepperGetIndex());
    for (int i = 0; i < 8; i++) stepperStepReverse();
    TEST_ASSERT_EQUAL(7, stepperGetIndex());
}

// --- Non-blocking timing tests (new) ---

void test_step_returns_true_when_delay_elapsed() {
    stepperSetDelay(1000);
    _mock_micros = 1000;  // exactly at threshold
    TEST_ASSERT_EQUAL(true, stepperStep());
}

void test_step_returns_false_before_delay_elapsed() {
    stepperSetDelay(1000);
    _mock_micros = 999;
    TEST_ASSERT_EQUAL(false, stepperStep());
}

void test_step_reverse_returns_false_before_delay_elapsed() {
    stepperSetDelay(1000);
    _mock_micros = 500;
    TEST_ASSERT_EQUAL(false, stepperStepReverse());
}

void test_step_does_not_advance_index_when_blocked() {
    stepperSetDelay(1000);
    _mock_micros = 0;
    int indexBefore = stepperGetIndex();
    stepperStep();
    TEST_ASSERT_EQUAL(indexBefore, stepperGetIndex());
}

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
    RUN_TEST(test_step_returns_true_when_delay_elapsed);
    RUN_TEST(test_step_returns_false_before_delay_elapsed);
    RUN_TEST(test_step_reverse_returns_false_before_delay_elapsed);
    RUN_TEST(test_step_does_not_advance_index_when_blocked);
    return UNITY_END();
}
```

- [ ] **Step 5: Run test_stepper — expect FAIL**

```bash
pio test -e native -f test_stepper
```

Expected: compilation errors — `stepperSetDelay` not defined, `stepperStep` return type mismatch.

- [ ] **Step 6: Update src/stepper.h**

```cpp
// src/stepper.h
#pragma once
#include <stdint.h>

void     stepperInit();
bool     stepperStep();
bool     stepperStepReverse();
void     stepperSetDelay(uint32_t us);
void     stepperStop();
void     stepperResetCount();
uint32_t stepperGetCount();

// Exposed for testing only
int     stepperSequenceLength();
uint8_t stepperSequencePattern(int index);
int     stepperGetIndex();
```

- [ ] **Step 7: Replace src/stepper.cpp**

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
    if (micros() - _lastStepUs < _delayUs) return false;
    _lastStepUs = micros();
    _stepIndex  = (_stepIndex + 1) % 8;
    applyPattern(SEQUENCE[_stepIndex]);
    _stepCount++;
    return true;
}

bool stepperStepReverse() {
    if (micros() - _lastStepUs < _delayUs) return false;
    _lastStepUs = micros();
    _stepIndex  = (_stepIndex + 7) % 8;
    applyPattern(SEQUENCE[_stepIndex]);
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
```

- [ ] **Step 8: Run test_stepper — expect PASS**

```bash
pio test -e native -f test_stepper
```

Expected: 13 tests PASS.

- [ ] **Step 9: Run all native tests — expect PASS**

```bash
pio test -e native
```

Expected: test_stepper (13) + test_button (4) + test_input (10) + test_controller (17) = 44 tests PASS.

Note: controller tests call `controllerHandleCommand()` directly. `controllerUpdate()` with `tickMotor()` calls the old `stepperStep()` as void — now it returns bool but the return value is ignored, which is valid C++ and still compiles. These tests remain green.

- [ ] **Step 10: Commit**

```bash
git add test/mocks/Arduino.h src/config.h src/stepper.h src/stepper.cpp \
        test/test_stepper/test_main.cpp test/test_button/test_main.cpp \
        test/test_input/test_main.cpp test/test_controller/test_main.cpp
git commit -m "feat: stepper non-blocking micros timing, stepperSetDelay, 3x speed config"
```

---

## Task 2: Motor ramp in controller

**Files:**
- Modify: `src/controller.cpp`

- [ ] **Step 1: Update tickMotor() and calibration speed in src/controller.cpp**

Replace the `tickMotor()` function and update the `CAL_WAIT → CAL_RUNNING` transition in `controllerHandleCommand()`, and add the `computeStepDelay` helper. No test file changes needed — ramp code is `#ifndef NATIVE` guarded so controller tests are unaffected.

**Add `computeStepDelay` immediately before `tickMotor()`:**

```cpp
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
```

**Replace `tickMotor()`:**

```cpp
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
```

**In `controllerHandleCommand()`, find the `CAL_WAIT` case and add `stepperSetDelay` when motor starts:**

Find:
```cpp
case CAL_WAIT:
    if (cmd == CMD_RUN) {
        _calSub = CAL_RUNNING;
        ledSetMode(LED_SOLID);
        Serial.println("[CAL] Motor started");
    }
```

Replace with:
```cpp
case CAL_WAIT:
    if (cmd == CMD_RUN) {
        _calSub = CAL_RUNNING;
        ledSetMode(LED_SOLID);
#ifndef NATIVE
        stepperSetDelay(MOTOR_STEP_MIN_DELAY_US);
#endif
        Serial.println("[CAL] Motor started");
    }
```

- [ ] **Step 2: Run all native tests — expect PASS**

```bash
pio test -e native
```

Expected: 44 tests PASS. In native builds, `stepperSetDelay` and `computeStepDelay` are guarded out. `tickMotor()` calls `stepperStep()` which returns bool; `if (stepped)` correctly gates `_stepsDone` increment. Controller tests that advance the motor via `controllerUpdate()` still work because `_delayUs = 0` (reset by `stepperResetCount()` in `controllerTestReset()`).

- [ ] **Step 3: Build for ESP32-C3**

```bash
pio run -e esp32-c3-devkitc-02
```

Expected: `SUCCESS`.

- [ ] **Step 4: Commit**

```bash
git add src/controller.cpp
git commit -m "feat: motor ramp acceleration/deceleration over 100 steps, 3x top speed"
```

---

## Task 3: BLE module

**Files:**
- Modify: `src/controller.h`
- Modify: `src/controller.cpp`
- Create: `src/ble.h`
- Create: `src/ble.cpp`
- Modify: `src/main.cpp`

- [ ] **Step 1: Add `controllerGetTotalSteps()` to src/controller.h**

Add one line to the getters section:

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
uint32_t       controllerGetTotalSteps();
CalSubState    controllerGetCalSubState();

// Exposed for testing only
void controllerHandleCommand(Command cmd);
void controllerTestReset();
void controllerTestSetTotalSteps(uint32_t steps);
void controllerTestSetPosition(DevicePosition pos);
void controllerTestSetCalibrated(bool calibrated);
```

- [ ] **Step 2: Add getter implementation to src/controller.cpp**

In the `// --- Getters ---` section, add after `controllerGetStepsDone()`:

```cpp
uint32_t controllerGetTotalSteps()    { return _totalSteps; }
```

- [ ] **Step 3: Run all native tests — expect PASS**

```bash
pio test -e native
```

Expected: 44 tests PASS (getter addition is trivial, no test changes needed).

- [ ] **Step 4: Create src/ble.h**

```cpp
// src/ble.h
#pragma once
#include "input.h"

void    bleInit();
void    bleUpdate();
Command bleGetCommand();
```

- [ ] **Step 5: Create src/ble.cpp**

```cpp
// src/ble.cpp
#ifndef NATIVE
#include "ble.h"
#include "controller.h"
#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include <stdio.h>
#include <string.h>

#define SERVICE_UUID     "12345678-1234-1234-1234-123456789abc"
#define STATUS_CHAR_UUID "12345678-1234-1234-1234-123456789a01"
#define CMD_CHAR_UUID    "12345678-1234-1234-1234-123456789a02"

static BLEServer*         _server          = nullptr;
static BLECharacteristic* _statusChar      = nullptr;
static bool               _clientConnected = false;
static Command            _pendingCmd      = CMD_NONE;

// Cached state for change detection — initialised to sentinel values
static DeviceMode     _lastMode  = (DeviceMode)0xFF;
static DevicePosition _lastPos   = (DevicePosition)0xFF;
static uint32_t       _lastDone  = 0xFFFFFFFFu;

static void buildStatus(char* buf, size_t len) {
    DeviceMode     mode  = controllerGetMode();
    DevicePosition pos   = controllerGetPosition();
    uint32_t       done  = controllerGetStepsDone();
    uint32_t       total = controllerGetTotalSteps();

    if (mode == MODE_CALIBRATION) {
        snprintf(buf, len, "CALIBRATION");
    } else if (mode == MODE_RUNNING || mode == MODE_PAUSED) {
        snprintf(buf, len, "%s|%u/%u",
                 mode == MODE_RUNNING ? "RUNNING" : "PAUSED",
                 (unsigned)done, (unsigned)total);
    } else {
        const char* posStr = (pos == POS_OPEN)   ? "OPEN"
                           : (pos == POS_CLOSED) ? "CLOSED"
                                                 : "UNKNOWN";
        snprintf(buf, len, "IDLE|%s", posStr);
    }
}

class _ServerCB : public BLEServerCallbacks {
    void onConnect(BLEServer*) override {
        _clientConnected = true;
    }
    void onDisconnect(BLEServer* srv) override {
        _clientConnected = false;
        delay(500);
        srv->startAdvertising();
    }
};

class _CmdCB : public BLECharacteristicCallbacks {
    void onWrite(BLECharacteristic* c) override {
        std::string val = c->getValue();
        if (val == "run") _pendingCmd = CMD_RUN;
    }
};

void bleInit() {
    BLEDevice::init("SmartBlind");

    _server = BLEDevice::createServer();
    _server->setCallbacks(new _ServerCB());

    BLEService* svc = _server->createService(SERVICE_UUID);

    _statusChar = svc->createCharacteristic(
        STATUS_CHAR_UUID,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY
    );
    _statusChar->addDescriptor(new BLE2902());

    BLECharacteristic* cmdChar = svc->createCharacteristic(
        CMD_CHAR_UUID,
        BLECharacteristic::PROPERTY_WRITE
    );
    cmdChar->setCallbacks(new _CmdCB());

    svc->start();
    BLEDevice::startAdvertising();

    Serial.println("[BLE] Advertising as SmartBlind");
}

void bleUpdate() {
    DeviceMode     mode = controllerGetMode();
    DevicePosition pos  = controllerGetPosition();
    uint32_t       done = controllerGetStepsDone();

    bool changed = (mode != _lastMode) || (pos != _lastPos) ||
                   (mode == MODE_RUNNING && done != _lastDone);

    if (changed) {
        _lastMode = mode;
        _lastPos  = pos;
        _lastDone = done;

        char buf[32];
        buildStatus(buf, sizeof(buf));
        _statusChar->setValue((uint8_t*)buf, strlen(buf));
        if (_clientConnected) _statusChar->notify();
    }
}

Command bleGetCommand() {
    Command c  = _pendingCmd;
    _pendingCmd = CMD_NONE;
    return c;
}
#endif
```

- [ ] **Step 6: Update src/controller.cpp — include ble.h and add BLE calls to controllerUpdate()**

Add near the top of `controller.cpp` (after existing includes):

```cpp
#ifndef NATIVE
#include "ble.h"
#endif
```

Replace `controllerUpdate()`:

```cpp
void controllerUpdate() {
    inputUpdate();
    controllerHandleCommand(inputGetCommand());

#ifndef NATIVE
    bleUpdate();
    controllerHandleCommand(bleGetCommand());
#endif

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
```

- [ ] **Step 7: Update src/main.cpp**

```cpp
// src/main.cpp
#include <Arduino.h>
#include "stepper.h"
#include "input.h"
#include "led.h"
#include "ble.h"
#include "controller.h"

void setup() {
    Serial.begin(115200);
    delay(100);
    stepperInit();
    inputInit();
    ledInit();
    bleInit();
    controllerInit();
}

void loop() {
    controllerUpdate();
}
```

- [ ] **Step 8: Run all native tests — expect PASS**

```bash
pio test -e native
```

Expected: 44 tests PASS. BLE code is entirely `#ifndef NATIVE` guarded and never compiled in the native environment.

- [ ] **Step 9: Build for ESP32-C3**

```bash
pio run -e esp32-c3-devkitc-02
```

Expected: `SUCCESS`. If you see a BLE-related linker error, ensure `platform = espressif32` is at a recent version (`pio pkg update`).

- [ ] **Step 10: Commit**

```bash
git add src/controller.h src/controller.cpp src/ble.h src/ble.cpp src/main.cpp
git commit -m "feat: BLE GATT interface — status notifications, run command"
```

---

## Hardware Verification Checklist

**Motor acceleration:**
- [ ] Motor ramps up audibly/visibly at start of run
- [ ] Motor ramps down before reaching target position
- [ ] Short moves (< 200 steps, e.g. during early calibration) run at safe constant speed
- [ ] Calibration motor runs at full speed throughout

**BLE:**
- [ ] Device appears as `"SmartBlind"` in phone BLE scanner
- [ ] Phone can connect and read status characteristic
- [ ] Status reads `"IDLE|UNKNOWN"` before calibration
- [ ] After calibration: status reads `"IDLE|OPEN"` or `"IDLE|CLOSED"`
- [ ] Physical RUN button press → phone receives `"RUNNING|0/N"` notification then step-count updates
- [ ] Motor completing → phone receives `"IDLE|OPEN"` or `"IDLE|CLOSED"` notification
- [ ] Phone writes `"run"` → motor starts; phone receives `"RUNNING|..."` notification
- [ ] Phone writes `"run"` again while running → pauses; phone receives `"PAUSED|..."` notification
- [ ] Disconnecting phone → device restarts advertising and phone can reconnect