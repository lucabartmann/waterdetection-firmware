#include "domain/alarm_state_machine.h"

namespace wd {

void AlarmStateMachine::begin(Milliseconds now) {
    // The machine has no boot time; the sensor timeout starts at the first call.
    if (!started_) {
        started_ = true;
        lastValidSampleAt_ = now;
    }
}

void AlarmStateMachine::resetDebounce() {
    wet_ = false;
    wetSince_.reset();
    drySince_.reset();
}

void AlarmStateMachine::clearAlarm() {
    alarmActive_ = false;
    acknowledged_ = false;
}

bool AlarmStateMachine::blinkPhaseOn(Milliseconds sinceStart) {
    return (sinceStart.value() % (kSirenOnMs + kSirenOffMs)) < kSirenOnMs;
}

Event AlarmStateMachine::onSample(Millivolts sample, Milliseconds now) {
    begin(now);

    // An implausible reading proves neither wet nor dry, so it breaks both "continuously"
    // conditions. It must not raise an alarm (floating input) and must not clear one either.
    if (!isPlausible(sample)) {
        resetDebounce();
        return Event::None;
    }

    lastValidSampleAt_ = now;
    Event event = Event::None;
    if (sensorFault_) {
        sensorFault_ = false;
        event = Event::SensorRecovered;
    }
    if (!armed_) {
        return event;
    }

    wet_ = threshold_.isWet(sample, wet_);
    if (wet_) {
        drySince_.reset();
        if (!wetSince_) {
            wetSince_ = now;
        }
        if (!alarmActive_ && elapsed(now, *wetSince_) >= kAlarmDelay && event == Event::None) {
            alarmActive_ = true;
            acknowledged_ = false;
            alarmStartedAt_ = now;
            event = Event::AlarmRaised;
        }
    } else {
        wetSince_.reset();
        if (!drySince_) {
            drySince_ = now;
        }
        if (alarmActive_ && elapsed(now, *drySince_) >= kClearDelay && event == Event::None) {
            clearAlarm();
            event = Event::AlarmCleared;
        }
    }
    return event;
}

Event AlarmStateMachine::onAcknowledge(Milliseconds now) {
    begin(now);
    if (testActive_) {
        testActive_ = false;
        return Event::TestEnded;
    }
    if (alarmActive_ && !acknowledged_) {
        acknowledged_ = true;
        return Event::AlarmAcknowledged;
    }
    return Event::None;
}

Event AlarmStateMachine::onTestRequested(Milliseconds now) {
    begin(now);
    if (testActive_) {
        return Event::None;
    }
    // Allowed while disarmed: testing the siren must not require arming the device.
    testActive_ = true;
    testStartedAt_ = now;
    return Event::TestStarted;
}

Event AlarmStateMachine::setArmed(bool armed, Milliseconds now) {
    begin(now);
    if (armed == armed_) {
        return Event::None;
    }
    armed_ = armed;
    resetDebounce();
    if (!armed_ && alarmActive_) {
        clearAlarm();
        return Event::AlarmCleared;
    }
    return Event::None;
}

Event AlarmStateMachine::tick(Milliseconds now) {
    begin(now);
    if (testActive_ && elapsed(now, testStartedAt_) >= kTestDuration) {
        testActive_ = false;
        return Event::TestEnded;
    }
    if (!sensorFault_ && elapsed(now, lastValidSampleAt_) >= kSensorTimeout) {
        sensorFault_ = true;
        resetDebounce();
        return Event::SensorFaulted;
    }
    return Event::None;
}

State AlarmStateMachine::state() const {
    if (testActive_) {
        return State::Test;
    }
    if (!armed_) {
        return State::Disarmed;
    }
    if (alarmActive_) {
        return acknowledged_ ? State::Acknowledged : State::Alarm;
    }
    return wetSince_ ? State::Wet : State::Dry;
}

Output AlarmStateMachine::output(Milliseconds now) const {
    Output out;
    if (testActive_) {
        out.display = Display::TestBlink;
        out.blinkOn = blinkPhaseOn(elapsed(now, testStartedAt_));
        out.sirenOn = out.blinkOn && !sirenMuted_;
    } else if (alarmActive_ && acknowledged_) {
        out.display = Display::AlarmAcknowledged;
        out.blinkOn = true;
    } else if (alarmActive_) {
        out.display = Display::AlarmBlink;
        out.blinkOn = blinkPhaseOn(elapsed(now, alarmStartedAt_));
        out.sirenOn = out.blinkOn && !sirenMuted_;
    } else if (sensorFault_) {
        out.display = Display::SensorFault;
        out.blinkOn = true;
    } else if (!armed_) {
        out.display = Display::Disarmed;
        out.blinkOn = true;
    } else {
        out.blinkOn = true;
    }
    return out;
}

}  // namespace wd
