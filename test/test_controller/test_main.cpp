// test/test_controller/test_main.cpp
#include <Arduino.h>
#include <unity.h>
#include "../../src/config.h"
#include "../../src/input.h"
#include "../../src/controller.h"

uint32_t _mock_millis    = 0;
int      _mock_pin_state = HIGH;

void setUp() {
    _mock_millis    = 0;
    _mock_pin_state = HIGH;
    controllerTestReset();
}

void tearDown() {}

// --- IDLE transitions ---

void test_initial_state_is_idle_pos_unknown() {
    TEST_ASSERT_EQUAL(MODE_IDLE,    controllerGetMode());
    TEST_ASSERT_EQUAL(POS_UNKNOWN,  controllerGetPosition());
}

void test_cmd_long_in_idle_enters_calibration() {
    controllerHandleCommand(CMD_LONG);
    TEST_ASSERT_EQUAL(MODE_CALIBRATION, controllerGetMode());
    TEST_ASSERT_EQUAL(CAL_WAIT,         controllerGetCalSubState());
}

void test_cmd_short_in_idle_with_unknown_pos_stays_idle() {
    controllerHandleCommand(CMD_SHORT);
    TEST_ASSERT_EQUAL(MODE_IDLE, controllerGetMode());
}

void test_cmd_short_in_idle_with_known_pos_enters_running() {
    controllerTestSetPosition(POS_CLOSED);
    controllerTestSetTotalSteps(100);
    controllerTestSetCalibrated(true);
    controllerHandleCommand(CMD_SHORT);
    TEST_ASSERT_EQUAL(MODE_RUNNING, controllerGetMode());
}

// --- Calibration transitions ---

void test_cmd_short_in_cal_wait_enters_cal_running() {
    controllerHandleCommand(CMD_LONG);
    controllerHandleCommand(CMD_SHORT);
    TEST_ASSERT_EQUAL(CAL_RUNNING, controllerGetCalSubState());
}

void test_cmd_long_in_cal_wait_aborts_to_idle() {
    controllerHandleCommand(CMD_LONG);   // IDLE → CAL_WAIT
    controllerHandleCommand(CMD_LONG);   // CAL_WAIT → IDLE
    TEST_ASSERT_EQUAL(MODE_IDLE, controllerGetMode());
}

void test_cmd_short_in_cal_running_enters_cal_done() {
    controllerHandleCommand(CMD_LONG);
    controllerHandleCommand(CMD_SHORT);  // → CAL_RUNNING
    controllerHandleCommand(CMD_SHORT);  // → CAL_DONE
    TEST_ASSERT_EQUAL(CAL_DONE, controllerGetCalSubState());
}

void test_cmd_long_in_cal_done_exits_to_idle_pos_open() {
    controllerHandleCommand(CMD_LONG);
    controllerHandleCommand(CMD_SHORT);
    controllerHandleCommand(CMD_SHORT);  // → CAL_DONE
    controllerHandleCommand(CMD_LONG);   // → IDLE
    TEST_ASSERT_EQUAL(MODE_IDLE, controllerGetMode());
    TEST_ASSERT_EQUAL(POS_OPEN,  controllerGetPosition());
}

void test_cmd_short_in_cal_done_restarts_to_cal_wait() {
    controllerHandleCommand(CMD_LONG);
    controllerHandleCommand(CMD_SHORT);
    controllerHandleCommand(CMD_SHORT);  // → CAL_DONE
    controllerHandleCommand(CMD_SHORT);  // → CAL_WAIT (redo)
    TEST_ASSERT_EQUAL(CAL_WAIT, controllerGetCalSubState());
}

// --- Running / Paused transitions ---

void test_cmd_short_in_running_enters_paused() {
    controllerTestSetPosition(POS_CLOSED);
    controllerTestSetTotalSteps(100);
    controllerTestSetCalibrated(true);
    controllerHandleCommand(CMD_SHORT);  // → RUNNING
    controllerHandleCommand(CMD_SHORT);  // → PAUSED
    TEST_ASSERT_EQUAL(MODE_PAUSED, controllerGetMode());
}

void test_cmd_short_in_paused_resumes_as_running() {
    controllerTestSetPosition(POS_CLOSED);
    controllerTestSetTotalSteps(100);
    controllerTestSetCalibrated(true);
    controllerHandleCommand(CMD_SHORT);  // → RUNNING
    controllerHandleCommand(CMD_SHORT);  // → PAUSED
    controllerHandleCommand(CMD_SHORT);  // → RUNNING (returning)
    TEST_ASSERT_EQUAL(MODE_RUNNING, controllerGetMode());
}

// --- Motor completion via controllerUpdate ---

void test_running_to_completion_flips_position_to_open() {
    controllerTestSetPosition(POS_CLOSED);
    controllerTestSetTotalSteps(3);
    controllerTestSetCalibrated(true);
    controllerHandleCommand(CMD_SHORT);  // → RUNNING

    controllerUpdate();  // step 1
    controllerUpdate();  // step 2
    controllerUpdate();  // step 3 → completion

    TEST_ASSERT_EQUAL(MODE_IDLE, controllerGetMode());
    TEST_ASSERT_EQUAL(POS_OPEN,  controllerGetPosition());
}

void test_running_to_completion_flips_position_to_closed() {
    controllerTestSetPosition(POS_OPEN);
    controllerTestSetTotalSteps(3);
    controllerTestSetCalibrated(true);
    controllerHandleCommand(CMD_SHORT);  // → RUNNING (close direction)

    controllerUpdate();
    controllerUpdate();
    controllerUpdate();

    TEST_ASSERT_EQUAL(MODE_IDLE,   controllerGetMode());
    TEST_ASSERT_EQUAL(POS_CLOSED,  controllerGetPosition());
}

void test_paused_then_returned_stays_at_original_position() {
    controllerTestSetPosition(POS_CLOSED);
    controllerTestSetTotalSteps(6);
    controllerTestSetCalibrated(true);
    controllerHandleCommand(CMD_SHORT);  // → RUNNING

    controllerUpdate();  // step 1
    controllerUpdate();  // step 2
    controllerUpdate();  // step 3

    controllerHandleCommand(CMD_SHORT);  // → PAUSED (at step 3)
    controllerHandleCommand(CMD_SHORT);  // → RUNNING (returning)

    controllerUpdate();  // step 2
    controllerUpdate();  // step 1
    controllerUpdate();  // step 0 → IDLE

    TEST_ASSERT_EQUAL(MODE_IDLE,   controllerGetMode());
    TEST_ASSERT_EQUAL(POS_CLOSED,  controllerGetPosition());  // unchanged
}

// --- Watchdog ---

void test_watchdog_expires_and_returns_to_idle() {
    controllerHandleCommand(CMD_LONG);  // → CALIBRATION
    TEST_ASSERT_EQUAL(MODE_CALIBRATION, controllerGetMode());

    _mock_millis = CAL_WATCHDOG_MS + 1;
    controllerUpdate();  // watchdog check fires

    TEST_ASSERT_EQUAL(MODE_IDLE, controllerGetMode());
}

void test_watchdog_resets_on_command() {
    controllerHandleCommand(CMD_LONG);  // → CALIBRATION, watchdog starts at millis()=0
    _mock_millis = CAL_WATCHDOG_MS - 100;
    controllerHandleCommand(CMD_SHORT); // any command resets watchdog

    _mock_millis = CAL_WATCHDOG_MS + 1; // past original start but not past reset time
    controllerUpdate();
    // Should still be in CALIBRATION (watchdog reset at CAL_WATCHDOG_MS-100)
    TEST_ASSERT_EQUAL(MODE_CALIBRATION, controllerGetMode());
}

int main(int argc, char **argv) {
    UNITY_BEGIN();
    RUN_TEST(test_initial_state_is_idle_pos_unknown);
    RUN_TEST(test_cmd_long_in_idle_enters_calibration);
    RUN_TEST(test_cmd_short_in_idle_with_unknown_pos_stays_idle);
    RUN_TEST(test_cmd_short_in_idle_with_known_pos_enters_running);
    RUN_TEST(test_cmd_short_in_cal_wait_enters_cal_running);
    RUN_TEST(test_cmd_long_in_cal_wait_aborts_to_idle);
    RUN_TEST(test_cmd_short_in_cal_running_enters_cal_done);
    RUN_TEST(test_cmd_long_in_cal_done_exits_to_idle_pos_open);
    RUN_TEST(test_cmd_short_in_cal_done_restarts_to_cal_wait);
    RUN_TEST(test_cmd_short_in_running_enters_paused);
    RUN_TEST(test_cmd_short_in_paused_resumes_as_running);
    RUN_TEST(test_running_to_completion_flips_position_to_open);
    RUN_TEST(test_running_to_completion_flips_position_to_closed);
    RUN_TEST(test_paused_then_returned_stays_at_original_position);
    RUN_TEST(test_watchdog_expires_and_returns_to_idle);
    RUN_TEST(test_watchdog_resets_on_command);
    return UNITY_END();
}
