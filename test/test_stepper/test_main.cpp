// test/test_stepper/test_main.cpp
#include <Arduino.h>
#include <unity.h>
#include "../../src/config.h"
#include "../../src/stepper.h"

uint32_t _mock_millis        = 0;
uint32_t _mock_micros        = 0;
int      _mock_pin_states[32] = {};

void setUp() {
    _mock_millis = 0;
    _mock_micros = 0;
    for (int i = 0; i < 32; i++) _mock_pin_states[i] = HIGH;
    stepperResetCount();
    stepperSetDelay(0);  // delay=0: always step immediately in tests
}

void tearDown() {}

void test_half_step_sequence_has_eight_steps() {
    TEST_ASSERT_EQUAL(8, stepperSequenceLength());
}

void test_step_zero_energises_only_in1() {
    TEST_ASSERT_EQUAL(0b0001, stepperSequencePattern(0));
}

void test_step_one_energises_in1_and_in2() {
    TEST_ASSERT_EQUAL(0b0011, stepperSequencePattern(1));
}

void test_step_four_energises_only_in3() {
    TEST_ASSERT_EQUAL(0b0100, stepperSequencePattern(4));
}

void test_step_counter_increments() {
    stepperStep();
    stepperStep();
    TEST_ASSERT_EQUAL(2, stepperGetCount());
}

void test_reset_clears_count() {
    stepperStep();
    stepperResetCount();
    stepperSetDelay(0);
    TEST_ASSERT_EQUAL(0, stepperGetCount());
}

void test_step_reverse_decrements_index() {
    stepperResetCount();
    stepperSetDelay(0);
    stepperStep();
    TEST_ASSERT_EQUAL(0, stepperGetIndex());
    stepperStepReverse();
    TEST_ASSERT_EQUAL(7, stepperGetIndex());
}

void test_step_reverse_wraps_below_zero() {
    stepperResetCount();
    stepperSetDelay(0);
    stepperStepReverse();
    TEST_ASSERT_EQUAL(6, stepperGetIndex());
}

void test_step_reverse_full_cycle_returns_to_start() {
    stepperResetCount();
    stepperSetDelay(0);
    for (int i = 0; i < 8; i++) stepperStep();
    TEST_ASSERT_EQUAL(7, stepperGetIndex());
    for (int i = 0; i < 8; i++) stepperStepReverse();
    TEST_ASSERT_EQUAL(7, stepperGetIndex());
}

void test_step_returns_true_when_delay_elapsed() {
    stepperSetDelay(1000);
    _mock_micros = 1000;
    TEST_ASSERT_EQUAL(true, stepperStep());
}

void test_step_returns_false_before_delay_elapsed() {
    stepperSetDelay(1000);
    _mock_micros = 999;
    TEST_ASSERT_EQUAL(false, stepperStep());
}

void test_step_reverse_returns_false_before_delay_elapsed() {
    stepperSetDelay(1000);
    _mock_micros = 500;
    TEST_ASSERT_EQUAL(false, stepperStepReverse());
}

void test_step_does_not_advance_index_when_blocked() {
    stepperSetDelay(1000);
    _mock_micros = 0;
    int indexBefore = stepperGetIndex();
    stepperStep();
    TEST_ASSERT_EQUAL(indexBefore, stepperGetIndex());
}

int main(int argc, char **argv) {
    UNITY_BEGIN();
    RUN_TEST(test_half_step_sequence_has_eight_steps);
    RUN_TEST(test_step_zero_energises_only_in1);
    RUN_TEST(test_step_one_energises_in1_and_in2);
    RUN_TEST(test_step_four_energises_only_in3);
    RUN_TEST(test_step_counter_increments);
    RUN_TEST(test_reset_clears_count);
    RUN_TEST(test_step_reverse_decrements_index);
    RUN_TEST(test_step_reverse_wraps_below_zero);
    RUN_TEST(test_step_reverse_full_cycle_returns_to_start);
    RUN_TEST(test_step_returns_true_when_delay_elapsed);
    RUN_TEST(test_step_returns_false_before_delay_elapsed);
    RUN_TEST(test_step_reverse_returns_false_before_delay_elapsed);
    RUN_TEST(test_step_does_not_advance_index_when_blocked);
    return UNITY_END();
}
