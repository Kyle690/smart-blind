// src/input.cpp
#include "input.h"
#include "button.h"
#include "config.h"
#include <Arduino.h>
#include <string.h>

static Command      _command  = CMD_NONE;
static ButtonHandle _runBtn;
static ButtonHandle _resetBtn;

void inputInit() {
    buttonInit(&_runBtn,   RUN_BUTTON);
    buttonInit(&_resetBtn, RESET_BUTTON);
    _command = CMD_NONE;
}

Command parseSerialLine(const char* line) {
    if (strcmp(line, "run")    == 0) return CMD_RUN;
    if (strcmp(line, "reset")  == 0) return CMD_RESET;
    if (strcmp(line, "status") == 0) return CMD_STATUS;
    return CMD_NONE;
}

void inputUpdate() {
    buttonUpdate(&_runBtn);
    buttonUpdate(&_resetBtn);

    ButtonEvent runEv   = buttonGetEvent(&_runBtn);
    ButtonEvent resetEv = buttonGetEvent(&_resetBtn);

    if (_command != CMD_NONE) return;

    if (runEv   == BTN_SHORT) { Serial.println("[BTN] RUN pressed");   _command = CMD_RUN;   return; }
    if (resetEv == BTN_SHORT) { Serial.println("[BTN] RESET pressed"); _command = CMD_RESET; return; }

#ifndef NATIVE
    if (Serial.available()) {
        String line = Serial.readStringUntil('\n');
        line.trim();
        Command c = parseSerialLine(line.c_str());
        if (c != CMD_NONE) _command = c;
    }
#endif
}

Command inputGetCommand() {
    Command c = _command;
    _command  = CMD_NONE;
    return c;
}
