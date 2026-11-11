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

class INotifier {
public:
    virtual ~INotifier() = default;
    virtual void notify(Event event) = 0;
};

}  // namespace wd
