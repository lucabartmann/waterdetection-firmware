#pragma once

#include <optional>

#include "app/console_command.h"
#include "domain/alarm_state_machine.h"
#include "domain/button_hold.h"
#include "domain/touch_gesture.h"
#include "ports/ports.h"

namespace wd {

struct Ports {
    IClock& clock;
    IMoistureSensor& sensor;
    ITouchButton& touch;
    IPushButton& button;
    ISiren& siren;
    IStatusLed& led;
    ISettingsStore& store;
    INotifier& notifier;
    ILog& log;
    ISystem& system;
};

// Read-only view for publishers (MQTT). Comparable so they can publish on change only.
struct Snapshot {
    State state{State::Dry};
    bool wet{false};
    bool alarm{false};
    bool armed{true};
    bool muted{false};
    bool sensorFault{false};
    int sensorMv{-1};  // -1: no reading yet.
    int wetThresholdMv{0};

    friend bool operator==(const Snapshot& a, const Snapshot& b) {
        return a.state == b.state && a.wet == b.wet && a.alarm == b.alarm && a.armed == b.armed &&
               a.muted == b.muted && a.sensorFault == b.sensorFault && a.sensorMv == b.sensorMv &&
               a.wetThresholdMv == b.wetThresholdMv;
    }
};

// Orchestrates domain and ports. Knows no hardware; everything it touches is injected.
class WaterAlarmApp {
public:
    explicit WaterAlarmApp(const Ports& ports) : ports_(ports) {}

    void begin(const char* resetReason = "unknown");
    void step();  // One non-blocking loop iteration.

    // Commands, used by touch/button here and by MQTT later.
    void acknowledge();
    void requestTestAlarm();
    void setArmed(bool armed);
    void setSirenMuted(bool muted);
    void setWetThreshold(Threshold threshold);
    void setTouchThreshold(uint16_t threshold);
    // Calibration prints raw readings continuously; toggled at runtime so no re-flash is needed.
    void setCalibrationMode(bool enabled);
    void execute(const Command& command);

    Snapshot snapshot() const;
    const AlarmStateMachine& machine() const { return machine_; }
    const Settings& settings() const { return settings_; }

private:
    void logStatus();
    void logCalibrationSample(Millivolts sample);
    void dispatch(Event event);
    void render(Milliseconds now);
    void persist();
    static LedFrame frameFor(const Output& out);

    Ports ports_;
    Settings settings_{};
    AlarmStateMachine machine_{};
    TouchGestureDetector gesture_{};
    bool buttonWasPressed_{false};
    ButtonHoldDetector buttonHold_{};
    std::optional<Milliseconds> resetRequestedAt_;
    bool restartIssued_{false};
    bool calibration_{false};
    uint16_t lastTouchRaw_{0};
    std::optional<Millivolts> lastSample_;
    std::optional<Milliseconds> lastCalibrationLogAt_;
    std::optional<LedFrame> lastFrame_;
    std::optional<bool> lastSiren_;
};

}  // namespace wd
