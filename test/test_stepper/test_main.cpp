// test/test_stepper/test_main.cpp
#include <Arduino.h>
#include <unity.h>
#include "../../src/config.h"
#include "../../src/stepper.h"

// Satisfy extern declarations in Arduino.h
uint32_t _mock_millis   = 0;
int      _mock_pin_state = HIGH;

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

int main(int argc, char **argv) {
    UNITY_BEGIN();
    RUN_TEST(test_half_step_sequence_has_eight_steps);
    RUN_TEST(test_step_zero_energises_only_in1);
    RUN_TEST(test_step_one_energises_in1_and_in2);
    RUN_TEST(test_step_four_energises_only_in3);
    RUN_TEST(test_step_counter_increments);
    RUN_TEST(test_reset_clears_count);
    return UNITY_END();
}
