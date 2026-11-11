#include "app/ha_bridge.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "app/names.h"

namespace wd {

namespace {

constexpr const char* kTopicRoot = "waterdetection";

bool safeId(const char* id) {
    if (*id == '\0') {
        return false;
    }
    for (; *id != '\0'; ++id) {
        const char c = *id;
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_')) {
            return false;
        }
    }
    return true;
}

bool format(char* out, size_t size, const char* deviceId, const char* suffix) {
    const int n = std::snprintf(out, size, "%s/%s/%s", kTopicRoot, deviceId, suffix);
    return n > 0 && static_cast<size_t>(n) < size;
}

}  // namespace

bool buildTopics(const char* deviceId, MqttTopics& out) {
    if (!safeId(deviceId)) {
        return false;
    }
    return format(out.availability, sizeof out.availability, deviceId, "availability") &&
           format(out.state, sizeof out.state, deviceId, "state") &&
           format(out.armedSet, sizeof out.armedSet, deviceId, "armed/set") &&
           format(out.mutedSet, sizeof out.mutedSet, deviceId, "siren_muted/set") &&
           format(out.ackSet, sizeof out.ackSet, deviceId, "acknowledge/set") &&
           format(out.testSet, sizeof out.testSet, deviceId, "test_alarm/set") &&
           format(out.wetThresholdSet, sizeof out.wetThresholdSet, deviceId, "wet_threshold/set");
}

HaBridge::HaBridge(IMqttLink& link, WaterAlarmApp& app, const char* deviceId,
                   const char* firmwareVersion)
    : link_(link), app_(app) {
    if (std::strlen(deviceId) >= sizeof deviceId_ ||
        std::strlen(firmwareVersion) >= sizeof firmwareVersion_) {
        return;
    }
    std::strcpy(deviceId_, deviceId);
    std::strcpy(firmwareVersion_, firmwareVersion);
    valid_ = buildTopics(deviceId_, topics_);
}

bool HaBridge::publishDiscovery(const char* component, const char* object, const char* name,
                                const char* extraFields) {
    char topic[112];
    std::snprintf(topic, sizeof topic, "homeassistant/%s/%s/%s/config", component, deviceId_,
                  object);
    char payload[768];
    // No JSON escaping: every interpolated value is either a compile-time constant or was
    // restricted to [a-z0-9_-] (deviceId) at construction.
    const int n = std::snprintf(payload, sizeof payload,
                                "{\"name\":\"%s\",\"unique_id\":\"%s_%s\","
                                "\"availability_topic\":\"%s\","
                                "\"device\":{\"identifiers\":[\"%s\"],\"name\":\"Water alarm\","
                                "\"manufacturer\":\"DIY\",\"model\":\"M5Stack ATOM Lite\","
                                "\"sw_version\":\"%s\"},%s}",
                                name, deviceId_, object, topics_.availability, deviceId_,
                                firmwareVersion_, extraFields);
    if (n <= 0 || static_cast<size_t>(n) >= sizeof payload) {
        return false;  // Truncated JSON is worse than no entity.
    }
    return link_.publish(topic, payload, /*retain=*/true);
}

void HaBridge::publishDiscoveryAll() {
    char extra[400];
    const auto build = [&extra](const char* fmt, auto... args) {
        std::snprintf(extra, sizeof extra, fmt, args...);
        return static_cast<const char*>(extra);
    };

    publishDiscovery("binary_sensor", "water", "Water",
                     build("\"device_class\":\"moisture\",\"state_topic\":\"%s\","
                           "\"value_template\":\"{{ 'ON' if value_json.wet else 'OFF' }}\"",
                           topics_.state));
    publishDiscovery("binary_sensor", "alarm", "Alarm",
                     build("\"device_class\":\"problem\",\"state_topic\":\"%s\","
                           "\"value_template\":\"{{ 'ON' if value_json.alarm else 'OFF' }}\"",
                           topics_.state));
    publishDiscovery(
        "binary_sensor", "sensor_fault", "Sensor fault",
        build("\"device_class\":\"problem\",\"entity_category\":\"diagnostic\","
              "\"state_topic\":\"%s\","
              "\"value_template\":\"{{ 'ON' if value_json.sensor_fault else 'OFF' }}\"",
              topics_.state));
    publishDiscovery("switch", "armed", "Armed",
                     build("\"state_topic\":\"%s\",\"command_topic\":\"%s\","
                           "\"value_template\":\"{{ 'ON' if value_json.armed else 'OFF' }}\"",
                           topics_.state, topics_.armedSet));
    publishDiscovery("switch", "siren_muted", "Siren muted",
                     build("\"state_topic\":\"%s\",\"command_topic\":\"%s\","
                           "\"value_template\":\"{{ 'ON' if value_json.siren_muted else 'OFF' }}\"",
                           topics_.state, topics_.mutedSet));
    publishDiscovery("button", "acknowledge", "Acknowledge",
                     build("\"command_topic\":\"%s\",\"payload_press\":\"PRESS\"", topics_.ackSet));
    publishDiscovery(
        "button", "test_alarm", "Test alarm",
        build("\"command_topic\":\"%s\",\"payload_press\":\"PRESS\"", topics_.testSet));
    publishDiscovery(
        "number", "wet_threshold", "Wet threshold",
        build("\"entity_category\":\"config\",\"min\":100,\"max\":3000,\"step\":10,"
              "\"unit_of_measurement\":\"mV\",\"state_topic\":\"%s\",\"command_topic\":\"%s\","
              "\"value_template\":\"{{ value_json.wet_threshold_mv }}\"",
              topics_.state, topics_.wetThresholdSet));
    publishDiscovery(
        "sensor", "sensor_mv", "Sensor voltage",
        build("\"device_class\":\"voltage\",\"entity_category\":\"diagnostic\","
              "\"unit_of_measurement\":\"mV\",\"state_topic\":\"%s\","
              "\"value_template\":\"{{ value_json.sensor_mv if value_json.sensor_mv is not none "
              "else 'unknown' }}\"",
              topics_.state));
}

void HaBridge::publishState(const Snapshot& s, Milliseconds now) {
    // No reading yet: JSON null so the sensor entity shows "unknown" instead of a fake 0 mV.
    char sensor[16] = "null";
    if (s.sensorMv >= 0) {
        std::snprintf(sensor, sizeof sensor, "%d", s.sensorMv);
    }
    char payload[256];
    const int n =
        std::snprintf(payload, sizeof payload,
                      "{\"state\":\"%s\",\"wet\":%s,\"alarm\":%s,\"armed\":%s,\"siren_muted\":%s,"
                      "\"sensor_fault\":%s,\"sensor_mv\":%s,\"wet_threshold_mv\":%d}",
                      toString(s.state), s.wet ? "true" : "false", s.alarm ? "true" : "false",
                      s.armed ? "true" : "false", s.muted ? "true" : "false",
                      s.sensorFault ? "true" : "false", sensor, s.wetThresholdMv);
    if (n <= 0 || static_cast<size_t>(n) >= sizeof payload) {
        return;
    }
    if (link_.publish(topics_.state, payload, /*retain=*/true)) {
        lastPublished_ = s;
        lastPublishedAt_ = now;
        needsPublish_ = false;
    }
}

void HaBridge::step(Milliseconds now) {
    link_.pump(*this);
    if (!valid_ || !link_.connected()) {
        return;
    }
    const Snapshot s = app_.snapshot();
    if (needsPublish_ || !(s == lastPublished_) ||
        elapsed(now, lastPublishedAt_) >= Milliseconds{kRepublishMs}) {
        publishState(s, now);
    }
}

void HaBridge::onConnected() {
    if (!valid_) {
        return;
    }
    link_.subscribe(topics_.armedSet);
    link_.subscribe(topics_.mutedSet);
    link_.subscribe(topics_.ackSet);
    link_.subscribe(topics_.testSet);
    link_.subscribe(topics_.wetThresholdSet);
    publishDiscoveryAll();
    // Retained "online" overrides the retained "offline" that the broker published for our last
    // will.
    link_.publish(topics_.availability, "online", /*retain=*/true);
    needsPublish_ = true;
}

void HaBridge::onMessage(const char* topic, const char* payload) {
    if (!valid_) {
        return;
    }
    Command command{CommandKind::Unknown, 0};
    if (std::strcmp(topic, topics_.armedSet) == 0) {
        command.kind = std::strcmp(payload, "ON") == 0    ? CommandKind::Arm
                       : std::strcmp(payload, "OFF") == 0 ? CommandKind::Disarm
                                                          : CommandKind::Unknown;
    } else if (std::strcmp(topic, topics_.mutedSet) == 0) {
        command.kind = std::strcmp(payload, "ON") == 0    ? CommandKind::Mute
                       : std::strcmp(payload, "OFF") == 0 ? CommandKind::Unmute
                                                          : CommandKind::Unknown;
    } else if (std::strcmp(topic, topics_.ackSet) == 0) {
        if (std::strcmp(payload, "PRESS") == 0) {
            command.kind = CommandKind::Acknowledge;
        }
    } else if (std::strcmp(topic, topics_.testSet) == 0) {
        if (std::strcmp(payload, "PRESS") == 0) {
            command.kind = CommandKind::TestAlarm;
        }
    } else if (std::strcmp(topic, topics_.wetThresholdSet) == 0) {
        // Home Assistant sends numbers as "450.0"; accept that, reject anything else.
        char* end = nullptr;
        const double v = std::strtod(payload, &end);
        if (end != payload && *end == '\0' && std::isfinite(v) && v >= 0 && v <= 100000) {
            command = {CommandKind::SetWetThreshold, static_cast<int32_t>(std::lround(v))};
        }
    }
    if (command.kind != CommandKind::Unknown) {
        app_.execute(command);
    }
}

}  // namespace wd
