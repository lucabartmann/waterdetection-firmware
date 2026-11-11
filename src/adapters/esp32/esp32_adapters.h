#pragma once

#include <Preferences.h>

#include "adapters/esp32/improv_serial.h"
#include "ports/ports.h"

namespace wd {

class Esp32Clock : public IClock {
public:
    Milliseconds now() override;
};

// Non-blocking pulsed measurement: powers the probe, waits until the reading has settled, takes
// one averaged reading and powers the probe down again. The state machine lives across loop()
// calls, so nothing here ever calls delay().
class Esp32MoistureSensor : public IMoistureSensor {
public:
    void begin();
    std::optional<Millivolts> poll() override;

private:
    bool powered_{false};
    bool haveCycle_{false};
    uint32_t cycleStartMs_{0};
};

class Esp32Siren : public ISiren {
public:
    void begin();
    void setOn(bool on) override;
};

class Esp32StatusLed : public IStatusLed {
public:
    void show(const LedFrame& frame) override;
};

class Esp32TouchButton : public ITouchButton {
public:
    uint16_t readRaw() override;
};

class Esp32PushButton : public IPushButton {
public:
    void begin();
    bool isPressed() override;
};

class Esp32SettingsStore : public ISettingsStore {
public:
    Settings load() override;
    void save(const Settings& settings) override;

private:
    Preferences prefs_;
};

class SerialLog : public ILog {
public:
    void line(const char* text) override;
};

// Collects serial input into a fixed buffer (no String, no heap) and hands out complete lines.
class SerialConsole {
public:
    explicit SerialConsole(ImprovSerial& improv) : improv_(improv) {}

    // Returns a complete line, valid until the next call, or nullptr if none is ready yet.
    // Improv Wi-Fi packets arriving on the same port are routed to ImprovSerial.
    const char* poll();

private:
    ImprovSerial& improv_;
    char buffer_[64]{};
    size_t length_{0};
    bool overflow_{false};
};

const char* resetReasonName();

}  // namespace wd
