





# Reset Button Calibration Design

**Date:** 2026-06-14

## Overview

Introduce a dedicated RESET button (pin 7) for entering and exiting calibration mode, replacing the previous long-press-to-calibrate gesture on the single RUN button. The RUN button (pin 6) handles all motor control in every mode.

## Scope of Change

| File | Change |
|------|--------|
| `src/button.h` | Struct-based API; remove `BTN_LONG` |
| `src/button.cpp` | Implement struct API; remove long-press state machine |
| `src/input.h` | Remove `CMD_LONG`; rename `CMD_SHORT` → `CMD_RUN`; add `CMD_RESET` |
| `src/input.cpp` | Two `ButtonHandle` instances; update serial command strings |
| `src/controller.cpp` | Replace `CMD_LONG` with `CMD_RESET`; replace `CMD_SHORT` with `CMD_RUN`; update boot message |
| `test/mocks/Arduino.h` | `_mock_pin_state` → `_mock_pin_states[32]` array |
| `test/test_button/test_main.cpp` | Update to new struct API; remove long-press tests |
| `test/test_input/test_main.cpp` | Two buttons; new command names; new serial strings |
| `test/test_controller/test_main.cpp` | `CMD_LONG` → `CMD_RESET`; `CMD_SHORT` → `CMD_RUN` |

## Section 1: Button Module

### button.h

`BTN_LONG` is removed. The event enum becomes:

```cpp
enum ButtonEvent { BTN_NONE, BTN_SHORT };
```

State is held in a `ButtonHandle` struct. All functions take a pointer to it:

```cpp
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

### button.cpp

The state machine simplifies to two states (`BS_IDLE`, `BS_PRESSED`). `BS_LONG_HELD` is removed. `buttonUpdate` reads `btn->pin` via `digitalRead`. All static variables move into the struct fields.

### Arduino mock

`_mock_pin_state` (single int) is replaced by `_mock_pin_states[32]` (array indexed by pin number), initialised to `HIGH`. `digitalRead(pin)` returns `_mock_pin_states[pin]`. Test files that previously set `_mock_pin_state` are updated to set `_mock_pin_states[RUN_BUTTON]` or `_mock_pin_states[RESET_BUTTON]`.

## Section 2: Input Module

### input.h

```cpp
enum Command { CMD_NONE, CMD_RUN, CMD_RESET, CMD_STATUS };
```

`CMD_LONG` is removed. `CMD_SHORT` is renamed `CMD_RUN`.

### input.cpp

Two `ButtonHandle` instances at file scope:

```cpp
static ButtonHandle _runBtn;
static ButtonHandle _resetBtn;
```

`inputInit()` calls `buttonInit` for each:

```cpp
buttonInit(&_runBtn,   RUN_BUTTON);
buttonInit(&_resetBtn, RESET_BUTTON);
```

`inputUpdate()` updates both handles each cycle. RUN button is checked first; if it fires, RESET is not checked that cycle (first-event-wins). Serial commands: `"run"` → `CMD_RUN`, `"reset"` → `CMD_RESET`, `"status"` → `CMD_STATUS`. `"short"` and `"long"` are removed.

## Section 3: Controller State Machine

`CMD_SHORT` → `CMD_RUN` and `CMD_LONG` → `CMD_RESET` throughout. Full transition table:

| Mode | Command | Result |
|------|---------|--------|
| IDLE | CMD_RUN | Start motor run (if calibrated); warn if `POS_UNKNOWN` |
| IDLE | CMD_RESET | → `MODE_CALIBRATION` / `CAL_WAIT`; LED fast blink |
| CAL_WAIT | CMD_RUN | → `CAL_RUNNING`; LED solid; start motor |
| CAL_WAIT | CMD_RESET | Abort → `MODE_IDLE`; LED off if calibrated, slow blink if not |
| CAL_RUNNING | CMD_RUN | Stop motor; save steps → `CAL_DONE`; LED fast blink |
| CAL_DONE | CMD_RESET | Exit → `MODE_IDLE`; LED off if calibrated, slow blink if not |
| RUNNING | CMD_RUN | → `MODE_PAUSED`; stop motor; LED slow blink |
| RUNNING | CMD_RESET | Ignored (motor is running) |
| PAUSED | CMD_RUN | → `MODE_RUNNING` (returning); LED medium blink |
| PAUSED | CMD_RESET | → `MODE_CALIBRATION` / `CAL_WAIT`; LED fast blink; paused position abandoned |

Boot message: `"(press reset button to calibrate)"` replaces `"(long-press button to calibrate)"`.

## Constraints

- RESET is only blocked in `MODE_RUNNING`. It is valid in IDLE and PAUSED.
- Entering calibration from PAUSED discards `_stepsDone` and the paused direction — the stepper count is reset by the calibration entry path.
- No long-press detection anywhere in the system after this change.