#include "adapters/esp32/esp32_push_sender.h"

#include <Arduino.h>
#include <WiFi.h>
#include <esp_crt_bundle.h>
#include <esp_http_client.h>

#include <cstdio>
#include <cstring>

namespace wd {

namespace {
// A push stays eligible for 30 minutes: long enough to ride out a router reboot, short enough that
// a stale "water detected" is not delivered hours later.
constexpr uint32_t kMaxAgeMs = 30UL * 60UL * 1000UL;
constexpr TickType_t kRetryDelay = pdMS_TO_TICKS(5000);

void copy(char* dst, size_t size, const char* src) {
    std::snprintf(dst, size, "%s", src);
}
}  // namespace

bool Esp32PushSender::begin(const DeviceConfig& config) {
    if (config.ntfyTopic[0] == '\0') {
        return false;
    }
    const int n = std::snprintf(url_, sizeof url_, "%s/%s", config.ntfyServer, config.ntfyTopic);
    if (n <= 0 || static_cast<size_t>(n) >= sizeof url_) {
        url_[0] = '\0';
        return false;
    }
    queue_ = xQueueCreate(8, sizeof(Job));
    if (queue_ == nullptr) {
        return false;
    }
    return xTaskCreate(&Esp32PushSender::run, "ntfy", 8192, this, 1, nullptr) == pdPASS;
}

bool Esp32PushSender::send(const char* title, const char* message, PushPriority priority) {
    if (queue_ == nullptr) {
        return false;
    }
    Job job{};
    copy(job.title, sizeof job.title, title);
    copy(job.message, sizeof job.message, message);
    job.priority = static_cast<uint8_t>(priority);
    job.enqueuedMs = static_cast<uint32_t>(millis());
    // Never blocks: a full queue drops the message rather than stalling the alarm logic.
    return xQueueSend(queue_, &job, 0) == pdTRUE;
}

void Esp32PushSender::run(void* arg) {
    auto* self = static_cast<Esp32PushSender*>(arg);
    Job job;
    for (;;) {
        if (xQueueReceive(self->queue_, &job, portMAX_DELAY) != pdTRUE) {
            continue;
        }
        // An alarm push is the one message that must not be lost to a flaky link, so keep trying
        // (including while WiFi is down) until it is delivered or too old to matter.
        while (static_cast<uint32_t>(millis()) - job.enqueuedMs < kMaxAgeMs) {
            if (WiFi.status() == WL_CONNECTED && self->post(job)) {
                break;
            }
            vTaskDelay(kRetryDelay);
        }
    }
}

bool Esp32PushSender::post(const Job& job) const {
    esp_http_client_config_t cfg = {};
    cfg.url = url_;
    cfg.method = HTTP_METHOD_POST;
    cfg.timeout_ms = 8000;
    // Verifies the server certificate against the built-in CA bundle. Never switched off.
    cfg.crt_bundle_attach = esp_crt_bundle_attach;

    esp_http_client_handle_t client = esp_http_client_init(&cfg);
    if (client == nullptr) {
        return false;
    }
    char priority[4];
    std::snprintf(priority, sizeof priority, "%u", static_cast<unsigned>(job.priority));
    esp_http_client_set_header(client, "Title", job.title);
    esp_http_client_set_header(client, "Priority", priority);
    esp_http_client_set_header(client, "Content-Type", "text/plain");
    esp_http_client_set_post_field(client, job.message, static_cast<int>(std::strlen(job.message)));

    const esp_err_t err = esp_http_client_perform(client);
    const int status = esp_http_client_get_status_code(client);
    esp_http_client_cleanup(client);
    return err == ESP_OK && status >= 200 && status < 300;
}

}  // namespace wd
