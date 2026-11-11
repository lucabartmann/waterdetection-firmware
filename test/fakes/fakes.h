#pragma once

#include <cstring>
#include <optional>
#include <string>
#include <vector>

#include "ports/ports.h"

namespace wd::fakes {

class FakeClock : public IClock {
public:
    Milliseconds now() override { return Milliseconds{now_}; }
    void set(uint32_t ms) { now_ = ms; }
    void advance(uint32_t ms) { now_ += ms; }  // Wraps like millis(), on purpose.

private:
    uint32_t now_{0};
};

class FakeMoistureSensor : public IMoistureSensor {
public:
    std::optional<Millivolts> poll() override {
        auto s = next_;
        next_.reset();
        return s;
    }
    void push(int32_t mv) { next_ = Millivolts{mv}; }

private:
    std::optional<Millivolts> next_;
};

class FakeSiren : public ISiren {
public:
    void setOn(bool on) override {
        on_ = on;
        ++calls_;
    }
    bool on() const { return on_; }
    int calls() const { return calls_; }

private:
    bool on_{false};
    int calls_{0};
};

class FakeStatusLed : public IStatusLed {
public:
    void show(const LedFrame& frame) override {
        last_ = frame;
        ++calls_;
    }
    const LedFrame& last() const { return last_; }
    int calls() const { return calls_; }

private:
    LedFrame last_{};
    int calls_{0};
};

class FakeTouchButton : public ITouchButton {
public:
    uint16_t readRaw() override { return raw_; }
    void setRaw(uint16_t raw) { raw_ = raw; }

private:
    uint16_t raw_{100};  // Idle, well above the default threshold.
};

class FakePushButton : public IPushButton {
public:
    bool isPressed() override { return pressed_; }
    void set(bool pressed) { pressed_ = pressed; }

private:
    bool pressed_{false};
};

class FakeSettingsStore : public ISettingsStore {
public:
    Settings load() override { return stored; }
    void save(const Settings& settings) override {
        stored = settings;
        ++saveCount;
    }
    Settings stored{};
    int saveCount{0};
};

class FakeNotifier : public INotifier {
public:
    void notify(Event event) override { events.push_back(event); }
    std::vector<Event> events;
};

class FakeLog : public ILog {
public:
    void line(const char* text) override { lines.emplace_back(text); }
    bool contains(const char* needle) const {
        for (const std::string& l : lines) {
            if (l.find(needle) != std::string::npos) {
                return true;
            }
        }
        return false;
    }
    std::vector<std::string> lines;
};

}  // namespace wd::fakes
