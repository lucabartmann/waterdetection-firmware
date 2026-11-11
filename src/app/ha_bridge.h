#pragma once

#include <cstddef>

#include "app/water_alarm_app.h"
#include "ports/ports.h"

namespace wd {

struct MqttTopics {
    char availability[72]{};
    char state[72]{};
    char armedSet[72]{};
    char mutedSet[72]{};
    char ackSet[72]{};
    char testSet[72]{};
    char wetThresholdSet[72]{};
};

// Builds all topics from the device id. Returns false if anything would not fit.
bool buildTopics(const char* deviceId, MqttTopics& out);

// Home Assistant integration over MQTT with auto-discovery. Pure application logic: the broker
// connection is behind IMqttLink, so the whole protocol is testable on the host.
class HaBridge : public IMqttListener {
public:
    static constexpr uint32_t kRepublishMs = 60000;

    // deviceId must contain only [a-z0-9_-]: it ends up in topics and JSON without escaping.
    HaBridge(IMqttLink& link, WaterAlarmApp& app, const char* deviceId,
             const char* firmwareVersion);

    bool valid() const { return valid_; }
    const MqttTopics& topics() const { return topics_; }

    // Call every loop: drains broker events and publishes state when it changed.
    void step(Milliseconds now);

    void onConnected() override;
    void onMessage(const char* topic, const char* payload) override;

private:
    bool publishDiscovery(const char* component, const char* object, const char* name,
                          const char* extraFields);
    void publishDiscoveryAll();
    void publishState(const Snapshot& snapshot, Milliseconds now);

    IMqttLink& link_;
    WaterAlarmApp& app_;
    char deviceId_[32]{};
    char firmwareVersion_[24]{};
    MqttTopics topics_{};
    bool valid_{false};
    bool needsPublish_{true};
    Snapshot lastPublished_{};
    Milliseconds lastPublishedAt_{};
};

}  // namespace wd
