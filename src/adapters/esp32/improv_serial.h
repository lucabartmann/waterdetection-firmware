#pragma once

#include <cstddef>
#include <cstdint>

#include "ports/ports.h"

namespace wd {

// Improv Wi-Fi over the USB serial port (https://www.improv-wifi.com): lets a Chromium browser
// provision WiFi through the USB cable with no toolchain installed. Packet parsing comes from the
// official improv SDK; this class frames packets, drives WiFi and answers the RPC commands.
//
// Improv packets and plain-text console lines share the same port. Improv packets always start
// with 'I' (the "IMPROV" header) and no console command does, so one byte stream can carry both.
class ImprovSerial {
public:
    explicit ImprovSerial(ILog& log) : log_(log) {}

    // Offers one received byte. Returns true if it belonged to an Improv packet (consumed).
    bool feed(uint8_t byte, uint32_t nowMs);
    // Advances provisioning attempts and WiFi scans without blocking.
    void step(uint32_t nowMs);

private:
    void handleCommand(int command, const char* ssid, const char* password, uint32_t nowMs);
    void sendState();
    void sendError(uint8_t error);
    void sendPacket(uint8_t type, const uint8_t* data, size_t length);
    void sendRpcResult(int command, const char* const* strings, size_t count);
    void finishScan();

    ILog& log_;
    uint8_t buffer_[272]{};
    size_t position_{0};
    uint32_t lastByteAtMs_{0};
    uint8_t state_{0x02};  // improv::STATE_AUTHORIZED: no extra authorization step.
    bool provisioning_{false};
    uint32_t provisioningStartedMs_{0};
    bool scanning_{false};
};

}  // namespace wd
