// src/input.h
#pragma once

enum Command { CMD_NONE, CMD_SHORT, CMD_LONG, CMD_STATUS };

void    inputInit();
void    inputUpdate();
Command inputGetCommand();

// Exposed for testing only
Command parseSerialLine(const char* line);
