// src/button.h
#pragma once

enum ButtonEvent { BTN_NONE, BTN_SHORT, BTN_LONG };

void        buttonInit();
void        buttonUpdate();
ButtonEvent buttonGetEvent();
