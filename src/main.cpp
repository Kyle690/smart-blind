#include <Arduino.h>
#include "stepper.h"
#include "button.h"
#include "led.h"
#include "calibration.h"

void setup() {
    Serial.begin(115200);
    while (!Serial) {}
    Serial.println("[BOOT] Smart blind online");
    stepperInit();
    buttonInit();
    ledInit();
    calibrationInit();
}

void loop() {
    calibrationUpdate();
}