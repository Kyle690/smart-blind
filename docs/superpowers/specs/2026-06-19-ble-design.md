# BLE + Motor Acceleration Design

**Date:** 2026-06-19

## Overview

Two independent improvements delivered together:
1. **BLE** — phone app can read device status and trigger open/pause/close via Bluetooth Low Energy
2. **Motor acceleration** — 3× speed increase with 100-step ramp-up and ramp-down for smooth, safe operation

BLE is a self-contained module polled each tick from `controllerUpdate()`. Motor acceleration is a non-blocking timing refactor in `stepper.cpp` with ramp logic in `controller.cpp`.

## Scope of Change

| File | Change |
|------|--------|
| `src/config.h` | Replace `MOTOR_STEP_DELAY_MS` with `MOTOR_STEP_MIN_DELAY_US`, `MOTOR_STEP_MAX_DELAY_US`, `MOTOR_RAMP_STEPS` |
| `src/stepper.h` | `stepperStep()`/`stepperStepReverse()` return `bool`; add `stepperSetDelay(uint32_t us)` |
| `src/stepper.cpp` | Non-blocking timing via `micros()`; remove `delay()` |
| `src/controller.h` | Add `controllerGetTotalSteps()` getter |
| `src/controller.cpp` | Ramp computation in `tickMotor()`; call `bleUpdate()`/`bleGetCommand()`; calibration uses full speed |
| `src/ble.h` | New — BLE module API |
| `src/ble.cpp` | New — BLE implementation (`#ifndef NATIVE` guarded) |
| `src/main.cpp` | Call `bleInit()` in `setup()` |
| `test/mocks/Arduino.h` | Add `_mock_micros` and `micros()` |
| `test/test_stepper/test_main.cpp` | Advance `_mock_micros` to trigger steps; update for bool return and new API |
| `src/controller.cpp` | Add getter; call `bleUpdate()`/`bleGetCommand()` in `controllerUpdate()` |
| `src/main.cpp` | Call `bleInit()` in `setup()` |

No changes to `src/input.h`, `src/input.cpp`, `src/button.h/cpp`, or any test files.

## Section 1: GATT Layout

One custom BLE service, two characteristics.

**Device name:** `"SmartBlind"`

**Service UUID:** `12345678-1234-1234-1234-123456789abc`

| Characteristic | UUID suffix | Properties | Description |
|----------------|-------------|------------|-------------|
| Status | `...9a01` | Read + Notify | Current device state as ASCII string |
| Command | `...9a02` | Write | Accepts `"run"` to trigger motor |

### Status String Format

```
"IDLE|OPEN"        — at rest, calibrated open
"IDLE|CLOSED"      — at rest, calibrated closed
"IDLE|UNKNOWN"     — not yet calibrated
"RUNNING|45/100"   — motor moving, 45 of 100 steps done
"PAUSED|30/100"    — paused mid-run
"CALIBRATION"      — in calibration mode
```

Position is omitted during RUNNING and PAUSED because `_position` in the controller reflects the *start* position (not the target), which would be misleading. The phone app infers direction from the preceding IDLE status — if the last IDLE was `"IDLE|CLOSED"`, a subsequent `"RUNNING"` means it is opening.

A notification is sent whenever mode or position changes — the phone hears immediately when the motor starts, pauses, or reaches its target.

### Command

Phone writes `"run"` to trigger the motor. The controller is context-aware:
- From `MODE_IDLE` (calibrated): starts motor in correct direction (open if closed, close if open)
- From `MODE_RUNNING`: pauses
- From `MODE_PAUSED`: reverses to start
- From `MODE_IDLE` (uncalibrated): ignored (controller prints warning)

The phone app labels its button "Open", "Close", or "Pause" based on the status notifications — no explicit open/close wire commands needed.

Calibration entry/exit is not exposed over BLE. It remains physical-button-only (RESET button).

## Section 2: Module API

```cpp
// src/ble.h
#pragma once

#include "input.h"

void    bleInit();
void    bleUpdate();
Command bleGetCommand();
```

`bleUpdate()` is called every tick. It reads controller state via public getters, detects changes, sends notifications, and drains any pending write from the command characteristic.

`bleGetCommand()` returns `CMD_RUN` if the phone wrote `"run"` this cycle, `CMD_NONE` otherwise. Consume-and-clear, same pattern as `inputGetCommand()`.

## Section 3: Integration

### controllerUpdate()

```cpp
void controllerUpdate() {
    inputUpdate();
    controllerHandleCommand(inputGetCommand());

#ifndef NATIVE
    bleUpdate();
    controllerHandleCommand(bleGetCommand());
#endif

    if (_mode == MODE_RUNNING) tickMotor();
    if (_mode == MODE_CALIBRATION && _calSub == CAL_RUNNING) stepperStep();  // non-blocking
    checkWatchdog();
    ledUpdate();
    streamStatus();
}
```

### setup() in main.cpp

```cpp
void setup() {
    Serial.begin(115200);
    delay(100);
    stepperInit();
    inputInit();
    ledInit();
    bleInit();
    controllerInit();
}
```

### New getter in controller.h/cpp

```cpp
uint32_t controllerGetTotalSteps();   // returns _totalSteps
```

## Section 4: ble.cpp Internals

### bleInit()

- Calls `BLEDevice::init("SmartBlind")`
- Creates BLE server with disconnect callback that restarts advertising
- Creates service with status (Read+Notify) and command (Write) characteristics
- Sets write callback on command characteristic to store received string
- Starts service and advertising

### bleUpdate()

Each call:
1. Reads `controllerGetMode()`, `controllerGetPosition()`, `controllerGetStepsDone()`, `controllerGetTotalSteps()`
2. Compares to cached previous values
3. If any changed: formats status string, updates status characteristic value, sends notification to connected client (if any)
4. Updates cache

### bleGetCommand()

- Checks internal command buffer (set by write callback)
- If buffer contains `"run"` → clears buffer, returns `CMD_RUN`
- Otherwise returns `CMD_NONE`

### Advertising

- Advertises continuously when no client is connected
- Advertising stops automatically when client connects (ESP32 default)
- Disconnect callback restarts advertising so the phone can reconnect

### Security

No pairing or PIN required. Open BLE connection. Appropriate for a home device on a local radio.

## Library

Uses `BLEDevice.h` from the ESP32 Arduino framework (`platform = espressif32`, `framework = arduino`). No additional `lib_deps` entry required.

---

## Motor Acceleration

### Section 1: Config Constants

Replace `MOTOR_STEP_DELAY_MS` in `config.h` with:

```cpp
#define MOTOR_STEP_MIN_DELAY_US  667   // full speed (~3× current 2ms)
#define MOTOR_STEP_MAX_DELAY_US  3000  // ramp start/end delay
#define MOTOR_RAMP_STEPS         100   // steps to accelerate / decelerate
```

### Section 2: Stepper API Changes

`stepperStep()` and `stepperStepReverse()` become non-blocking and return `bool` (true = step taken this tick). A new setter controls the inter-step delay:

```cpp
bool stepperStep();
bool stepperStepReverse();
void stepperSetDelay(uint32_t us);
```

Internally, `stepper.cpp` tracks `_lastStepUs` (set by `micros()` on each step). `stepperStep()` checks `micros() - _lastStepUs >= _delayUs` — if not enough time has elapsed it returns `false` immediately. The blocking `delay(MOTOR_STEP_DELAY_MS)` call is removed entirely.

### Section 3: Ramp Logic in controller.cpp

All acceleration intelligence lives in `tickMotor()`. A `computeStepDelay()` helper calculates the current delay based on position in the move:

```cpp
static uint32_t computeStepDelay(uint32_t stepsDone, uint32_t totalSteps) {
    const uint32_t ramp = MOTOR_RAMP_STEPS;
    const uint32_t minD = MOTOR_STEP_MIN_DELAY_US;
    const uint32_t maxD = MOTOR_STEP_MAX_DELAY_US;

    if (totalSteps < 2 * ramp)          return maxD;   // short move — no ramp
    if (stepsDone < ramp)               return maxD - (maxD - minD) * stepsDone / ramp;
    if (stepsDone >= totalSteps - ramp) return maxD - (maxD - minD) * (totalSteps - stepsDone) / ramp;
    return minD;
}
```

`tickMotor()` calls `stepperSetDelay(computeStepDelay(...))` then `if (stepperStep()) _stepsDone++` (only counting confirmed steps).

Calibration calls `stepperSetDelay(MOTOR_STEP_MIN_DELAY_US)` once on `CAL_WAIT → CAL_RUNNING` entry and runs at full speed throughout.

### Section 4: Testing Changes

`_mock_micros` (`uint32_t`) is added to `test/mocks/Arduino.h` alongside `_mock_millis`:

```cpp
extern uint32_t _mock_micros;
inline uint32_t micros() { return _mock_micros; }
```

`test/test_stepper/test_main.cpp` is updated:
- `setUp()` initialises `_mock_micros = 0` and calls `stepperSetDelay(0)` so steps fire immediately in tests (delay of 0 always passes the timing check)
- Existing step/sequence tests continue to work unchanged
- New tests verify: `stepperStep()` returns false when delay not elapsed; returns true and advances index when delay elapsed
- `stepperSetDelay(0)` is the canonical "always step" mode for tests

Controller and input tests are unaffected — they call `controllerHandleCommand()` directly.

---

## Testing Summary

| Test suite | Status after changes |
|------------|---------------------|
| `test_stepper` | Updated — new timing tests, `_mock_micros` added |
| `test_button` | Unaffected |
| `test_input` | Unaffected |
| `test_controller` | Unaffected |
| BLE | Hardware-only (no native BLE stack) |

## Hardware Verification Checklist

**BLE:**
- [ ] Device advertises as `"SmartBlind"` in phone BLE scanner
- [ ] Phone can connect and read status characteristic
- [ ] Status reads `"IDLE|UNKNOWN"` before calibration
- [ ] After calibration: status reads `"IDLE|OPEN"` or `"IDLE|CLOSED"`
- [ ] Pressing physical RUN button → phone receives `"RUNNING|..."` notification
- [ ] Motor completing → phone receives `"IDLE|..."` notification
- [ ] Phone writes `"run"` → motor starts; phone receives `"RUNNING|..."` notification
- [ ] Phone writes `"run"` again while running → motor pauses; phone receives `"PAUSED|..."` notification
- [ ] Disconnecting phone → device restarts advertising, phone can reconnect

**Motor acceleration:**
- [ ] Motor ramps up smoothly at start of run (audible/visible deceleration to full speed)
- [ ] Motor ramps down smoothly before reaching target position
- [ ] Short moves (< 200 steps) run at safe constant speed with no ramp
- [ ] Calibration runs at full speed throughout
- [ ] Native tests still pass (stepper: timing-aware; others: unchanged)