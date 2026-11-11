#include "domain/backoff.h"
#include "domain/button_hold.h"
#include "tests.h"

using namespace wd;

static void backoffDoublesUntilCap() {
    Backoff b{T(1000), T(8000)};
    // random = UINT32_MAX % (half+1) is not special here; use 0 to read the lower bound (half).
    TEST_ASSERT_EQUAL_UINT32(500, b.nextDelay(0).value());
    TEST_ASSERT_EQUAL_UINT32(1000, b.nextDelay(0).value());
    TEST_ASSERT_EQUAL_UINT32(2000, b.nextDelay(0).value());
    TEST_ASSERT_EQUAL_UINT32(4000, b.nextDelay(0).value());
    TEST_ASSERT_EQUAL_UINT32(4000, b.nextDelay(0).value());  // Capped at 8000 -> lower bound 4000.
}

static void backoffJitterStaysWithinBounds() {
    for (uint32_t r = 0; r < 5000; r += 37) {
        Backoff b{T(2000), T(60000)};
        const uint32_t d = b.nextDelay(r).value();
        TEST_ASSERT_TRUE(d >= 1000 && d <= 2000);
    }
}

static void backoffResetStartsOver() {
    Backoff b{T(1000), T(64000)};
    b.nextDelay(0);
    b.nextDelay(0);
    b.reset();
    TEST_ASSERT_EQUAL_UINT32(500, b.nextDelay(0).value());
}

static void backoffNeverOverflowsAtLargeCap() {
    Backoff b{T(1000), T(0x80000000u)};
    uint32_t last = 0;
    for (int i = 0; i < 64; ++i) {
        last = b.nextDelay(0xFFFFFFFFu).value();
    }
    TEST_ASSERT_TRUE(last <= 0x80000000u);
}

static void holdFiresOnceAfterTenSeconds() {
    ButtonHoldDetector d;
    TEST_ASSERT_FALSE(d.update(true, T(100)));
    TEST_ASSERT_FALSE(d.update(true, T(10099)));
    TEST_ASSERT_TRUE(d.update(true, T(10100)));
    TEST_ASSERT_FALSE(d.update(true, T(30000)));
}

static void holdResetsOnRelease() {
    ButtonHoldDetector d;
    d.update(true, T(0));
    TEST_ASSERT_FALSE(d.update(false, T(9000)));
    TEST_ASSERT_FALSE(d.update(true, T(9500)));
    TEST_ASSERT_FALSE(d.update(true, T(18000)));
    TEST_ASSERT_TRUE(d.update(true, T(19500)));
}

static void holdWorksAcrossClockWraparound() {
    ButtonHoldDetector d;
    d.update(true, T(0xFFFFF000u));
    TEST_ASSERT_TRUE(d.update(true, T(static_cast<uint32_t>(0xFFFFF000u + 10000u))));
}

void runBackoffTests() {
    RUN_TEST(backoffDoublesUntilCap);
    RUN_TEST(backoffJitterStaysWithinBounds);
    RUN_TEST(backoffResetStartsOver);
    RUN_TEST(backoffNeverOverflowsAtLargeCap);
    RUN_TEST(holdFiresOnceAfterTenSeconds);
    RUN_TEST(holdResetsOnRelease);
    RUN_TEST(holdWorksAcrossClockWraparound);
}
