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

    bool pressed = (raw == LOW);

    switch (_state) {
        case BS_IDLE:
            // Apply debounce only when detecting initial press
            if (pressed && (now - _lastChange >= DEBOUNCE_MS)) {
                _pressStart = now;
                _state      = BS_PRESSED;
            }
            break;

        case BS_PRESSED:
            if (!pressed) {
                _pressStart = 0;
                _event = BTN_SHORT;
                _state = BS_IDLE;
            } else if (now - _pressStart >= LONG_PRESS_MS) {
                _event = BTN_LONG;
                _state = BS_LONG_HELD;
            }
            break;

        case BS_LONG_HELD:
            if (!pressed) {
                _pressStart = 0;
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
