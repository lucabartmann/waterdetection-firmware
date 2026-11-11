#pragma once

#include <optional>

#include "app/console_command.h"
#include "domain/alarm_state_machine.h"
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
};

// Orchestrates domain and ports. Knows no hardware; everything it touches is injected.
class WaterAlarmApp {
public:
    explicit WaterAlarmApp(const Ports& ports) : ports_(ports) {}

    void begin();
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
    bool calibration_{false};
    uint16_t lastTouchRaw_{0};
    std::optional<Millivolts> lastSample_;
    std::optional<Milliseconds> lastCalibrationLogAt_;
    std::optional<LedFrame> lastFrame_;
    std::optional<bool> lastSiren_;
};

}  // namespace wd
