#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

#include "app/device_config.h"
#include "ports/ports.h"

namespace wd {

// ntfy push over HTTPS. send() only enqueues; a dedicated task performs the request, because a
// TLS handshake over a weak link takes seconds and must never stall the loop (task watchdog: 5 s).
class Esp32PushSender : public IPushSender {
public:
    // Returns false if ntfy is disabled (empty topic) or the worker could not be started.
    bool begin(const DeviceConfig& config);
    bool send(const char* title, const char* message, PushPriority priority) override;

private:
    struct Job {
        char title[48];
        char message[96];
        uint8_t priority;
        uint32_t enqueuedMs;
    };

    static void run(void* arg);
    bool post(const Job& job) const;

    QueueHandle_t queue_{nullptr};
    char url_[128]{};
};

}  // namespace wd
