// test/test_button/test_main.cpp
#include <Arduino.h>
#include <unity.h>
#include "../../src/config.h"
#include "../../src/button.h"

uint32_t _mock_millis        = 0;
uint32_t _mock_micros        = 0;
int      _mock_pin_states[32] = {};

static ButtonHandle _btn;

void setUp() {
    _mock_millis = 0;
    _mock_micros = 0;
    for (int i = 0; i < 32; i++) _mock_pin_states[i] = HIGH;
    buttonInit(&_btn, RUN_BUTTON);
}

void tearDown() {}

void test_no_event_when_idle() {
    buttonUpdate(&_btn);
    TEST_ASSERT_EQUAL(BTN_NONE, buttonGetEvent(&_btn));
}

void test_short_press_detected_on_release() {
    _mock_pin_states[RUN_BUTTON] = LOW;
    _mock_millis = 0;
    buttonUpdate(&_btn);
    TEST_ASSERT_EQUAL(BTN_NONE, buttonGetEvent(&_btn));

    _mock_millis = DEBOUNCE_MS + 1;
    buttonUpdate(&_btn);

    _mock_millis = DEBOUNCE_MS + 100;
    _mock_pin_states[RUN_BUTTON] = HIGH;
    buttonUpdate(&_btn);
    TEST_ASSERT_EQUAL(BTN_SHORT, buttonGetEvent(&_btn));
}

void test_no_event_before_debounce_clears() {
    _mock_pin_states[RUN_BUTTON] = LOW;
    _mock_millis = 0;
    buttonUpdate(&_btn);

    _mock_millis = DEBOUNCE_MS - 1;
    _mock_pin_states[RUN_BUTTON] = HIGH;
    buttonUpdate(&_btn);
    TEST_ASSERT_EQUAL(BTN_NONE, buttonGetEvent(&_btn));
}

void test_event_consumed_after_get() {
    _mock_pin_states[RUN_BUTTON] = LOW;
    _mock_millis = 0;
    buttonUpdate(&_btn);
    _mock_millis = DEBOUNCE_MS + 1;
    buttonUpdate(&_btn);
    _mock_millis += 100;
    _mock_pin_states[RUN_BUTTON] = HIGH;
    buttonUpdate(&_btn);
    buttonGetEvent(&_btn);
    TEST_ASSERT_EQUAL(BTN_NONE, buttonGetEvent(&_btn));
}

int main(int argc, char **argv) {
    UNITY_BEGIN();
    RUN_TEST(test_no_event_when_idle);
    RUN_TEST(test_short_press_detected_on_release);
    RUN_TEST(test_no_event_before_debounce_clears);
    RUN_TEST(test_event_consumed_after_get);
    return UNITY_END();
}
