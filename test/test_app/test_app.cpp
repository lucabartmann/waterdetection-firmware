#include <unity.h>

#include "app/water_alarm_app.h"
#include "fakes/fakes.h"

using namespace wd;
using namespace wd::fakes;

#define MV(v) (wd::Millivolts{(v)})

namespace {

struct Rig {
    FakeClock clock;
    FakeMoistureSensor sensor;
    FakeTouchButton touch;
    FakePushButton button;
    FakeSiren siren;
    FakeStatusLed led;
    FakeSettingsStore store;
    FakeNotifier notifier;
    WaterAlarmApp app{Ports{clock, sensor, touch, button, siren, led, store, notifier}};

    void sampleAt(uint32_t ms, int mv) {
        clock.set(ms);
        sensor.push(mv);
        app.step();
    }
    void raiseAlarm() {
        app.begin();
        sampleAt(0, 500);
        sampleAt(5000, 500);
        sampleAt(10000, 500);
    }
};

}  // namespace

void setUp() {}
void tearDown() {}

static void restShowsDimWhiteAndSilence() {
    Rig r;
    r.app.begin();
    TEST_ASSERT_EQUAL_UINT8(6, r.led.last().brightnessPercent);
    TEST_ASSERT_FALSE(r.siren.on());
}

static void alarmDrivesSirenLedAndNotifier() {
    Rig r;
    r.raiseAlarm();
    TEST_ASSERT_TRUE(r.siren.on());
    TEST_ASSERT_EQUAL_UINT8(255, r.led.last().color.r);
    TEST_ASSERT_EQUAL_UINT8(0, r.led.last().color.g);
    TEST_ASSERT_EQUAL_INT(1, static_cast<int>(r.notifier.events.size()));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(Event::AlarmRaised),
                          static_cast<int>(r.notifier.events[0]));
}

static void sirenFollowsPatternWithinAlarm() {
    Rig r;
    r.raiseAlarm();
    r.clock.set(10500);
    r.app.step();
    TEST_ASSERT_FALSE(r.siren.on());
    r.clock.set(11000);
    r.app.step();
    TEST_ASSERT_TRUE(r.siren.on());
}

static void shortTouchAcknowledges() {
    Rig r;
    r.raiseAlarm();
    r.touch.setRaw(5);
    r.clock.set(10100);
    r.app.step();
    r.touch.setRaw(100);
    r.clock.set(10300);
    r.app.step();
    TEST_ASSERT_FALSE(r.siren.on());
    TEST_ASSERT_EQUAL_INT(static_cast<int>(State::Acknowledged),
                          static_cast<int>(r.app.machine().state()));
}

static void onboardButtonAcknowledgesOncePerPress() {
    Rig r;
    r.raiseAlarm();
    r.button.set(true);
    r.clock.set(10100);
    r.app.step();
    r.clock.set(10200);
    r.app.step();
    int acks = 0;
    for (Event e : r.notifier.events) {
        acks += (e == Event::AlarmAcknowledged) ? 1 : 0;
    }
    TEST_ASSERT_EQUAL_INT(1, acks);
}

static void longTouchStartsTestAlarm() {
    Rig r;
    r.app.begin();
    r.touch.setRaw(5);
    r.clock.set(1000);
    r.app.step();
    r.touch.setRaw(100);
    r.clock.set(4500);
    r.app.step();
    TEST_ASSERT_EQUAL_INT(static_cast<int>(State::Test), static_cast<int>(r.app.machine().state()));
    TEST_ASSERT_TRUE(r.siren.on());
}

static void beginRestoresPersistedSettings() {
    Rig r;
    r.store.stored.wetThreshold = Threshold{MV(800)};
    r.app.begin();
    TEST_ASSERT_TRUE(r.app.machine().threshold() == Threshold{MV(800)});
}

static void onlyThresholdsArePersisted() {
    Rig r;
    r.app.begin();
    r.app.setArmed(false);
    r.app.setSirenMuted(true);
    TEST_ASSERT_EQUAL_INT(0, r.store.saveCount);
    r.app.setWetThreshold(Threshold{MV(450)});
    TEST_ASSERT_EQUAL_INT(1, r.store.saveCount);
    TEST_ASSERT_TRUE(r.store.stored.wetThreshold == Threshold{MV(450)});
}

static void bootsArmedAndUnmutedAfterReset() {
    Rig r;
    r.app.begin();
    r.app.setArmed(false);
    r.app.setSirenMuted(true);
    // Simulated reset: a new app instance on the same persistent store.
    WaterAlarmApp rebooted{
        Ports{r.clock, r.sensor, r.touch, r.button, r.siren, r.led, r.store, r.notifier}};
    rebooted.begin();
    TEST_ASSERT_TRUE(rebooted.machine().armed());
    TEST_ASSERT_FALSE(rebooted.machine().sirenMuted());
}

static void hardwareOnlyTouchedOnChange() {
    Rig r;
    r.app.begin();
    const int ledCalls = r.led.calls();
    const int sirenCalls = r.siren.calls();
    for (uint32_t t = 100; t < 1000; t += 100) {
        r.clock.set(t);
        r.app.step();
    }
    TEST_ASSERT_EQUAL_INT(ledCalls, r.led.calls());
    TEST_ASSERT_EQUAL_INT(sirenCalls, r.siren.calls());
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(restShowsDimWhiteAndSilence);
    RUN_TEST(alarmDrivesSirenLedAndNotifier);
    RUN_TEST(sirenFollowsPatternWithinAlarm);
    RUN_TEST(shortTouchAcknowledges);
    RUN_TEST(onboardButtonAcknowledgesOncePerPress);
    RUN_TEST(longTouchStartsTestAlarm);
    RUN_TEST(beginRestoresPersistedSettings);
    RUN_TEST(onlyThresholdsArePersisted);
    RUN_TEST(bootsArmedAndUnmutedAfterReset);
    RUN_TEST(hardwareOnlyTouchedOnChange);
    return UNITY_END();
}
