// src/main.cpp
#include <Arduino.h>
#include "stepper.h"
#include "input.h"
#include "led.h"
#include "controller.h"

void setup() {
    Serial.begin(115200);
    while (!Serial) {}
    stepperInit();
    inputInit();
    ledInit();
    controllerInit();
}

void loop() {
    controllerUpdate();
}
