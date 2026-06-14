// src/config.h
#pragma once

// Stepper coil pins (ULN2003 IN1–IN4)
#define PIN_IN1  0
#define PIN_IN2  1
#define PIN_IN3  2
#define PIN_IN4  3

// Button and LED
#define RUN_BUTTON  6
#define PIN_LED     5
#define RESET_BUTTON 7

// Button timing
#define DEBOUNCE_MS    50

// Motor
#define MOTOR_STEP_DELAY_MS  2

// LED blink periods (ms)
#define LED_SLOW_BLINK_MS    1000
#define LED_FAST_BLINK_MS    200
#define LED_MEDIUM_BLINK_MS  500

// Calibration watchdog (5 minutes in ms)
#define CAL_WATCHDOG_MS  300000
