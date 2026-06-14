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