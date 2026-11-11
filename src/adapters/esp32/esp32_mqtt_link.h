#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <mqtt_client.h>

#include "app/device_config.h"
#include "domain/backoff.h"
#include "ports/ports.h"

namespace wd {

// MQTT over the ESP-IDF client (Espressif-maintained, ships with the framework: no third-party
// dependency). The client runs in its own task; everything it reports is copied into a queue and
// handed to the loop task by pump(), so application state is never touched from two tasks.
class Esp32MqttLink : public IMqttLink {
public:
    Esp32MqttLink();

    // Returns false if MQTT is disabled (no host) or the client could not be created.
    bool begin(const DeviceConfig& config, const char* clientId, const char* willTopic);
    void setNetworkUp(bool up) { networkUp_ = up; }

    bool connected() override { return connected_; }
    bool publish(const char* topic, const char* payload, bool retain) override;
    bool subscribe(const char* topic) override;
    void pump(IMqttListener& listener) override;

private:
    struct Event {
        uint8_t kind;  // 1 = connected, 2 = message
        char topic[96];
        char payload[48];
    };

    static void handleEvent(void* arg, esp_event_base_t base, int32_t id, void* data);
    void onEvent(esp_mqtt_event_handle_t event);

    esp_mqtt_client_handle_t client_{nullptr};
    QueueHandle_t queue_{nullptr};
    // Written by the MQTT task, read by the loop task: volatile is enough for single-word flags.
    volatile bool connected_{false};
    volatile bool reconnectNeeded_{false};
    bool started_{false};
    bool networkUp_{false};
    bool reconnectScheduled_{false};
    uint32_t reconnectAtMs_{0};
    Backoff backoff_{Milliseconds{2000}, Milliseconds{300000}};
};

}  // namespace wd
