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
    if (_mode != LED_SLOW_BLINK && _mode != LED_MEDIUM_BLINK && _mode != LED_FAST_BLINK) return;

    uint32_t period = (_mode == LED_SLOW_BLINK)   ? LED_SLOW_BLINK_MS   :
                      (_mode == LED_MEDIUM_BLINK)  ? LED_MEDIUM_BLINK_MS :
                                                     LED_FAST_BLINK_MS;
    uint32_t now    = millis();

    if (now - _lastToggle >= period) {
        _lastToggle = now;
        _ledState   = (_ledState == LOW) ? HIGH : LOW;
        digitalWrite(PIN_LED, _ledState);
    }
}