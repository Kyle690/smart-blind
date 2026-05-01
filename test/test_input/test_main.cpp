// test/test_input/test_main.cpp
#include <Arduino.h>
#include <unity.h>
#include "../../src/config.h"
#include "../../src/input.h"

uint32_t _mock_millis    = 0;
int      _mock_pin_state = HIGH;

void setUp() {
    _mock_millis    = 0;
    _mock_pin_state = HIGH;
    inputInit();
}

void tearDown() {}

// --- parseSerialLine tests ---

void test_parse_short_returns_cmd_short() {
    TEST_ASSERT_EQUAL(CMD_SHORT, parseSerialLine("short"));
}

void test_parse_long_returns_cmd_long() {
    TEST_ASSERT_EQUAL(CMD_LONG, parseSerialLine("long"));
}

void test_parse_status_returns_cmd_status() {
    TEST_ASSERT_EQUAL(CMD_STATUS, parseSerialLine("status"));
}

void test_parse_unknown_returns_cmd_none() {
    TEST_ASSERT_EQUAL(CMD_NONE, parseSerialLine("blah"));
}

void test_parse_empty_returns_cmd_none() {
    TEST_ASSERT_EQUAL(CMD_NONE, parseSerialLine(""));
}

// --- Button → Command mapping ---

void test_button_short_press_produces_cmd_short() {
    _mock_pin_state = LOW;
    _mock_millis    = 0;
    inputUpdate();

    _mock_millis    = DEBOUNCE_MS + 1;
    inputUpdate();

    _mock_millis   += 100;
    _mock_pin_state = HIGH;
    inputUpdate();

    TEST_ASSERT_EQUAL(CMD_SHORT, inputGetCommand());
}

void test_button_long_press_produces_cmd_long() {
    _mock_pin_state = LOW;
    _mock_millis    = 0;
    inputUpdate();

    _mock_millis = DEBOUNCE_MS + 1;
    inputUpdate();

    _mock_millis = DEBOUNCE_MS + LONG_PRESS_MS + 1;
    inputUpdate();

    TEST_ASSERT_EQUAL(CMD_LONG, inputGetCommand());
}

void test_command_consumed_after_get() {
    _mock_pin_state = LOW;
    _mock_millis    = 0;
    inputUpdate();
    _mock_millis    = DEBOUNCE_MS + 1;
    inputUpdate();
    _mock_millis   += 100;
    _mock_pin_state = HIGH;
    inputUpdate();
    inputGetCommand();
    TEST_ASSERT_EQUAL(CMD_NONE, inputGetCommand());
}

int main(int argc, char **argv) {
    UNITY_BEGIN();
    RUN_TEST(test_parse_short_returns_cmd_short);
    RUN_TEST(test_parse_long_returns_cmd_long);
    RUN_TEST(test_parse_status_returns_cmd_status);
    RUN_TEST(test_parse_unknown_returns_cmd_none);
    RUN_TEST(test_parse_empty_returns_cmd_none);
    RUN_TEST(test_button_short_press_produces_cmd_short);
    RUN_TEST(test_button_long_press_produces_cmd_long);
    RUN_TEST(test_command_consumed_after_get);
    return UNITY_END();
}
