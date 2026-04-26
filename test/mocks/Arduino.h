// test/mocks/Arduino.h
#pragma once
#include <stdint.h>

// Defined in each test_main.cpp — shared across all compilation units in that test binary
extern uint32_t _mock_millis;
extern int      _mock_pin_state;

inline uint32_t millis()               { return _mock_millis; }
inline void     delay(uint32_t)        {}
inline void     digitalWrite(int, int) {}
inline int      digitalRead(int)       { return _mock_pin_state; }
inline void     pinMode(int, int)      {}

#define OUTPUT       1
#define INPUT        0
#define INPUT_PULLUP 2
#define HIGH         1
#define LOW          0