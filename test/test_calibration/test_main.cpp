// test/test_calibration/test_main.cpp
#include <Arduino.h>
#include <unity.h>
#include "../../src/button.h"
#include "../../src/calibration.h"

// Satisfy extern declarations in Arduino.h
uint32_t _mock_millis    = 0;
int      _mock_pin_state = HIGH;

void setUp()    { calibrationTestReset(); }
void tearDown() {}

void test_initial_state_is_idle() {
    TEST_ASSERT_EQUAL(CAL_IDLE, calibrationGetState());
}

void test_long_press_in_idle_enters_cal_wait() {
    calibrationHandleEvent(BTN_LONG);
    TEST_ASSERT_EQUAL(CAL_WAIT, calibrationGetState());
}

void test_short_press_in_cal_wait_enters_cal_running() {
    calibrationHandleEvent(BTN_LONG);
    calibrationHandleEvent(BTN_SHORT);
    TEST_ASSERT_EQUAL(CAL_RUNNING, calibrationGetState());
}

void test_long_press_in_cal_wait_aborts_to_idle() {
    calibrationHandleEvent(BTN_LONG);
    calibrationHandleEvent(BTN_LONG);
    TEST_ASSERT_EQUAL(CAL_IDLE, calibrationGetState());
}

void test_short_press_in_cal_running_returns_to_idle() {
    calibrationHandleEvent(BTN_LONG);
    calibrationHandleEvent(BTN_SHORT);
    calibrationHandleEvent(BTN_SHORT);
    TEST_ASSERT_EQUAL(CAL_IDLE, calibrationGetState());
}

void test_long_press_in_cal_running_aborts_to_idle() {
    calibrationHandleEvent(BTN_LONG);
    calibrationHandleEvent(BTN_SHORT);
    calibrationHandleEvent(BTN_LONG);
    TEST_ASSERT_EQUAL(CAL_IDLE, calibrationGetState());
}

void test_no_event_leaves_state_unchanged() {
    calibrationHandleEvent(BTN_LONG);
    calibrationHandleEvent(BTN_NONE);
    TEST_ASSERT_EQUAL(CAL_WAIT, calibrationGetState());
}

int main(int argc, char **argv) {
    UNITY_BEGIN();
    RUN_TEST(test_initial_state_is_idle);
    RUN_TEST(test_long_press_in_idle_enters_cal_wait);
    RUN_TEST(test_short_press_in_cal_wait_enters_cal_running);
    RUN_TEST(test_long_press_in_cal_wait_aborts_to_idle);
    RUN_TEST(test_short_press_in_cal_running_returns_to_idle);
    RUN_TEST(test_long_press_in_cal_running_aborts_to_idle);
    RUN_TEST(test_no_event_leaves_state_unchanged);
    return UNITY_END();
}
