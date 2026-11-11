#include "adapters/esp32/esp32_mqtt_link.h"

#include <Arduino.h>
#include <esp_crt_bundle.h>
#include <esp_random.h>

#include <cstring>

namespace wd {

Esp32MqttLink::Esp32MqttLink() = default;

bool Esp32MqttLink::begin(const DeviceConfig& config, const char* clientId, const char* willTopic) {
    if (config.mqttHost[0] == '\0') {
        return false;
    }
    queue_ = xQueueCreate(8, sizeof(Event));
    if (queue_ == nullptr) {
        return false;
    }

    esp_mqtt_client_config_t cfg = {};
    cfg.broker.address.hostname = config.mqttHost;
    cfg.broker.address.port = config.mqttPort;
    if (config.mqttTls) {
        cfg.broker.address.transport = MQTT_TRANSPORT_OVER_SSL;
        // Verifies the broker certificate (chain and hostname) against the built-in CA bundle.
        // No skip_cert_common_name_check: that would reopen the door to man-in-the-middle.
        cfg.broker.verification.crt_bundle_attach = esp_crt_bundle_attach;
    } else {
        cfg.broker.address.transport = MQTT_TRANSPORT_OVER_TCP;
    }
    cfg.credentials.client_id = clientId;
    if (config.mqttUser[0] != '\0') {
        cfg.credentials.username = config.mqttUser;
        cfg.credentials.authentication.password = config.mqttPassword;
    }
    // Last will: the broker publishes "offline" if we vanish without saying goodbye.
    cfg.session.last_will.topic = willTopic;
    cfg.session.last_will.msg = "offline";
    cfg.session.last_will.msg_len = 0;  // 0: length taken from the NUL-terminated string.
    cfg.session.last_will.qos = 1;
    cfg.session.last_will.retain = 1;
    cfg.session.keepalive = 30;
    // Reconnects are driven from pump() with exponential backoff and jitter instead of the
    // client's fixed interval.
    cfg.network.disable_auto_reconnect = true;
    cfg.network.timeout_ms = 8000;
    cfg.buffer.size = 1024;
    cfg.buffer.out_size = 1024;

    client_ = esp_mqtt_client_init(&cfg);
    if (client_ == nullptr) {
        return false;
    }
    esp_mqtt_client_register_event(client_, MQTT_EVENT_ANY, &Esp32MqttLink::handleEvent, this);
    return true;
}

void Esp32MqttLink::handleEvent(void* arg, esp_event_base_t, int32_t, void* data) {
    static_cast<Esp32MqttLink*>(arg)->onEvent(static_cast<esp_mqtt_event_handle_t>(data));
}

void Esp32MqttLink::onEvent(esp_mqtt_event_handle_t event) {
    switch (event->event_id) {
        case MQTT_EVENT_CONNECTED: {
            connected_ = true;
            Event e{};
            e.kind = 1;
            xQueueSend(queue_, &e, 0);
            break;
        }
        case MQTT_EVENT_DISCONNECTED:
        case MQTT_EVENT_ERROR:
            connected_ = false;
            reconnectNeeded_ = true;
            break;
        case MQTT_EVENT_DATA: {
            // Commands are tiny. Fragmented or oversized messages are dropped rather than
            // truncated: a clipped payload could turn "OFF" semantics into something else.
            const bool whole =
                event->current_data_offset == 0 && event->data_len == event->total_data_len;
            if (whole && event->topic_len > 0 &&
                event->topic_len < static_cast<int>(sizeof(Event::topic)) &&
                event->data_len < static_cast<int>(sizeof(Event::payload))) {
                Event e{};
                e.kind = 2;
                std::memcpy(e.topic, event->topic, static_cast<size_t>(event->topic_len));
                std::memcpy(e.payload, event->data, static_cast<size_t>(event->data_len));
                xQueueSend(queue_, &e, 0);
            }
            break;
        }
        default:
            break;
    }
}

bool Esp32MqttLink::publish(const char* topic, const char* payload, bool retain) {
    if (client_ == nullptr || !connected_) {
        return false;
    }
    // len = 0: length from the NUL-terminated payload. QoS 1 for retained state, QoS 0 otherwise.
    return esp_mqtt_client_publish(client_, topic, payload, 0, retain ? 1 : 0, retain ? 1 : 0) >= 0;
}

bool Esp32MqttLink::subscribe(const char* topic) {
    // The generic esp_mqtt_client_subscribe macro uses C11 _Generic; the _single function is the
    // plain symbol behind it.
    return client_ != nullptr && esp_mqtt_client_subscribe_single(client_, topic, 1) >= 0;
}

void Esp32MqttLink::pump(IMqttListener& listener) {
    if (client_ == nullptr) {
        return;
    }
    const uint32_t now = static_cast<uint32_t>(millis());

    if (!started_) {
        if (networkUp_ && esp_mqtt_client_start(client_) == ESP_OK) {
            started_ = true;
        }
    } else if (reconnectNeeded_) {
        if (!reconnectScheduled_) {
            reconnectScheduled_ = true;
            reconnectAtMs_ = now + backoff_.nextDelay(esp_random()).value();
        } else if (networkUp_ && static_cast<int32_t>(now - reconnectAtMs_) >= 0) {
            reconnectScheduled_ = false;
            reconnectNeeded_ = false;
            esp_mqtt_client_reconnect(client_);
        }
    }

    Event e;
    while (xQueueReceive(queue_, &e, 0) == pdTRUE) {
        if (e.kind == 1) {
            backoff_.reset();
            listener.onConnected();
        } else if (e.kind == 2) {
            listener.onMessage(e.topic, e.payload);
        }
    }
}

}  // namespace wd
