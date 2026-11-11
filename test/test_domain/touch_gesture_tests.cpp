#include "domain/touch_gesture.h"
#include "tests.h"

using namespace wd;

namespace {
Gesture pressFor(uint32_t holdMs) {
    TouchGestureDetector d;
    d.update(true, T(1000));
    return d.update(false, T(1000 + holdMs));
}
}  // namespace

static void touchedMeansBelowThreshold() {
    TEST_ASSERT_TRUE(isTouched(10, 30));
    TEST_ASSERT_FALSE(isTouched(30, 30));
    TEST_ASSERT_FALSE(isTouched(80, 30));
}

static void shortPressAcknowledgesWithinWindow() {
    ASSERT_ENUM_EQ(Gesture::None, pressFor(79));
    ASSERT_ENUM_EQ(Gesture::Acknowledge, pressFor(80));
    ASSERT_ENUM_EQ(Gesture::Acknowledge, pressFor(1500));
    ASSERT_ENUM_EQ(Gesture::None, pressFor(1501));
}

static void longPressTriggersTestAlarmWithinWindow() {
    ASSERT_ENUM_EQ(Gesture::None, pressFor(2999));
    ASSERT_ENUM_EQ(Gesture::TestAlarm, pressFor(3000));
    ASSERT_ENUM_EQ(Gesture::TestAlarm, pressFor(10000));
    ASSERT_ENUM_EQ(Gesture::None, pressFor(10001));
}

static void gapBetweenWindowsIsIgnored() {
    ASSERT_ENUM_EQ(Gesture::None, pressFor(2000));
}

static void noGestureWhileHeldOrIdle() {
    TouchGestureDetector d;
    ASSERT_ENUM_EQ(Gesture::None, d.update(false, T(0)));
    ASSERT_ENUM_EQ(Gesture::None, d.update(true, T(100)));
    ASSERT_ENUM_EQ(Gesture::None, d.update(true, T(500)));
}

static void worksAcrossClockWraparound() {
    TouchGestureDetector d;
    d.update(true, T(0xFFFFFF00u));
    ASSERT_ENUM_EQ(Gesture::Acknowledge, d.update(false, T(0xFFFFFF00u + 200u)));
}

void runTouchGestureTests() {
    RUN_TEST(touchedMeansBelowThreshold);
    RUN_TEST(shortPressAcknowledgesWithinWindow);
    RUN_TEST(longPressTriggersTestAlarmWithinWindow);
    RUN_TEST(gapBetweenWindowsIsIgnored);
    RUN_TEST(noGestureWhileHeldOrIdle);
    RUN_TEST(worksAcrossClockWraparound);
}
