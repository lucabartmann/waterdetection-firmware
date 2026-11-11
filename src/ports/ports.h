#pragma once

// Ports are abstract classes with pure virtual methods: Java's interfaces. The virtual destructor
// is required so that deleting through a base pointer runs the derived destructor.

#include <cstdint>
#include <optional>

#include "domain/alarm_state_machine.h"
#include "domain/settings.h"
#include "domain/units.h"

namespace wd {

class IClock {
public:
    virtual ~IClock() = default;
    virtual Milliseconds now() = 0;
};

class IMoistureSensor {
public:
    virtual ~IMoistureSensor() = default;
    // Non-blocking. Returns a value only when a fresh pulsed measurement just completed
    // (the sensor is powered 50 ms every 5 s), otherwise nothing.
    virtual std::optional<Millivolts> poll() = 0;
};

class ISiren {
public:
    virtual ~ISiren() = default;
    virtual void setOn(bool on) = 0;
};

struct Rgb {
    uint8_t r{0};
    uint8_t g{0};
    uint8_t b{0};
};

struct LedFrame {
    Rgb color{};
    uint8_t brightnessPercent{0};
    friend bool operator==(const LedFrame& a, const LedFrame& b) {
        return a.color.r == b.color.r && a.color.g == b.color.g && a.color.b == b.color.b &&
               a.brightnessPercent == b.brightnessPercent;
    }
};

class IStatusLed {
public:
    virtual ~IStatusLed() = default;
    virtual void show(const LedFrame& frame) = 0;
};

// Capacitive touch pad. Returns the RAW value; deciding what counts as "touched" is domain logic.
class ITouchButton {
public:
    virtual ~ITouchButton() = default;
    virtual uint16_t readRaw() = 0;
};

// Onboard push button. Adapter hides the active-low wiring: true means pressed.
class IPushButton {
public:
    virtual ~IPushButton() = default;
    virtual bool isPressed() = 0;
};

class ISettingsStore {
public:
    virtual ~ISettingsStore() = default;
    virtual Settings load() = 0;
    virtual void save(const Settings& settings) = 0;
};

// Human-readable diagnostics (serial console on hardware). One call per line, no trailing newline.
class ILog {
public:
    virtual ~ILog() = default;
    virtual void line(const char* text) = 0;
};

// Things that are not alarm state transitions but must stay visible: a silent disarm or an
// unexplained reboot is exactly what an attacker or a flaky power supply would produce.
enum class AuditEvent : uint8_t { Booted, Armed, Disarmed, Muted, Unmuted, ConfigReset };

class INotifier {
public:
    virtual ~INotifier() = default;
    virtual void notify(Event event) = 0;
    virtual void audit(AuditEvent event, const char* detail) = 0;
};

class IRandom {
public:
    virtual ~IRandom() = default;
    virtual uint32_t next() = 0;  // Hardware RNG on the device; scripted in tests.
};

class ISystem {
public:
    virtual ~ISystem() = default;
    virtual void eraseAllConfiguration() = 0;  // Device config, thresholds and WiFi credentials.
    virtual void restart() = 0;
};

enum class PushPriority : uint8_t { Low = 2, Normal = 3, High = 4, Urgent = 5 };

class IPushSender {
public:
    virtual ~IPushSender() = default;
    // Must not block: HTTPS round trips take seconds and the task watchdog is 5 s.
    virtual bool send(const char* title, const char* message, PushPriority priority) = 0;
};

class IMqttListener {
public:
    virtual ~IMqttListener() = default;
    virtual void onConnected() = 0;
    virtual void onMessage(const char* topic, const char* payload) = 0;
};

class IMqttLink {
public:
    virtual ~IMqttLink() = default;
    virtual bool connected() = 0;
    virtual bool publish(const char* topic, const char* payload, bool retain) = 0;
    virtual bool subscribe(const char* topic) = 0;
    // Delivers pending connect/message events on the CALLING task. The MQTT client runs its own
    // task; handing events over here keeps all application state single-threaded.
    virtual void pump(IMqttListener& listener) = 0;
};

}  // namespace wd
