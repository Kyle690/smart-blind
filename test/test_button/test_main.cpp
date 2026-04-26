// test/test_button/test_main.cpp
#include <Arduino.h>
#include <unity.h>
#include "../../src/config.h"
#include "../../src/button.h"

// Satisfy extern declarations in Arduino.h
uint32_t _mock_millis    = 0;
int      _mock_pin_state = HIGH;

void setUp() {
    _mock_millis    = 0;
    _mock_pin_state = HIGH;
    buttonInit();
}

void tearDown() {}

void test_no_event_when_idle() {
    buttonUpdate();
    TEST_ASSERT_EQUAL(BTN_NONE, buttonGetEvent());
}

void test_short_press_detected_on_release() {
    _mock_pin_state = LOW;
    _mock_millis    = 0;
    buttonUpdate();
    TEST_ASSERT_EQUAL(BTN_NONE, buttonGetEvent());

    _mock_millis    = DEBOUNCE_MS + 1;
    buttonUpdate();                       // debounce clears

    _mock_millis    = DEBOUNCE_MS + 100;
    _mock_pin_state = HIGH;               // release
    buttonUpdate();
    TEST_ASSERT_EQUAL(BTN_SHORT, buttonGetEvent());
}

void test_long_press_fires_while_button_held() {
    _mock_pin_state = LOW;
    _mock_millis    = 0;
    buttonUpdate();

    _mock_millis = DEBOUNCE_MS + 1;
    buttonUpdate();

    _mock_millis = DEBOUNCE_MS + LONG_PRESS_MS + 1;
    buttonUpdate();
    TEST_ASSERT_EQUAL(BTN_LONG, buttonGetEvent());
}

void test_no_short_press_emitted_after_long_press() {
    _mock_pin_state = LOW;
    _mock_millis    = 0;
    buttonUpdate();

    _mock_millis = DEBOUNCE_MS + 1;
    buttonUpdate();

    _mock_millis = DEBOUNCE_MS + LONG_PRESS_MS + 1;
    buttonUpdate();
    buttonGetEvent();  // consume BTN_LONG

    _mock_pin_state = HIGH;
    _mock_millis   += 50;
    buttonUpdate();
    TEST_ASSERT_EQUAL(BTN_NONE, buttonGetEvent());
}

void test_event_consumed_after_get() {
    _mock_pin_state = LOW;
    _mock_millis    = 0;
    buttonUpdate();

    _mock_millis    = DEBOUNCE_MS + 1;
    buttonUpdate();

    _mock_millis   += 100;
    _mock_pin_state = HIGH;
    buttonUpdate();

    buttonGetEvent();  // consume
    TEST_ASSERT_EQUAL(BTN_NONE, buttonGetEvent());
}

int main(int argc, char **argv) {
    UNITY_BEGIN();
    RUN_TEST(test_no_event_when_idle);
    RUN_TEST(test_short_press_detected_on_release);
    RUN_TEST(test_long_press_fires_while_button_held);
    RUN_TEST(test_no_short_press_emitted_after_long_press);
    RUN_TEST(test_event_consumed_after_get);
    return UNITY_END();
}
