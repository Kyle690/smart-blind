// test/mocks/Arduino.h
#pragma once
#include <stdint.h>
#include <string.h>

extern uint32_t _mock_millis;
extern uint32_t _mock_micros;
extern int      _mock_pin_states[32];

inline uint32_t millis()                 { return _mock_millis; }
inline uint32_t micros()                 { return _mock_micros; }
inline void     delay(uint32_t)          {}
inline void     digitalWrite(int, int)   {}
inline int      digitalRead(int pin)     { return _mock_pin_states[pin]; }
inline void     pinMode(int, int)        {}

#define OUTPUT       1
#define INPUT        0
#define INPUT_PULLUP 2
#define HIGH         1
#define LOW          0

struct _SerialMock {
    void begin(long) {}
    explicit operator bool() const { return true; }
    template<typename T> void print(T)   {}
    template<typename T> void println(T) {}
    void println() {}
    int  available() { return 0; }
};
static _SerialMock Serial;