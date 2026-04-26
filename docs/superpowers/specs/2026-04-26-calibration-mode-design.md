# Smart Blind — Calibration Mode Design

**Date:** 2026-04-26
**Hardware:** ESP32-C3-DevKitC-02, 28BYJ-48 stepper motor, ULN2003 driver, 1 button, 1 LED

---

## Overview

Calibration mode lets the user teach the device the full travel distance (closed → open) by running the motor and counting steps. The step count is saved to NVS and used as the reference for future open/close sequences.

---

## Hardware Pin Assignments

| Pin    | Purpose         |
|--------|-----------------|
| GPIO 0 | ULN2003 IN1     |
| GPIO 1 | ULN2003 IN2     |
| GPIO 2 | ULN2003 IN3     |
| GPIO 3 | ULN2003 IN4     |
| GPIO 5 | Button (single) |
| GPIO 6 | LED             |

GPIO 4, 7, 8, 10 reserved for future use. Button wired with internal pull-up (active LOW).

---

## State Machine

Three states:

| State         | Description                                              |
|---------------|----------------------------------------------------------|
| `IDLE`        | Normal operation, waiting for long-press                 |
| `CAL_WAIT`    | Calibration entered, LED fast-blinks, waiting for input  |
| `CAL_RUNNING` | Motor running, counting steps, waiting for stop input    |

### Transitions

| From          | Trigger              | To            | Action                          |
|---------------|----------------------|---------------|---------------------------------|
| `IDLE`        | Long-press (≥2s)     | `CAL_WAIT`    | Start LED fast-blink            |
| `CAL_WAIT`    | Short-press          | `CAL_RUNNING` | Start motor, begin step count   |
| `CAL_WAIT`    | Long-press (≥2s)     | `IDLE`        | Abort calibration               |
| `CAL_RUNNING` | Short-press          | `IDLE`        | Stop motor, save steps to NVS   |
| `CAL_RUNNING` | Long-press (≥2s)     | `IDLE`        | Stop motor, discard step count  |

---

## Motor Control

- **Mode:** Half-step (8-step electrical cycle, 2048 steps/revolution)
- **Coil pins:** GPIO 0–3 (IN1–IN4)
- **Step delay:** `MOTOR_STEP_DELAY_MS` (default 2ms, tunable via config.h)
- **Direction:** `MOTOR_DIRECTION` constant (open direction set at compile time)
- **Coil de-energisation:** All coil pins set LOW when motor is not moving to prevent heat buildup

---

## Persistence (NVS)

| Key           | Type       | Description                              |
|---------------|------------|------------------------------------------|
| `total_steps` | `uint32_t` | Step count from fully closed → fully open |

- Read on boot; if missing or zero the device is considered **uncalibrated**
- Written only on a successful short-press stop at end of `CAL_RUNNING`
- Discarded (not written) if calibration is aborted via long-press

---

## LED Feedback

| State / Condition       | Behaviour               | Timing constant          |
|-------------------------|-------------------------|--------------------------|
| `IDLE`, uncalibrated    | Slow blink              | `LED_SLOW_BLINK_MS` (1000ms) |
| `IDLE`, calibrated      | Off                     | —                        |
| `CAL_WAIT`              | Fast blink              | `LED_FAST_BLINK_MS` (200ms)  |
| `CAL_RUNNING`           | Solid on                | —                        |

---

## Config Constants (config.h)

| Constant              | Default | Description                        |
|-----------------------|---------|------------------------------------|
| `PIN_IN1`–`PIN_IN4`   | 0–3     | Stepper coil pins                  |
| `PIN_BUTTON`          | 5       | Single control button              |
| `PIN_LED`             | 6       | Status LED                         |
| `LONG_PRESS_MS`       | 2000    | Long-press threshold (ms)          |
| `MOTOR_STEP_DELAY_MS` | 2       | Delay between steps (ms)           |
| `MOTOR_DIRECTION`     | 1       | 1 or -1 for open direction         |
| `LED_SLOW_BLINK_MS`   | 1000    | Slow blink period (ms)             |
| `LED_FAST_BLINK_MS`   | 200     | Fast blink period (ms)             |

---

## Out of Scope (Future)

- Open/close sequences using saved `total_steps`
- Position tracking during normal operation
- Any network/remote control interface