# Smart Blind — Full State Machine Design

**Date:** 2026-04-28
**Hardware:** ESP32-C3-DevKitC-02, 28BYJ-48 stepper, ULN2003, 1 button, 1 LED

---

## Overview

Replaces the calibration-only state machine with a full device controller covering calibration, running, and pause modes. Introduces a command abstraction layer so button, serial, and future BLE inputs all feed the same state machine.

---

## Architecture

```
[Button] ──┐
[Serial] ──┤──▶ input.cpp ──▶ Command ──▶ controller.cpp ──▶ stepper.cpp
[BLE]    ──┘                                     │               led.cpp
                                                 ▼
                                              NVS (total_steps, position)
```

**Modules:**

| File | Role |
|------|------|
| `src/input.h/cpp` | Aggregates all command sources into a single `Command` enum |
| `src/controller.h/cpp` | Full state machine — MODE + POSITION + calibration sub-states |
| `src/stepper.h/cpp` | Motor driver — unchanged except adding reverse-step support |
| `src/button.h/cpp` | Button debounce + press classification — unchanged |
| `src/led.h/cpp` | LED modes — unchanged |
| `src/config.h` | Constants — add `LED_MEDIUM_BLINK_MS`, `CAL_WATCHDOG_MS` |

`calibration.h/cpp` is removed and replaced by `controller.h/cpp`.

---

## Command Enum

```cpp
enum Command { CMD_NONE, CMD_SHORT, CMD_LONG };
```

All input sources produce one of these three values. The controller never knows or cares about the source.

---

## Device State

### MODE

| Value | Description |
|-------|-------------|
| `MODE_IDLE` | Waiting for a command |
| `MODE_CALIBRATION` | Running the calibration sequence |
| `MODE_RUNNING` | Motor moving toward target position |
| `MODE_PAUSED` | Motor stopped mid-run |

### POSITION

| Value | Description |
|-------|-------------|
| `POS_UNKNOWN` | Uncalibrated or position lost |
| `POS_OPEN` | Blind is fully open |
| `POS_CLOSED` | Blind is fully closed |

Both are persisted to NVS and restored on boot.

---

## Calibration Sub-States

Internal to the controller (not exposed in the header):

| Sub-state | LED | Trigger |
|-----------|-----|---------|
| `CAL_WAIT` | Fast blink | Short press → start motor (`CAL_RUNNING`) |
| `CAL_RUNNING` | Solid | Short press → save steps + `CAL_DONE` |
| `CAL_DONE` | Fast blink | Short press → `CAL_WAIT` (redo); Long press → `IDLE` |

**Watchdog:** 5-minute inactivity timer while in `MODE_CALIBRATION`. Resets on any command. On expiry → `MODE_IDLE`.

---

## State Transitions

### From IDLE

| Command | Condition | Action |
|---------|-----------|--------|
| `CMD_LONG` | Any | Enter `MODE_CALIBRATION` / `CAL_WAIT`. Reset step counter. |
| `CMD_SHORT` | Position known | Enter `MODE_RUNNING`. Set direction from position. |
| `CMD_SHORT` | `POS_UNKNOWN` | Stay in `IDLE`. Print `[WARN] Cannot run — position unknown, calibrate first`. |

### Calibration

| Sub-state | Command | Action |
|-----------|---------|--------|
| `CAL_WAIT` | `CMD_SHORT` | Start motor → `CAL_RUNNING` |
| `CAL_WAIT` | `CMD_LONG` | Abort → `MODE_IDLE` |
| `CAL_RUNNING` | `CMD_SHORT` | Stop motor, save `total_steps` + `position=POS_OPEN` to NVS → `CAL_DONE` |
| `CAL_DONE` | `CMD_SHORT` | Reset step counter → `CAL_WAIT` (redo) |
| `CAL_DONE` | `CMD_LONG` | Set `position=POS_OPEN` → `MODE_IDLE` |
| Any | Watchdog fires | Stop motor → `MODE_IDLE` |

### Running

| State | Command / Event | Action |
|-------|-----------------|--------|
| `MODE_RUNNING` | `CMD_SHORT` | Stop motor → `MODE_PAUSED` |
| `MODE_RUNNING` | Steps reach `total_steps` | Stop motor, flip position → `MODE_IDLE` |
| `MODE_PAUSED` | `CMD_SHORT` | Reverse motor from `_stepsDone` back to 0 → `MODE_IDLE`, position unchanged |

---

## Motor Direction

`config.h` defines `MOTOR_DIRECTION` (1 or -1) for the open direction. The stepper module gains a `stepperStepReverse()` function that walks the sequence backward. The controller passes direction implicitly by calling `stepperStep()` or `stepperStepReverse()`.

During RUNNING:
- `POS_CLOSED` → call `stepperStep()` (open direction)
- `POS_OPEN` → call `stepperStepReverse()` (close direction)

During PAUSED → reverse:
- Whichever direction was active, swap to the other.

`_stepsDone` tracks progress: increments on forward step, decrements on reverse step.

---

## NVS Persistence

| Key | Type | Description |
|-----|------|-------------|
| `total_steps` | `uint32_t` | Full travel step count from calibration |
| `position` | `uint8_t` | 0=unknown, 1=open, 2=closed |

Read on boot. Written after successful calibration and after each completed run.

---

## Input Module (`input.cpp`)

`inputUpdate()` — called every loop:
1. Calls `buttonUpdate()`, reads `buttonGetEvent()`, maps to `Command`
2. Checks `Serial.available()`, reads a line, maps text to `Command`:
   - `"short"` → `CMD_SHORT`
   - `"long"` → `CMD_LONG`
   - `"status"` → prints current status immediately (does not produce a Command)

`inputGetCommand()` — returns and clears the pending command (consume-once).

---

## Serial Protocol

**Input commands (line-terminated):**

| Command | Effect |
|---------|--------|
| `short` | Equivalent to short button press |
| `long` | Equivalent to long button press |
| `status` | Immediately prints current device status |

**Boot sequence:**
```
================================
  Smart Blind Controller v1.0
================================
[BOOT] Calibrated:  yes
[BOOT] Total steps: 4096
[BOOT] Position:    OPEN
[BOOT] Mode:        IDLE
[BOOT] Ready.
================================
```

**Streaming status** (every 500ms at rest, 250ms while motor is running):
```
[STATUS] mode=IDLE        position=OPEN    steps=-
[STATUS] mode=RUNNING     position=CLOSING steps=12/4096
[STATUS] mode=PAUSED      position=CLOSING steps=512/4096
[STATUS] mode=CALIBRATION(CAL_RUNNING)     steps=128
```

**Event log (one-shot on state changes):**
```
[CAL]  Entered calibration mode
[CAL]  Motor started
[CAL]  Saved 4096 steps — position=OPEN
[CAL]  Calibration complete — long-press to exit
[CAL]  Exited calibration — mode=IDLE
[RUN]  Opening blind (4096 steps)
[RUN]  Closing blind (4096 steps)
[RUN]  Paused at step 512
[RUN]  Reversing to start
[RUN]  Reached target — position=OPEN
[RUN]  Reached target — position=CLOSED
[WARN] Cannot run — position unknown, calibrate first
[WARN] Calibration watchdog expired — returning to IDLE
```

---

## LED Feedback

| State | LED | Constant |
|-------|-----|----------|
| `IDLE`, uncalibrated | Slow blink (1 Hz) | `LED_SLOW_BLINK_MS` (1000) |
| `IDLE`, calibrated | Off | — |
| `CALIBRATION` CAL_WAIT / CAL_DONE | Fast blink (5 Hz) | `LED_FAST_BLINK_MS` (200) |
| `CALIBRATION` CAL_RUNNING | Solid | — |
| `RUNNING` | Medium blink | `LED_MEDIUM_BLINK_MS` (500) |
| `PAUSED` | Slow blink (1 Hz) | `LED_SLOW_BLINK_MS` (1000) |

---

## New Config Constants

| Constant | Value | Description |
|----------|-------|-------------|
| `LED_MEDIUM_BLINK_MS` | 500 | Blink period during RUNNING |
| `CAL_WATCHDOG_MS` | 300000 | Calibration inactivity timeout (5 min) |

---

## Out of Scope

- BLE command source (architecture supports it via input.cpp, not implemented)
- Any network/OTA interface
- Multiple blinds / grouping