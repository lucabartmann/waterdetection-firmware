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
    void audit(AuditEvent event, const char* detail) override {
        audits.push_back(event);
        auditDetails.emplace_back(detail);
    }
    std::vector<Event> events;
    std::vector<AuditEvent> audits;
    std::vector<std::string> auditDetails;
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

class FakeRandom : public IRandom {
public:
    uint32_t next() override {
        return values.empty() ? counter++ : values[index++ % values.size()];
    }
    std::vector<uint32_t> values;
    size_t index{0};
    uint32_t counter{0};
};

class FakeSystem : public ISystem {
public:
    void eraseAllConfiguration() override { ++erased; }
    void restart() override { ++restarts; }
    int erased{0};
    int restarts{0};
};

struct SentPush {
    std::string title;
    std::string message;
    PushPriority priority;
};

class FakePushSender : public IPushSender {
public:
    bool send(const char* title, const char* message, PushPriority priority) override {
        sent.push_back({title, message, priority});
        return true;
    }
    std::vector<SentPush> sent;
};

struct Published {
    std::string topic;
    std::string payload;
    bool retain;
};

class FakeMqttLink : public IMqttLink {
public:
    bool connected() override { return connected_; }
    bool publish(const char* topic, const char* payload, bool retain) override {
        if (!connected_) {
            return false;
        }
        published.push_back({topic, payload, retain});
        return true;
    }
    bool subscribe(const char* topic) override {
        subscribed.emplace_back(topic);
        return connected_;
    }
    void pump(IMqttListener& listener) override {
        if (announce_) {
            announce_ = false;
            listener.onConnected();
        }
        while (!inbox.empty()) {
            const auto msg = inbox.front();
            inbox.erase(inbox.begin());
            listener.onMessage(msg.first.c_str(), msg.second.c_str());
        }
    }

    void connect() {
        connected_ = true;
        announce_ = true;
    }
    void disconnect() { connected_ = false; }
    void receive(const std::string& topic, const std::string& payload) {
        inbox.emplace_back(topic, payload);
    }
    const Published* last(const std::string& topic) const {
        for (auto it = published.rbegin(); it != published.rend(); ++it) {
            if (it->topic == topic) {
                return &*it;
            }
        }
        return nullptr;
    }
    int countFor(const std::string& topic) const {
        int n = 0;
        for (const auto& p : published) {
            n += p.topic == topic ? 1 : 0;
        }
        return n;
    }

    std::vector<Published> published;
    std::vector<std::string> subscribed;
    std::vector<std::pair<std::string, std::string>> inbox;

private:
    bool connected_{false};
    bool announce_{false};
};

}  // namespace wd::fakes
