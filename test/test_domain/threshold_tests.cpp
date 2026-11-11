#include "domain/settings.h"
#include "domain/threshold.h"
#include "tests.h"

using namespace wd;

static void wetAtThresholdDryBelow() {
    const Threshold t{MV(300)};
    TEST_ASSERT_FALSE(t.isWet(MV(299), false));
    TEST_ASSERT_TRUE(t.isWet(MV(300), false));
}

static void hysteresisKeepsWetInsideBand() {
    const Threshold t{MV(300)};
    TEST_ASSERT_TRUE(t.isWet(MV(251), true));
    TEST_ASSERT_TRUE(t.isWet(MV(250), true));
    TEST_ASSERT_FALSE(t.isWet(MV(249), true));
}

static void hysteresisKeepsDryInsideBand() {
    const Threshold t{MV(300)};
    TEST_ASSERT_FALSE(t.isWet(MV(280), false));
}

static void thresholdIsClamped() {
    TEST_ASSERT_TRUE(Threshold{MV(-5)}.wetAtOrAbove() == Threshold::kMin);
    TEST_ASSERT_TRUE(Threshold{MV(0)}.wetAtOrAbove() == Threshold::kMin);
    TEST_ASSERT_TRUE(Threshold{MV(99999)}.wetAtOrAbove() == Threshold::kMax);
}

static void defaultThresholdIs300mV() {
    TEST_ASSERT_TRUE(Threshold{}.wetAtOrAbove() == MV(300));
    TEST_ASSERT_TRUE(Settings{}.wetThreshold.wetAtOrAbove() == MV(300));
    TEST_ASSERT_TRUE(Settings{}.armed);
}

static void plausibilityBounds() {
    TEST_ASSERT_FALSE(isPlausible(MV(-1)));
    TEST_ASSERT_TRUE(isPlausible(MV(0)));
    TEST_ASSERT_TRUE(isPlausible(MV(3300)));
    TEST_ASSERT_FALSE(isPlausible(MV(3301)));
}

void runThresholdTests() {
    RUN_TEST(wetAtThresholdDryBelow);
    RUN_TEST(hysteresisKeepsWetInsideBand);
    RUN_TEST(hysteresisKeepsDryInsideBand);
    RUN_TEST(thresholdIsClamped);
    RUN_TEST(defaultThresholdIs300mV);
    RUN_TEST(plausibilityBounds);
}
