#pragma once

enum LedMode { LED_OFF, LED_SOLID, LED_SLOW_BLINK, LED_MEDIUM_BLINK, LED_FAST_BLINK };

void ledInit();
void ledSetMode(LedMode mode);
void ledUpdate();