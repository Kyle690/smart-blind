// src/button.h
#pragma once
#include <stdint.h>

enum ButtonEvent { BTN_NONE, BTN_SHORT };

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