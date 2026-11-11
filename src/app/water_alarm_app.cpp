#include "app/water_alarm_app.h"

namespace wd {

void WaterAlarmApp::begin() {
    settings_ = ports_.store.load();
    machine_ = AlarmStateMachine{settings_.wetThreshold, settings_.armed};
    render(ports_.clock.now());
}

void WaterAlarmApp::step() {
    const Milliseconds now = ports_.clock.now();

    if (const std::optional<Millivolts> sample = ports_.sensor.poll()) {
        dispatch(machine_.onSample(*sample, now));
    }

    const bool touched = isTouched(ports_.touch.readRaw(), settings_.touchThreshold);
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
    dispatch(machine_.setArmed(armed, ports_.clock.now()));
    settings_.armed = armed;
    persist();
}

void WaterAlarmApp::setSirenMuted(bool muted) {
    machine_.setSirenMuted(muted);  // Not persisted by design.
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
