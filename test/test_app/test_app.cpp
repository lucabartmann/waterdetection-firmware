#include <unity.h>

#include "app/water_alarm_app.h"
#include "fakes/rig.h"

using namespace wd;
using namespace wd::fakes;
#define SECONDS(n) ((n) * 1000u)

#define MV(v) (wd::Millivolts{(v)})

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
    WaterAlarmApp rebooted{Ports{r.clock, r.sensor, r.touch, r.button, r.siren, r.led, r.store,
                                 r.notifier, r.log, r.system}};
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

static void parserRecognisesBareCommands() {
    TEST_ASSERT_EQUAL_INT(static_cast<int>(CommandKind::Empty),
                          static_cast<int>(parseCommand("   ").kind));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(CommandKind::Arm),
                          static_cast<int>(parseCommand("arm").kind));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(CommandKind::Disarm),
                          static_cast<int>(parseCommand("  disarm\r\n").kind));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(CommandKind::CalibrationOn),
                          static_cast<int>(parseCommand("cal on").kind));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(CommandKind::CalibrationOff),
                          static_cast<int>(parseCommand("cal   off").kind));
}

static void parserRejectsNearMissesAndTrailingGarbage() {
    TEST_ASSERT_EQUAL_INT(static_cast<int>(CommandKind::Unknown),
                          static_cast<int>(parseCommand("armed").kind));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(CommandKind::Unknown),
                          static_cast<int>(parseCommand("arm mute").kind));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(CommandKind::Unknown),
                          static_cast<int>(parseCommand("cal").kind));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(CommandKind::Unknown),
                          static_cast<int>(parseCommand("cal maybe").kind));
}

static void parserReadsNumbersStrictly() {
    Command c = parseCommand("wet 450");
    TEST_ASSERT_EQUAL_INT(static_cast<int>(CommandKind::SetWetThreshold), static_cast<int>(c.kind));
    TEST_ASSERT_EQUAL_INT(450, c.value);
    c = parseCommand("touch 22");
    TEST_ASSERT_EQUAL_INT(static_cast<int>(CommandKind::SetTouchThreshold),
                          static_cast<int>(c.kind));
    TEST_ASSERT_EQUAL_INT(22, c.value);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(CommandKind::Unknown),
                          static_cast<int>(parseCommand("wet abc").kind));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(CommandKind::Unknown),
                          static_cast<int>(parseCommand("wet 12x").kind));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(CommandKind::Unknown),
                          static_cast<int>(parseCommand("wet").kind));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(CommandKind::Unknown),
                          static_cast<int>(parseCommand("touch 0").kind));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(CommandKind::Unknown),
                          static_cast<int>(parseCommand("touch 70000").kind));
}

static void calibrationModeStreamsRawValuesUntilSwitchedOff() {
    Rig r;
    r.app.begin();
    r.app.execute(parseCommand("cal on"));
    r.touch.setRaw(42);
    r.sampleAt(1000, 123);
    TEST_ASSERT_TRUE(r.log.contains("CAL touch=42"));
    TEST_ASSERT_TRUE(r.log.contains("CAL sensor=123mV"));
    r.app.execute(parseCommand("cal off"));
    const size_t before = r.log.lines.size();
    r.sampleAt(2000, 200);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(before), static_cast<int>(r.log.lines.size()));
}

static void calibrationTouchLogIsRateLimited() {
    Rig r;
    r.app.begin();
    r.app.execute(parseCommand("cal on"));
    const size_t before = r.log.lines.size();
    for (uint32_t t = 0; t < 1000; t += 10) {
        r.clock.set(t);
        r.app.step();
    }
    TEST_ASSERT_EQUAL_INT(4, static_cast<int>(r.log.lines.size() - before));
}

static void consoleCommandsChangeSettingsAndReply() {
    Rig r;
    r.app.begin();
    r.app.execute(parseCommand("wet 99999"));
    TEST_ASSERT_TRUE(Threshold::kMax == r.app.settings().wetThreshold.wetAtOrAbove());
    TEST_ASSERT_TRUE(r.log.contains("clamped"));
    r.app.execute(parseCommand("touch 25"));
    TEST_ASSERT_EQUAL_UINT16(25, r.app.settings().touchThreshold);
    r.app.execute(parseCommand("disarm"));
    TEST_ASSERT_FALSE(r.app.machine().armed());
    r.app.execute(parseCommand("status"));
    TEST_ASSERT_TRUE(r.log.contains("state=disarmed"));
    r.app.execute(parseCommand("nonsense"));
    TEST_ASSERT_TRUE(r.log.contains("unknown command"));
}

static void bootIsAuditedWithResetReason() {
    Rig r;
    r.app.begin("brownout");
    TEST_ASSERT_EQUAL_INT(1, static_cast<int>(r.notifier.audits.size()));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(AuditEvent::Booted),
                          static_cast<int>(r.notifier.audits[0]));
    TEST_ASSERT_EQUAL_STRING("brownout", r.notifier.auditDetails[0].c_str());
}

static void disarmAndMuteAreAuditedOnlyOnChange() {
    Rig r;
    r.app.begin();
    r.app.setArmed(true);  // Already armed: nothing to report.
    r.app.setArmed(false);
    r.app.setSirenMuted(true);
    r.app.setSirenMuted(true);
    r.app.setArmed(true);
    r.app.setSirenMuted(false);
    const AuditEvent expected[] = {AuditEvent::Booted, AuditEvent::Disarmed, AuditEvent::Muted,
                                   AuditEvent::Armed, AuditEvent::Unmuted};
    TEST_ASSERT_EQUAL_INT(5, static_cast<int>(r.notifier.audits.size()));
    for (size_t i = 0; i < 5; ++i) {
        TEST_ASSERT_EQUAL_INT(static_cast<int>(expected[i]),
                              static_cast<int>(r.notifier.audits[i]));
    }
}

static void buttonHeldTenSecondsErasesConfigurationAndRestarts() {
    Rig r;
    r.app.begin();
    r.button.set(true);
    r.clock.set(1000);
    r.app.step();
    r.clock.set(1000 + SECONDS(9) + 900);
    r.app.step();
    TEST_ASSERT_EQUAL_INT(0, r.system.erased);
    r.clock.set(1000 + SECONDS(10));
    r.app.step();
    TEST_ASSERT_EQUAL_INT(1, r.system.erased);
    TEST_ASSERT_EQUAL_UINT8(160, r.led.last().color.r);  // Purple confirmation.
    TEST_ASSERT_EQUAL_INT(0, r.system.restarts);         // Delayed so the LED is actually seen.
    r.clock.set(1000 + SECONDS(10) + 1500);
    r.app.step();
    TEST_ASSERT_EQUAL_INT(1, r.system.restarts);
    // Keeps being held: must not erase or restart a second time.
    r.clock.set(1000 + SECONDS(20));
    r.app.step();
    TEST_ASSERT_EQUAL_INT(1, r.system.erased);
    TEST_ASSERT_EQUAL_INT(1, r.system.restarts);
}

static void shortButtonPressDoesNotReset() {
    Rig r;
    r.app.begin();
    r.button.set(true);
    r.clock.set(0);
    r.app.step();
    r.clock.set(SECONDS(9));
    r.app.step();
    r.button.set(false);
    r.clock.set(SECONDS(9) + 100);
    r.app.step();
    r.button.set(true);
    r.clock.set(SECONDS(15));
    r.app.step();
    TEST_ASSERT_EQUAL_INT(0, r.system.erased);
}

static void snapshotReflectsMachineAndLastSample() {
    Rig r;
    r.raiseAlarm();
    const Snapshot s = r.app.snapshot();
    TEST_ASSERT_TRUE(s.alarm);
    TEST_ASSERT_TRUE(s.wet);
    TEST_ASSERT_EQUAL_INT(500, s.sensorMv);
    TEST_ASSERT_EQUAL_INT(300, s.wetThresholdMv);
    TEST_ASSERT_TRUE(Snapshot{} == Snapshot{});
    TEST_ASSERT_FALSE(s == Snapshot{});
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(bootIsAuditedWithResetReason);
    RUN_TEST(disarmAndMuteAreAuditedOnlyOnChange);
    RUN_TEST(buttonHeldTenSecondsErasesConfigurationAndRestarts);
    RUN_TEST(shortButtonPressDoesNotReset);
    RUN_TEST(snapshotReflectsMachineAndLastSample);
    RUN_TEST(parserRecognisesBareCommands);
    RUN_TEST(parserRejectsNearMissesAndTrailingGarbage);
    RUN_TEST(parserReadsNumbersStrictly);
    RUN_TEST(calibrationModeStreamsRawValuesUntilSwitchedOff);
    RUN_TEST(calibrationTouchLogIsRateLimited);
    RUN_TEST(consoleCommandsChangeSettingsAndReply);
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
