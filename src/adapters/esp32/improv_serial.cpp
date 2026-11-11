#include "adapters/esp32/improv_serial.h"

#include <Arduino.h>
#include <WiFi.h>
#include <improv.h>

#include <string>
#include <vector>

#include "app/version.h"

namespace wd {

namespace {
constexpr uint32_t kPacketTimeoutMs = 500;
constexpr uint32_t kConnectTimeoutMs = 20000;
constexpr int kMaxNetworks = 20;
constexpr const char* kHeader = "IMPROV";
}  // namespace

bool ImprovSerial::feed(uint8_t byte, uint32_t nowMs) {
    // A half-received packet that went quiet must not swallow the next console byte.
    if (position_ > 0 && nowMs - lastByteAtMs_ > kPacketTimeoutMs) {
        position_ = 0;
    }
    if (position_ == 0 && byte != 'I') {
        return false;
    }
    if (position_ >= sizeof buffer_) {
        position_ = 0;
        return false;
    }
    lastByteAtMs_ = nowMs;
    buffer_[position_] = byte;

    const bool accepted = improv::parse_improv_serial_byte(
        position_, byte, buffer_,
        [this, nowMs](improv::ImprovCommand command) {
            handleCommand(command.command, command.ssid.c_str(), command.password.c_str(), nowMs);
            return true;
        },
        [this](improv::Error error) { sendError(error); });

    // The last byte of a packet is the checksum at index 9 + length. The SDK reports "accepted"
    // for a handled command, so completion is tracked here to restart framing on the next byte.
    const bool complete = position_ >= 9 && position_ == 9u + buffer_[8];
    if (!accepted || complete) {
        position_ = 0;
    } else {
        ++position_;
    }
    return true;
}

void ImprovSerial::sendPacket(uint8_t type, const uint8_t* data, size_t length) {
    uint8_t packet[272];
    if (length > 255) {
        return;
    }
    size_t n = 0;
    for (const char* h = kHeader; *h != '\0'; ++h) {
        packet[n++] = static_cast<uint8_t>(*h);
    }
    packet[n++] = improv::IMPROV_SERIAL_VERSION;
    packet[n++] = type;
    packet[n++] = static_cast<uint8_t>(length);
    for (size_t i = 0; i < length; ++i) {
        packet[n++] = data[i];
    }
    uint8_t checksum = 0;
    for (size_t i = 0; i < n; ++i) {
        checksum = static_cast<uint8_t>(checksum + packet[i]);
    }
    packet[n++] = checksum;
    Serial.write(packet, n);
}

void ImprovSerial::sendState() {
    sendPacket(improv::TYPE_CURRENT_STATE, &state_, 1);
}

void ImprovSerial::sendError(uint8_t error) {
    sendPacket(improv::TYPE_ERROR_STATE, &error, 1);
}

void ImprovSerial::sendRpcResult(int command, const char* const* strings, size_t count) {
    std::vector<std::string> datum;
    for (size_t i = 0; i < count; ++i) {
        datum.emplace_back(strings[i]);
    }
    // Without the inner checksum: in serial framing the packet checksum covers the data. The
    // vector may carry a trailing placeholder byte, so the length is derived from the data
    // length field (byte 1) rather than from vector size.
    const std::vector<uint8_t> response =
        improv::build_rpc_response(static_cast<improv::Command>(command), datum, false);
    sendPacket(improv::TYPE_RPC_RESPONSE, response.data(), 2u + response[1]);
}

void ImprovSerial::handleCommand(int command, const char* ssid, const char* password,
                                 uint32_t nowMs) {
    switch (command) {
        case improv::WIFI_SETTINGS:
            if (ssid[0] == '\0') {
                sendError(improv::ERROR_INVALID_RPC);
                return;
            }
            state_ = improv::STATE_PROVISIONING;
            sendState();
            WiFi.begin(ssid, password);
            provisioning_ = true;
            provisioningStartedMs_ = nowMs;
            log_.line("improv: connecting to the submitted network");
            return;
        case improv::GET_CURRENT_STATE:  // Same value as IDENTIFY (0x02).
            sendState();
            return;
        case improv::GET_DEVICE_INFO: {
            const char* info[] = {"Wasseralarm", kFirmwareVersion, "ESP32", "Wasseralarm"};
            sendRpcResult(improv::GET_DEVICE_INFO, info, 4);
            return;
        }
        case improv::GET_WIFI_NETWORKS:
            // Asynchronous: a blocking scan takes seconds and the loop must keep running.
            WiFi.scanNetworks(/*async=*/true);
            scanning_ = true;
            return;
        default:
            sendError(improv::ERROR_UNKNOWN_RPC);
            return;
    }
}

void ImprovSerial::finishScan() {
    const int16_t found = WiFi.scanComplete();
    if (found == WIFI_SCAN_RUNNING) {
        return;
    }
    scanning_ = false;
    for (int i = 0; i < found && i < kMaxNetworks; ++i) {
        const String ssid = WiFi.SSID(static_cast<uint8_t>(i));
        const String rssi = String(WiFi.RSSI(static_cast<uint8_t>(i)));
        const char* secured =
            WiFi.encryptionType(static_cast<uint8_t>(i)) == WIFI_AUTH_OPEN ? "NO" : "YES";
        const char* row[] = {ssid.c_str(), rssi.c_str(), secured};
        sendRpcResult(improv::GET_WIFI_NETWORKS, row, 3);
    }
    sendRpcResult(improv::GET_WIFI_NETWORKS, nullptr, 0);  // Empty result ends the list.
    WiFi.scanDelete();
}

void ImprovSerial::step(uint32_t nowMs) {
    if (scanning_) {
        finishScan();
    }
    if (!provisioning_) {
        return;
    }
    if (WiFi.status() == WL_CONNECTED) {
        provisioning_ = false;
        state_ = improv::STATE_PROVISIONED;
        sendState();
        sendRpcResult(improv::WIFI_SETTINGS, nullptr, 0);
        log_.line("improv: connected, credentials stored");
    } else if (nowMs - provisioningStartedMs_ > kConnectTimeoutMs) {
        provisioning_ = false;
        WiFi.disconnect();
        state_ = improv::STATE_AUTHORIZED;
        sendError(improv::ERROR_UNABLE_TO_CONNECT);
        sendState();
        log_.line("improv: could not connect");
    }
}

}  // namespace wd
