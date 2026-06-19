# BLE Design

**Date:** 2026-06-19

## Overview

Add Bluetooth Low Energy to the Smart Blind controller so a phone app can read device status and trigger open/pause/close. BLE is a self-contained module polled each tick from `controllerUpdate()`, with no changes to the input layer or existing tests.

## Scope of Change

| File | Change |
|------|--------|
| `src/ble.h` | New — BLE module API |
| `src/ble.cpp` | New — BLE implementation (ESP32 only, `#ifndef NATIVE` guarded) |
| `src/controller.h` | Add `controllerGetTotalSteps()` getter |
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
    if (_mode == MODE_CALIBRATION && _calSub == CAL_RUNNING) stepperStep();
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

## Testing

All 40 existing native tests are unaffected — BLE code is entirely `#ifndef NATIVE` guarded. No new native tests are added (BLE stack cannot be simulated in the native environment). Hardware verification is the test path for BLE.

## Hardware Verification Checklist

- [ ] Device advertises as `"SmartBlind"` in phone BLE scanner
- [ ] Phone can connect and read status characteristic
- [ ] Status reads `"IDLE|UNKNOWN"` before calibration
- [ ] After calibration: status reads `"IDLE|OPEN"` or `"IDLE|CLOSED"`
- [ ] Pressing physical RUN button → phone receives `"RUNNING|..."` notification
- [ ] Motor completing → phone receives `"IDLE|..."` notification
- [ ] Phone writes `"run"` → motor starts; phone receives `"RUNNING|..."` notification
- [ ] Phone writes `"run"` again while running → motor pauses; phone receives `"PAUSED|..."` notification
- [ ] Disconnecting phone → device restarts advertising, phone can reconnect
- [ ] All 40 native tests still pass after changes