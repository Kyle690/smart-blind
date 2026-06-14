// test/test_stepper/test_main.cpp
#include <Arduino.h>
#include <unity.h>
#include "../../src/config.h"
#include "../../src/stepper.h"

// Satisfy extern declarations in Arduino.h
uint32_t _mock_millis        = 0;
int      _mock_pin_states[32] = {};

void setUp()  { stepperResetCount(); }
void tearDown() {}

void test_half_step_sequence_has_eight_steps() {
    TEST_ASSERT_EQUAL(8, stepperSequenceLength());
}

void test_step_zero_energises_only_in1() {
    // bit 0=IN1, 1=IN2, 2=IN3, 3=IN4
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
    TEST_ASSERT_EQUAL(0, stepperGetCount());
}

void test_step_reverse_decrements_index() {
    stepperResetCount();        // index resets to 7
    stepperStep();              // index → 0
    TEST_ASSERT_EQUAL(0, stepperGetIndex());
    stepperStepReverse();       // index → 7
    TEST_ASSERT_EQUAL(7, stepperGetIndex());
}

void test_step_reverse_wraps_below_zero() {
    stepperResetCount();        // index = 7
    stepperStepReverse();       // index → 6 (7-1)
    TEST_ASSERT_EQUAL(6, stepperGetIndex());
}

void test_step_reverse_full_cycle_returns_to_start() {
    stepperResetCount();        // index = 7
    for (int i = 0; i < 8; i++) stepperStep();
    TEST_ASSERT_EQUAL(7, stepperGetIndex());  // back to 7 after 8 steps
    for (int i = 0; i < 8; i++) stepperStepReverse();
    TEST_ASSERT_EQUAL(7, stepperGetIndex());  // back to 7 after 8 reverse steps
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
    return UNITY_END();
}
