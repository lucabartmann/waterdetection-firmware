#include "app/water_alarm_app.h"

#include <cstdio>

#include "app/names.h"

namespace wd {

namespace {
constexpr uint32_t kCalibrationLogMs = 250;
constexpr uint32_t kResetRestartDelayMs = 1500;
}  // namespace

void WaterAlarmApp::begin(const char* resetReason) {
    settings_ = ports_.store.load();
    machine_ = AlarmStateMachine{settings_.wetThreshold, /*armed=*/true};
    render(ports_.clock.now());
    ports_.notifier.audit(AuditEvent::Booted, resetReason);
}

Snapshot WaterAlarmApp::snapshot() const {
    Snapshot s;
    s.state = machine_.state();
    s.wet = machine_.wet();
    s.alarm = machine_.alarmActive();
    s.armed = machine_.armed();
    s.muted = machine_.sirenMuted();
    s.sensorFault = machine_.sensorFault();
    s.sensorMv = lastSample_ ? static_cast<int>(lastSample_->value()) : -1;
    s.wetThresholdMv = static_cast<int>(settings_.wetThreshold.wetAtOrAbove().value());
    return s;
}

void WaterAlarmApp::step() {
    const Milliseconds now = ports_.clock.now();

    if (const std::optional<Millivolts> sample = ports_.sensor.poll()) {
        lastSample_ = sample;
        if (calibration_) {
            logCalibrationSample(*sample);
        }
        dispatch(machine_.onSample(*sample, now));
    }

    lastTouchRaw_ = ports_.touch.readRaw();
    if (calibration_ && (!lastCalibrationLogAt_ ||
                         elapsed(now, *lastCalibrationLogAt_) >= Milliseconds{kCalibrationLogMs})) {
        lastCalibrationLogAt_ = now;
        char buf[64];
        std::snprintf(buf, sizeof buf, "CAL touch=%u threshold=%u",
                      static_cast<unsigned>(lastTouchRaw_),
                      static_cast<unsigned>(settings_.touchThreshold));
        ports_.log.line(buf);
    }
    const bool touched = isTouched(lastTouchRaw_, settings_.touchThreshold);
    switch (gesture_.update(touched, now)) {
        case Gesture::Acknowledge:
            dispatch(machine_.onAcknowledge(now));
            break;
        case Gesture::TestAlarm:
            dispatch(machine_.onTestRequested(now));
            break;
        case Gesture::None:
            break;
    }

    // Edge-triggered so that holding the button acknowledges once, not on every loop.
    const bool pressed = ports_.button.isPressed();
    if (pressed && !buttonWasPressed_) {
        dispatch(machine_.onAcknowledge(now));
    }
    buttonWasPressed_ = pressed;

    // Held long enough: wipe the configuration. The LED turns solid purple so the user can see the
    // gesture was recognised, and the restart is delayed so that it is actually visible.
    if (buttonHold_.update(pressed, now) && !resetRequestedAt_) {
        ports_.system.eraseAllConfiguration();
        ports_.notifier.audit(AuditEvent::ConfigReset, "button held 10 s");
        resetRequestedAt_ = now;
    }
    if (resetRequestedAt_ && !restartIssued_ &&
        elapsed(now, *resetRequestedAt_) >= Milliseconds{kResetRestartDelayMs}) {
        restartIssued_ = true;
        ports_.system.restart();
    }

    dispatch(machine_.tick(now));
    render(now);
}

void WaterAlarmApp::acknowledge() {
    dispatch(machine_.onAcknowledge(ports_.clock.now()));
}

void WaterAlarmApp::requestTestAlarm() {
    dispatch(machine_.onTestRequested(ports_.clock.now()));
}

void WaterAlarmApp::setArmed(bool armed) {
    const bool changed = armed != machine_.armed();
    dispatch(machine_.setArmed(armed, ports_.clock.now()));  // Not persisted by design.
    if (changed) {
        ports_.notifier.audit(armed ? AuditEvent::Armed : AuditEvent::Disarmed, "");
    }
}

void WaterAlarmApp::setSirenMuted(bool muted) {
    const bool changed = muted != machine_.sirenMuted();
    machine_.setSirenMuted(muted);  // Not persisted by design.
    if (changed) {
        ports_.notifier.audit(muted ? AuditEvent::Muted : AuditEvent::Unmuted, "");
    }
}

void WaterAlarmApp::setWetThreshold(Threshold threshold) {
    machine_.setThreshold(threshold);
    settings_.wetThreshold = threshold;
    persist();
}

void WaterAlarmApp::setTouchThreshold(uint16_t threshold) {
    settings_.touchThreshold = threshold;
    persist();
}

void WaterAlarmApp::setCalibrationMode(bool enabled) {
    calibration_ = enabled;
    lastCalibrationLogAt_.reset();
}

void WaterAlarmApp::logCalibrationSample(Millivolts sample) {
    char buf[96];
    std::snprintf(buf, sizeof buf, "CAL sensor=%dmV threshold=%dmV plausible=%d",
                  static_cast<int>(sample.value()),
                  static_cast<int>(settings_.wetThreshold.wetAtOrAbove().value()),
                  isPlausible(sample) ? 1 : 0);
    ports_.log.line(buf);
}

void WaterAlarmApp::logStatus() {
    char buf[160];
    std::snprintf(buf, sizeof buf,
                  "state=%s armed=%d muted=%d sensorFault=%d wetThreshold=%dmV touchThreshold=%u "
                  "lastSensor=%dmV touchRaw=%u",
                  toString(machine_.state()), machine_.armed() ? 1 : 0,
                  machine_.sirenMuted() ? 1 : 0, machine_.sensorFault() ? 1 : 0,
                  static_cast<int>(settings_.wetThreshold.wetAtOrAbove().value()),
                  static_cast<unsigned>(settings_.touchThreshold),
                  lastSample_ ? static_cast<int>(lastSample_->value()) : -1,
                  static_cast<unsigned>(lastTouchRaw_));
    ports_.log.line(buf);
}

void WaterAlarmApp::execute(const Command& command) {
    switch (command.kind) {
        case CommandKind::Empty:
            return;
        case CommandKind::Help:
            ports_.log.line(
                "commands: help | status | cal on|off | wet <mV> | touch <raw> | arm | disarm | "
                "mute | unmute | ack | test");
            return;
        case CommandKind::Status:
            logStatus();
            return;
        case CommandKind::CalibrationOn:
            setCalibrationMode(true);
            ports_.log.line("calibration on: touch raw every 250 ms, sensor once per 5 s pulse");
            return;
        case CommandKind::CalibrationOff:
            setCalibrationMode(false);
            ports_.log.line("calibration off");
            return;
        case CommandKind::SetWetThreshold: {
            setWetThreshold(Threshold{Millivolts{command.value}});
            char buf[64];
            std::snprintf(buf, sizeof buf, "wetThreshold=%dmV (clamped to %d..%d)",
                          static_cast<int>(settings_.wetThreshold.wetAtOrAbove().value()),
                          static_cast<int>(Threshold::kMin.value()),
                          static_cast<int>(Threshold::kMax.value()));
            ports_.log.line(buf);
            return;
        }
        case CommandKind::SetTouchThreshold: {
            setTouchThreshold(static_cast<uint16_t>(command.value));
            char buf[48];
            std::snprintf(buf, sizeof buf, "touchThreshold=%u",
                          static_cast<unsigned>(settings_.touchThreshold));
            ports_.log.line(buf);
            return;
        }
        case CommandKind::Arm:
            setArmed(true);
            break;
        case CommandKind::Disarm:
            setArmed(false);
            break;
        case CommandKind::Mute:
            setSirenMuted(true);
            break;
        case CommandKind::Unmute:
            setSirenMuted(false);
            break;
        case CommandKind::Acknowledge:
            acknowledge();
            break;
        case CommandKind::TestAlarm:
            requestTestAlarm();
            break;
        case CommandKind::Unknown:
            ports_.log.line("unknown command, try 'help'");
            return;
    }
    ports_.log.line("ok");
}

void WaterAlarmApp::dispatch(Event event) {
    if (event != Event::None) {
        ports_.notifier.notify(event);
    }
}

void WaterAlarmApp::persist() {
    ports_.store.save(settings_);
}

LedFrame WaterAlarmApp::frameFor(const Output& out) {
    constexpr Rgb kRed{255, 0, 0};
    switch (out.display) {
        case Display::Rest:
            return {{255, 255, 255}, 6};
        case Display::Disarmed:
            return {{255, 100, 0}, 6};
        case Display::SensorFault:
            return {{255, 200, 0}, 30};
        case Display::AlarmBlink:
            return {kRed, out.blinkOn ? uint8_t{100} : uint8_t{0}};
        case Display::AlarmAcknowledged:
            return {kRed, 30};
        case Display::TestBlink:
            return {{0, 0, 255}, out.blinkOn ? uint8_t{100} : uint8_t{0}};
    }
    return {};
}

void WaterAlarmApp::render(Milliseconds now) {
    const Output out = machine_.output(now);
    if (resetRequestedAt_) {
        const LedFrame purple{{160, 0, 255}, 100};
        if (!lastFrame_ || !(*lastFrame_ == purple)) {
            ports_.led.show(purple);
            lastFrame_ = purple;
        }
        return;
    }
    // Only touch hardware on change: pushing identical frames to the LED every loop is wasted work.
    const LedFrame frame = frameFor(out);
    if (!lastFrame_ || !(*lastFrame_ == frame)) {
        ports_.led.show(frame);
        lastFrame_ = frame;
    }
    if (!lastSiren_ || *lastSiren_ != out.sirenOn) {
        ports_.siren.setOn(out.sirenOn);
        lastSiren_ = out.sirenOn;
    }
}

}  // namespace wd
