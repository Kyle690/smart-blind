#include <Arduino.h>
#include "stepper.h"
#include "button.h"
#include "led.h"
#include "calibration.h"

void setup() {
    stepperInit();
    buttonInit();
    ledInit();
    calibrationInit();
}

void loop() {
    calibrationUpdate();
}