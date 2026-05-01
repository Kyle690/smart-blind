// src/input.cpp
#include "input.h"
#include "button.h"
#include "config.h"
#include <Arduino.h>
#include <string.h>

static Command _command = CMD_NONE;

void inputInit() {
    buttonInit();
    _command = CMD_NONE;
}

Command parseSerialLine(const char* line) {
    if (strcmp(line, "short")  == 0) return CMD_SHORT;
    if (strcmp(line, "long")   == 0) return CMD_LONG;
    if (strcmp(line, "status") == 0) return CMD_STATUS;
    return CMD_NONE;
}

void inputUpdate() {
    // Priority: button > serial. First event wins per cycle; pending command is never overwritten.
    buttonUpdate();
    ButtonEvent ev = buttonGetEvent();
    if (ev == BTN_SHORT && _command == CMD_NONE) { _command = CMD_SHORT; return; }
    if (ev == BTN_LONG  && _command == CMD_NONE) { _command = CMD_LONG;  return; }

    // Serial (hardware only)
#ifndef NATIVE
    if (Serial.available()) {
        String line = Serial.readStringUntil('\n');
        line.trim();
        Command c = parseSerialLine(line.c_str());
        if (c != CMD_NONE && _command == CMD_NONE) _command = c;
    }
#endif
}

Command inputGetCommand() {
    Command c = _command;
    _command  = CMD_NONE;
    return c;
}
