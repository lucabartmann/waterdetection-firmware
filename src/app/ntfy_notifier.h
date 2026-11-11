#pragma once

#include <cstdio>

#include "app/names.h"
#include "ports/ports.h"

namespace wd {

// Maps events to push messages. Only what a human should react to is pushed: acknowledgements and
// test alarms are the user's own actions and stay local.
class NtfyNotifier : public INotifier {
public:
    explicit NtfyNotifier(IPushSender& sender) : sender_(sender) {}

    void notify(Event event) override {
        switch (event) {
            case Event::AlarmRaised:
                sender_.send("Water alarm", "Water detected. Check the device.",
                             PushPriority::Urgent);
                break;
            case Event::AlarmCleared:
                sender_.send("Water alarm cleared", "The sensor has been dry for 30 seconds.",
                             PushPriority::Normal);
                break;
            case Event::SensorFaulted:
                sender_.send("Water sensor fault",
                             "No valid sensor reading for 30 seconds. Leaks may go undetected.",
                             PushPriority::High);
                break;
            case Event::SensorRecovered:
                sender_.send("Water sensor recovered", "Readings are valid again.",
                             PushPriority::Low);
                break;
            case Event::None:
            case Event::AlarmAcknowledged:
            case Event::TestStarted:
            case Event::TestEnded:
                break;
        }
    }

    void audit(AuditEvent event, const char* detail) override {
        char message[80];
        switch (event) {
            case AuditEvent::Booted:
                std::snprintf(message, sizeof message, "Device started (reset reason: %s).",
                              detail);
                sender_.send("Water alarm device restarted", message, PushPriority::Low);
                break;
            case AuditEvent::Disarmed:
                sender_.send("Water alarm DISARMED",
                             "Leaks will not raise an alarm until re-armed or reset.",
                             PushPriority::High);
                break;
            case AuditEvent::Armed:
                sender_.send("Water alarm armed", "Detection is active again.", PushPriority::Low);
                break;
            case AuditEvent::Muted:
                sender_.send("Water alarm siren muted",
                             "The alarm will stay silent but still notify.", PushPriority::Normal);
                break;
            case AuditEvent::Unmuted:
                break;
            case AuditEvent::ConfigReset:
                sender_.send("Water alarm configuration erased",
                             "The device returns to setup mode.", PushPriority::High);
                break;
        }
    }

private:
    IPushSender& sender_;
};

}  // namespace wd
