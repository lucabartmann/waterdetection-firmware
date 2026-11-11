#pragma once

#include <unity.h>

#include "domain/alarm_state_machine.h"

#define T(ms) (wd::Milliseconds{static_cast<uint32_t>(ms)})
#define MV(v) (wd::Millivolts{(v)})

#define ASSERT_ENUM_EQ(expected, actual) \
    TEST_ASSERT_EQUAL_INT(static_cast<int>(expected), static_cast<int>(actual))

void runThresholdTests();
void runStateMachineTests();
void runTouchGestureTests();
void runBackoffTests();
