#pragma once

#include "domain/alarm_state_machine.h"
#include "ports/ports.h"

namespace wd {

inline const char* toString(State state) {
    switch (state) {
        case State::Disarmed:
            return "disarmed";
        case State::Dry:
            return "dry";
        case State::Wet:
            return "wet";
        case State::Alarm:
            return "alarm";
        case State::Acknowledged:
            return "acknowledged";
        case State::Test:
            return "testAlarm";
    }
    return "?";
}

inline const char* toString(Event event) {
    switch (event) {
        case Event::None:
            return "none";
        case Event::AlarmRaised:
            return "alarm raised";
        case Event::AlarmCleared:
            return "alarm cleared";
        case Event::AlarmAcknowledged:
            return "alarm acknowledged";
        case Event::TestStarted:
            return "testAlarm started";
        case Event::TestEnded:
            return "testAlarm ended";
        case Event::SensorFaulted:
            return "sensor fault";
        case Event::SensorRecovered:
            return "sensor recovered";
    }
    return "?";
}

inline const char* toString(AuditEvent event) {
    switch (event) {
        case AuditEvent::Booted:
            return "booted";
        case AuditEvent::Armed:
            return "armed";
        case AuditEvent::Disarmed:
            return "DISARMED";
        case AuditEvent::Muted:
            return "siren muted";
        case AuditEvent::Unmuted:
            return "siren unmuted";
        case AuditEvent::ConfigReset:
            return "CONFIG RESET";
    }
    return "?";
}

}  // namespace wd
