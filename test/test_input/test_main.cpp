// test/test_input/test_main.cpp
#include <Arduino.h>
#include <unity.h>
#include "../../src/config.h"
#include "../../src/input.h"

uint32_t _mock_millis        = 0;
uint32_t _mock_micros        = 0;
int      _mock_pin_states[32] = {};

void setUp() {
    _mock_millis = 0;
    _mock_micros = 0;
    for (int i = 0; i < 32; i++) _mock_pin_states[i] = HIGH;
    inputInit();
}

void tearDown() {}

// --- parseSerialLine ---

void test_parse_run_returns_cmd_run() {
    TEST_ASSERT_EQUAL(CMD_RUN, parseSerialLine("run"));
}

void test_parse_reset_returns_cmd_reset() {
    TEST_ASSERT_EQUAL(CMD_RESET, parseSerialLine("reset"));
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

// --- Button → Command helpers ---

static void simulateShortPress(int pin) {
    _mock_pin_states[pin] = LOW;
    _mock_millis = 0;
    inputUpdate();
    _mock_millis = DEBOUNCE_MS + 1;
    inputUpdate();
    _mock_millis += 100;
    _mock_pin_states[pin] = HIGH;
    inputUpdate();
}

// --- Tests ---

void test_run_button_produces_cmd_run() {
    simulateShortPress(RUN_BUTTON);
    TEST_ASSERT_EQUAL(CMD_RUN, inputGetCommand());
}

void test_reset_button_produces_cmd_reset() {
    simulateShortPress(RESET_BUTTON);
    TEST_ASSERT_EQUAL(CMD_RESET, inputGetCommand());
}

void test_command_consumed_after_get() {
    simulateShortPress(RUN_BUTTON);
    inputGetCommand();
    TEST_ASSERT_EQUAL(CMD_NONE, inputGetCommand());
}

void test_run_button_has_priority_over_reset_button() {
    _mock_pin_states[RUN_BUTTON]   = LOW;
    _mock_pin_states[RESET_BUTTON] = LOW;
    _mock_millis = 0;
    inputUpdate();
    _mock_millis = DEBOUNCE_MS + 1;
    inputUpdate();
    _mock_millis += 100;
    _mock_pin_states[RUN_BUTTON]   = HIGH;
    _mock_pin_states[RESET_BUTTON] = HIGH;
    inputUpdate();
    TEST_ASSERT_EQUAL(CMD_RUN, inputGetCommand());
}

void test_pending_command_not_overwritten_by_second_press() {
    simulateShortPress(RUN_BUTTON);
    // CMD_RUN is now pending (not consumed yet)
    // Reset button fires — should not overwrite, and should not ghost on next cycle
    simulateShortPress(RESET_BUTTON);
    TEST_ASSERT_EQUAL(CMD_RUN, inputGetCommand());
    TEST_ASSERT_EQUAL(CMD_NONE, inputGetCommand());  // no ghost event
}

int main(int argc, char **argv) {
    UNITY_BEGIN();
    RUN_TEST(test_parse_run_returns_cmd_run);
    RUN_TEST(test_parse_reset_returns_cmd_reset);
    RUN_TEST(test_parse_status_returns_cmd_status);
    RUN_TEST(test_parse_unknown_returns_cmd_none);
    RUN_TEST(test_parse_empty_returns_cmd_none);
    RUN_TEST(test_run_button_produces_cmd_run);
    RUN_TEST(test_reset_button_produces_cmd_reset);
    RUN_TEST(test_command_consumed_after_get);
    RUN_TEST(test_run_button_has_priority_over_reset_button);
    RUN_TEST(test_pending_command_not_overwritten_by_second_press);
    return UNITY_END();
}