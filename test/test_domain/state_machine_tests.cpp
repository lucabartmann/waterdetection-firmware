#include "domain/alarm_state_machine.h"
#include "tests.h"

using namespace wd;

namespace {

constexpr int kWet = 500;
constexpr int kDry = 50;

// Feeds one sample every 5 s (the real sensor cadence) from `from` to `to` inclusive and
// returns the first non-None event.
Event feed(AlarmStateMachine& sm, int mv, uint32_t from, uint32_t to) {
    Event first = Event::None;
    for (uint32_t t = from; t <= to; t += 5000) {
        const Event e = sm.onSample(MV(mv), T(t));
        if (first == Event::None) {
            first = e;
        }
    }
    return first;
}

AlarmStateMachine alarming() {
    AlarmStateMachine sm;
    feed(sm, kWet, 0, 10000);
    return sm;
}

}  // namespace

static void startsDryAndArmedAndSilent() {
    const AlarmStateMachine sm;
    ASSERT_ENUM_EQ(State::Dry, sm.state());
    TEST_ASSERT_TRUE(sm.armed());
    TEST_ASSERT_FALSE(sm.sirenMuted());
    TEST_ASSERT_FALSE(sm.output(T(0)).sirenOn);
    ASSERT_ENUM_EQ(Display::Rest, sm.output(T(0)).display);
}

static void wetShorterThanDebounceDoesNotAlarm() {
    AlarmStateMachine sm;
    ASSERT_ENUM_EQ(Event::None, feed(sm, kWet, 0, 5000));
    ASSERT_ENUM_EQ(State::Wet, sm.state());
    TEST_ASSERT_FALSE(sm.alarmActive());
}

static void alarmAfterTenSecondsContinuouslyWet() {
    AlarmStateMachine sm;
    ASSERT_ENUM_EQ(Event::AlarmRaised, feed(sm, kWet, 0, 10000));
    ASSERT_ENUM_EQ(State::Alarm, sm.state());
}

static void dryReadingRestartsWetDebounce() {
    AlarmStateMachine sm;
    feed(sm, kWet, 0, 5000);
    sm.onSample(MV(kDry), T(7000));
    ASSERT_ENUM_EQ(Event::None, feed(sm, kWet, 10000, 15000));
    ASSERT_ENUM_EQ(Event::AlarmRaised, sm.onSample(MV(kWet), T(20000)));
}

static void allClearOnlyAfterThirtySecondsContinuouslyDry() {
    AlarmStateMachine sm = alarming();
    ASSERT_ENUM_EQ(Event::None, feed(sm, kDry, 15000, 40000));
    TEST_ASSERT_TRUE(sm.alarmActive());
    ASSERT_ENUM_EQ(Event::AlarmCleared, sm.onSample(MV(kDry), T(45000)));
    ASSERT_ENUM_EQ(State::Dry, sm.state());
}

static void wetBlipRestartsDryDebounce() {
    AlarmStateMachine sm = alarming();
    feed(sm, kDry, 15000, 35000);
    sm.onSample(MV(kWet), T(40000));
    ASSERT_ENUM_EQ(Event::None, feed(sm, kDry, 45000, 70000));
    ASSERT_ENUM_EQ(Event::AlarmCleared, sm.onSample(MV(kDry), T(75000)));
}

static void hysteresisBandDoesNotRestartDebounce() {
    AlarmStateMachine sm;
    feed(sm, kWet, 0, 5000);
    // 270 mV is inside the 250..300 band: still wet because the previous state was wet.
    ASSERT_ENUM_EQ(Event::AlarmRaised, sm.onSample(MV(270), T(10000)));
}

static void acknowledgeSilencesSirenButKeepsAlarmActive() {
    AlarmStateMachine sm = alarming();
    TEST_ASSERT_TRUE(sm.output(T(10000)).sirenOn);
    ASSERT_ENUM_EQ(Event::AlarmAcknowledged, sm.onAcknowledge(T(10100)));
    ASSERT_ENUM_EQ(State::Acknowledged, sm.state());
    TEST_ASSERT_FALSE(sm.output(T(10100)).sirenOn);
    ASSERT_ENUM_EQ(Display::AlarmAcknowledged, sm.output(T(10100)).display);
    feed(sm, kWet, 15000, 60000);
    ASSERT_ENUM_EQ(State::Acknowledged, sm.state());
}

static void acknowledgeIsOnlyReportedOnce() {
    AlarmStateMachine sm = alarming();
    sm.onAcknowledge(T(10100));
    ASSERT_ENUM_EQ(Event::None, sm.onAcknowledge(T(10200)));
}

static void acknowledgeWithoutAlarmDoesNothing() {
    AlarmStateMachine sm;
    ASSERT_ENUM_EQ(Event::None, sm.onAcknowledge(T(0)));
    ASSERT_ENUM_EQ(State::Dry, sm.state());
}

static void newAlarmAfterClearIsNotAcknowledged() {
    AlarmStateMachine sm = alarming();
    sm.onAcknowledge(T(10100));
    feed(sm, kDry, 15000, 45000);
    ASSERT_ENUM_EQ(Event::AlarmRaised, feed(sm, kWet, 50000, 60000));
    ASSERT_ENUM_EQ(State::Alarm, sm.state());
}

static void sirenPatternIs400On600Off() {
    const AlarmStateMachine sm = alarming();  // Alarm started at t = 10000.
    TEST_ASSERT_TRUE(sm.output(T(10000)).sirenOn);
    TEST_ASSERT_TRUE(sm.output(T(10399)).sirenOn);
    TEST_ASSERT_FALSE(sm.output(T(10400)).sirenOn);
    TEST_ASSERT_FALSE(sm.output(T(10999)).sirenOn);
    TEST_ASSERT_TRUE(sm.output(T(11000)).sirenOn);
}

static void ledBlinksInSirenRhythm() {
    const AlarmStateMachine sm = alarming();
    ASSERT_ENUM_EQ(Display::AlarmBlink, sm.output(T(10000)).display);
    TEST_ASSERT_TRUE(sm.output(T(10000)).blinkOn);
    TEST_ASSERT_FALSE(sm.output(T(10500)).blinkOn);
}

static void muteSilencesSirenButLedKeepsBlinking() {
    AlarmStateMachine sm = alarming();
    sm.setSirenMuted(true);
    TEST_ASSERT_FALSE(sm.output(T(10000)).sirenOn);
    TEST_ASSERT_TRUE(sm.output(T(10000)).blinkOn);
    sm.setSirenMuted(false);
    TEST_ASSERT_TRUE(sm.output(T(10000)).sirenOn);
}

static void testAlarmRunsFiveSecondsThenEnds() {
    AlarmStateMachine sm;
    ASSERT_ENUM_EQ(Event::TestStarted, sm.onTestRequested(T(1000)));
    ASSERT_ENUM_EQ(State::Test, sm.state());
    TEST_ASSERT_TRUE(sm.output(T(1000)).sirenOn);
    ASSERT_ENUM_EQ(Event::None, sm.tick(T(5999)));
    ASSERT_ENUM_EQ(Event::TestEnded, sm.tick(T(6000)));
    ASSERT_ENUM_EQ(State::Dry, sm.state());
    TEST_ASSERT_FALSE(sm.output(T(6000)).sirenOn);
}

static void acknowledgeEndsTestEarly() {
    AlarmStateMachine sm;
    sm.onTestRequested(T(0));
    ASSERT_ENUM_EQ(Event::TestEnded, sm.onAcknowledge(T(100)));
    ASSERT_ENUM_EQ(State::Dry, sm.state());
}

static void testAlarmHonoursMute() {
    AlarmStateMachine sm;
    sm.setSirenMuted(true);
    sm.onTestRequested(T(0));
    TEST_ASSERT_FALSE(sm.output(T(0)).sirenOn);
    ASSERT_ENUM_EQ(Display::TestBlink, sm.output(T(0)).display);
}

static void testAlarmWorksWhileDisarmed() {
    AlarmStateMachine sm{Threshold{}, false};
    ASSERT_ENUM_EQ(Event::TestStarted, sm.onTestRequested(T(0)));
    TEST_ASSERT_TRUE(sm.output(T(0)).sirenOn);
}

static void disarmingClearsActiveAlarm() {
    AlarmStateMachine sm = alarming();
    ASSERT_ENUM_EQ(Event::AlarmCleared, sm.setArmed(false, T(11000)));
    ASSERT_ENUM_EQ(State::Disarmed, sm.state());
    TEST_ASSERT_FALSE(sm.output(T(11000)).sirenOn);
}

static void disarmedIgnoresWetAndRearmNeedsFreshDebounce() {
    AlarmStateMachine sm;
    sm.setArmed(false, T(0));
    ASSERT_ENUM_EQ(Event::None, feed(sm, kWet, 0, 60000));
    sm.setArmed(true, T(60000));
    ASSERT_ENUM_EQ(Event::None, sm.onSample(MV(kWet), T(60000)));
    ASSERT_ENUM_EQ(Event::AlarmRaised, feed(sm, kWet, 65000, 70000));
}

static void implausibleReadingNeverRaisesAlarm() {
    AlarmStateMachine sm;
    ASSERT_ENUM_EQ(Event::None, feed(sm, 3301, 0, 60000));
    ASSERT_ENUM_EQ(Event::None, feed(sm, -20, 0, 60000));
    TEST_ASSERT_FALSE(sm.alarmActive());
}

static void implausibleReadingBreaksContinuity() {
    AlarmStateMachine sm;
    feed(sm, kWet, 0, 5000);
    sm.onSample(MV(4095), T(7000));
    ASSERT_ENUM_EQ(Event::None, sm.onSample(MV(kWet), T(10000)));
}

static void implausibleReadingDoesNotClearActiveAlarm() {
    AlarmStateMachine sm = alarming();
    feed(sm, 4095, 15000, 120000);
    TEST_ASSERT_TRUE(sm.alarmActive());
}

static void sensorFaultAfterThirtySecondsWithoutValidSample() {
    AlarmStateMachine sm;
    sm.onSample(MV(kDry), T(0));
    ASSERT_ENUM_EQ(Event::None, sm.tick(T(29999)));
    ASSERT_ENUM_EQ(Event::SensorFaulted, sm.tick(T(30000)));
    TEST_ASSERT_TRUE(sm.sensorFault());
    ASSERT_ENUM_EQ(Display::SensorFault, sm.output(T(30000)).display);
    ASSERT_ENUM_EQ(Event::None, sm.tick(T(31000)));  // Reported once.
}

static void sensorRecoversOnValidSample() {
    AlarmStateMachine sm;
    sm.tick(T(0));
    sm.tick(T(30000));
    ASSERT_ENUM_EQ(Event::SensorRecovered, sm.onSample(MV(kDry), T(31000)));
    TEST_ASSERT_FALSE(sm.sensorFault());
    ASSERT_ENUM_EQ(Display::Rest, sm.output(T(31000)).display);
}

static void activeAlarmDisplayWinsOverSensorFault() {
    AlarmStateMachine sm = alarming();
    sm.tick(T(40000));
    TEST_ASSERT_TRUE(sm.sensorFault());
    ASSERT_ENUM_EQ(Display::AlarmBlink, sm.output(T(40000)).display);
}

static void debounceWorksAcrossClockWraparound() {
    AlarmStateMachine sm;
    const uint32_t base = 0xFFFFFFFFu - 4999u;
    sm.onSample(MV(kWet), T(base));
    sm.onSample(MV(kWet), T(static_cast<uint32_t>(base + 5000u)));  // Wrapped to 0.
    ASSERT_ENUM_EQ(Event::AlarmRaised,
                   sm.onSample(MV(kWet), T(static_cast<uint32_t>(base + 10000u))));
}

static void thresholdChangeAppliesImmediately() {
    AlarmStateMachine sm;
    sm.setThreshold(Threshold{MV(800)});
    ASSERT_ENUM_EQ(Event::None, feed(sm, 500, 0, 60000));
    sm.setThreshold(Threshold{MV(400)});
    ASSERT_ENUM_EQ(Event::AlarmRaised, feed(sm, 500, 65000, 75000));
}

void runStateMachineTests() {
    RUN_TEST(startsDryAndArmedAndSilent);
    RUN_TEST(wetShorterThanDebounceDoesNotAlarm);
    RUN_TEST(alarmAfterTenSecondsContinuouslyWet);
    RUN_TEST(dryReadingRestartsWetDebounce);
    RUN_TEST(allClearOnlyAfterThirtySecondsContinuouslyDry);
    RUN_TEST(wetBlipRestartsDryDebounce);
    RUN_TEST(hysteresisBandDoesNotRestartDebounce);
    RUN_TEST(acknowledgeSilencesSirenButKeepsAlarmActive);
    RUN_TEST(acknowledgeIsOnlyReportedOnce);
    RUN_TEST(acknowledgeWithoutAlarmDoesNothing);
    RUN_TEST(newAlarmAfterClearIsNotAcknowledged);
    RUN_TEST(sirenPatternIs400On600Off);
    RUN_TEST(ledBlinksInSirenRhythm);
    RUN_TEST(muteSilencesSirenButLedKeepsBlinking);
    RUN_TEST(testAlarmRunsFiveSecondsThenEnds);
    RUN_TEST(acknowledgeEndsTestEarly);
    RUN_TEST(testAlarmHonoursMute);
    RUN_TEST(testAlarmWorksWhileDisarmed);
    RUN_TEST(disarmingClearsActiveAlarm);
    RUN_TEST(disarmedIgnoresWetAndRearmNeedsFreshDebounce);
    RUN_TEST(implausibleReadingNeverRaisesAlarm);
    RUN_TEST(implausibleReadingBreaksContinuity);
    RUN_TEST(implausibleReadingDoesNotClearActiveAlarm);
    RUN_TEST(sensorFaultAfterThirtySecondsWithoutValidSample);
    RUN_TEST(sensorRecoversOnValidSample);
    RUN_TEST(activeAlarmDisplayWinsOverSensorFault);
    RUN_TEST(debounceWorksAcrossClockWraparound);
    RUN_TEST(thresholdChangeAppliesImmediately);
}
