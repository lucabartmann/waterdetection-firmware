#pragma once

#include <cstdint>
#include <optional>

#include "domain/threshold.h"
#include "domain/units.h"

namespace wd {

enum class State : uint8_t {
    Disarmed,
    Dry,
    Wet,           // Wet reading seen, debounce still running. No alarm yet.
    Alarm,         // Alarm active, not acknowledged.
    Acknowledged,  // Alarm still active (water present), but acknowledged.
    Test           // testAlarm running; overlays everything else.
};

// Reported by the call that caused it so no event can be lost or queued without bound.
// Each public mutator causes at most one event.
enum class Event : uint8_t {
    None,
    AlarmRaised,
    AlarmCleared,
    AlarmAcknowledged,
    TestStarted,
    TestEnded,
    SensorFaulted,
    SensorRecovered
};

enum class Display : uint8_t {
    Rest,
    Disarmed,
    SensorFault,
    AlarmBlink,
    AlarmAcknowledged,
    TestBlink
};

struct Output {
    Display display{Display::Rest};
    bool blinkOn{false};  // Phase of the 400 ms on / 600 ms off pattern, shared by LED and siren.
    bool sirenOn{false};
};

class AlarmStateMachine {
public:
    static constexpr Milliseconds kAlarmDelay{10000};  // Continuously wet before alarm.
    static constexpr Milliseconds kClearDelay{30000};  // Continuously dry before all-clear.
    static constexpr Milliseconds kTestDuration{5000};
    static constexpr Milliseconds kSensorTimeout{30000};  // No valid sample => sensor fault.
    static constexpr uint32_t kSirenOnMs = 400;
    static constexpr uint32_t kSirenOffMs = 600;

    explicit AlarmStateMachine(Threshold threshold = Threshold{}, bool armed = true)
        : threshold_(threshold), armed_(armed) {}

    Event onSample(Millivolts sample, Milliseconds now);
    Event onAcknowledge(Milliseconds now);
    Event onTestRequested(Milliseconds now);
    Event setArmed(bool armed, Milliseconds now);
    Event tick(Milliseconds now);

    void setThreshold(Threshold threshold) { threshold_ = threshold; }
    void setSirenMuted(bool muted) { sirenMuted_ = muted; }

    State state() const;
    Output output(Milliseconds now) const;

    bool armed() const { return armed_; }
    bool sirenMuted() const { return sirenMuted_; }
    bool sensorFault() const { return sensorFault_; }
    bool alarmActive() const { return alarmActive_; }
    bool wet() const { return wet_; }
    Threshold threshold() const { return threshold_; }

private:
    static bool blinkPhaseOn(Milliseconds sinceStart);
    void begin(Milliseconds now);
    void resetDebounce();
    void clearAlarm();

    Threshold threshold_;
    bool armed_;
    bool sirenMuted_{false};

    bool started_{false};
    bool wet_{false};
    std::optional<Milliseconds> wetSince_;
    std::optional<Milliseconds> drySince_;
    bool alarmActive_{false};
    bool acknowledged_{false};
    Milliseconds alarmStartedAt_{};

    bool testActive_{false};
    Milliseconds testStartedAt_{};

    bool sensorFault_{false};
    Milliseconds lastValidSampleAt_{};
};

}  // namespace wd
