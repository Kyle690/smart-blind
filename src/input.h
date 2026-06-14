// src/input.h
#pragma once

enum Command { CMD_NONE, CMD_RUN, CMD_RESET, CMD_STATUS };

void    inputInit();
void    inputUpdate();
Command inputGetCommand();

// Exposed for testing only
Command parseSerialLine(const char* line);
